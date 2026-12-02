// Programmed networks (Prompt 37, REQ-CHAT-20261128-165, RES-PHC-060..063): see the header for the
// stages and the strips' relation.
#include "coupling/ComputingProgrammable.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingMaterialState.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "simulation/Job.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::string num(double v)
{
    std::ostringstream s;
    s << v;
    return s.str();
}

double valueOf(const json& params, const char* name, double fallback)
{
    if (!params.contains(name))
        return fallback;
    const json& v = params[name];
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return v.is_number() ? v.get<double>() : fallback;
}

// The density of the layer: the material's own parameter when it states one, else the referenced
// piezoelectric catalog material's.
Result<double> densityOf(const fpcm::FieldResponsiveMaterial& m)
{
    if (const auto it = m.parameters.find("density"); it != m.parameters.end() && it->second.value > 0.0)
        return it->second.value;
    if (m.material.source == "piezoelectric-catalog") {
        auto c = mechanics::piezoelectricMaterial(m.material.reference);
        if (!c)
            return Result<double>::failure(c.message());
        auto b = mechanics::beamReduction(c.value());
        if (!b)
            return Result<double>::failure(b.message());
        if (b.value().density > 0.0)
            return b.value().density;
    }
    return Result<double>::failure("the material " + m.id + " states no density: the strips' mass and longitudinal resonance need it");
}

std::string targetKindOf(const computing::PhysicalComputingDevice& d, const std::string& target)
{
    for (const auto& n : d.network.nodes)
        if (n.id == target)
            return n.kind;
    for (const auto& c : d.network.couplings)
        if (c.id == target)
            return c.kind;
    return "";
}

bool isNode(const computing::PhysicalComputingDevice& d, const std::string& target)
{
    return std::any_of(d.network.nodes.begin(), d.network.nodes.end(), [&](const auto& n) { return n.id == target; });
}

}  // namespace

bool ProgrammedConfiguration::frequencyDependent() const
{
    return std::any_of(elements.begin(), elements.end(), [](const ProgrammedElement& e) { return e.frequencyDependent; });
}

json ProgrammedConfiguration::toJson() const
{
    json list = json::array();
    for (const auto& e : elements)
        list.push_back({{"id", e.id},
                        {"target", e.target},
                        {"targetKind", e.targetKind},
                        {"parameter", e.parameter},
                        {"region", e.region},
                        {"geometry", e.geometry},
                        {"axis", e.axis},
                        {"cells", e.cells},
                        {"value", {e.value.real(), e.value.imag()}},
                        {"unit", "N/m"},
                        {"lossFactor", e.value.real() != 0.0 ? e.value.imag() / e.value.real() : 0.0},
                        {"passive", e.passive},
                        {"longitudinalResonanceHz", e.longitudinalResonanceHz},
                        {"stripMass", e.stripMass},
                        {"frequencyDependent", e.frequencyDependent},
                        {"chain", e.chain}});
    return {{"format", "resonant.programmed-configuration"},
            {"configuration", configuration},
            {"device", device},
            {"configurationKey", configurationKey},
            {"frequencyHz", frequencyHz},
            {"frequencyDependent", frequencyDependent()},
            {"elements", list},
            {"stages", {"control input", "material state", "constitutive response", "element parameter", "network response"}}};
}

