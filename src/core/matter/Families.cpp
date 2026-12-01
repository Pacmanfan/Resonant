#include "matter/Families.h"

#include "matter/PropertyResolution.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::matter {

using nlohmann::json;

namespace {

const double kPi = std::numbers::pi;

using P3 = std::array<double, 3>;

struct Segment {
    P3 a, b;
};

// The struts of a cell, in fractional coordinates. Each is listed once.
std::vector<Segment> strutsOf(const std::string& family)
{
    std::vector<Segment> out;
    auto add = [&](const P3& from, const P3& step) { out.push_back({from, {from[0] + step[0], from[1] + step[1], from[2] + step[2]}}); };
    if (family == "cubic") {
        add({0, 0, 0}, {1, 0, 0});
        add({0, 0, 0}, {0, 1, 0});
        add({0, 0, 0}, {0, 0, 1});
    } else if (family == "octet-truss") {
        // The face-centred-cubic lattice with a strut to each of the twelve nearest neighbours.
        const P3 nodes[4] = {{0, 0, 0}, {0.5, 0.5, 0}, {0.5, 0, 0.5}, {0, 0.5, 0.5}};
        const P3 steps[6] = {{0.5, 0.5, 0}, {0.5, -0.5, 0}, {0.5, 0, 0.5}, {0.5, 0, -0.5}, {0, 0.5, 0.5}, {0, 0.5, -0.5}};
        for (const auto& n : nodes)
            for (const auto& s : steps)
                add(n, s);
    } else if (family == "tetrahedral") {
        // The diamond structure: each node of one face-centred sublattice joins four of the other.
        const P3 nodes[4] = {{0, 0, 0}, {0.5, 0.5, 0}, {0.5, 0, 0.5}, {0, 0.5, 0.5}};
        const P3 steps[4] = {{0.25, 0.25, 0.25}, {0.25, -0.25, -0.25}, {-0.25, 0.25, -0.25}, {-0.25, -0.25, 0.25}};
        for (const auto& n : nodes)
            for (const auto& s : steps)
                add(n, s);
    }
    return out;
}

// The squared distance (in cell units) from a point to the nearest periodic image of a segment.
// Each segment is treated as two halves, so that the nearest image of a half's middle is the
// nearest image of the half (its half-length plus the strut radius stays below half a cell).
double squaredDistance(const P3& x, const Segment& s)
{
    double best = 1e300;
    for (int half = 0; half < 2; ++half) {
        P3 a, b;
        for (int k = 0; k < 3; ++k) {
            const double mid = 0.5 * (s.a[k] + s.b[k]);
            a[k] = half == 0 ? s.a[k] : mid;
            b[k] = half == 0 ? mid : s.b[k];
        }
        P3 d, h;
        double hh = 0.0, dh = 0.0;
        for (int k = 0; k < 3; ++k) {
            const double mid = 0.5 * (a[k] + b[k]);
            h[k] = 0.5 * (b[k] - a[k]);
            d[k] = x[k] - mid;
            d[k] -= std::round(d[k]);
            hh += h[k] * h[k];
            dh += d[k] * h[k];
        }
        const double t = std::clamp(dh / hh, -1.0, 1.0);
        double r2 = 0.0;
        for (int k = 0; k < 3; ++k) {
            const double e = d[k] - t * h[k];
            r2 += e * e;
        }
        best = std::min(best, r2);
    }
    return best;
}

// The level-set function of a triply periodic surface and the norm of its gradient
// with respect to the fractional coordinates.
void levelSet(const std::string& family, const P3& x, double& f, double& gradient)
{
    const double X = 2.0 * kPi * x[0], Y = 2.0 * kPi * x[1], Z = 2.0 * kPi * x[2];
    const double sx = std::sin(X), sy = std::sin(Y), sz = std::sin(Z), cx = std::cos(X), cy = std::cos(Y), cz = std::cos(Z);
    double gx = 0.0, gy = 0.0, gz = 0.0;
    if (family == "gyroid") {
        f = sx * cy + sy * cz + sz * cx;
        gx = cx * cy - sz * sx;
        gy = -sx * sy + cy * cz;
        gz = -sy * sz + cz * cx;
    } else if (family == "diamond") {
        f = sx * sy * sz + sx * cy * cz + cx * sy * cz + cx * cy * sz;
        gx = cx * sy * sz + cx * cy * cz - sx * sy * cz - sx * cy * sz;
        gy = sx * cy * sz - sx * sy * cz + cx * cy * cz - cx * sy * sz;
        gz = sx * sy * cz - sx * cy * sz - cx * sy * sz + cx * cy * cz;
    } else {  // primitive
        f = cx + cy + cz;
        gx = -sx;
        gy = -sy;
        gz = -sz;
    }
    gradient = 2.0 * kPi * std::sqrt(gx * gx + gy * gy + gz * gz);
}

// The area of the level set f = 0 in a cell of unit edge (dimensionless).
double sheetArea(const std::string& family)
{
    if (family == "gyroid")
        return 3.0915;
    if (family == "diamond")
        return 3.8378;
    return 2.3451;  // primitive
}

bool isStrut(const Family& f)
{
    return f.topology == "strut";
}
bool isSheet(const Family& f)
{
    return f.topology == "sheet";
}

double value(const FamilyParameters& p, const std::string& key)
{
    auto it = p.find(key);
    return it == p.end() ? 0.0 : it->second;
}

}  // namespace

