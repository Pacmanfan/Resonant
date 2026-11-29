#include "metastructure/CellAssembly.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::metastructure {

namespace {
using json = nlohmann::json;

bool lengthKey(std::string_view key, int& axis)
{
    if (key == "lattice.a") {
        axis = 0;
        return true;
    }
    if (key == "lattice.b") {
        axis = 1;
        return true;
    }
    return false;
}

// A graded cell length stretches the cell along its own translation only, so that the cells still tile.
Status applyParameter(UnitCell& cell, std::string_view key, double value)
{
    int axis = 0;
    if (lengthKey(key, axis)) {
        if (axis >= cell.lattice.dimensions)
            return Status::failure("the lattice has no second translation");
        if (!(value > 0.0))
            return Status::failure("a lattice length must be positive");
        const Lattice before = cell.lattice;
        const double s = value / before.vectors[static_cast<size_t>(axis)].norm();
        cell.lattice = axis == 0 ? before.scaled(s, 1.0) : before.scaled(1.0, s);
        for (CellRegion& r : cell.regions)
            if (r.shape.kind != ShapeKind::Slab)
                r.shape.centre = cell.lattice.position(before.fractional(r.shape.centre));
        for (EmbeddedResonator& r : cell.resonators)
            r.position = cell.lattice.position(before.fractional(r.position));
        return Status::success();
    }
    return cell.setParameter(key, value);
}

json vecJson(const Vec3& v)
{
    return json::array({v.x(), v.y(), v.z()});
}
}  // namespace

std::string_view toString(DefectKind kind)
{
    switch (kind) {
    case DefectKind::Missing: return "missing";
    case DefectKind::Modified: return "modified";
    case DefectKind::Replaced: return "replaced";
    }
    return "missing";
}

std::string_view toString(GradingProfile profile)
{
    switch (profile) {
    case GradingProfile::Linear: return "linear";
    case GradingProfile::Power: return "power";
    case GradingProfile::Table: return "table";
    }
    return "linear";
}

std::string_view toString(Periodicity periodicity)
{
    return periodicity == Periodicity::Finite ? "finite" : "infinite-approximation";
}

double Grading::valueAt(int index, int count) const
{
    if (profile == GradingProfile::Table)
        return table.empty() ? start : table[static_cast<size_t>(std::clamp(index, 0, static_cast<int>(table.size()) - 1))];
    double s = 0.0;
    if (symmetric) {
        const double middle = 0.5 * (count - 1);
        s = middle > 0.0 ? std::abs(index - middle) / middle : 0.0;
    } else {
        s = count > 1 ? static_cast<double>(index) / (count - 1) : 0.0;
    }
    if (profile == GradingProfile::Power)
        s = std::pow(s, exponent);
    return start + (end - start) * s;
}

const std::string& RegionHit::materialId() const
{
    static const std::string none;
    if (region)
        return region->materialId;
    return cell ? cell->matrixMaterialId : none;
}

size_t Assembly::cellCount() const
{
    return static_cast<size_t>(std::max(counts[0], 0)) * static_cast<size_t>(std::max(counts[1], 0)) * static_cast<size_t>(std::max(counts[2], 0));
}