Result<ProgrammedConfiguration> programConfiguration(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w,
                                                     std::string_view configuration, double frequencyHz)
{
    using R = Result<ProgrammedConfiguration>;
    const auto report = computing::checkMaterialReferences(design, w);
    if (!report.ok())
        return R::failure("the material configuration is not valid: " + report.issues.front().path + ": " + report.issues.front().message);
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& d = normalized.value();
    const computing::Configuration* c = d.configuration(configuration);
    if (!c)
        return R::failure("the design has no configuration '" + std::string(configuration) + "'");
    const computing::PhysicalComputingDevice* dev = d.device(c->device);
    ProgrammedConfiguration out;
    out.configuration = c->identity.id;
    out.device = dev->identity.id;
    out.configurationKey = computing::configurationKey(d, *c);
    out.frequencyHz = frequencyHz;
    for (const computing::ProgrammableElement& e : dev->programmableElements) {
        const computing::KindSpec* g = computing::findKind(computing::CatalogSection::ProgrammableGeometry, e.geometry);
        if (!g || g->status != "implemented" || e.geometry != "axial-strip")
            return R::failure("the programmable geometry " + e.geometry + " is not executed");
        const fpcm::ProgrammableRegion* region = w.region(e.region);
        const fpcm::FieldResponsiveMaterial* m = region ? w.material(region->material) : nullptr;
        if (!m)
            return R::failure("the element " + e.id + "'s region or material is not defined");
        auto rho = densityOf(*m);
        if (!rho)
            return R::failure(e.id + ": " + rho.message());
        ProgrammedElement pe;
        pe.id = e.id;
        pe.target = e.target;
        pe.targetKind = targetKindOf(*dev, e.target);
        pe.parameter = e.parameter;
        pe.region = e.region;
        pe.geometry = e.geometry;
        pe.cells = e.cells;
        if (pe.cells.empty())
            for (int i = 0; i < region->cellCount(); ++i)
                pe.cells.push_back(i);
        if (e.geometryParameters.contains("axis") && e.geometryParameters["axis"].is_string())
            pe.axis = e.geometryParameters["axis"].get<std::string>();
        pe.passive = valueOf(e.geometryParameters, "passiveStiffness", 0.0);
        std::complex<double> k{pe.passive, 0.0};
        json cells = json::array();
        for (int i : pe.cells) {
            auto cell = materialCell(w, *c, e.region, i);
            if (!cell)
                return R::failure(e.id + ": " + cell.message());
            const MaterialCell& mc = cell.value();
            if (mc.shunt && (mc.shunt->kind == "resistance" || mc.shunt->kind == "resistance-capacitance"))
                pe.frequencyDependent = true;
            if (pe.frequencyDependent && !(frequencyHz > 0.0))
                return R::failure("the element " + e.id + " has a resistive shunt: its stiffness depends on the frequency, so the network is resolved at "
                                  "each frequency (a frequency-independent analysis such as a transient is not possible)");
            auto response = cellResponse(w, mc, frequencyHz);
            if (!response)
                return R::failure(e.id + ", cell " + std::to_string(i) + ": " + response.message());
            const FpcmPropertyValue* modulus = response.value().property("mechanical.stiffness");
            if (!modulus)
                return R::failure("the mechanism " + mc.mechanism + " of " + mc.material + " gives no mechanical.stiffness: it cannot program the strips");
            const std::complex<double> Y = modulus->complexValue != std::complex<double>(0.0, 0.0) ? modulus->complexValue
                                                                                                  : std::complex<double>(modulus->values.at(0), 0.0);
            const double L = pe.axis == "y" ? mc.width : mc.length, width = pe.axis == "y" ? mc.length : mc.width, t = mc.thickness;
            const std::complex<double> ki = Y * width * t / L;
            const double fL = std::sqrt(Y.real() / rho.value()) / (2.0 * L), mass = rho.value() * L * width * t;
            k += ki;
            pe.stripMass += mass;
            pe.longitudinalResonanceHz = pe.longitudinalResonanceHz > 0.0 ? std::min(pe.longitudinalResonanceHz, fL) : fL;
            cells.push_back({{"cell", i},
                             {"state", mc.toJson()},
                             {"constitutive", response.value().toJson()},
                             {"strip",
                              {{"length", L},
                               {"width", width},
                               {"thickness", t},
                               {"modulus", {Y.real(), Y.imag()}},
                               {"stiffness", {ki.real(), ki.imag()}},
                               {"relation", "k = Y_eff w t / L (uniaxial stress along the strip, the 31 mode)"},
                               {"longitudinalResonanceHz", fL},
                               {"mass", mass}}}});
        }
        pe.value = k;
        pe.chain = cells;
        out.elements.push_back(pe);
    }
    return out;
}