double ScalingLaw::at(double relativeDensity) const
{
    return coefficient * std::pow(relativeDensity, exponent);
}

json ScalingLaw::toJson() const
{
    return {{"property", property}, {"direction", direction}, {"coefficient", coefficient}, {"exponent", exponent},
            {"expression", expression}, {"validity", validity}, {"source", source}};
}

json Family::toJson() const
{
    json ps = json::array(), ls = json::array();
    for (const auto& p : parameters)
        ps.push_back({{"key", p.key}, {"title", p.title}, {"unit", p.unit}, {"note", p.note}});
    for (const auto& l : laws)
        ls.push_back(l.toJson());
    return {{"id", id},       {"title", title},           {"category", category}, {"topology", topology}, {"behaviour", behaviour},
            {"parameters", ps}, {"closedForm", closedForm}, {"exact", exact},       {"laws", ls},           {"notes", notes}};
}

const std::vector<Family>& families()
{
    static const std::vector<FamilyParameter> strut{{"cellSize", "Cell size", "m", 0.0, "the edge of the cubic cell"},
                                                    {"strutDiameter", "Strut diameter", "m", 0.0, "round struts; nodes are spheres of the same diameter"}};
    static const std::vector<FamilyParameter> sheet{{"cellSize", "Cell size", "m", 0.0, "the edge of the cubic cell"},
                                                    {"wallThickness", "Wall thickness", "m", 0.0, "measured along the surface normal, to first order"}};
    const std::string thin = "thin struts: first order in the strut diameter over the cell size; node volumes are counted more than once, so it overestimates";
    const std::string thinSheet = "thin sheets: first order in the wall thickness over the cell size";
    static const std::vector<Family> list{
        {"cubic", "Cubic lattice", "lattice", "strut", "direction-dependent", strut,
         "3 pi (r/a)^2 - 8 sqrt(2) (r/a)^3: three orthogonal cylinders with their intersections counted once", true,
         {{"stiffness", "[100]", 1.0 / 3.0, 1.0, "E*/Es = rho/3", "thin struts, loaded along a cell edge: one strut in three carries the load", "axial stiffness of the aligned struts"},
          {"conductivity", "[100]", 1.0 / 3.0, 1.0, "k*/ks = rho/3", "thin struts, empty pores", "conduction along the aligned struts"}},
         {"Stretch-dominated along the cell edges, bending-dominated in shear and along the diagonals: strongly anisotropic.",
          "The relative density is exact for strut radii up to half the cell size."}},
        {"octet-truss", "Octet-truss lattice", "lattice", "strut", "stretch-dominated", strut, "12 sqrt(2) pi (r/a)^2 = 6 sqrt(2) pi (r/l)^2 with the strut length l = a / sqrt(2)", false,
         {{"stiffness", "[100]", 1.0 / 9.0, 1.0, "E*/Es = rho/9", thin + "; pin-jointed struts", "Deshpande, Fleck and Ashby, J. Mech. Phys. Solids 49 (2001) 1747"},
          {"conductivity", "isotropic", 1.0 / 3.0, 1.0, "k*/ks = rho/3", "thin struts of a cubic-symmetric lattice, empty pores", "the mean of cos^2 over the strut directions"}},
         {"Twenty-four struts per cell between face-centred-cubic neighbours; rigid by Maxwell's criterion."}},
        {"tetrahedral", "Tetrahedral (diamond) lattice", "lattice", "strut", "bending-dominated", strut, "4 sqrt(3) pi (r/a)^2", false,
         {{"conductivity", "isotropic", 1.0 / 3.0, 1.0, "k*/ks = rho/3", "thin struts of a cubic-symmetric lattice, empty pores", "the mean of cos^2 over the strut directions"}},
         {"Sixteen struts per cell, four at each node: not rigid as a pin-jointed frame, so its stiffness comes from bending.",
          "No stiffness relation is given: it depends on the joints and must be computed or measured."}},
        {"gyroid", "Gyroid sheet lattice", "lattice", "sheet", "stretch-dominated", sheet, "3.0915 t/a", false,
         {{"conductivity", "isotropic", 2.0 / 3.0, 1.0, "k*/ks = 2 rho/3", thinSheet + ", empty pores", "the low-density limit of the upper Hashin-Shtrikman bound"}},
         {"sin X cos Y + sin Y cos Z + sin Z cos X = 0 with X = 2 pi x / a; the sheet is the set within half the wall thickness of it."}},
        {"diamond", "Diamond sheet lattice", "lattice", "sheet", "stretch-dominated", sheet, "3.8378 t/a", false,
         {{"conductivity", "isotropic", 2.0 / 3.0, 1.0, "k*/ks = 2 rho/3", thinSheet + ", empty pores", "the low-density limit of the upper Hashin-Shtrikman bound"}},
         {"sin X sin Y sin Z + sin X cos Y cos Z + cos X sin Y cos Z + cos X cos Y sin Z = 0."}},
        {"primitive", "Primitive sheet lattice", "lattice", "sheet", "stretch-dominated", sheet, "2.3451 t/a", false,
         {{"conductivity", "isotropic", 2.0 / 3.0, 1.0, "k*/ks = 2 rho/3", thinSheet + ", empty pores", "the low-density limit of the upper Hashin-Shtrikman bound"}},
         {"cos X + cos Y + cos Z = 0."}},
        {"closed-cell-cubic", "Closed cubic cells", "cellular", "closed-cell", "stretch-dominated", sheet, "1 - (1 - t/a)^3", true,
         {{"conductivity", "[100]", 2.0 / 3.0, 1.0, "k*/ks = 2 rho/3", "thin walls, empty cells: two of the three wall families lie along the flow", "conduction along the aligned walls"}},
         {"Walls on the faces of the cubic cell; every cell is closed."}},
        {"custom-implicit", "Custom implicit surface", "lattice", "implicit", "unstated", {{"cellSize", "Cell size", "m", 0.0, "the edge of the cubic cell"}}, "", false, {},
         {"Solid where a sampled scalar field is below a level. Its relative density is counted on the samples; no relation is assumed for it."}},
    };
    return list;
}