Result<UnitCell> Assembly::cellAt(int i, int j, int k) const
{
    using R = Result<UnitCell>;
    const std::array<int, 3> index{i, j, k};
    for (int a = 0; a < 3; ++a)
        if (index[static_cast<size_t>(a)] < 0 || index[static_cast<size_t>(a)] >= counts[static_cast<size_t>(a)])
            return R::failure("cell (" + std::to_string(i) + ", " + std::to_string(j) + ", " + std::to_string(k) + ") is outside the assembly");
    UnitCell c = cell;
    for (const Grading& g : gradings) {
        if (g.axis < 0 || g.axis >= cell.lattice.dimensions)
            return R::failure("grading of '" + g.parameter + "': axis " + std::to_string(g.axis) + " is not a translation of the lattice");
        int lengthAxis = 0;
        if (lengthKey(g.parameter, lengthAxis) && lengthAxis != g.axis)
            return R::failure("grading of '" + g.parameter + "' along translation " + std::to_string(g.axis + 1) +
                              ": a cell length can only vary along its own translation, or the cells would not tile");
        if (g.profile == GradingProfile::Table && static_cast<int>(g.table.size()) != counts[static_cast<size_t>(g.axis)])
            return R::failure("grading of '" + g.parameter + "': the table needs one value per cell along its axis (" +
                              std::to_string(counts[static_cast<size_t>(g.axis)]) + ")");
        const double v = g.valueAt(index[static_cast<size_t>(g.axis)], counts[static_cast<size_t>(g.axis)]);
        if (Status s = applyParameter(c, g.parameter, v); !s.ok())
            return R::failure("grading: " + s.message());
    }
    for (const CellDefect& d : defects) {
        if (d.index != index)
            continue;
        switch (d.kind) {
        case DefectKind::Missing:
            c.regions.clear();
            c.resonators.clear();
            c.interfaces.clear();
            break;
        case DefectKind::Modified:
            for (const auto& [key, value] : d.parameters) {
                int axis = 0;
                if (lengthKey(key, axis))
                    return R::failure("defect at (" + std::to_string(i) + ", " + std::to_string(j) + ", " + std::to_string(k) +
                                      "): one cell cannot change its lattice length; grade the length instead");
                if (Status s = c.setParameter(key, value); !s.ok())
                    return R::failure("defect at (" + std::to_string(i) + ", " + std::to_string(j) + ", " + std::to_string(k) + "): " + s.message());
            }
            break;
        case DefectKind::Replaced: {
            if (!d.replacement)
                return R::failure("a replaced cell needs its replacement");
            const Lattice kept = c.lattice;
            if (!(d.replacement->lattice == cell.lattice))
                return R::failure("defect at (" + std::to_string(i) + ", " + std::to_string(j) + ", " + std::to_string(k) +
                                  "): the replacement must have the lattice of the assembly's cell");
            c = *d.replacement;
            // Keep the graded dimensions of this position.
            for (CellRegion& r : c.regions)
                if (r.shape.kind != ShapeKind::Slab)
                    r.shape.centre = kept.position(cell.lattice.fractional(r.shape.centre));
            c.lattice = kept;
            break;
        }
        }
    }
    for (const MaterialAssignment& m : assignments) {
        if (m.cell && *m.cell != index)
            continue;
        if (m.level == "cell") {
            c.matrixMaterialId = m.materialId;
        } else if (m.level == "interface") {
            for (CellInterface& f : c.interfaces)
                if (f.id == m.target)
                    f.materialId = m.materialId;
        } else {
            for (CellRegion& r : c.regions) {
                const bool role = m.level == "region" || (m.level == "inclusion" && (r.role == RegionRole::Inclusion || r.role == RegionRole::Resonator)) ||
                                  (m.level == "layer" && r.role == RegionRole::Layer);
                const bool named = m.level == "region" ? r.id == m.target : (m.target.empty() || r.id == m.target);
                if (role && named) {
                    r.materialId = m.materialId;
                    if (r.role == RegionRole::Void)
                        r.role = RegionRole::Inclusion;  // a void that is given a material is no longer a void
                }
            }
        }
    }
    return c;
}