Result<ResolvedDesign> resolveMaterialConfiguration(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, double frequencyHz)
{
    using R = Result<ResolvedDesign>;
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    ResolvedDesign out;
    out.design = normalized.value();
    computing::PhysicalComputingDesign& rd = out.design;
    std::vector<std::string> dropped;
    for (computing::Configuration& c : rd.configurations) {
        computing::PhysicalComputingDevice* dev = nullptr;
        for (auto& x : rd.devices)
            if (x.identity.id == c.device)
                dev = &x;
        if (!dev || dev->programmableElements.empty())
            continue;
        if (!(frequencyHz > 0.0)) {
            auto at = programConfiguration(design, w, c.identity.id, 1.0);
            if (at && at.value().frequencyDependent()) {
                out.unresolved[c.identity.id] = "a resistive shunt makes its stiffness frequency dependent: it is resolved at each frequency";
                out.frequencyDependent = true;
                dropped.push_back(c.identity.id);
                continue;
            }
        }
        auto programmed = programConfiguration(design, w, c.identity.id, frequencyHz);
        if (!programmed)
            return R::failure(c.identity.id + ": " + programmed.message());
        const ProgrammedConfiguration& pc = programmed.value();
        out.frequencyDependent = out.frequencyDependent || pc.frequencyDependent();
        for (const ProgrammedElement& e : pc.elements) {
            json& set = isNode(*dev, e.target) ? c.nodeParameters : c.couplingParameters;
            set[e.target][e.parameter] = {{"value", e.value.real()}, {"unit", "N/m"}};
            if (e.value.imag() == 0.0)
                continue;
            // The loss of a frequency-dependent stiffness at this frequency: a damper c = k'' / omega.
            const double loss = e.value.imag() / (2.0 * kPi * frequencyHz);
            if (e.targetKind == "spring") {
                const std::string id = e.id + "~loss";
                const auto target = std::find_if(dev->network.couplings.begin(), dev->network.couplings.end(), [&](const auto& x) { return x.id == e.target; });
                if (std::none_of(dev->network.couplings.begin(), dev->network.couplings.end(), [&](const auto& x) { return x.id == id; })) {
                    computing::PhysicalCoupling damper;
                    damper.id = id;
                    damper.name = "the loss of " + e.id + " at the analysis frequency";
                    damper.kind = "damper";
                    damper.from = target->from;
                    damper.to = target->to;
                    damper.parameters = {{"damping", {{"value", 0.0}, {"unit", "N s/m"}}}, {"mechanism", "resistive shunt"}};
                    dev->network.couplings.push_back(damper);
                }
                c.couplingParameters[id]["damping"] = {{"value", loss}, {"unit", "N s/m"}};
            } else {
                const json effective = isNode(*dev, e.target) ? computing::effectiveNodeParameters(*dev, c, e.target)
                                                              : computing::effectiveCouplingParameters(*dev, c, e.target);
                set[e.target]["damping"] = {{"value", valueOf(effective, "damping", 0.0) + loss}, {"unit", "N s/m"}};
            }
        }
        out.materials[c.identity.id] = pc.toJson();
    }
    rd.configurations.erase(std::remove_if(rd.configurations.begin(), rd.configurations.end(),
                                           [&](const computing::Configuration& c) {
                                               return std::find(dropped.begin(), dropped.end(), c.identity.id) != dropped.end();
                                           }),
                            rd.configurations.end());
    // The resolved devices: their parameters are in the configurations; the device states the
    // first configuration's value (every configuration of the device overrides it).
    for (auto& dev : rd.devices) {
        if (dev.programmableElements.empty())
            continue;
        const computing::Configuration* first = nullptr;
        for (const auto& c : rd.configurations)
            if (c.device == dev.identity.id && !first)
                first = &c;
        if (!first)
            continue;  // no resolved configuration: the device stays programmed (and the backends refuse it)
        for (const auto& e : dev.programmableElements) {
            const bool node = isNode(dev, e.target);
            const json& set = node ? first->nodeParameters : first->couplingParameters;
            if (!set.contains(e.target))
                return R::failure("the device " + dev.identity.id + " has no configuration to program it");
            if (node) {
                for (auto& n : dev.network.nodes)
                    if (n.id == e.target)
                        n.parameters[e.parameter] = set[e.target][e.parameter];
            } else {
                for (auto& k : dev.network.couplings)
                    if (k.id == e.target)
                        k.parameters[e.parameter] = set[e.target][e.parameter];
            }
        }
        dev.programmableElements.clear();
        // Material-state encodings are carried by the elements: they are the material stage's, not the resolved network's.
        dev.encodings.erase(std::remove_if(dev.encodings.begin(), dev.encodings.end(), [](const auto& s) { return s.kind == "material-state"; }),
                            dev.encodings.end());
        rd.encodings.erase(std::remove_if(rd.encodings.begin(), rd.encodings.end(),
                                          [&](const auto& x) { return x.kind == "material-state" && x.device == dev.identity.id; }),
                           rd.encodings.end());
        dev.limitations.push_back("programmed: its element parameters are computed from each configuration's material state (coupling/ComputingProgrammable)");
    }
    for (auto& c : rd.configurations)
        c.materialStates.clear();
    return out;
}