const Family* findFamily(const std::string& id)
{
    for (const auto& f : families())
        if (f.id == id)
            return &f;
    return nullptr;
}

Status checkParameters(const Family& family, const FamilyParameters& parameters)
{
    for (const auto& p : family.parameters) {
        auto it = parameters.find(p.key);
        if (it == parameters.end())
            return Status::failure("the " + family.title + " needs its " + p.key + " (" + p.unit + ")");
        if (!(it->second > p.minimum) || !std::isfinite(it->second))
            return Status::failure("the " + p.key + " of the " + family.title + " is not positive");
    }
    const double a = value(parameters, "cellSize");
    if (isStrut(family)) {
        // The struts stay slender enough for the half-segment search and for a cell that is not solid.
        if (value(parameters, "strutDiameter") >= 0.25 * a)
            return Status::failure("a strut diameter of a quarter of the cell size or more is not a lattice of this description");
    } else if (isSheet(family) || family.topology == "closed-cell") {
        if (value(parameters, "wallThickness") >= 0.25 * a)
            return Status::failure("a wall thickness of a quarter of the cell size or more is not a sheet or wall of this description");
    }
    return Status::success();
}

bool insideSolid(const Family& family, const FamilyParameters& parameters, const P3& x)
{
    const double a = value(parameters, "cellSize");
    if (isStrut(family)) {
        const double r = 0.5 * value(parameters, "strutDiameter") / a;
        static const std::map<std::string, std::vector<Segment>> cache{{"cubic", strutsOf("cubic")}, {"octet-truss", strutsOf("octet-truss")}, {"tetrahedral", strutsOf("tetrahedral")}};
        const auto& struts = cache.at(family.id);
        for (const auto& s : struts)
            if (squaredDistance(x, s) <= r * r)
                return true;
        return false;
    }
    if (isSheet(family)) {
        double f = 0.0, gradient = 0.0;
        levelSet(family.id, x, f, gradient);
        // |f| / |grad f| is the distance to the surface to first order (in cell units).
        const double half = 0.5 * value(parameters, "wallThickness") / a;
        return std::abs(f) <= half * gradient;
    }
    if (family.topology == "closed-cell") {
        const double half = 0.5 * value(parameters, "wallThickness") / a;
        for (int k = 0; k < 3; ++k)
            if (std::abs(x[k] - std::round(x[k])) <= half)
                return true;
        return false;
    }
    return false;
}

Result<ClosedForm> closedFormDensity(const Family& family, const FamilyParameters& parameters)
{
    using R = Result<ClosedForm>;
    if (auto ok = checkParameters(family, parameters); !ok)
        return R::failure(ok.message());
    if (family.closedForm.empty())
        return R::failure("the " + family.title + " has no closed form for its relative density: it is counted on the cell");
    const double a = value(parameters, "cellSize");
    ClosedForm out;
    out.exact = family.exact;
    out.expression = family.closedForm;
    if (isStrut(family)) {
        const double rho = 0.5 * value(parameters, "strutDiameter") / a;
        if (family.id == "cubic") {
            out.value = 3.0 * kPi * rho * rho - 8.0 * std::sqrt(2.0) * rho * rho * rho;
            out.validity = "exact for strut radii up to half the cell size";
        } else {
            out.value = (family.id == "octet-truss" ? 12.0 * std::sqrt(2.0) : 4.0 * std::sqrt(3.0)) * kPi * rho * rho;
            out.validity = "first order in r/a: the volume where struts meet is counted more than once, so the value is an upper estimate";
        }
    } else if (isSheet(family)) {
        out.value = sheetArea(family.id) * value(parameters, "wallThickness") / a;
        out.validity = "first order in t/a: the area of the level set times the thickness";
    } else {
        const double t = value(parameters, "wallThickness") / a;
        out.value = 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
        out.validity = "exact";
    }
    return out;
}

