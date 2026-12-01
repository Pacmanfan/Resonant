#include "coupling/FpcmPropertyFields.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

namespace {

int rank(const std::string& envelopeClass)
{
    if (envelopeClass == std::string(fpcm::toString(fpcm::Envelope::Validated)))
        return 0;
    if (envelopeClass == std::string(fpcm::toString(fpcm::Envelope::DocumentedUnvalidated)))
        return 1;
    if (envelopeClass == std::string(fpcm::toString(fpcm::Envelope::OutsideKnown)))
        return 2;
    return 3;
}

const fpcm::ControlInput* controlById(const fpcm::FieldResponsiveMaterial& m, const std::string& id)
{
    for (const auto& c : m.controls)
        if (c.id == id)
            return &c;
    return nullptr;
}

}  // namespace

json FpcmConfiguration::toJson() const
{
    json c = json::array();
    for (const auto& x : cells) {
        json j{{"controls", x.controls}};
        if (x.shunt)
            j["shunt"] = {{"kind", x.shunt->kind}, {"capacitance", x.shunt->capacitance}, {"resistance", x.shunt->resistance}};
        c.push_back(j);
    }
    return {{"id", id}, {"region", region}, {"cells", c}, {"frequency", frequency}, {"source", source}, {"notes", notes}};
}

Result<double> FpcmPropertyMap::at(double x, double y) const
{
    if (!(x >= 0.0 && x <= length && y >= 0.0 && y <= width))
        return Result<double>::failure("the point lies outside the region: the map does not extend beyond it");
    const int ix = std::clamp(int(x / length * cellsX), 0, cellsX - 1), iy = std::clamp(int(y / width * cellsY), 0, cellsY - 1);
    return value(ix, iy);
}

json FpcmPropertyMap::toJson() const
{
    json j{{"region", region},         {"property", property},     {"kind", kind},     {"unit", unit},
           {"mechanism", mechanism},   {"materialRevision", materialRevision},      {"component", component},
           {"cellsX", cellsX},         {"cellsY", cellsY},         {"length", length}, {"width", width},
           {"interpolation", interpolation}, {"values", values}, {"envelope", envelope}, {"fidelity", fidelity},
           {"resolution", resolution}, {"assumptions", assumptions}, {"warnings", warnings}};
    if (!complexValues.empty()) {
        json c = json::array();
        for (const auto& v : complexValues)
            c.push_back({v.real(), v.imag()});
        j["complexValues"] = c;
    }
    return j;
}