Result<computing::TransferRelationship> programmedTransfer(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w,
                                                           std::string_view configuration, const std::string& input, const std::string& output,
                                                           const std::vector<double>& frequenciesHz, const ModelOptions& options, JobContext* context)
{
    using R = Result<computing::TransferRelationship>;
    if (frequenciesHz.empty())
        return R::failure("a transfer relationship needs frequencies");
    auto first = programConfiguration(design, w, configuration, frequenciesHz.front());
    if (!first)
        return R::failure(first.message());
    const ProgrammedConfiguration& pc = first.value();
    for (const auto& e : pc.elements)
        for (double f : frequenciesHz)
            if (f > 0.5 * e.longitudinalResonanceHz)
                return R::failure("the strips of " + e.id + " resonate longitudinally at " + num(e.longitudinalResonanceHz) + " Hz: the quasi-static strip holds "
                                  "below half of it, not at " + num(f) + " Hz");
    computing::TransferRelationship t;
    t.device = pc.device;
    t.configuration = pc.configuration;
    t.configurationKey = pc.configurationKey;
    t.input = input;
    t.output = output;
    t.frequenciesHz = frequenciesHz;
    auto pick = [&](const ComputingModel& model, const TransferResult& tr, size_t k) -> Result<std::complex<double>> {
        const auto in = std::find(model.inputs.begin(), model.inputs.end(), input);
        const auto out = std::find(model.outputs.begin(), model.outputs.end(), output);
        if (in == model.inputs.end() || out == model.outputs.end())
            return Result<std::complex<double>>::failure("the configuration does not use the channels '" + input + "' and '" + output + "'");
        return tr.H[k](out - model.outputs.begin(), in - model.inputs.begin());
    };
    computing::ComputationRecord record;
    std::string resolvedKey;
    auto evaluate = [&](double resolveAt, const std::vector<double>& freqs, size_t offset) -> Status {
        auto resolved = resolveMaterialConfiguration(design, w, resolveAt);
        if (!resolved)
            return Status::failure(resolved.message());
        auto model = buildComputingModel(resolved.value().design, configuration, options);
        if (!model)
            return Status::failure(model.message());
        auto tr = computingTransfer(model.value(), freqs, context);
        if (!tr)
            return Status::failure(tr.message());
        for (size_t k = 0; k < freqs.size(); ++k) {
            auto h = pick(model.value(), tr.value(), k);
            if (!h)
                return Status::failure(h.message());
            t.values[offset + k] = h.value();
        }
        const auto in = std::find(model.value().inputs.begin(), model.value().inputs.end(), input) - model.value().inputs.begin();
        const auto out = std::find(model.value().outputs.begin(), model.value().outputs.end(), output) - model.value().outputs.begin();
        t.unit = model.value().outputUnits[static_cast<size_t>(out)] + " per " + model.value().inputUnits[static_cast<size_t>(in)];
        record = tr.value().record;
        resolvedKey = model.value().configurationKey;
        return Status::success();
    };
    t.values.assign(frequenciesHz.size(), {0.0, 0.0});
    if (pc.frequencyDependent()) {
        for (size_t k = 0; k < frequenciesHz.size(); ++k) {
            if (context && context->cancelRequested())
                return R::failure("cancelled");
            if (Status s = evaluate(frequenciesHz[k], {frequenciesHz[k]}, k); !s)
                return R::failure(s.message());
        }
        record.assumptions.push_back("a resistive shunt: the stiffness and its loss (a damper k'' / omega) evaluated at each frequency");
    } else if (Status s = evaluate(0.0, frequenciesHz, 0); !s) {
        return R::failure(s.message());
    }
    record.configurationKey = pc.configurationKey;
    record.assumptions.push_back("computed on the network resolved from the configuration's material state (resolved key " + resolvedKey + ")");
    record.assumptions.push_back("axial strips: k = Y_eff w t / L, quasi-static (below half of the strips' first longitudinal resonance)");
    record.omittedEffects.push_back("the strips' own mass and longitudinal dynamics (reported: their mass and first longitudinal resonance)");
    record.omittedEffects.push_back("the strips' end fixtures and the bonding layers' compliance");
    t.record = record;
    if (Status s = computing::validate(t); !s)
        return R::failure(s.message());
    return t;
}

