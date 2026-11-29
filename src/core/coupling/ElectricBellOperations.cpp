#include "coupling/ElectricBellOperations.h"

#include "coupling/ElectricBellResponse.h"
#include "coupling/ElectricBellSpatial.h"
#include "coupling/ElectricBellStudies.h"
#include "coupling/ElectricBellValidation.h"
#include "coupling/ElectricBellVisualization.h"
#include "coupling/ElectricBellWorkspace.h"
#include "coupling/HandBell.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using nlohmann::json;

namespace {

using R = Result<json>;

Result<ElectricBellSystem> systemOf(const json& request, const Project* project, const char* idKey = "system", const char* inlineKey = "inline",
                                    const char* changesKey = "changes")
{
    using S = Result<ElectricBellSystem>;
    Result<ElectricBellSystem> system = S::failure("the request names no system: give \"system\" (an id in the project) or \"inline\" (a definition)");
    if (request.contains(inlineKey)) {
        system = ElectricBellSystem::fromJson(request.at(inlineKey));
    } else if (request.contains(idKey) && request.at(idKey).is_string()) {
        if (!project)
            return S::failure("a system named by id needs a project");
        auto workspace = bellWorkspaceOf(*project);
        if (!workspace)
            return S::failure(workspace.message());
        const std::string id = request.at(idKey).get<std::string>();
        const ElectricBellSystem* found = workspace.value().find(id);
        if (!found)
            return S::failure("the project has no electric-bell system '" + id + "'");
        system = *found;
    }
    if (!system)
        return system;
    // Changes by parameter path: all applied to the definition, which is then validated once (so
    // that changes which depend on each other - a circuit kind and its elements - need no order).
    const json changes = request.value(changesKey, json::object());
    if (!changes.is_object())
        return S::failure(std::string("\"") + changesKey + "\" maps parameter paths to values");
    if (changes.empty())
        return system;
    if (changes.contains("material")) {
        if (!changes["material"].is_string())
            return S::failure("the change \"material\" names a tabulated piezoelectric material");
        system = withTransducerMaterial(system.value(), 0, changes["material"].get<std::string>());
        if (!system)
            return system;
    }
    json definition = system.value().toJson();
    for (const auto& [path, value] : changes.items()) {
        if (path == "material")
            continue;
        const bool name = path == "circuit.kind" || path == "source.model" || path == "source.waveform" || path == "resonator.mounting" || path == "connection";
        if (name != value.is_string() || (!name && !value.is_number()))
            return S::failure("the change \"" + path + "\" needs a " + (name ? "name" : "number"));
        if (!name)
            if (auto known = bellParameter(system.value(), path); !known)
                return S::failure(known.message());
        // Walk the path: object keys and array indices separated by dots.
        json* at = &definition;
        size_t from = 0;
        while (from <= path.size()) {
            const size_t dot = path.find('.', from);
            const std::string part = path.substr(from, dot == std::string::npos ? std::string::npos : dot - from);
            if (at->is_array()) {
                const size_t index = size_t(std::stoul(part));
                if (index >= at->size())
                    return S::failure("the system has no '" + path + "'");
                at = &(*at)[index];
            } else if (at->is_object() && at->contains(part)) {
                at = &(*at)[part];
            } else {
                return S::failure("the system has no '" + path + "'");
            }
            if (dot == std::string::npos)
                break;
            from = dot + 1;
        }
        if (at->is_number_integer() && value.is_number())
            *at = static_cast<long long>(std::llround(value.get<double>()));
        else
            *at = value;
    }
    auto changed = ElectricBellSystem::fromJson(definition);
    if (!changed)
        return S::failure("the changes are refused: " + changed.message());
    return changed;
}

Result<BellSolveOptions> solveOptions(const json& request)
{
    BellSolveOptions o;
    const std::string fidelity = request.value("fidelity", std::string("reduced-order"));
    if (fidelity == "modal")
        o.fidelity = BellFidelity::Modal;
    else if (fidelity != "reduced-order")
        return Result<BellSolveOptions>::failure("the coupled chain is solved at reduced-order or modal fidelity, not '" + fidelity +
                                                 "' (the spatially resolved resonator is the operation \"spatial\")");
    o.modes = request.value("modes", 3);
    o.radiation = request.value("radiation", true);
    return o;
}

BellSpatialOptions spatialOptions(const json& request)
{
    BellSpatialOptions o;
    o.elementsAlong = request.value("elementsAlong", o.elementsAlong);
    o.elementsAcross = request.value("elementsAcross", o.elementsAcross);
    o.elementsThrough = request.value("elementsThrough", o.elementsThrough);
    o.maxNonUniformity = request.value("maxNonUniformity", o.maxNonUniformity);
    return o;
}

std::vector<double> numbers(const json& list)
{
    std::vector<double> out;
    if (list.is_array())
        for (const auto& v : list)
            if (v.is_number())
                out.push_back(v.get<double>());
    return out;
}

}  // namespace