Result<ResolvedAssembly> Assembly::resolve() const
{
    using R = Result<ResolvedAssembly>;
    if (Status s = cell.lattice.validate(); !s.ok())
        return R::failure(s.message());
    const int dims = cell.lattice.dimensions;
    for (int a = 0; a < 3; ++a) {
        if (counts[static_cast<size_t>(a)] < 1)
            return R::failure("an assembly needs at least one cell along each translation");
        if (a >= dims && counts[static_cast<size_t>(a)] != 1)
            return R::failure("the lattice has " + std::to_string(dims) + " translation(s); the count along the others must be 1");
    }
    if (cellCount() > 4000000)
        return R::failure("the assembly has more than 4,000,000 cells");
    ResolvedAssembly r;
    r.counts_ = counts;
    r.dimensions_ = dims;
    r.origin_ = origin;
    r.placed_ = placed;
    Mat3 dirs;
    for (int a = 0; a < 3; ++a) {
        r.directions_[static_cast<size_t>(a)] = cell.lattice.vectors[static_cast<size_t>(a)].normalized();
        dirs.col(a) = r.directions_[static_cast<size_t>(a)];
    }
    r.inverseDirections_ = dirs.inverse();
    r.cells_.reserve(cellCount());
    for (int k = 0; k < counts[2]; ++k)
        for (int j = 0; j < counts[1]; ++j)
            for (int i = 0; i < counts[0]; ++i) {
                auto c = cellAt(i, j, k);
                if (!c)
                    return R::failure(c.message());
                r.cells_.push_back(std::move(c.value()));
            }
    // Cumulative lengths: the cells of one index along a translation share its length (a length is graded
    // only along its own translation).
    for (int a = 0; a < 3; ++a) {
        std::vector<double>& o = r.offsets_[static_cast<size_t>(a)];
        o.assign(1, 0.0);
        for (int n = 0; n < counts[static_cast<size_t>(a)]; ++n) {
            const UnitCell& c = r.cells_[r.flat(a == 0 ? n : 0, a == 1 ? n : 0, a == 2 ? n : 0)];
            o.push_back(o.back() + (a < dims ? c.lattice.vectors[static_cast<size_t>(a)].norm() : 1.0));
        }
    }
    Vec3 lo = Vec3::Constant(std::numeric_limits<double>::infinity()), hi = -lo;
    const auto grow = [&](const Vec3& p) {
        lo = lo.cwiseMin(p);
        hi = hi.cwiseMax(p);
    };
    for (int c = 0; c < (1 << dims); ++c) {
        Vec3 p = origin;
        for (int a = 0; a < dims; ++a)
            if (c & (1 << a))
                p += r.offsets_[static_cast<size_t>(a)].back() * r.directions_[static_cast<size_t>(a)];
        grow(p);
    }
    for (const PlacedCell& pc : placed) {
        if (Status s = pc.cell.lattice.validate(); !s.ok())
            return R::failure("placed cell '" + pc.cell.id + "': " + s.message());
        for (int c = 0; c < (1 << pc.cell.lattice.dimensions); ++c) {
            Vec3 p = pc.origin;
            for (int a = 0; a < pc.cell.lattice.dimensions; ++a)
                if (c & (1 << a))
                    p += pc.cell.lattice.vectors[static_cast<size_t>(a)];
            grow(p);
        }
    }
    r.min_ = lo;
    r.max_ = hi;
    return r;
}

const UnitCell& ResolvedAssembly::cell(int i, int j, int k) const
{
    return cells_[flat(i, j, k)];
}

Vec3 ResolvedAssembly::cellOrigin(int i, int j, int k) const
{
    return origin_ + offsets_[0][static_cast<size_t>(i)] * directions_[0] + (dimensions_ > 1 ? offsets_[1][static_cast<size_t>(j)] : 0.0) * directions_[1] +
           (dimensions_ > 2 ? offsets_[2][static_cast<size_t>(k)] : 0.0) * directions_[2];
}