namespace {

// The fraction of `count` points of the cell that lie in the solid. The points are a
// low-discrepancy sequence (the three-dimensional golden-ratio sequence): deterministic,
// and not aligned with the cell, so that struts and walls along the cell's axes are not
// counted with the bias a regular grid has for them.
double sample(const Family& family, const FamilyParameters& parameters, long long count)
{
    static const double g = 1.2207440846057596;  // the root of x^4 = x + 1
    static const double a1 = 1.0 / g, a2 = 1.0 / (g * g), a3 = 1.0 / (g * g * g);
    long long inside = 0;
    for (long long k = 0; k < count; ++k) {
        const double x = 0.5 + a1 * static_cast<double>(k), y = 0.5 + a2 * static_cast<double>(k), z = 0.5 + a3 * static_cast<double>(k);
        if (insideSolid(family, parameters, {x - std::floor(x), y - std::floor(y), z - std::floor(z)}))
            ++inside;
    }
    return static_cast<double>(inside) / static_cast<double>(count);
}

}  // namespace

Result<DensityEstimate> sampledDensity(const Family& family, const FamilyParameters& parameters, int n)
{
    using R = Result<DensityEstimate>;
    if (auto ok = checkParameters(family, parameters); !ok)
        return R::failure(ok.message());
    if (family.topology == "implicit")
        return R::failure("a custom implicit surface is counted on its own samples (voxelizeImplicit)");
    if (n < 8 || n > 256)
        return R::failure("the number of samples per axis lies between 8 and 256");
    DensityEstimate out;
    out.samples = n;
    const long long count = static_cast<long long>(n) * n * n;
    out.value = sample(family, parameters, count);
    out.change = std::abs(out.value - sample(family, parameters, count / 8));
    return out;
}

Result<std::vector<std::uint8_t>> voxelize(const std::vector<FamilyInstance>& instances, int n)
{
    using R = Result<std::vector<std::uint8_t>>;
    if (instances.empty())
        return R::failure("no family to voxelize");
    if (n < 4 || n > 256)
        return R::failure("the number of voxels per axis lies between 4 and 256");
    std::vector<const Family*> fams;
    for (const auto& instance : instances) {
        const Family* f = findFamily(instance.family);
        if (!f)
            return R::failure("'" + instance.family + "' is not an architectural family");
        if (f->topology == "implicit")
            return R::failure("a custom implicit surface is voxelized from its own samples (voxelizeImplicit)");
        if (auto ok = checkParameters(*f, instance.parameters); !ok)
            return R::failure(ok.message());
        fams.push_back(f);
    }
    std::vector<std::uint8_t> out(static_cast<size_t>(n) * n * n, 0);
    size_t index = 0;
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i, ++index) {
                const P3 x{(i + 0.5) / n, (j + 0.5) / n, (k + 0.5) / n};
                for (size_t f = 0; f < fams.size(); ++f)
                    if (insideSolid(*fams[f], instances[f].parameters, x)) {
                        out[index] = 1;
                        break;
                    }
            }
    return out;
}

Result<std::vector<double>> voxelSolidFractions(const std::vector<FamilyInstance>& instances, int n, int sub)
{
    using R = Result<std::vector<double>>;
    if (instances.empty())
        return R::failure("no family to voxelize");
    if (n < 4 || n > 128 || sub < 1 || sub > 6)
        return R::failure("the voxels per axis lie between 4 and 128, the points per voxel edge between 1 and 6");
    std::vector<const Family*> fams;
    for (const auto& instance : instances) {
        const Family* f = findFamily(instance.family);
        if (!f)
            return R::failure("'" + instance.family + "' is not an architectural family");
        if (f->topology == "implicit")
            return R::failure("a custom implicit surface is voxelized from its own samples (voxelizeImplicit)");
        if (auto ok = checkParameters(*f, instance.parameters); !ok)
            return R::failure(ok.message());
        fams.push_back(f);
    }
    // The points inside a voxel: a low-discrepancy set, the same in every voxel. A regular
    // sub-grid would line up with struts and walls along the axes and give only sub^2 levels.
    static const double g = 1.2207440846057596;
    static const double a1 = 1.0 / g, a2 = 1.0 / (g * g), a3 = 1.0 / (g * g * g);
    const int count = sub * sub * sub;
    std::vector<P3> offsets;
    for (int q = 0; q < count; ++q) {
        const double x = 0.5 + a1 * q, y = 0.5 + a2 * q, z = 0.5 + a3 * q;
        offsets.push_back({x - std::floor(x), y - std::floor(y), z - std::floor(z)});
    }
    std::vector<double> out(static_cast<size_t>(n) * n * n, 0.0);
    size_t index = 0;
    for (int k = 0; k < n; ++k)
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i, ++index) {
                int inside = 0;
                for (const P3& o : offsets) {
                    const P3 x{(i + o[0]) / n, (j + o[1]) / n, (k + o[2]) / n};
                    for (size_t f = 0; f < fams.size(); ++f)
                        if (insideSolid(*fams[f], instances[f].parameters, x)) {
                            ++inside;
                            break;
                        }
                }
                out[index] = static_cast<double>(inside) / count;
            }
    return out;
}

