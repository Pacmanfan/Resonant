#include "coupling/FpcmElectrostatics.h"

#include "fpcm/Mechanisms.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "mechanics/PiezoelectricSolid.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::coupling {

using nlohmann::json;

const FpcmCellField* FpcmFieldResult::cell(int ix, int iy) const
{
    for (const auto& c : cells)
        if (c.ix == ix && c.iy == iy)
            return &c;
    return nullptr;
}

json FpcmFieldResult::toJson() const
{
    json c = json::array();
    for (const auto& x : cells)
        c.push_back({{"ix", x.ix}, {"iy", x.iy}, {"meanField", x.meanField}, {"minField", x.minField}, {"maxField", x.maxField},
                     {"reducedOrderField", x.reducedOrderField}, {"elements", x.elements}});
    return {{"region", region},
            {"material", material},
            {"materialRevision", materialRevision},
            {"cells", c},
            {"unit", "V/m"},
            {"channelCharge", channelCharge},
            {"channelEnvelope", channelEnvelope},
            {"energy", {{"supplied", suppliedEnergy}, {"stored", storedEnergy}, {"unit", "J"}}},
            {"maxField", {{"value", maxField}, {"unit", "V/m"}}},
            {"fieldEnvelope", fieldEnvelope},
            {"fidelity", fidelity},
            {"assumptions", assumptions},
            {"warnings", warnings}};
}