RegionHit ResolvedAssembly::at(const Vec3& point) const
{
    RegionHit hit;
    // Placed cells lie on top of the periodic arrangement.
    for (size_t n = placed_.size(); n-- > 0;) {
        const PlacedCell& pc = placed_[n];
        const Vec3 f = pc.cell.lattice.fractional(point - pc.origin);
        bool in = true;
        for (int a = 0; a < pc.cell.lattice.dimensions && in; ++a)
            in = f[a] >= 0.0 && f[a] < 1.0;
        if (in) {
            hit.inside = true;
            hit.placed = static_cast<int>(n);
            hit.index = {-1, -1, -1};
            hit.cell = &pc.cell;
            hit.region = pc.cell.regionAt(point - pc.origin);
            return hit;
        }
    }
    const Vec3 along = inverseDirections_ * (point - origin_);  // lengths along each translation
    std::array<int, 3> index{0, 0, 0};
    for (int a = 0; a < dimensions_; ++a) {
        const std::vector<double>& o = offsets_[static_cast<size_t>(a)];
        if (along[a] < 0.0 || along[a] >= o.back())
            return hit;
        index[static_cast<size_t>(a)] = static_cast<int>(std::upper_bound(o.begin(), o.end(), along[a]) - o.begin()) - 1;
    }
    hit.inside = true;
    hit.index = index;
    hit.cell = &cells_[flat(index[0], index[1], index[2])];
    hit.region = hit.cell->regionAt(point - cellOrigin(index[0], index[1], index[2]));
    return hit;
}

std::vector<std::string> ResolvedAssembly::materialIds() const
{
    std::set<std::string> ids;
    const auto add = [&](const UnitCell& c) {
        ids.insert(c.matrixMaterialId);
        for (const CellRegion& r : c.regions)
            ids.insert(r.materialId);
    };
    for (const UnitCell& c : cells_)
        add(c);
    for (const PlacedCell& p : placed_)
        add(p.cell);
    ids.erase(std::string());
    return {ids.begin(), ids.end()};
}

std::vector<CellIssue> Assembly::validate() const
{
    std::vector<CellIssue> issues = cell.validate();
    const auto error = [&](std::string code, std::string message) { issues.push_back({"error", std::move(code), std::move(message)}); };
    for (const CellIssue& i : issues)
        if (i.severity == "error")
            return issues;
    for (int a = 0; a < 3; ++a) {
        if (counts[static_cast<size_t>(a)] < 1)
            error("counts", "an assembly needs at least one cell along each translation");
        else if (a >= cell.lattice.dimensions && counts[static_cast<size_t>(a)] != 1)
            error("counts", "the count along a direction that is not a translation of the lattice must be 1");
    }
    std::set<std::array<int, 3>> seen;
    for (const CellDefect& d : defects) {
        bool in = true;
        for (int a = 0; a < 3; ++a)
            in = in && d.index[static_cast<size_t>(a)] >= 0 && d.index[static_cast<size_t>(a)] < counts[static_cast<size_t>(a)];
        if (!in)
            error("defect.index", "a defect lies outside the assembly");
        else if (!seen.insert(d.index).second)
            error("defect.index", "two defects name the same cell");
        if (d.kind == DefectKind::Modified && d.parameters.empty())
            error("defect.parameters", "a modified cell needs the parameters it changes");
    }
    for (const Grading& g : gradings) {
        if (!cell.parameter(g.parameter))
            error("grading.parameter", "grading: the cell has no parameter '" + g.parameter + "'");
        if (g.profile == GradingProfile::Power && !(g.exponent > 0.0))
            error("grading.exponent", "grading of '" + g.parameter + "': the exponent must be positive");
    }
    for (const MaterialAssignment& m : assignments) {
        static const std::set<std::string> levels{"cell", "region", "inclusion", "layer", "interface"};
        if (!levels.count(m.level)) {
            error("assignment.level", "material assignment: unknown level '" + m.level + "' (cell, region, inclusion, layer, interface)");
            continue;
        }
        if (m.materialId.empty())
            error("assignment.material", "a material assignment at level '" + m.level + "' names no material");
        if (m.cell) {
            bool in = true;
            for (int a = 0; a < 3; ++a)
                in = in && (*m.cell)[static_cast<size_t>(a)] >= 0 && (*m.cell)[static_cast<size_t>(a)] < counts[static_cast<size_t>(a)];
            if (!in)
                error("assignment.cell", "a material assignment names a cell outside the assembly");
        }
        // The target must exist in the cell it applies to (the assembly's cell, or the replacement at that position).
        const UnitCell* where = &cell;
        if (m.cell)
            for (const CellDefect& d : defects)
                if (d.index == *m.cell && d.kind == DefectKind::Replaced && d.replacement)
                    where = &*d.replacement;
        bool found = m.level == "cell";
        if (m.level == "interface") {
            for (const CellInterface& f : where->interfaces)
                found = found || f.id == m.target;
        } else if (m.level != "cell") {
            for (const CellRegion& r : where->regions) {
                const bool role = m.level == "region" || (m.level == "inclusion" && (r.role == RegionRole::Inclusion || r.role == RegionRole::Resonator)) ||
                                  (m.level == "layer" && r.role == RegionRole::Layer);
                found = found || (role && (m.level == "region" ? r.id == m.target : (m.target.empty() || r.id == m.target)));
            }
        }
        if (!found)
            error("assignment.target", "material assignment at level '" + m.level + "': nothing named '" + m.target + "' of that level in the cell");
    }
    for (const CellIssue& i : issues)
        if (i.severity == "error")
            return issues;
    if (cellCount() > 4000000) {
        error("counts", "the assembly has more than 4,000,000 cells");
        return issues;
    }
    // Every resolved cell: a graded radius may outgrow its cell, a defect may break a rule.
    std::set<std::string> reported;
    for (int k = 0; k < counts[2]; ++k)
        for (int j = 0; j < counts[1]; ++j)
            for (int i = 0; i < counts[0]; ++i) {
                auto c = cellAt(i, j, k);
                const std::string where = "cell (" + std::to_string(i) + ", " + std::to_string(j) + ", " + std::to_string(k) + "): ";
                if (!c) {
                    if (reported.insert(c.message()).second)
                        error("cell", c.message());
                    continue;
                }
                for (const CellIssue& issue : c.value().validate())
                    if (issue.severity == "error" && reported.insert(issue.code + issue.message).second)
                        error(issue.code, where + issue.message);
            }
    for (const PlacedCell& p : placed)
        for (const CellIssue& issue : p.cell.validate())
            if (issue.severity == "error")
                error(issue.code, "placed cell '" + p.cell.id + "': " + issue.message);
    return issues;
}