Result<json> rveSpecification(const std::vector<FamilyInstance>& instances, int n, const std::string& solidPhase, const std::string& emptyPhase)
{
    auto voxels = voxelize(instances, n);
    if (!voxels)
        return Result<json>::failure(voxels.message());
    const double a = value(instances.front().parameters, "cellSize");
    json data = json::array();
    for (auto v : voxels.value())
        data.push_back(static_cast<int>(v));
    json names = json::array();
    for (const auto& instance : instances)
        names.push_back(instance.family);
    return json{{"generator", "voxels"}, {"voxels", {n, n, n}},   {"size", {a, a, a}},      {"phases", {emptyPhase, solidPhase}},
                {"data", data},          {"periodic", true},      {"families", names},      {"relativeDensity", solidFraction(voxels.value())}};
}

Result<std::vector<std::uint8_t>> voxelizeImplicit(const std::vector<double>& field, int n, double level)
{
    using R = Result<std::vector<std::uint8_t>>;
    if (n < 2 || field.size() != static_cast<size_t>(n) * n * n)
        return R::failure("an implicit field has n^3 samples, x fastest");
    std::vector<std::uint8_t> out(field.size(), 0);
    for (size_t i = 0; i < field.size(); ++i) {
        if (!std::isfinite(field[i]))
            return R::failure("an implicit field with a sample that is not finite");
        out[i] = field[i] < level ? 1 : 0;
    }
    return out;
}

double solidFraction(const std::vector<std::uint8_t>& voxels)
{
    if (voxels.empty())
        return 0.0;
    size_t solid = 0;
    for (auto v : voxels)
        solid += v ? 1 : 0;
    return static_cast<double>(solid) / static_cast<double>(voxels.size());
}

Result<double> parameterForDensity(const Family& family, FamilyParameters parameters, const std::string& key, double relativeDensity)
{
    using R = Result<double>;
    if (key != "strutDiameter" && key != "wallThickness")
        return R::failure("the relative density is set through the strut diameter or the wall thickness");
    if (!(relativeDensity > 0.0 && relativeDensity < 1.0))
        return R::failure("a relative density lies between 0 and 1");
    const double a = value(parameters, "cellSize");
    if (!(a > 0.0))
        return R::failure("the cell size is needed");
    // The exact closed form where the family has one; otherwise the count on the cell (a
    // first-order closed form overestimates, by a tenth and more for stout struts).
    auto density = [&](double v) -> Result<double> {
        parameters[key] = v;
        if (family.exact) {
            auto c = closedFormDensity(family, parameters);
            return c ? Result<double>(c.value().value) : Result<double>::failure(c.message());
        }
        auto s = sampledDensity(family, parameters, 40);
        return s ? Result<double>(s.value().value) : Result<double>::failure(s.message());
    };
    double lo = 1e-6 * a, hi = 0.2499 * a;
    auto top = density(hi);
    if (!top)
        return R::failure(top.message());
    if (top.value() < relativeDensity)
        return R::failure("the " + family.title + " does not reach a relative density of " + std::to_string(relativeDensity) +
                          " within this description (its " + key + " stays below a quarter of the cell size; the largest is " + std::to_string(top.value()) + ")");
    for (int i = 0; i < (family.exact ? 60 : 26); ++i) {
        const double mid = 0.5 * (lo + hi);
        auto d = density(mid);
        if (!d)
            return R::failure(d.message());
        (d.value() < relativeDensity ? lo : hi) = mid;
    }
    return 0.5 * (lo + hi);
}

Result<std::vector<double>> gradedDensity(const Family& family, const FamilyParameters& parameters, const FamilyGrading& grading)
{
    using R = Result<std::vector<double>>;
    if (grading.cells < 1)
        return R::failure("a graded lattice has at least one cell");
    if (!parameters.count(grading.parameter))
        return R::failure("the graded parameter '" + grading.parameter + "' is not one of the family's");
    if (!(grading.exponent > 0.0))
        return R::failure("the grading exponent is positive");
    std::vector<double> out;
    for (int c = 0; c < grading.cells; ++c) {
        const double s = (c + 0.5) / grading.cells;
        FamilyParameters p = parameters;
        p[grading.parameter] = grading.from + (grading.to - grading.from) * std::pow(s, grading.exponent);
        if (family.exact) {
            auto d = closedFormDensity(family, p);
            if (!d)
                return R::failure("cell " + std::to_string(c) + ": " + d.message());
            out.push_back(d.value().value);
        } else {
            auto d = sampledDensity(family, p, 40);
            if (!d)
                return R::failure("cell " + std::to_string(c) + ": " + d.message());
            out.push_back(d.value().value);
        }
    }
    return out;
}

Result<FamilyParameters> familyParametersOf(const Feature& feature)
{
    using R = Result<FamilyParameters>;
    if (feature.family.empty())
        return R::failure("the feature '" + feature.id + "' names no family");
    const Family* family = findFamily(feature.family);
    if (!family)
        return R::failure("'" + feature.family + "' is not an architectural family");
    const std::string shape = family->topology == "strut" ? "strut-network" : family->topology == "implicit" ? "custom" : "sheet-network";
    if (feature.shape != shape)
        return R::failure("the " + family->title + " is a " + shape + ", not a " + feature.shape);
    FamilyParameters p;
    for (const auto& parameter : family->parameters) {
        auto it = feature.dimensions.find(parameter.key);
        if (it == feature.dimensions.end())
            return R::failure("the feature '" + feature.id + "' states no " + parameter.key + " for its " + family->title);
        p[parameter.key] = it->second.value;
    }
    if (auto ok = checkParameters(*family, p); !ok)
        return R::failure(ok.message());
    return p;
}