Result<json> runProgrammedOperation(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, const OperationRequest& request,
                                    JobContext* context)
{
    using R = Result<json>;
    if (!computing::hasMaterialConfiguration(design))
        return runComputingOperation(design, request, context);
    auto resolved = resolveMaterialConfiguration(design, w, 0.0);
    if (!resolved)
        return R::failure(resolved.message());
    if (resolved.value().unresolved.contains(request.configuration))
        return R::failure("the configuration " + request.configuration + " has no frequency-independent network (" +
                          resolved.value().unresolved[request.configuration].get<std::string>() + "): its transfer relationship is computed instead");
    auto run = runComputingOperation(resolved.value().design, request, context);
    if (!run)
        return run;
    json out = run.take();
    const std::string id = out.contains("configuration") ? out["configuration"].value("id", request.configuration) : request.configuration;
    const computing::Configuration* c = design.configuration(id);
    if (c && resolved.value().materials.contains(id)) {
        json controls = json::array();
        for (const auto& s : c->materialStates) {
            json values = json::object();
            for (const auto& [channel, v] : s.controls)
                values[channel] = v;
            json setting = {{"region", s.region}, {"cells", s.cells}, {"controls", values}, {"snapshot", s.snapshot}, {"materialRevision", s.materialRevision}};
            if (s.shunt)
                setting["shunt"] = {{"kind", s.shunt->kind}, {"capacitance", s.shunt->capacitance}, {"resistance", s.shunt->resistance}};
            controls.push_back(setting);
        }
        const json& programmed = resolved.value().materials[id];
        out["materialState"] = {{"configuration", id},
                                {"configurationKey", programmed["configurationKey"]},
                                {"controlConditions", controls},
                                {"programmed", programmed}};
    } else {
        out["materialState"] = {{"configuration", id}, {"fixed", "the device has no programmable element"}};
    }
    return out;
}

}  // namespace resonant::coupling