bool Assembly::valid() const
{
    for (const CellIssue& i : validate())
        if (i.severity == "error")
            return false;
    return true;
}

std::vector<std::string> Assembly::parameterKeys() const
{
    std::vector<std::string> keys = cell.parameterKeys();
    for (int a = 0; a < cell.lattice.dimensions; ++a)
        keys.push_back("counts." + std::to_string(a + 1));
    for (size_t n = 0; n < gradings.size(); ++n) {
        const std::string p = "grading/" + std::to_string(n) + "/";
        if (gradings[n].profile != GradingProfile::Table) {
            keys.push_back(p + "start");
            keys.push_back(p + "end");
        }
        if (gradings[n].profile == GradingProfile::Power)
            keys.push_back(p + "exponent");
    }
    return keys;
}

Result<double> Assembly::parameter(std::string_view key) const
{
    if (key.starts_with("counts.") && key.size() == 8 && key[7] >= '1' && key[7] <= '3')
        return static_cast<double>(counts[static_cast<size_t>(key[7] - '1')]);
    if (key.starts_with("grading/")) {
        const size_t slash = key.rfind('/');
        const std::string n(key.substr(8, slash - 8));
        const std::string_view field = key.substr(slash + 1);
        if (!n.empty() && std::all_of(n.begin(), n.end(), [](char c) { return c >= '0' && c <= '9'; }) && std::stoul(n) < gradings.size()) {
            const Grading& g = gradings[std::stoul(n)];
            if (field == "start") return g.start;
            if (field == "end") return g.end;
            if (field == "exponent") return g.exponent;
        }
        return Result<double>::failure("the assembly has no parameter '" + std::string(key) + "'");
    }
    return cell.parameter(key);
}