Result<FamilyDensity> familyDensityOf(const Feature& feature)
{
    using R = Result<FamilyDensity>;
    auto p = familyParametersOf(feature);
    if (!p)
        return R::failure(p.message());
    const Family& family = *findFamily(feature.family);
    if (family.topology == "implicit")
        return R::failure("a custom implicit surface is counted on its own samples, which the feature's geometry source holds");
    FamilyDensity out;
    if (family.exact) {
        out.value = closedFormDensity(family, p.value()).value().value;
        out.method = "closed form (exact)";
        return out;
    }
    auto counted = sampledDensity(family, p.value(), 48);
    if (!counted)
        return R::failure(counted.message());
    out.value = counted.value().value;
    out.error = counted.value().change;
    out.method = "counted on the cell";
    return out;
}

std::vector<MemberInclination> strutInclinations(const Family& family, const std::array<double, 3>& build)
{
    std::vector<MemberInclination> out;
    if (!isStrut(family))
        return out;
    const double bn = std::sqrt(build[0] * build[0] + build[1] * build[1] + build[2] * build[2]);
    if (!(bn > 0.0))
        return out;
    for (const auto& s : strutsOf(family.id)) {
        P3 d{s.b[0] - s.a[0], s.b[1] - s.a[1], s.b[2] - s.a[2]};
        const double length = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        for (double& c : d)
            c /= length;
        // A strut has no sign: the first non-zero component is made positive.
        for (int k = 0; k < 3; ++k) {
            if (std::abs(d[k]) < 1e-12)
                continue;
            if (d[k] < 0.0)
                for (double& c : d)
                    c = -c;
            break;
        }
        bool merged = false;
        for (auto& m : out)
            if (std::abs(m.direction[0] - d[0]) + std::abs(m.direction[1] - d[1]) + std::abs(m.direction[2] - d[2]) < 1e-9) {
                ++m.count;
                merged = true;
            }
        if (merged)
            continue;
        MemberInclination m;
        m.direction = d;
        const double along = std::abs(d[0] * build[0] + d[1] * build[1] + d[2] * build[2]) / bn;
        m.inclination = std::asin(std::min(1.0, along));
        m.length = length;
        m.count = 1;
        out.push_back(m);
    }
    return out;
}

Result<double> flatAreaShare(const Family& family, const FamilyParameters& parameters, const std::array<double, 3>& build, double limit)
{
    using R = Result<double>;
    const double bn = std::sqrt(build[0] * build[0] + build[1] * build[1] + build[2] * build[2]);
    if (!(bn > 0.0))
        return R::failure("a build direction is needed");
    if (family.topology == "closed-cell") {
        // Three families of walls, normal to x, y and z: a wall is flat when its normal is along the build direction.
        double flat = 0.0;
        for (int k = 0; k < 3; ++k) {
            const double inclination = std::acos(std::min(1.0, std::abs(build[static_cast<size_t>(k)]) / bn));  // of the wall from the layer plane
            if (inclination < limit)
                flat += 1.0 / 3.0;
        }
        return flat;
    }
    if (!isSheet(family))
        return R::failure("the " + family.title + " has no sheets or walls");
    if (auto ok = checkParameters(family, parameters); !ok)
        return R::failure(ok.message());
    // The level set's area is sampled where the sheet is: each sample weighs with the area it
    // stands for (uniform in volume inside a sheet of uniform thickness).
    static const double g = 1.2207440846057596;
    static const double a1 = 1.0 / g, a2 = 1.0 / (g * g), a3 = 1.0 / (g * g * g);
    long long inside = 0, flat = 0;
    for (long long k = 0; k < 200000; ++k) {
        const double x = 0.5 + a1 * static_cast<double>(k), y = 0.5 + a2 * static_cast<double>(k), z = 0.5 + a3 * static_cast<double>(k);
        const P3 point{x - std::floor(x), y - std::floor(y), z - std::floor(z)};
        if (!insideSolid(family, parameters, point))
            continue;
        ++inside;
        // The surface normal: the gradient of the level set, by central differences.
        const double h = 1e-5;
        P3 normal{};
        for (int c = 0; c < 3; ++c) {
            P3 plus = point, minus = point;
            plus[static_cast<size_t>(c)] += h;
            minus[static_cast<size_t>(c)] -= h;
            double fp = 0.0, fm = 0.0, unused = 0.0;
            levelSet(family.id, plus, fp, unused);
            levelSet(family.id, minus, fm, unused);
            normal[static_cast<size_t>(c)] = (fp - fm) / (2.0 * h);
        }
        const double nn = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
        if (!(nn > 0.0))
            continue;
        const double cosine = std::abs(normal[0] * build[0] + normal[1] * build[1] + normal[2] * build[2]) / (nn * bn);
        // The surface's inclination from the layer plane is the angle between its normal and the build direction.
        if (std::acos(std::min(1.0, cosine)) < limit)
            ++flat;
    }
    if (inside == 0)
        return R::failure("the sheet is too thin to be sampled");
    return static_cast<double>(flat) / static_cast<double>(inside);
}