Result<std::vector<FpcmPropertyMap>> evaluateConfiguration(const fpcm::Workspace& w, const FpcmConfiguration& cfg)
{
    using R = Result<std::vector<FpcmPropertyMap>>;
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    const fpcm::ProgrammableRegion* r = w.region(cfg.region);
    if (!r)
        return R::failure("there is no programmable region '" + cfg.region + "'");
    if (int(cfg.cells.size()) != r->cellCount())
        return R::failure("the configuration commands " + std::to_string(cfg.cells.size()) + " cells, the region '" + r->id + "' has " +
                          std::to_string(r->cellCount()));
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    const double area = (r->length / r->cellsX) * (r->width / r->cellsY);
    std::vector<FpcmPropertyMap> maps;
    for (int c = 0; c < r->cellCount(); ++c) {
        FpcmCellInput in;
        in.controls = cfg.cells[size_t(c)].controls;
        in.shunt = cfg.cells[size_t(c)].shunt;
        in.thickness = r->thickness;
        in.area = area;
        in.frequency = cfg.frequency;
        auto res = evaluateMechanism(*m, in);
        if (!res)
            return R::failure("cell (" + std::to_string(c % r->cellsX) + ", " + std::to_string(c / r->cellsX) + "): " + res.message());
        const FpcmResponse& resp = res.value();
        std::string worst = std::string(fpcm::toString(fpcm::Envelope::Validated));
        for (const auto& [id, cls] : resp.envelope)
            if (rank(cls) > rank(worst))
                worst = cls;
        if (c == 0) {
            for (const auto& p : resp.properties)
                for (size_t k = 0; k < p.values.size(); ++k) {
                    FpcmPropertyMap map;
                    map.region = r->id;
                    map.property = p.property;
                    map.kind = p.kind;
                    map.unit = k == 1 && p.property == "mechanical.stiffness" ? "1" : p.unit;  // the stiffness's second component is its loss factor
                    map.mechanism = m->mechanism;
                    map.materialRevision = resp.materialRevision;
                    map.component = int(k);
                    map.cellsX = r->cellsX;
                    map.cellsY = r->cellsY;
                    map.length = r->length;
                    map.width = r->width;
                    map.fidelity = resp.fidelity;
                    map.resolution = std::to_string(r->cellsX) + " x " + std::to_string(r->cellsY) + " addressable cells of " +
                                     std::to_string(r->length / r->cellsX * 1e3) + " x " + std::to_string(r->width / r->cellsY * 1e3) + " mm";
                    map.assumptions = resp.assumptions;
                    map.assumptions.push_back(p.relation);
                    map.assumptions.push_back("cell-constant: the mechanism is evaluated at each cell; nothing is interpolated between cells");
                    maps.push_back(std::move(map));
                }
        }
        size_t at = 0;
        for (const auto& p : resp.properties)
            for (size_t k = 0; k < p.values.size(); ++k, ++at) {
                if (at >= maps.size() || maps[at].property != p.property)
                    return R::failure("the mechanism's properties differ between cells");
                maps[at].values.push_back(p.values[k]);
                if (p.complexValue != std::complex<double>(0.0, 0.0) && k == 0)
                    maps[at].complexValues.push_back(p.complexValue);
                maps[at].envelope.push_back(worst);
            }
        for (const auto& wmsg : resp.warnings)
            for (auto& map : maps)
                if (map.warnings.size() < 20)
                    map.warnings.push_back("cell " + std::to_string(c) + ": " + wmsg);
    }
    for (auto& map : maps)
        if (!map.complexValues.empty() && int(map.complexValues.size()) != r->cellCount())
            map.complexValues.clear();
    return maps;
}