Status Assembly::setParameter(std::string_view key, double value)
{
    if (key.starts_with("counts.") && key.size() == 8 && key[7] >= '1' && key[7] <= '3') {
        if (!(value >= 1.0) || value != std::floor(value))
            return Status::failure("a cell count is a whole number of at least 1");
        counts[static_cast<size_t>(key[7] - '1')] = static_cast<int>(value);
        return Status::success();
    }
    if (key.starts_with("grading/")) {
        const size_t slash = key.rfind('/');
        const std::string n(key.substr(8, slash - 8));
        const std::string_view field = key.substr(slash + 1);
        if (!n.empty() && std::all_of(n.begin(), n.end(), [](char c) { return c >= '0' && c <= '9'; }) && std::stoul(n) < gradings.size()) {
            Grading& g = gradings[std::stoul(n)];
            if (field == "start") { g.start = value; return Status::success(); }
            if (field == "end") { g.end = value; return Status::success(); }
            if (field == "exponent") { g.exponent = value; return Status::success(); }
        }
        return Status::failure("the assembly has no parameter '" + std::string(key) + "'");
    }
    return cell.setParameter(key, value);
}

json Assembly::toJson() const
{
    json ds = json::array();
    for (const CellDefect& d : defects) {
        json j{{"index", d.index}, {"kind", std::string(toString(d.kind))}};
        if (!d.parameters.empty())
            j["parameters"] = d.parameters;
        if (d.replacement)
            j["replacement"] = d.replacement->toJson();
        if (!d.note.empty())
            j["note"] = d.note;
        ds.push_back(j);
    }
    json gs = json::array();
    for (const Grading& g : gradings) {
        json j{{"parameter", g.parameter}, {"axis", g.axis}, {"profile", std::string(toString(g.profile))}, {"symmetric", g.symmetric}};
        if (g.profile == GradingProfile::Table)
            j["table"] = g.table;
        else {
            j["start"] = g.start;
            j["end"] = g.end;
        }
        if (g.profile == GradingProfile::Power)
            j["exponent"] = g.exponent;
        gs.push_back(j);
    }
    json as = json::array();
    for (const MaterialAssignment& m : assignments) {
        json j{{"level", m.level}, {"target", m.target}, {"material", m.materialId}};
        if (m.cell)
            j["cell"] = *m.cell;
        if (!m.note.empty())
            j["note"] = m.note;
        as.push_back(j);
    }
    json ps = json::array();
    for (const PlacedCell& p : placed)
        ps.push_back({{"origin", vecJson(p.origin)}, {"cell", p.cell.toJson()}});
    return {{"id", id}, {"name", name}, {"cell", cell.toJson()}, {"counts", counts}, {"origin", vecJson(origin)}, {"defects", ds},
            {"gradings", gs}, {"assignments", as}, {"placed", ps}, {"periodicity", std::string(toString(periodicity))}};
}