bool enclosesVoids(const Family& family)
{
    return family.topology == "closed-cell";
}

// --- composites ---------------------------------------------------------------------------------

double halpinTsai(double ratio, double fraction, double xi)
{
    const double eta = (ratio - 1.0) / (ratio + xi);
    return (1.0 + xi * eta * fraction) / (1.0 - eta * fraction);
}

json Lamina::toJson() const
{
    return {{"E1", E1}, {"E2", E2}, {"G12", G12}, {"nu12", nu12}, {"method", method}, {"validity", validity}, {"assumptions", assumptions}};
}

Result<Lamina> unidirectionalLamina(const FibreComposite& c)
{
    using R = Result<Lamina>;
    if (!(c.fibreModulus > 0.0) || !(c.matrixModulus > 0.0))
        return R::failure("the fibre and the matrix need their Young's moduli");
    if (!(c.fibrePoisson > -1.0 && c.fibrePoisson < 0.5) || !(c.matrixPoisson > -1.0 && c.matrixPoisson < 0.5))
        return R::failure("a Poisson's ratio lies between -1 and 0.5");
    if (!(c.fibreFraction >= 0.0 && c.fibreFraction <= 1.0))
        return R::failure("the fibre volume fraction lies between 0 and 1");
    if (c.aspectRatio < 0.0)
        return R::failure("a negative fibre aspect ratio");
    const double Vf = c.fibreFraction, Vm = 1.0 - Vf;
    const double Gf = c.fibreModulus / (2.0 * (1.0 + c.fibrePoisson)), Gm = c.matrixModulus / (2.0 * (1.0 + c.matrixPoisson));
    Lamina out;
    const bool continuous = c.aspectRatio == 0.0;
    out.E1 = continuous ? Vf * c.fibreModulus + Vm * c.matrixModulus
                        : c.matrixModulus * halpinTsai(c.fibreModulus / c.matrixModulus, Vf, 2.0 * c.aspectRatio);
    out.E2 = c.matrixModulus * halpinTsai(c.fibreModulus / c.matrixModulus, Vf, 2.0);
    out.G12 = Gm * halpinTsai(Gf / Gm, Vf, 1.0);
    out.nu12 = Vf * c.fibrePoisson + Vm * c.matrixPoisson;
    out.method = continuous ? "rule of mixtures (E1, nu12) and Halpin-Tsai (E2 with xi = 2, G12 with xi = 1)"
                            : "Halpin-Tsai (E1 with xi = 2 l/d, E2 with xi = 2, G12 with xi = 1) and the rule of mixtures (nu12)";
    out.validity = "aligned fibres, perfectly bonded; Halpin-Tsai is semi-empirical and loses accuracy above a fibre fraction of about 0.6";
    out.assumptions = {"isotropic fibres and matrix", "no voids", "perfect bonding", "circular fibres"};
    if (!continuous)
        out.assumptions.push_back("discontinuous fibres all aligned with the 1 axis");
    return out;
}

Result<Lamina> laminaOfRegion(const FunctionalRegion& region, const std::string& fibreConstituent, double aspectRatio, const MaterialLibrary& library)
{
    using R = Result<Lamina>;
    if (region.composition.constituents.size() != 2)
        return R::failure("the lamina estimate takes a composition of two constituents, the fibre and the matrix; '" + region.id + "' has " +
                          std::to_string(region.composition.constituents.size()));
    if (region.composition.basis != "volume")
        return R::failure("the lamina estimate needs volume fractions; the composition of '" + region.id + "' is by " + region.composition.basis);
    const Constituent* fibre = nullptr;
    const Constituent* matrix = nullptr;
    for (const auto& c : region.composition.constituents)
        (c.id == fibreConstituent ? fibre : matrix) = &c;
    if (!fibre || !matrix)
        return R::failure("'" + fibreConstituent + "' is not a constituent of '" + region.id + "'");
    FibreComposite composite;
    composite.fibreFraction = fibre->fraction;
    composite.aspectRatio = aspectRatio;
    const std::pair<const Constituent*, std::pair<double*, double*>> wanted[] = {{fibre, {&composite.fibreModulus, &composite.fibrePoisson}},
                                                                                 {matrix, {&composite.matrixModulus, &composite.matrixPoisson}}};
    for (const auto& [constituent, into] : wanted) {
        const ResolvedProperty modulus = constituentProperty(*constituent, "mechanical.youngsModulus", library);
        const ResolvedProperty poisson = constituentProperty(*constituent, "mechanical.poissonsRatio", library);
        if (!modulus.ok())
            return R::failure("the constituent '" + constituent->id + "' has no Young's modulus: " + modulus.message);
        if (!poisson.ok())
            return R::failure("the constituent '" + constituent->id + "' has no Poisson's ratio: " + poisson.message);
        *into.first = modulus.value;
        *into.second = poisson.value;
    }
    return unidirectionalLamina(composite);
}

