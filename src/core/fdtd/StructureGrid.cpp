#include "fdtd/StructureGrid.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace resonant::fdtd {

nlohmann::json StructureGridReport::toJson() const
{
    return {{"structureCells", structureCells}, {"rigidCells", rigidCells}, {"pressureReleaseCells", pressureReleaseCells},
            {"cellsByMaterial", cellsByMaterial}, {"smallestFeatureCells", smallestFeatureCells}, {"smallestFeatureRegion", smallestFeatureRegion},
            {"notRepresented", notRepresented}, {"warnings", warnings}};
}

Result<StructureGridReport> rasterizeStructure(const metastructure::ResolvedAssembly& structure, const acoustics::StructureMaterials& materials,
                                               const Vec3& gridOrigin, GridSpec& grid)
{
    using R = Result<StructureGridReport>;
    using namespace metastructure;
    if (grid.materials.empty())
        return R::failure("the grid needs its background material first");
    if (grid.cellMaterial.empty())
        grid.cellMaterial.assign(grid.interiorCells(), 0);
    if (grid.cellMaterial.size() != grid.interiorCells())
        return R::failure("the grid's cell materials do not match its size");
    StructureGridReport report;
    std::map<std::string, int> index;  // "m:<reference>", "rigid", "release" -> material index
    const auto materialIndex = [&](const std::string& key, const CellMaterial& m) -> int {
        const auto it = index.find(key);
        if (it != index.end())
            return it->second;
        if (grid.materials.size() >= 255)
            return -1;
        grid.materials.push_back(m);
        return index[key] = static_cast<int>(grid.materials.size()) - 1;
    };
    for (int k = 0; k < grid.nz; ++k)
        for (int j = 0; j < grid.ny; ++j)
            for (int i = 0; i < grid.nx; ++i) {
                const Vec3 p = gridOrigin + Vec3((i + 0.5) * grid.dx, (j + 0.5) * grid.dx, grid.is2D() ? 0.0 : (k + 0.5) * grid.dx);
                const RegionHit hit = structure.at(p);
                if (!hit.inside)
                    continue;
                ++report.structureCells;
                int m = -1;
                const std::string treatment = hit.treatment();
                if (treatment == "rigid") {
                    m = materialIndex("rigid", CellMaterial{"rigid", 0.0, 0.0, 0.0, true, false});
                    ++report.rigidCells;
                } else if (treatment == "pressure-release") {
                    m = materialIndex("release", CellMaterial{"pressure release", 0.0, 0.0, 0.0, false, true});
                    ++report.pressureReleaseCells;
                } else {
                    const std::string& reference = hit.materialId();
                    const acoustics::StructureMaterial* sm = materials.find(reference);
                    if (!sm)
                        return R::failure("the material '" + reference + "' of the structure was not resolved");
                    m = materialIndex("m:" + reference, CellMaterial{sm->name, sm->density, sm->soundSpeed, sm->attenuation, false, false});
                    ++report.cellsByMaterial[reference];
                }
                if (m < 0)
                    return R::failure("the grid would need more than 255 materials");
                grid.cellMaterial[grid.interiorIndex(i, j, k)] = static_cast<std::uint8_t>(m);
            }
    // Resolution of the smallest region, and what the grid does not hold.
    double smallest = std::numeric_limits<double>::infinity();
    bool resonators = false, interfaces = false;
    const auto inspect = [&](const UnitCell& cell) {
        for (const CellRegion& r : cell.regions) {
            const double s = r.shape.smallestFeature(cell.lattice);
            if (s > 0.0 && s < smallest) {
                smallest = s;
                report.smallestFeatureRegion = r.id;
            }
        }
        resonators = resonators || !cell.resonators.empty();
        for (const CellInterface& i : cell.interfaces)
            interfaces = interfaces || i.condition != "continuous" || !i.materialId.empty();
    };
    const auto counts = structure.counts();
    for (int k = 0; k < counts[2]; ++k)
        for (int j = 0; j < counts[1]; ++j)
            for (int i = 0; i < counts[0]; ++i)
                inspect(structure.cell(i, j, k));
    for (const PlacedCell& p : structure.placed())
        inspect(p.cell);
    if (std::isfinite(smallest)) {
        report.smallestFeatureCells = smallest / grid.dx;
        if (report.smallestFeatureCells < 4.0)
            report.warnings.push_back("the smallest feature (region '" + report.smallestFeatureRegion + "') spans " +
                                      std::to_string(report.smallestFeatureCells) + " grid cells; below about 4 its shape is not resolved");
    }
    if (report.structureCells == 0)
        report.warnings.push_back("no grid cell lies inside the structure");
    if (resonators)
        report.notRepresented.push_back("embedded lumped resonators (they are data of the cell; a resonator is in the grid only as geometry)");
    if (interfaces)
        report.notRepresented.push_back("interface conditions other than continuity, and interface materials");
    report.notRepresented.push_back("shear waves in solid regions (a solid is a fluid with its density and longitudinal speed)");
    return report;
}