Result<Assembly> Assembly::fromJson(const json& value)
{
    using R = Result<Assembly>;
    if (!value.is_object() || !value.contains("cell"))
        return R::failure("an assembly is an object with a cell and counts");
    try {
        Assembly a;
        a.id = value.value("id", std::string());
        a.name = value.value("name", std::string());
        auto c = UnitCell::fromJson(value["cell"]);
        if (!c)
            return R::failure(c.message());
        a.cell = c.value();
        const auto readIndex = [](const json& v, std::array<int, 3>& out, int fill) {
            if (!v.is_array() || v.empty() || v.size() > 3)
                return false;
            out = {fill, fill, fill};
            for (size_t i = 0; i < v.size(); ++i) {
                if (!v[i].is_number_integer())
                    return false;
                out[i] = v[i].get<int>();
            }
            return true;
        };
        if (value.contains("counts") && !readIndex(value["counts"], a.counts, 1))
            return R::failure("counts: one to three whole numbers");
        const auto readVec = [](const json& v, Vec3& out) {
            if (!v.is_array() || v.size() != 3)
                return false;
            out = Vec3(v[0].get<double>(), v[1].get<double>(), v[2].get<double>());
            return true;
        };
        if (value.contains("origin") && !readVec(value["origin"], a.origin))
            return R::failure("origin: an array of three numbers");
        const std::string periodicity = value.value("periodicity", std::string("finite"));
        if (periodicity == "finite")
            a.periodicity = Periodicity::Finite;
        else if (periodicity == "infinite-approximation")
            a.periodicity = Periodicity::InfiniteApproximation;
        else
            return R::failure("periodicity: finite or infinite-approximation");
        const json defects = value.value("defects", json::array());
        for (const json& d : defects) {
            CellDefect defect;
            if (!d.contains("index") || !readIndex(d["index"], defect.index, 0))
                return R::failure("a defect needs the index of its cell");
            const std::string kind = d.value("kind", std::string("missing"));
            if (kind == "missing")
                defect.kind = DefectKind::Missing;
            else if (kind == "modified")
                defect.kind = DefectKind::Modified;
            else if (kind == "replaced")
                defect.kind = DefectKind::Replaced;
            else
                return R::failure("defect kind: missing, modified or replaced");
            defect.parameters = d.value("parameters", std::map<std::string, double>{});
            defect.note = d.value("note", std::string());
            if (d.contains("replacement")) {
                auto rc = UnitCell::fromJson(d["replacement"]);
                if (!rc)
                    return R::failure("defect replacement: " + rc.message());
                defect.replacement = rc.value();
            }
            a.defects.push_back(std::move(defect));
        }
        const json gradings = value.value("gradings", json::array());
        for (const json& g : gradings) {
            Grading grading;
            grading.parameter = g.value("parameter", std::string());
            grading.axis = g.value("axis", 0);
            const std::string profile = g.value("profile", std::string("linear"));
            if (profile == "linear")
                grading.profile = GradingProfile::Linear;
            else if (profile == "power")
                grading.profile = GradingProfile::Power;
            else if (profile == "table")
                grading.profile = GradingProfile::Table;
            else
                return R::failure("grading profile: linear, power or table");
            grading.start = g.value("start", 0.0);
            grading.end = g.value("end", 0.0);
            grading.exponent = g.value("exponent", 1.0);
            grading.symmetric = g.value("symmetric", false);
            grading.table = g.value("table", std::vector<double>{});
            a.gradings.push_back(std::move(grading));
        }
        const json assignments = value.value("assignments", json::array());
        for (const json& m : assignments) {
            MaterialAssignment assignment;
            assignment.level = m.value("level", std::string("region"));
            assignment.target = m.value("target", std::string());
            assignment.materialId = m.value("material", std::string());
            assignment.note = m.value("note", std::string());
            if (m.contains("cell")) {
                std::array<int, 3> index{0, 0, 0};
                if (!readIndex(m["cell"], index, 0))
                    return R::failure("a material assignment's cell is an index of one to three whole numbers");
                assignment.cell = index;
            }
            a.assignments.push_back(std::move(assignment));
        }
        const json placed = value.value("placed", json::array());
        for (const json& p : placed) {
            PlacedCell pc;
            if (!p.contains("cell"))
                return R::failure("a placed cell needs its cell");
            auto cc = UnitCell::fromJson(p["cell"]);
            if (!cc)
                return R::failure("placed cell: " + cc.message());
            pc.cell = cc.value();
            if (p.contains("origin") && !readVec(p["origin"], pc.origin))
                return R::failure("placed cell origin: an array of three numbers");
            a.placed.push_back(std::move(pc));
        }
        return a;
    } catch (const json::exception& e) {
        return R::failure(std::string("assembly: ") + e.what());
    }
}

}  // namespace resonant::metastructure