AnisotropicSet elasticSetOf(const Lamina& lamina)
{
    AnisotropicSet set;
    auto put = [&](const std::string& key, double v, const std::string& unit) {
        SourcedValue s;
        s.value = v;
        s.unit = unit;
        s.provenance = "estimated";
        s.source = lamina.method;
        set.values[key] = s;
    };
    put("E1", lamina.E1, "Pa");
    put("E2", lamina.E2, "Pa");
    put("G12", lamina.G12, "Pa");
    put("nu12", lamina.nu12, "1");
    return set;
}

// --- declared functions -------------------------------------------------------------------------

const std::vector<FunctionKind>& functionKinds()
{
    static const std::vector<FunctionKind> kinds{
        {"stiffness", "Mechanical stiffness", "a modulus (Pa), a bending stiffness (N m) or a compliance (J)",
         {"laminate.Ex", "laminate.bendingStiffness", "layered-solid.compliance"}},
        {"flexibility", "Flexibility", "a displacement under a stated load (m) or a compliance (J)", {"layered-solid.maxDisplacement", "layered-solid.compliance"}},
        {"vibration-isolation", "Vibration isolation", "a transmissibility at a stated frequency (1) or a natural frequency (Hz)", {"modes.f1", "layered-solid.f1"}},
        {"acoustic-absorption", "Acoustic absorption", "an absorption coefficient at a stated frequency (1)", {}},
        {"wave-redirection", "Wave redirection", "a transmitted or reflected fraction in a stated direction (1)", {"electromagnetic.reflectance", "electromagnetic.transmittance"}},
        {"thermal-insulation", "Thermal insulation", "a thermal resistance (m^2 K/W)", {"thermal.resistance", "thermal.effectiveConductivity"}},
        {"thermal-conduction", "Thermal conduction", "a conductivity (W/(m K)) or a heat flow (W)", {"thermal.effectiveConductivity", "thermal.inPlaneConductivity", "layered-solid-thermal.heatIn"}},
        {"electrical-conduction", "Electrical conduction", "a series resistance (ohm m^2)", {"electrical.seriesResistance"}},
        {"electrical-insulation", "Electrical insulation", "a leakage current density (A/m^2) or a resistance (ohm m^2)", {"electrical.leakageCurrentDensity", "electrical.seriesResistance"}},
        {"energy-storage", "Energy storage", "a capacitance (F/m^2) or a stored energy (J)", {"electrical.capacitancePerArea"}},
        {"energy-conversion", "Energy conversion", "a converted power (W) and an efficiency (1) with a closed balance", {"harvester.power", "harvester.efficiency", "piezoelectric-solid.power", "piezoelectric-solid.efficiency"}},
        {"structural-health-monitoring", "Structural health monitoring", "a sensing voltage (V) or a frequency shift (1) per unit of damage", {"harvester.voltage", "modes.f1Shift"}},
        // The kinds of the first architectures (RES-FAM-012), kept.
        {"load-bearing", "Load bearing", "a stress (Pa), a stiffness (N m) or a failure index (1)", {"laminate.bendingStiffness", "layered-solid.maxVonMises", "layered-solid.maxFailureIndex"}},
        {"transformation", "Energy transformation", "a converted power (W) and an efficiency (1) with a closed balance", {"harvester.power", "harvester.efficiency", "piezoelectric-solid.power"}},
        {"sensing", "Sensing", "a voltage or a frequency shift per unit of the sensed quantity", {"harvester.voltage", "modes.f1Shift"}},
        {"damping", "Damping", "a dissipated power (W) or a loss factor (1)", {"harvester.dissipatedPower", "piezoelectric-solid.dampingPower"}},
        {"thermal-management", "Thermal management", "a thermal resistance (m^2 K/W) or a temperature drop (K)", {"thermal.resistance", "thermal.temperatureDrop"}},
        {"wave-control", "Wave control", "an absorbed, reflected or transmitted fraction (1)", {"electromagnetic.absorptance", "electromagnetic.reflectance", "electromagnetic.transmittance"}},
    };
    return kinds;
}

const FunctionKind* findFunctionKind(const std::string& id)
{
    for (const auto& k : functionKinds())
        if (k.id == id)
            return &k;
    return nullptr;
}

std::vector<FunctionSupport> functionSupport(const Architecture& a)
{
    std::vector<FunctionSupport> out;
    for (const auto& f : a.functions) {
        FunctionSupport s;
        s.function = f.id;
        s.kind = f.kind;
        const FunctionKind* kind = findFunctionKind(f.kind);
        if (kind)
            s.metrics = kind->metrics;
        const bool target = f.targets.is_object() && !f.targets.empty();
        if (target && kind && !kind->metrics.empty()) {
            s.status = "measurable";
            s.message = "it states a target, and an analysis gives " + kind->quantity;
        } else if (target) {
            s.status = "stated";
            s.message = kind ? "it states a target, but no analysis here measures " + kind->quantity
                             : "it states a target; '" + f.kind + "' is not a kind whose measure is known here";
        } else if (!f.intent.empty()) {
            s.status = "intent";
            s.message = "a documented design intent without a measurable target";
        } else {
            s.status = "label";
            s.message = "neither a measurable target nor a documented intent: a label, from which no performance is inferred";
        }
        out.push_back(s);
    }
    return out;
}

}  // namespace resonant::matter