Result<MediumFieldReport> applyMediumField(GridSpec& grid, const Vec3& gridOrigin, const std::function<MediumSample(const Vec3&)>& field,
                                           std::array<int, 3> from, std::array<int, 3> to, int maxLevels)
{
    using R = Result<MediumFieldReport>;
    if (grid.materials.empty())
        return R::failure("the grid needs its background material first");
    if (grid.cellMaterial.empty())
        grid.cellMaterial.assign(grid.interiorCells(), 0);
    const std::array<int, 3> n{grid.nx, grid.ny, grid.nz};
    for (int a = 0; a < 3; ++a)
        if (from[static_cast<size_t>(a)] < 0 || to[static_cast<size_t>(a)] > n[static_cast<size_t>(a)] || from[static_cast<size_t>(a)] >= to[static_cast<size_t>(a)])
            return R::failure("the field's index box lies outside the grid");
    if (maxLevels < 1 || grid.materials.size() + static_cast<size_t>(maxLevels) > 255)
        return R::failure("a grid holds at most 255 materials; lower the number of levels");
    struct Cell {
        size_t index;
        MediumSample sample;
    };
    std::vector<Cell> cells;
    for (int k = from[2]; k < to[2]; ++k)
        for (int j = from[1]; j < to[1]; ++j)
            for (int i = from[0]; i < to[0]; ++i) {
                const Vec3 p = gridOrigin + Vec3((i + 0.5) * grid.dx, (j + 0.5) * grid.dx, grid.is2D() ? 0.0 : (k + 0.5) * grid.dx);
                const MediumSample s = field(p);
                if (!(s.density > 0.0) || !(s.soundSpeed > 0.0) || !(s.attenuation >= 0.0) || !std::isfinite(s.density) || !std::isfinite(s.soundSpeed))
                    return R::failure("the field gives no usable density and sound speed at cell (" + std::to_string(i) + ", " + std::to_string(j) +
                                      ", " + std::to_string(k) + ")");
                cells.push_back({grid.interiorIndex(i, j, k), s});
            }
    std::sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) {
        if (a.sample.soundSpeed != b.sample.soundSpeed) return a.sample.soundSpeed < b.sample.soundSpeed;
        if (a.sample.density != b.sample.density) return a.sample.density < b.sample.density;
        return a.sample.attenuation < b.sample.attenuation;
    });
    const auto same = [](const MediumSample& a, const MediumSample& b) {
        return a.density == b.density && a.soundSpeed == b.soundSpeed && a.attenuation == b.attenuation;
    };
    size_t distinct = cells.empty() ? 0 : 1;
    for (size_t c = 1; c < cells.size(); ++c)
        if (!same(cells[c].sample, cells[c - 1].sample))
            ++distinct;
    MediumFieldReport report;
    report.exact = distinct <= static_cast<size_t>(maxLevels);
    // Group boundaries: runs of equal values when exact, equal counts of the sorted cells otherwise
    // (never splitting a run of equal values).
    size_t begin = 0;
    const size_t perGroup = report.exact ? 0 : (cells.size() + static_cast<size_t>(maxLevels) - 1) / static_cast<size_t>(maxLevels);
    while (begin < cells.size()) {
        size_t end = begin + 1;
        if (report.exact) {
            while (end < cells.size() && same(cells[end].sample, cells[begin].sample))
                ++end;
        } else {
            end = std::min(cells.size(), begin + perGroup);
            while (end < cells.size() && same(cells[end].sample, cells[end - 1].sample))
                ++end;
        }
        double density = 0.0, compressibility = 0.0, attenuation = 0.0;
        for (size_t c = begin; c < end; ++c) {
            density += cells[c].sample.density;
            compressibility += 1.0 / cells[c].sample.bulkModulus();
            attenuation += cells[c].sample.attenuation;
        }
        const double count = static_cast<double>(end - begin);
        density /= count;
        compressibility /= count;
        attenuation /= count;
        double speed = std::sqrt(1.0 / (compressibility * density));
        if (report.exact) {
            // One value in the group: use it as it is, not its mean (which differs by rounding).
            density = cells[begin].sample.density;
            speed = cells[begin].sample.soundSpeed;
            attenuation = cells[begin].sample.attenuation;
        }
        grid.materials.push_back(CellMaterial{"field level " + std::to_string(report.levels), density, speed, attenuation, false, false});
        const auto m = static_cast<std::uint8_t>(grid.materials.size() - 1);
        for (size_t c = begin; c < end; ++c) {
            grid.cellMaterial[cells[c].index] = m;
            report.maxDensityError = std::max(report.maxDensityError, std::abs(density - cells[c].sample.density) / cells[c].sample.density);
            report.maxSoundSpeedError = std::max(report.maxSoundSpeedError, std::abs(speed - cells[c].sample.soundSpeed) / cells[c].sample.soundSpeed);
            report.maxAttenuationError = std::max(report.maxAttenuationError, std::abs(attenuation - cells[c].sample.attenuation));
        }
        ++report.levels;
        begin = end;
    }
    return report;
}

}  // namespace resonant::fdtd
