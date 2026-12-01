#include "fdtd/StructureDisplay.h"

#include <algorithm>
#include <cmath>

namespace resonant::fdtd {

Result<std::shared_ptr<const acoustics::FieldResult>> fieldResultOf(const FocusResult& result, const acoustics::StructureMaterial& background, bool reference)
{
    using R = Result<std::shared_ptr<const acoustics::FieldResult>>;
    const std::vector<std::complex<double>>& field = reference ? result.referenceField : result.field;
    if (reference && !result.hasReference)
        return R::failure("the experiment has no reference run");
    if (result.nx < 2 || result.ny < 2 || field.size() != static_cast<size_t>(result.nx) * static_cast<size_t>(result.ny))
        return R::failure("the experiment holds no steady field");
    auto out = std::make_shared<acoustics::FieldResult>();
    // Samples at the cell centres: the frame runs from the first to the last centre.
    out->frame.origin = result.origin + Vec3(0.5 * result.dx, 0.5 * result.dx, 0.0);
    out->frame.axisU = Vec3((result.nx - 1) * result.dx, 0.0, 0.0);
    out->frame.axisV = Vec3(0.0, (result.ny - 1) * result.dx, 0.0);
    out->frame.axisW = Vec3::Zero();
    out->frame.nu = result.nx;
    out->frame.nv = result.ny;
    out->frame.nw = 1;
    out->pressure.reserve(field.size());
    double largest = 0.0, sum = 0.0;
    size_t at = 0;
    for (size_t n = 0; n < field.size(); ++n) {
        out->pressure.emplace_back(static_cast<float>(field[n].real()), static_cast<float>(field[n].imag()));
        const double magnitude = std::abs(field[n]);
        sum += magnitude;
        if (magnitude > largest) {
            largest = magnitude;
            at = n;
        }
    }
    out->nearSource.assign(field.size(), 0);
    out->frequencyHz = result.frequencyHz;
    out->medium.name = background.name;
    out->medium.density = background.density;
    out->medium.soundSpeed = background.soundSpeed;
    out->medium.attenuation = background.attenuation;
    out->medium.basis = "the background fluid of the focusing experiment";
    out->assumptions = result.assumptions;
    out->assumptions.push_back(reference ? "the run without the structure" : "the run with the structure");
    out->assumptions.push_back("steady complex pressure from the full-wave solver, sampled at its cell centres; inside a body that is not fluid the pressure is zero");
    out->statistics.maxMagnitude = largest;
    out->statistics.meanMagnitude = sum / static_cast<double>(field.size());
    out->statistics.maxPoint = out->frame.point(static_cast<int>(at % static_cast<size_t>(result.nx)), static_cast<int>(at / static_cast<size_t>(result.nx)), 0);
    return std::shared_ptr<const acoustics::FieldResult>(out);
}

nlohmann::json MapComparison::toJson() const
{
    return {{"largestIncrease", largestIncrease}, {"largestDecrease", largestDecrease},
            {"largestIncreaseAt", {largestIncreaseAt.x(), largestIncreaseAt.y(), largestIncreaseAt.z()}}, {"meanA", meanA}, {"meanB", meanB},
            {"totalA", totalA}, {"totalB", totalB}, {"totalRatio", totalB > 0.0 ? totalA / totalB : 0.0},
            {"grid", {{"nx", difference.nx}, {"ny", difference.ny}, {"dx", difference.dx}}}};
}

Result<MapComparison> compareMaps(const acoustics::ScalarMap& a, const acoustics::ScalarMap& b)
{
    using R = Result<MapComparison>;
    if (Status s = a.validate(); !s.ok())
        return R::failure(s.message());
    if (Status s = b.validate(); !s.ok())
        return R::failure(s.message());
    if (a.nx != b.nx || a.ny != b.ny || std::abs(a.dx - b.dx) > 1e-12 * a.dx || (a.origin - b.origin).norm() > 1e-9 * a.dx)
        return R::failure("the two maps are not on the same grid: a difference would compare different places");
    MapComparison c;
    c.difference = a;
    c.difference.quantity = "difference of " + a.quantity;
    c.ratio = a;
    c.ratio.quantity = "ratio of " + a.quantity;
    c.ratio.unit = "";
    c.largestIncrease = -std::numeric_limits<double>::infinity();
    c.largestDecrease = std::numeric_limits<double>::infinity();
    for (int j = 0; j < a.ny; ++j)
        for (int i = 0; i < a.nx; ++i) {
            const size_t n = static_cast<size_t>(i) + static_cast<size_t>(a.nx) * static_cast<size_t>(j);
            const double d = a.values[n] - b.values[n];
            c.difference.values[n] = d;
            c.ratio.values[n] = b.values[n] > 0.0 ? a.values[n] / b.values[n] : 0.0;
            if (d > c.largestIncrease) {
                c.largestIncrease = d;
                c.largestIncreaseAt = a.centre(i, j);
            }
            c.largestDecrease = std::min(c.largestDecrease, d);
            c.totalA += a.values[n];
            c.totalB += b.values[n];
        }
    const double count = static_cast<double>(a.values.size());
    c.meanA = c.totalA / count;
    c.meanB = c.totalB / count;
    c.totalA *= a.dx * a.dx;
    c.totalB *= a.dx * a.dx;
    return c;
}


nlohmann::json structureOutline(const metastructure::ResolvedAssembly& structure, const metastructure::Assembly& description)
{
    using namespace metastructure;
    using json = nlohmann::json;
    const auto vec = [](const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); };
    json cells = json::array(), regions = json::array(), resonators = json::array();
    const auto add = [&](const UnitCell& cell, const Vec3& origin, const std::array<int, 3>& index, const std::string& change) {
        json translations = json::array();
        for (int a = 0; a < cell.lattice.dimensions; ++a)
            translations.push_back(vec(cell.lattice.vectors[static_cast<size_t>(a)]));
        cells.push_back({{"index", index}, {"origin", vec(origin)}, {"translations", translations}, {"matrixMaterial", cell.matrixMaterialId}, {"change", change}});
        for (const CellRegion& r : cell.regions) {
            const Shape& s = r.shape;
            json shape{{"kind", std::string(toString(s.kind))}};
            if (s.kind == ShapeKind::Slab) {
                // A layer between two fractional positions along its translation.
                const Vec3 a = cell.lattice.vectors[static_cast<size_t>(s.axis)];
                shape["from"] = vec(origin + s.from * a);
                shape["to"] = vec(origin + s.to * a);
            } else {
                shape["centre"] = vec(origin + s.centre);
                shape["radius"] = s.radius;
                shape["innerRadius"] = s.innerRadius;
                shape["openingAngle"] = s.openingAngle;
                shape["openingDirection"] = s.openingDirection + s.rotation + cell.orientation;
                shape["halfSize"] = vec(s.halfSize);
                shape["rotation"] = s.rotation + cell.orientation;
                json vertices = json::array();
                for (const Vec3& v : s.vertices)
                    vertices.push_back(vec(origin + s.centre + v));
                shape["vertices"] = vertices;
            }
            regions.push_back({{"cell", index}, {"id", r.id}, {"role", std::string(toString(r.role))}, {"material", r.materialId},
                               {"treatment", r.treatment}, {"shape", shape}});
        }
        for (const EmbeddedResonator& e : cell.resonators)
            resonators.push_back({{"cell", index}, {"id", e.id}, {"kind", e.kind}, {"position", vec(origin + e.position)}, {"parameters", e.parameters}});
    };
    const auto counts = structure.counts();
    for (int k = 0; k < counts[2]; ++k)
        for (int j = 0; j < counts[1]; ++j)
            for (int i = 0; i < counts[0]; ++i) {
                std::string change;
                for (const CellDefect& d : description.defects)
                    if (d.index == std::array<int, 3>{i, j, k})
                        change = std::string(toString(d.kind));
                if (change.empty() && !description.gradings.empty())
                    change = "graded";
                add(structure.cell(i, j, k), structure.cellOrigin(i, j, k), {i, j, k}, change);
            }
    int n = 0;
    for (const PlacedCell& p : structure.placed())
        add(p.cell, p.origin, {-1, n++, 0}, "placed");
    return {{"cells", cells}, {"regions", regions}, {"resonators", resonators}, {"boundsMin", vec(structure.boundsMin())},
            {"boundsMax", vec(structure.boundsMax())}, {"counts", counts},
            {"legend", {{"cells", "outline of each unit cell: its corner and translation vectors"},
                        {"regions", "material regions with their shape, role, material and treatment"},
                        {"change", "missing, modified, replaced, graded or placed: how a cell differs from the base cell"}}}};
}

}  // namespace resonant::fdtd