json bellCatalog()
{
    const ElectricBellSystem reference = ElectricBellSystem::reference();
    json parameters = json::array();
    for (const auto& p : bellParameters(reference))
        parameters.push_back({{"path", p.path}, {"label", p.label}, {"group", p.group}, {"unit", p.unit}, {"reference", p.value},
                              {"minimum", p.minimum > -1e299 ? json(p.minimum) : json(nullptr)}, {"minimumExclusive", p.minimumExclusive}});
    json materials = json::array();
    for (const auto& k : mechanics::piezoelectricCatalog()) {
        auto beam = mechanics::beamReduction(k);
        json m = {{"name", k.name}, {"provenance", k.provenance}, {"density", k.density}};
        if (beam)
            m["beam"] = {{"youngsModulus", beam.value().youngsModulus}, {"d31", beam.value().d31}, {"eps33T", beam.value().eps33T}, {"k31Squared", beam.value().k31Squared}};
        materials.push_back(std::move(m));
    }
    json fidelities = json::array();
    for (auto f : {BellFidelity::ReducedOrder, BellFidelity::Modal, BellFidelity::SpatiallyResolved, BellFidelity::FullyCoupledSpatial})
        fidelities.push_back({{"id", std::string(toString(f))}, {"statement", std::string(fidelityStatement(f))},
                              {"available", f != BellFidelity::FullyCoupledSpatial}});
    auto op = [](const char* id, const char* title, const char* options, const char* fidelity) {
        return json{{"id", id}, {"title", title}, {"options", options}, {"fidelity", fidelity}};
    };
    return {{"format", "resonant.electric-bell-catalog"},
            {"operations",
             {op("describe", "The system's lumped properties and acoustic geometry", "", "reduced-order"),
              op("parameters", "Every numeric parameter by path", "", ""),
              op("acoustic-load", "The source's field on the face and the face's radiation", "frequencyHz", "reduced-order"),
              op("modes", "The resonator's bending modes and their couplings", "modes", "modal"),
              op("harmonic", "The coupled steady state with its energy chain", "frequencyHz, fidelity, modes, radiation", "reduced-order or modal"),
              op("transient", "The coupled response in time with its energy ledger", "duration, stepsPerPeriod, samples, fidelity, modes", "reduced-order or modal"),
              op("metrics", "The figures of merit at one drive frequency", "frequencyHz, retune, fidelity", "reduced-order or modal"),
              op("frequency-response", "Curves, resonances, bandwidth and Q", "startHz, endHz, points, fidelity", "reduced-order or modal"),
              op("resonance-exploration", "The response open, shorted and loaded", "startHz, endHz, points, fidelity", "reduced-order or modal"),
              op("sweep", "The figures of merit over a parameter", "parameter, values, retune, fidelity", "reduced-order or modal"),
              op("material-sweep", "The figures of merit per tabulated ceramic", "materials, retune, fidelity", "reduced-order or modal"),
              op("validate", "Analytical, convergence, independent and conservation checks", "transients, modes", "reduced-order and modal"),
              op("spatial", "The resonator as a 3D piezoelectric body under the source's pressure", "frequencyHz, elementsAlong, elementsAcross, elementsThrough", "spatially resolved"),
              op("spatial-modes", "Short- and open-circuit modes of the 3D body", "count, elementsAlong, elementsAcross, elementsThrough", "spatially resolved"),
              op("pressure-field", "The source's sound pressure on a plane through the source and the face", "frequencyHz, extent, points", "prescribed source"),
              op("ledger", "The energy ledger of the steady state or of a transient", "analysis, frequencyHz, duration", "reduced-order or modal"),
              op("compare", "Two designs: parameters, settings and results that differ", "other (id), otherInline or otherChanges", "reduced-order or modal"),
              op("hand-bell", "The struck hand bell's definition and its modes (kind, nodal diameters and circles)", "bell (a hand-bell definition; default the reference), modes",
                 "spatially resolved shell"),
              op("hand-bell-strike", "The clapper's strike: the contact force in time and the energy left in the bell", "bell, modes", "spatially resolved shell, modal"),
              op("hand-bell-ring",
                 "The struck bell ringing: its partials' sound at the face and a listener, the Helmholtz resonator and the chain they drive (two-way), the ledger, the uncertainty",
                 "bell, partials, duration, height, offset, cellSize, resolutionCheck, minimumFrequency, helmholtz, samples",
                 "shell modes, full-wave radiation per partial, lumped resonator and reduced-order chain"),
              op("scene", "The visualization datasets of every domain, grouped on one timeline (the catalogue, without the values)",
                 "frequencyHz, gridSamples, snapshots, modes, spatial, elementsAlong, elementsAcross, elementsThrough, duration, samples",
                 "spatially resolved fields, reduced-order records")}},
            {"parameters", parameters},
            {"materials", materials},
            {"sourceModels", {"monopole", "dipole", "plane-wave"}},
            {"waveforms", {"harmonic", "tone-burst", "sweep"}},
            {"mountings", {"baffle", "housing"}},
            {"circuits", {"open", "short", "resistive", "capacitive", "resistive-capacitive", "rectifier-storage"}},
            {"fidelities", fidelities},
            {"reference", reference.toJson()},
            {"limitations",
             {"the source is prescribed: no bell shell is solved", "the resonator is a layered cantilever, baffled or over a sealed housing",
              "the coupled chain is reduced-order or modal; the spatially resolved model covers the resonator, not the air",
              "values of the reference configuration are computed for an illustrative design, not measured"}}};
}