Result<FpcmFieldResult> solveControlField(const fpcm::Workspace& w, const std::string& regionId, const std::map<std::string, double>& voltages,
                                          const FpcmFieldSettings& settings)
{
    using R = Result<FpcmFieldResult>;
    if (Status v = w.validate(); !v)
        return R::failure(v.message());
    const fpcm::ProgrammableRegion* r = w.region(regionId);
    if (!r)
        return R::failure("there is no programmable region '" + regionId + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (m->mechanism.rfind("piezoelectric.", 0) != 0 || m->material.source != "piezoelectric-catalog")
        return R::failure("the solved control field is the piezoelectric layer's: '" + m->id +
                          "' is not a piezoelectric material of the catalog (other dielectrics carry no potential in this solver)");
    if (r->electrodes.empty())
        return R::failure("the region '" + r->id + "' has no electrodes: there is no field to solve");
    if (settings.elementsPerCell < 1 || settings.elementsPerCell > 8 || settings.elementsThrough < 1 || settings.elementsThrough > 6)
        return R::failure("1 to 8 elements per cell along each direction and 1 to 6 through the layer");
    if (r->cellsX * settings.elementsPerCell > 120 || r->cellsY * settings.elementsPerCell > 120)
        return R::failure("the mesh would exceed 120 elements along a side: use fewer elements per cell");
    for (const auto& [ch, v] : voltages)
        if (!w.channel(ch))
            return R::failure("there is no control channel '" + ch + "'");
    auto constants = mechanics::piezoelectricMaterial(m->material.reference);
    if (!constants)
        return R::failure(constants.message());
    auto reduction = mechanics::beamReduction(constants.value());
    if (!reduction)
        return R::failure(reduction.message());

    mechanics::PiezoelectricBody p;
    mechanics::LayeredBody& body = p.body;
    body.name = r->name.empty() ? r->id : r->name;
    body.surface.kind = mechanics::ReferenceSurface::Kind::Plane;
    body.surface.length = r->length;
    body.surface.width = r->width;
    body.elementsU = r->cellsX * settings.elementsPerCell;
    body.elementsV = r->cellsY * settings.elementsPerCell;
    auto bond = [] {
        mechanics::LayerInterface i;
        i.name = "bond";
        i.mechanical = mechanics::InterfaceMechanics::PerfectBonding;
        i.provenance = "perfect bonding";
        return i;
    };
    if (settings.substrate) {
        const auto& s = *settings.substrate;
        if (!(s.youngsModulus > 0.0) || !(s.density > 0.0) || !(s.thickness > 0.0) || !(s.poissonRatio > -1.0 && s.poissonRatio < 0.5))
            return R::failure("the substrate needs a positive modulus, density and thickness and a Poisson ratio between -1 and 0.5");
        mechanics::BodyLayer layer;
        layer.name = s.name;
        layer.material.base.name = s.name;
        layer.material.base.youngsModulus = s.youngsModulus;
        layer.material.base.poissonsRatio = s.poissonRatio;
        layer.material.base.density = s.density;
        layer.material.base.provenance = s.provenance;
        layer.thickness.start = s.thickness;
        layer.elementsThrough = 1;
        body.layers.push_back(layer);
    }
    mechanics::BodyLayer piezoLayer;
    piezoLayer.name = m->id;
    piezoLayer.material.base.name = m->material.reference;
    piezoLayer.material.base.youngsModulus = reduction.value().youngsModulus;
    piezoLayer.material.base.poissonsRatio = reduction.value().poissonRatio;
    piezoLayer.material.base.density = constants.value().density;
    piezoLayer.material.base.provenance = constants.value().provenance;
    piezoLayer.thickness.start = r->thickness;
    piezoLayer.elementsThrough = settings.elementsThrough;
    body.layers.push_back(piezoLayer);
    if (body.layers.size() == 2)
        body.interfaces.push_back(bond());
    const int piezoIndex = int(body.layers.size()) - 1;
    mechanics::PiezoLayer3D piezo;
    piezo.layer = piezoIndex;
    piezo.constants = constants.value();
    piezo.poling = +1;
    p.piezo = {piezo};
    std::set<std::string> used;
    for (const auto& e : r->electrodes) {
        mechanics::Electrode el;
        el.name = e.id;
        el.layer = piezoIndex;
        el.outerFace = e.face == "top";
        if (e.face != "top" && e.face != "bottom")
            return R::failure("the electrode '" + e.id + "' is on the face '" + e.face + "': the solved field takes top and bottom faces");
        el.region = mechanics::ParameterBox{e.x0 / r->length, e.x1 / r->length, e.y0 / r->width, e.y1 / r->width};
        el.terminal = e.channel == "ground" ? "ground" : e.channel;
        p.electrodes.push_back(el);
        if (e.channel != "ground")
            used.insert(e.channel);
    }
    for (const auto& ch : used) {
        auto it = voltages.find(ch);
        p.terminals.push_back({ch, mechanics::Terminal::Kind::Driven, it == voltages.end() ? 0.0 : it->second, 0.0});
    }
    if (Status v = p.validate(); !v)
        return R::failure(v.message());
    mechanics::LayeredSupports supports;
    if (settings.supports == "clamped-edges")
        supports.clamped = {mechanics::BodyEdge::U0, mechanics::BodyEdge::U1, mechanics::BodyEdge::V0, mechanics::BodyEdge::V1};
    else if (settings.supports == "bottom-held")
        supports.innerFaceClamped = true;
    else
        return R::failure("the supports are clamped-edges or bottom-held, not '" + settings.supports + "'");
    auto solved = mechanics::solvePiezoStatic(p, supports, mechanics::LayeredLoads{});
    if (!solved)
        return R::failure(solved.message());
    const mechanics::PiezoStaticResult& s = solved.value();

    FpcmFieldResult out;
    out.region = r->id;
    out.material = m->id;
    out.materialRevision = m->revision();
    out.cells.resize(size_t(r->cellCount()));
    for (int iy = 0; iy < r->cellsY; ++iy)
        for (int ix = 0; ix < r->cellsX; ++ix) {
            FpcmCellField& c = out.cells[size_t(iy * r->cellsX + ix)];
            c.ix = ix;
            c.iy = iy;
            c.minField = 1e300;
            c.maxField = -1e300;
            // The reduced-order field: the electrodes over the cell's centre on either face.
            const double xc = (ix + 0.5) * r->length / r->cellsX, yc = (iy + 0.5) * r->width / r->cellsY;
            std::optional<double> top, bottom;
            for (const auto& e : r->electrodes)
                if (xc >= e.x0 && xc <= e.x1 && yc >= e.y0 && yc <= e.y1) {
                    const double v = e.channel == "ground" ? 0.0 : (voltages.count(e.channel) ? voltages.at(e.channel) : 0.0);
                    (e.face == "top" ? top : bottom) = v;
                }
            c.reducedOrderField = top && bottom ? -(*top - *bottom) / r->thickness : 0.0;
        }
    for (const auto& e : s.elements) {
        if (!e.piezoelectric)
            continue;
        const int ix = std::clamp(int(e.parameter[0] * r->cellsX), 0, r->cellsX - 1);
        const int iy = std::clamp(int(e.parameter[1] * r->cellsY), 0, r->cellsY - 1);
        FpcmCellField& c = out.cells[size_t(iy * r->cellsX + ix)];
        const double ez = e.electricField(2).real();
        c.meanField += ez;
        c.minField = std::min(c.minField, ez);
        c.maxField = std::max(c.maxField, ez);
        ++c.elements;
        out.maxField = std::max(out.maxField, e.electricField.real().norm());
        out.elementCentres.push_back(e.centre);
        out.elementField.push_back(e.electricField.real());
        std::array<double, 6> strain{}, stress{};
        for (int k = 0; k < 6; ++k) {
            strain[size_t(k)] = e.strain(k).real();
            stress[size_t(k)] = e.stress(k).real();
        }
        out.elementStrain.push_back(strain);
        out.elementStress.push_back(stress);
    }
    for (auto& c : out.cells) {
        if (c.elements > 0)
            c.meanField /= c.elements;
        else
            c.minField = c.maxField = 0.0;
    }
    // Each channel's voltage against the material's electric-potential range (what is applied here is a
    // voltage, whatever the channel commands otherwise, e.g. a shunt); the warnings grouped by class.
    std::map<std::string, std::vector<std::string>> byClass;
    for (const auto& ch : used) {
        auto t = s.terminals.find(ch);
        const double q = t == s.terminals.end() ? 0.0 : t->second.charge.real();
        const double v = voltages.count(ch) ? voltages.at(ch) : 0.0;
        out.channelCharge[ch] = q;
        out.suppliedEnergy += 0.5 * v * q;
        const fpcm::ControlChannel* channel = w.channel(ch);
        const fpcm::Envelope cls = m->envelope.classify("electric-potential", v);
        out.channelEnvelope[ch] = std::string(fpcm::toString(cls));
        if ((channel->maximum && v > *channel->maximum) || (channel->minimum && v < *channel->minimum))
            out.warnings.push_back("the channel '" + ch + "' is commanded beyond its own limits");
        if (cls != fpcm::Envelope::Validated)
            byClass[std::string(fpcm::toString(cls))].push_back(ch);
    }
    for (const auto& [cls, channels] : byClass) {
        std::string names;
        for (size_t k = 0; k < channels.size() && k < 8; ++k)
            names += (k ? ", " : "") + channels[k];
        if (channels.size() > 8)
            names += " and " + std::to_string(channels.size() - 8) + " more";
        out.warnings.push_back("the voltage of " + std::to_string(channels.size()) + " channel(s) (" + names + ") is " + cls +
                               (m->envelope.limit("electric-potential") ? "" : ": the material states no voltage range"));
    }
    out.storedEnergy = s.storedEnergy;
    if (m->envelope.limit("electric-field")) {
        const fpcm::Envelope cls = m->envelope.classify("electric-field", out.maxField);
        out.fieldEnvelope = std::string(fpcm::toString(cls));
        if (cls != fpcm::Envelope::Validated)
            out.warnings.push_back("the largest field, " + std::to_string(out.maxField) + " V/m (at an electrode edge), is " + out.fieldEnvelope);
    } else {
        out.fieldEnvelope = "not stated: the material gives no electric-field range";
    }
    const double scale = std::max({std::abs(out.suppliedEnergy), std::abs(out.storedEnergy), 1e-300});
    if (std::abs(out.suppliedEnergy - out.storedEnergy) > 1e-6 * scale)
        out.warnings.push_back("the supplied energy 1/2 sum V Q and the stored energy differ by " +
                               std::to_string(std::abs(out.suppliedEnergy - out.storedEnergy) / scale) + " (relative)");
    out.nodePotential = s.potential;
    out.nodes = s.mesh.structure.nodes;
    out.fidelity = "solved: the coupled static piezoelectric finite elements (20-node, " + std::to_string(s.elements.size()) + " elements), " +
                   settings.supports;
    out.assumptions = s.assumptions;
    out.assumptions.push_back("the piezoelectric layer with the full stress-charge tensor of " + m->material.reference + ", poled along the outward normal");
    out.assumptions.push_back(settings.substrate ? "an elastic substrate under it, perfectly bonded, carrying no potential"
                                                 : "a free-standing layer (no substrate)");
    out.assumptions.push_back("the cell field: the mean, minimum and maximum of E3 over the elements whose centres lie in the cell");
    if (!m->parameters.empty())
        out.warnings.push_back("the material's own scalar parameters are not applied to the full tensor of the solved field: the catalog's tensor is used");
    return out;
}

Result<fpcm::StateSnapshot> fieldSnapshot(const fpcm::Workspace& w, const FpcmFieldResult& field, const std::string& id, double time)
{
    using R = Result<fpcm::StateSnapshot>;
    const fpcm::ProgrammableRegion* r = w.region(field.region);
    if (!r)
        return R::failure("there is no programmable region '" + field.region + "'");
    const fpcm::FieldResponsiveMaterial* m = w.material(r->material);
    if (std::none_of(m->state.begin(), m->state.end(), [](const materialstate::StateVariable& v) { return v.key == "electricField"; }))
        return R::failure("'" + m->id + "' has no state variable 'electricField' to hold the solved field");
    fpcm::StateSnapshot s;
    s.id = id;
    s.region = r->id;
    s.kind = "actual";
    s.materialRevision = field.materialRevision;
    s.modelConfiguration = field.fidelity;
    s.time = time;
    s.source = "coupling/FpcmElectrostatics";
    for (const auto& c : field.cells)
        s.cells.push_back({{"electricField", {c.meanField}}});
    return s;
}

}  // namespace resonant::coupling