Result<FpcmConfiguration> gradedConfiguration(const fpcm::Workspace& w, const std::string& regionId, const std::string& control, const matter::PropertyField& field,
                                              const FpcmCellCommand& base)
{
    using R = Result<FpcmConfiguration>;
    const fpcm::ProgrammableRegion* r = w.region(regionId);
    if (!r)
        return R::failure("there is no programmable region '" + regionId + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (!m || !controlById(*m, control))
        return R::failure("'" + control + "' is not a control input of the region's material");
    if (Status v = field.validate(); !v)
        return R::failure(v.message());
    if (field.axis != "x" && field.axis != "y")
        return R::failure("a graded configuration follows a field along x or y of the region, not '" + field.axis + "'");
    FpcmConfiguration cfg;
    cfg.id = regionId + "-graded-" + control;
    cfg.region = regionId;
    cfg.source = "the graded field '" + field.id + "' (" + field.kind + ") along " + field.axis;
    const int n = field.axis == "x" ? r->cellsX : r->cellsY;
    for (int iy = 0; iy < r->cellsY; ++iy)
        for (int ix = 0; ix < r->cellsX; ++ix) {
            FpcmCellCommand c = base;
            const double s = ((field.axis == "x" ? ix : iy) + 0.5) / n;
            c.controls[control] = field.at(s);
            cfg.cells.push_back(c);
        }
    cfg.notes.push_back("each cell takes the field at its centre; the discretization's relative error with " + std::to_string(n) +
                        " cells (the field's own estimate against " + std::to_string(2 * n) + "): " + std::to_string(field.discretizationError(n)));
    return cfg;
}

Result<FpcmConfiguration> configurationFromField(const fpcm::Workspace& w, const FpcmFieldResult& field)
{
    using R = Result<FpcmConfiguration>;
    const fpcm::ProgrammableRegion* r = w.region(field.region);
    if (!r)
        return R::failure("there is no programmable region '" + field.region + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (field.materialRevision != m->revision())
        return R::failure("the solved field is of another revision of '" + m->id + "': solve it again");
    const fpcm::ControlInput* v = nullptr;
    for (const auto& c : m->controls)
        if (c.kind == "electric-potential")
            v = &c;
    if (!v)
        return R::failure("'" + m->id + "' has no electric-potential control");
    FpcmConfiguration cfg;
    cfg.id = r->id + "-from-solved-field";
    cfg.region = r->id;
    cfg.source = "the solved field (" + field.fidelity + ")";
    for (const auto& c : field.cells) {
        FpcmCellCommand cmd;
        cmd.controls[v->id] = -c.meanField * r->thickness;  // the equivalent potential difference across the layer
        cfg.cells.push_back(cmd);
    }
    cfg.notes.push_back("each cell's equivalent potential difference -E t from its mean solved field: the response follows the solved field (one-way)");
    return cfg;
}

Result<FpcmPropertyMap> resample(const FpcmPropertyMap& map, int nx, int ny)
{
    using R = Result<FpcmPropertyMap>;
    if (nx < 1 || ny < 1)
        return R::failure("at least one cell along each direction");
    auto ratio = [](int from, int to, int& factor, bool& refine) {
        if (to % from == 0) {
            factor = to / from;
            refine = true;
            return true;
        }
        if (from % to == 0) {
            factor = from / to;
            refine = false;
            return true;
        }
        return false;
    };
    int fx = 1, fy = 1;
    bool rx = true, ry = true;
    if (!ratio(map.cellsX, nx, fx, rx) || !ratio(map.cellsY, ny, fy, ry))
        return R::failure("a map is resampled by integer factors only: " + std::to_string(map.cellsX) + " x " + std::to_string(map.cellsY) + " to " +
                          std::to_string(nx) + " x " + std::to_string(ny) + " would interpolate beyond the cells the mechanism was evaluated at");
    if (rx != ry && fx > 1 && fy > 1)
        return R::failure("refine or coarsen both directions, not one of each");
    FpcmPropertyMap out = map;
    out.cellsX = nx;
    out.cellsY = ny;
    out.values.assign(size_t(nx * ny), 0.0);
    out.envelope.assign(size_t(nx * ny), "");
    out.complexValues.clear();
    for (int iy = 0; iy < ny; ++iy)
        for (int ix = 0; ix < nx; ++ix) {
            const size_t k = size_t(iy * nx + ix);
            if ((rx || fx == 1) && (ry || fy == 1)) {
                const int sx = rx ? ix / fx : ix, sy = ry ? iy / fy : iy;
                out.values[k] = map.value(sx, sy);
                out.envelope[k] = map.envelope[size_t(sy * map.cellsX + sx)];
            } else {
                double sum = 0.0;
                std::string worst = std::string(fpcm::toString(fpcm::Envelope::Validated));
                const int gx = rx ? 1 : fx, gy = ry ? 1 : fy;
                for (int jy = 0; jy < gy; ++jy)
                    for (int jx = 0; jx < gx; ++jx) {
                        const int sx = ix * gx + jx, sy = iy * gy + jy;
                        sum += map.value(sx, sy);
                        const std::string& e = map.envelope[size_t(sy * map.cellsX + sx)];
                        if (rank(e) > rank(worst))
                            worst = e;
                    }
                out.values[k] = sum / (gx * gy);
                out.envelope[k] = worst;
            }
        }
    out.resolution = std::to_string(nx) + " x " + std::to_string(ny) + " (resampled from " + std::to_string(map.cellsX) + " x " + std::to_string(map.cellsY) + ")";
    if (!rx || !ry)
        out.assumptions.push_back("coarsened: each value the arithmetic mean of the cells merged (not an effective property of the merged region)");
    else
        out.assumptions.push_back("refined: each sub-cell keeps its cell's value (cell-constant)");
    return out;
}

}  // namespace resonant::coupling