Result<json> evaluateBell(const json& request, const Project* project)
{
    if (!request.is_object())
        return R::failure("an electric-bell request is a JSON object");
    const std::string operation = request.value("operation", std::string());
    if (operation.empty())
        return R::failure("the request names no operation (see the catalog)");
    auto system = systemOf(request, project);
    if (!system)
        return R::failure(system.message());
    const ElectricBellSystem& s = system.value();
    json out = {{"operation", operation}, {"system", s.id}, {"name", s.name}};
    auto finish = [&](json result, const char* fidelity = nullptr) {
        out["result"] = std::move(result);
        if (fidelity)
            out["fidelity"] = fidelity;
        else if (out["result"].is_object() && out["result"].contains("fidelity"))
            out["fidelity"] = out["result"]["fidelity"];
        out["definition"] = s.toJson();
        return R(out);
    };
    try {
        const double frequency = request.value("frequencyHz", 0.0);
        if (operation == "describe") {
            auto d = describeBell(s);
            if (!d)
                return R::failure(d.message());
            return finish(d.value().toJson());
        }
        if (operation == "parameters") {
            json list = json::array();
            for (const auto& p : bellParameters(s))
                list.push_back({{"path", p.path}, {"label", p.label}, {"group", p.group}, {"unit", p.unit}, {"value", p.value}});
            return finish(list);
        }
        if (operation == "acoustic-load") {
            auto a = bellAcousticLoad(s, frequency);
            if (!a)
                return R::failure(a.message());
            return finish(a.value().toJson(), "reduced-order");
        }
        if (operation == "modes") {
            auto m = bellModalModel(s, request.value("modes", 3));
            if (!m)
                return R::failure(m.message());
            json modes = json::array();
            for (size_t i = 0; i < m.value().mass.size(); ++i) {
                json shape = json::array();
                for (int k = 0; k <= 20; ++k)
                    shape.push_back(m.value().shapes[i].value(k / 20.0));
                modes.push_back({{"frequency", {{"value", m.value().shortCircuitHz[i]}, {"unit", "Hz"}}},
                                 {"modalMass", {{"value", m.value().mass[i]}, {"unit", "kg"}}},
                                 {"stiffness", {{"value", m.value().stiffness[i]}, {"unit", "N/m"}}},
                                 {"theta", {{"value", m.value().theta[i]}, {"unit", "N/V"}}},
                                 {"shape", shape}});
            }
            return finish({{"modes", modes}, {"capacitance", {{"value", m.value().capacitance}, {"unit", "F"}}}, {"assumptions", m.value().assumptions}}, "modal");
        }
        if (operation == "spatial" || operation == "spatial-modes") {
            const BellSpatialOptions so = spatialOptions(request);
            if (operation == "spatial-modes") {
                auto m = bellSpatialModes(s, request.value("count", 2), so);
                if (!m)
                    return R::failure(m.message());
                return finish({{"shortCircuitHz", m.value().shortCircuitHz}, {"openCircuitHz", m.value().openCircuitHz}, {"couplingSquared", m.value().couplingSquared}},
                              "spatially resolved");
            }
            auto r = solveBellSpatial(s, frequency, so);
            if (!r)
                return R::failure(r.message());
            return finish(r.value().toJson());
        }
        if (operation == "pressure-field") {
            // A plane through the source and the middle of the face, spanned by the beam's axis and the face's normal.
            const double extent = request.value("extent", 0.0) > 0.0 ? request.value("extent", 0.0)
                                                                      : 1.2 * std::max(s.resonator.length, (s.source.position - s.resonator.faceCentre()).norm());
            const int points = std::clamp(request.value("points", 41), 3, 401);
            acoustics::GridFrame frame;
            const Vec3 a = s.resonator.axis.normalized(), n = s.resonator.normal.normalized();
            frame.origin = s.resonator.faceCentre() - a * (0.5 * extent);
            frame.axisU = a * extent;
            frame.axisV = Vec3::Zero();
            frame.axisW = n * extent;
            frame.nu = points;
            frame.nv = 1;
            frame.nw = points;
            auto field = bellPressureField(s, frequency, frame, s.name.empty() ? "Electric bell" : s.name);
            if (!field)
                return R::failure(field.message());
            json magnitude = json::array(), phase = json::array();
            for (const auto& p : field.value()->pressure) {
                magnitude.push_back(std::abs(p));
                phase.push_back(std::arg(p));
            }
            return finish({{"frequency", {{"value", field.value()->frequencyHz}, {"unit", "Hz"}}},
                           {"grid", {{"origin", {frame.origin.x(), frame.origin.y(), frame.origin.z()}},
                                     {"axisU", {frame.axisU.x(), frame.axisU.y(), frame.axisU.z()}},
                                     {"axisW", {frame.axisW.x(), frame.axisW.y(), frame.axisW.z()}},
                                     {"nu", frame.nu}, {"nw", frame.nw}}},
                           {"magnitude", {{"unit", "Pa"}, {"values", magnitude}}},
                           {"phase", {{"unit", "rad"}, {"values", phase}}},
                           {"maxMagnitude", {{"value", field.value()->statistics.maxMagnitude}, {"unit", "Pa"}}},
                           {"assumptions", field.value()->assumptions}},
                          "prescribed source");
        }
        if (operation == "validate") {
            BellValidationOptions vo;
            vo.transients = request.value("transients", true);
            vo.modes = request.value("modes", 4);
            auto v = validateBell(s, vo);
            if (!v)
                return R::failure(v.message());
            return finish(v.value().toJson(), "reduced-order and modal");
        }
        auto options = solveOptions(request);
        if (!options)
            return R::failure(options.message());
        const BellSolveOptions& o = options.value();
        if (operation == "harmonic") {
            auto r = solveBellHarmonic(s, frequency, o);
            if (!r)
                return R::failure(r.message());
            json j = r.value().toJson();
            j["diagnostics"] = bellEnergyDiagnostics(r.value()).toJson();
            return finish(std::move(j));
        }
        if (operation == "transient" || (operation == "ledger" && request.value("analysis", std::string("harmonic")) == "transient")) {
            BellTransientOptions to;
            to.solve = o;
            to.duration = request.value("duration", 0.0);
            to.stepsPerPeriod = request.value("stepsPerPeriod", 200.0);
            to.samples = std::clamp(request.value("samples", 1000), 2, 100000);
            to.energyTolerance = request.value("energyTolerance", s.circuit.kind == "rectifier-storage" ? 1e-2 : 1e-6);
            auto r = solveBellTransient(s, to);
            if (!r)
                return R::failure(r.message());
            if (operation == "ledger")
                return finish({{"ledger", bellLedger(r.value()).toJson()}, {"diagnostics", bellEnergyDiagnostics(r.value()).toJson()},
                               {"ratios", r.value().toJson(false)["ratios"]}, {"fidelity", std::string(toString(r.value().fidelity))}});
            json j = r.value().toJson(request.value("series", true));
            j["diagnostics"] = bellEnergyDiagnostics(r.value()).toJson();
            return finish(std::move(j));
        }
        if (operation == "ledger") {
            auto r = solveBellHarmonic(s, frequency, o);
            if (!r)
                return R::failure(r.message());
            return finish({{"ledger", bellLedger(r.value()).toJson()}, {"diagnostics", bellEnergyDiagnostics(r.value()).toJson()},
                           {"ratios", r.value().toJson()["ratios"]}, {"fidelity", std::string(toString(r.value().fidelity))}});
        }
        if (operation == "metrics") {
            double f = frequency;
            if (request.value("retune", false)) {
                auto tuned = bellPowerResonance(s, o);
                if (!tuned)
                    return R::failure(tuned.message());
                f = tuned.value();
            }
            auto m = bellMetrics(s, f, o);
            if (!m)
                return R::failure(m.message());
            return finish(m.value().toJson(), toString(o.fidelity).data());
        }
        if (operation == "frequency-response" || operation == "resonance-exploration") {
            auto d = describeBell(s);
            if (!d)
                return R::failure(d.message());
            const double start = request.value("startHz", 0.85 * d.value().model.shortCircuitHz), end = request.value("endHz", 1.15 * d.value().model.openCircuitHz);
            const int points = request.value("points", 201);
            if (operation == "frequency-response") {
                auto r = bellFrequencyResponse(s, start, end, points, o);
                if (!r)
                    return R::failure(r.message());
                return finish(r.value().toJson());
            }
            auto r = bellResonanceExploration(s, start, end, points, o);
            if (!r)
                return R::failure(r.message());
            return finish(r.value().toJson(), toString(o.fidelity).data());
        }
        if (operation == "sweep") {
            const std::string parameter = request.value("parameter", std::string());
            auto r = bellSweep(s, parameter, numbers(request.value("values", json::array())), request.value("retune", false), o);
            if (!r)
                return R::failure(r.message());
            return finish(r.value().toJson(), toString(o.fidelity).data());
        }
        if (operation == "material-sweep") {
            std::vector<std::string> names;
            for (const auto& m : request.value("materials", json::array()))
                if (m.is_string())
                    names.push_back(m.get<std::string>());
            if (names.empty())
                for (const auto& k : mechanics::piezoelectricCatalog())
                    names.push_back(k.name);
            auto r = bellMaterialSweep(s, 0, names, request.value("retune", true), o);
            if (!r)
                return R::failure(r.message());
            return finish(r.value().toJson(), toString(o.fidelity).data());
        }
        if (operation == "compare") {
            // The other design: its own system ("other" or "otherInline"), or the same one, with "otherChanges".
            const bool named = request.contains("other") || request.contains("otherInline");
            if (!named && !request.contains("otherChanges"))
                return R::failure("a comparison needs another design: \"other\", \"otherInline\" or \"otherChanges\"");
            auto other = named ? systemOf(request, project, "other", "otherInline", "otherChanges") : systemOf(request, project, "system", "inline", "otherChanges");
            if (!other)
                return R::failure("the system to compare with: " + other.message());
            auto a = makeRevision(s.id.empty() ? "original" : s.id, s.name, s, "", "original", o);
            auto b = makeRevision(other.value().id.empty() || other.value().id == s.id ? "modified" : other.value().id, other.value().name, other.value(), "",
                                  "manual edit", o);
            if (!a || !b)
                return R::failure(a ? b.message() : a.message());
            return finish(compareRevisions(a.value(), b.value()).toJson(), toString(o.fidelity).data());
        }
        if (operation == "hand-bell" || operation == "hand-bell-strike" || operation == "hand-bell-ring") {
            HandBell bell = HandBell::reference();
            if (request.contains("bell")) {
                auto parsed = HandBell::fromJson(request["bell"]);
                if (!parsed)
                    return R::failure(parsed.message());
                bell = parsed.take();
            }
            if (operation == "hand-bell-ring") {
                HandBellRingingOptions ro;
                ro.modes = request.value("partials", ro.modes);
                ro.duration = request.value("duration", ro.duration);
                ro.height = request.value("height", ro.height);
                ro.offset = request.value("offset", ro.offset);
                ro.cellSize = request.value("cellSize", ro.cellSize);
                ro.resolutionCheck = request.value("resolutionCheck", ro.resolutionCheck);
                ro.minimumFrequency = request.value("minimumFrequency", ro.minimumFrequency);
                ro.helmholtz = request.value("helmholtz", ro.helmholtz);  // the resonator between the bell and the cantilever (two-way)
                auto ringing = ringHandBell(bell, s, ro);
                if (!ringing)
                    return R::failure(ringing.message());
                json result = ringing.value().toJson(false);
                // The pressures thinned to the requested count.
                const int keep = std::clamp(request.value("samples", 2000), 2, 200000);
                const size_t n = ringing.value().time.size(), stride = std::max<size_t>(1, n / size_t(keep));
                json t = json::array(), face = json::array(), listener = json::array(), cavity = json::array();
                const auto& helmholtz = ringing.value().helmholtz;
                for (size_t i = 0; i < n; i += stride) {
                    t.push_back(ringing.value().time[i]);
                    face.push_back(ringing.value().facePressure[i]);
                    listener.push_back(ringing.value().listenerPressure[i]);
                    if (helmholtz)
                        cavity.push_back(helmholtz->cavityPressure[i]);
                }
                result["series"] = {{"time", t}, {"face", face}, {"listener", listener}, {"unit", "Pa"}, {"stride", stride}};
                if (helmholtz)
                    result["series"]["cavity"] = cavity;
                return finish(result, "shell modes, full-wave radiation per partial, lumped resonator and reduced-order chain");
            }
            auto modes = handBellModes(bell, request.value("modes", 24));
            if (!modes)
                return R::failure(modes.message());
            if (operation == "hand-bell")
                return finish({{"bell", bell.toJson()}, {"modes", modes.value().toJson()}}, "spatially resolved shell");
            auto strike = strikeHandBell(bell, modes.value());
            if (!strike)
                return R::failure(strike.message());
            return finish(strike.value().toJson(), "spatially resolved shell, modal");
        }
        if (operation == "scene") {
            BellVisualizationOptions v;
            v.frequencyHz = frequency;
            v.gridSamples = request.value("gridSamples", 17);
            v.snapshots = request.value("snapshots", 8);
            v.modes = request.value("modes", 2);
            v.spatial3d = request.value("spatial", true);
            v.spatial.elementsAlong = request.value("elementsAlong", 12);
            v.spatial.elementsAcross = request.value("elementsAcross", 1);
            v.spatial.elementsThrough = request.value("elementsThrough", 2);
            v.transientDuration = request.value("duration", 0.0);
            v.transientSamples = request.value("samples", 400);
            auto scene = bellScene(s, v);
            if (!scene)
                return R::failure(scene.message());
            return finish(scene.value().toJson(), "spatially resolved fields, reduced-order records");
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("the request has a value of the wrong type: ") + e.what());
    }
    return R::failure("'" + operation + "' is not an electric-bell operation (see the catalog)");
}

}  // namespace resonant::coupling
