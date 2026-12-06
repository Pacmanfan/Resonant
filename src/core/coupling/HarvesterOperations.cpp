#include "coupling/HarvesterOperations.h"

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterAccounting.h"
#include "coupling/HarvesterArrays.h"
#include "coupling/HarvesterComparison.h"
#include "coupling/HarvesterStudy.h"
#include "coupling/HarvesterVisualization.h"
#include "project/Project.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;
using R = Result<json>;

namespace {

Result<HarvesterDevice> deviceOf(const json& request, const Project* project)
{
    using D = Result<HarvesterDevice>;
    HarvesterDevice device;
    if (request.contains("inline")) {
        auto d = HarvesterDevice::fromJson(request.at("inline"));
        if (!d)
            return D::failure("the inline device: " + d.message());
        device = d.take();
    } else {
        if (!project)
            return D::failure("a device by id needs a project");
        auto w = harvesterWorkspaceOf(*project);
        if (!w)
            return D::failure(w.message());
        if (request.contains("revision")) {
            const auto* r = w.value().revision(request.value("revision", std::string()));
            if (!r)
                return D::failure("the project keeps no revision '" + request.value("revision", std::string()) + "'");
            device = r->device;
        } else {
            const std::string id = request.value("device", std::string());
            const auto* d = w.value().find(id);
            if (!d)
                return D::failure(id.empty() ? "the request names no device (\"device\", \"revision\" or \"inline\")" : "the project has no device '" + id + "'");
            device = *d;
        }
    }
    const json stages = request.value("stages", json::object());  // named: items() of a temporary would dangle
    for (const auto& [name, form] : stages.items()) {
        const auto stage = harvesterStageFrom(name);
        if (!stage)
            return D::failure("'" + name + "' is not a stage of a device");
        auto changed = withHarvesterStage(device, *stage, form);
        if (!changed)
            return D::failure(changed.message());
        device = changed.take();
    }
    const json changes = request.value("changes", json::object());
    for (const auto& [path, value] : changes.items()) {
        if (!value.is_number())
            return D::failure("the change of '" + path + "' is a number");
        auto changed = withHarvesterParameter(device, path, value.get<double>());
        if (!changed)
            return D::failure(changed.message());
        device = changed.take();
    }
    return device;
}

HarvesterSolveOptions solveOptions(const json& request)
{
    HarvesterSolveOptions o;
    o.resistancesAtFrequency = request.value("resistancesAtFrequency", true);
    if (request.value("fidelity", std::string("reduced-order")) == "modal") {
        o.bell.fidelity = BellFidelity::Modal;
        o.bell.modes = request.value("modes", 3);
    }
    return o;
}

}  // namespace

json harvesterCatalog()
{
    const HarvesterDevice reference = HarvesterDevice::reference();
    json parameters = json::array();
    for (const auto& p : harvesterParameters(reference))
        parameters.push_back({{"path", p.parameter.path},
                              {"label", p.parameter.label},
                              {"stage", p.stage},
                              {"unit", p.parameter.unit},
                              {"reference", p.parameter.value},
                              {"basis", p.basis ? std::string(toString(*p.basis)) : std::string("not stated")}});
    json stages = json::array();
    for (HarvesterStage s : harvesterStages())
        stages.push_back(std::string(toString(s)));
    json fidelities = json::array();
    for (auto f : {HarvesterFidelity::Analytical, HarvesterFidelity::ReducedOrder, HarvesterFidelity::Homogenized, HarvesterFidelity::SpatiallyResolved,
                   HarvesterFidelity::FullyCoupled, HarvesterFidelity::PartiallyCoupled, HarvesterFidelity::Experimental, HarvesterFidelity::Calibrated,
                   HarvesterFidelity::IndependentlyValidated})
        fidelities.push_back({{"id", std::string(toString(f))}, {"statement", std::string(fidelityStatement(f))}});
    auto op = [](const char* id, const char* title, const char* options) { return json{{"id", id}, {"title", title}, {"options", options}}; };
    json styles = json::array();
    for (const auto& s : harvesterPresentationStyles())
        styles.push_back(s.toJson());
    return {{"format", "resonant.energy-harvester-catalog"},
            {"operations",
             {op("describe", "What follows from the definition: incident field, aperture, available power, collector, stages, boundary", ""),
              op("parameters", "Every numeric parameter by path, with its stage and the basis of its value", ""),
              op("stages", "The nine stages' forms", ""),
              op("harmonic", "The coupled steady state with its chain, ratios and stages", "frequencyHz, resistancesAtFrequency, fidelity, modes"),
              op("transient", "The response from rest in time with its energies", "duration, samples, stepsPerPeriod"),
              op("natural-frequencies", "The coupled undamped frequencies, shorted and open, and the uncoupled ones", ""),
              op("frequency-response", "Curves, the power peaks, the displacement resonance", "startHz, endHz, points"),
              op("load-sweep", "The load's power over resistors, the refined optimum and its validity", "frequencyHz, resistances"),
              op("band", "A band of plane-wave noise: the spectrum-weighted powers and efficiencies", "startHz, endHz, pressureRms, points"),
              op("ledger", "The accounting ledger of a steady state or a run", "analysis (harmonic, transient), frequencyHz, duration"),
              op("diagnostics", "The conservation checks and whether the result may be presented", "analysis, frequencyHz, duration"),
              op("compare", "Designs under one wave: outputs, band, mass, stress, the gain's factors by stage",
                 "designs: [{id, label, category, device | inline | changes | stages}], startHz, endHz, points, bandwidthFraction, interval"),
              op("array", "Copies in one wall coupled through their sound", "rows, columns, spacing, frequencyHz"),
              op("scene", "The visualization datasets of every domain from one steady solution (the catalogue; with values: true each "
                          "dataset too), with the style's encoding of each",
                 "frequencyHz, startHz, endHz, points, gridSamples, gridExtent, beamPoints, duration, samples, style, values"),
              op("state", "Every domain's value at one instant: a phase of the steady state, or a time of a run",
                 "frequencyHz, phaseDeg | analysis: transient, duration, samples, time"),
              op("reference-study", "The baseline and optimization study of a Helmholtz device with its engineering report and exports",
                 "startHz, endHz, points, optimizationEvaluations, robustSamples, optimizationPoints")}},
            {"stages", stages},
            {"collectors", {"baffle", "housing", "helmholtz"}},
            {"structures", {"none", "duct", "horn", "resonator-duct", "layered"}},
            {"layerArchitectures", {"homogeneous", "graded", "lattice"}},
            {"parameters", parameters},
            {"fidelities", fidelities},
            {"presentationStyles", styles},
            {"reference", reference.toJson()},
            {"limitations",
             {"the incident wave is prescribed", "reduced-order models throughout: no field is solved in space around the device",
              "REH-1's values are an illustrative design's, computed, not measured", "nothing is validated against experiment"}}};
}

Result<json> evaluateHarvester(const json& request, const Project* project)
{
    if (!request.is_object())
        return R::failure("an energy-harvester request is a JSON object");
    const std::string operation = request.value("operation", std::string());
    if (operation.empty())
        return R::failure("the request names no operation (see the catalog)");
    auto device = deviceOf(request, project);
    if (!device)
        return R::failure(device.message());
    const HarvesterDevice& d = device.value();
    json out = {{"operation", operation}, {"device", d.id}, {"revision", d.revision}, {"name", d.name}};
    // What made the result: the request's settings (the operation and how the device was named are above).
    json configuration = request;
    for (const char* key : {"operation", "device", "revision", "inline"})
        configuration.erase(key);
    out["configuration"] = configuration;
    auto finish = [&](json result, const std::string& fidelity) {
        out["result"] = std::move(result);
        out["fidelity"] = fidelity;
        out["definition"] = d.toJson();
        return R(out);
    };
    const std::string reduced(toString(HarvesterFidelity::ReducedOrder));
    try {
        const double f = request.value("frequencyHz", 0.0);
        const HarvesterSolveOptions options = solveOptions(request);
        if (operation == "describe") {
            auto x = describeHarvester(d);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), std::string(toString(x.value().fidelity)));
        }
        if (operation == "parameters") {
            json p = json::array();
            for (const auto& hp : harvesterParameters(d))
                p.push_back({{"path", hp.parameter.path}, {"label", hp.parameter.label}, {"stage", hp.stage}, {"unit", hp.parameter.unit},
                             {"value", hp.parameter.value}, {"basis", hp.basis ? std::string(toString(*hp.basis)) : std::string("not stated")},
                             {"source", hp.source}});
            return finish(p, "");
        }
        if (operation == "stages") {
            json s = json::object();
            for (HarvesterStage st : harvesterStages())
                s[std::string(toString(st))] = harvesterStageJson(d, st);
            return finish(s, "");
        }
        if (operation == "harmonic") {
            auto x = solveHarvesterHarmonic(d, f, options);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), std::string(toString(x.value().fidelity)));
        }
        if (operation == "transient") {
            HarvesterTransientOptions t;
            t.duration = request.value("duration", 0.0);
            t.samples = request.value("samples", 2000);
            t.stepsPerPeriod = request.value("stepsPerPeriod", 200.0);
            auto x = solveHarvesterTransient(d, t);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(request.value("series", true)), reduced);
        }
        if (operation == "natural-frequencies") {
            auto x = harvesterNaturalFrequencies(d);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), reduced);
        }
        if (operation == "frequency-response") {
            auto x = harvesterFrequencyResponse(d, request.value("startHz", 0.0), request.value("endHz", 0.0), request.value("points", 101), options);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), reduced);
        }
        if (operation == "load-sweep") {
            auto x = harvesterLoadSweep(d, f, request.value("resistances", std::vector<double>{}), options);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), reduced);
        }
        if (operation == "band") {
            HarvesterBand b;
            b.startHz = request.value("startHz", 0.0);
            b.endHz = request.value("endHz", 0.0);
            b.pressureRms = request.value("pressureRms", 0.0);
            b.points = request.value("points", 201);
            auto x = harvesterBandResponse(d, b, options);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), reduced);
        }
        if (operation == "ledger" || operation == "diagnostics") {
            const std::string analysis = request.value("analysis", std::string("harmonic"));
            if (analysis == "transient") {
                HarvesterTransientOptions t;
                t.duration = request.value("duration", 0.0);
                t.samples = request.value("samples", 2000);
                auto x = solveHarvesterTransient(d, t);
                if (!x)
                    return R::failure(x.message());
                return finish(operation == "ledger" ? harvesterLedger(x.value()).toJson() : harvesterDiagnostics(d, x.value(), t.duration).toJson(), reduced);
            }
            auto x = solveHarvesterHarmonic(d, f, options);
            if (!x)
                return R::failure(x.message());
            return finish(operation == "ledger" ? harvesterLedger(x.value()).toJson() : harvesterDiagnostics(d, x.value()).toJson(), reduced);
        }
        if (operation == "compare") {
            std::vector<HarvesterDesign> designs;
            designs.push_back({d.id, request.value("label", d.name), request.value("category", std::string("conventional")), d});
            const json others = request.value("designs", json::array());
            for (const json& x : others) {
                json sub = x;
                if (!sub.contains("device") && !sub.contains("inline") && !sub.contains("revision"))
                    sub["inline"] = d.toJson();
                auto other = deviceOf(sub, project);
                if (!other)
                    return R::failure("the design '" + x.value("id", std::string()) + "': " + other.message());
                designs.push_back({x.value("id", other.value().id), x.value("label", other.value().name), x.value("category", std::string("other")), other.take()});
            }
            HarvesterComparisonOptions o;
            o.startHz = request.value("startHz", 0.0);
            o.endHz = request.value("endHz", 0.0);
            o.points = request.value("points", 171);
            o.bandwidthFraction = request.value("bandwidthFraction", 0.5);
            o.interval = request.value("interval", 1.0);
            o.solve = options;
            auto c = compareHarvesterDesigns(designs, o);
            if (!c)
                return R::failure(c.message());
            return finish(c.value().toJson(), reduced);
        }
        if (operation == "array") {
            auto a = regularHarvesterArray(d, request.value("rows", 1), request.value("columns", 2), request.value("spacing", 0.0));
            if (!a)
                return R::failure(a.message());
            auto x = solveHarvesterArray(a.value(), f, options);
            if (!x)
                return R::failure(x.message());
            return finish(x.value().toJson(), reduced);
        }
        if (operation == "scene") {
            HarvesterSceneOptions o;
            o.frequencyHz = f;
            o.startHz = request.value("startHz", 0.0);
            o.endHz = request.value("endHz", 0.0);
            o.points = request.value("points", 121);
            o.gridSamples = request.value("gridSamples", 41);
            o.gridExtent = request.value("gridExtent", 0.0);
            o.beamPoints = request.value("beamPoints", 61);
            o.transientDuration = request.value("duration", 0.0);
            o.transientSamples = request.value("samples", 400);
            const std::string styleId = request.value("style", std::string("engineering"));
            const HarvesterPresentationStyle* style = harvesterPresentationStyle(styleId);
            if (!style)
                return R::failure("unknown presentation style '" + styleId + "' (engineering, analytical, material-science, cinematic)");
            auto scene = harvesterScene(d, o);
            if (!scene)
                return R::failure(scene.message());
            json s = scene.value().toJson();
            json encodings = json::array();
            for (const auto& item : scene.value().items) {
                auto e = harvesterEncoding(*style, item);
                if (!e)
                    return R::failure(e.message());
                encodings.push_back({{"id", e.value().id}, {"kind", e.value().kind}, {"encoding", e.value().encoding}, {"meaning", e.value().meaning},
                                     {"colourMap", e.value().colourMap}});
            }
            s["style"] = style->toJson();
            s["encodings"] = encodings;
            // With "values": each item's dataset too (the visualization engine's JSON), for the viewport (RES-REH-038).
            if (request.value("values", false))
                for (size_t i = 0; i < scene.value().items.size() && i < s["items"].size(); ++i)
                    s["items"][i]["dataset"] = visualization::toJson(scene.value().items[i].dataset);
            return finish(s, scene.value().fidelity);
        }
        if (operation == "state") {
            if (request.value("analysis", std::string("harmonic")) == "transient") {
                HarvesterTransientOptions t;
                t.duration = request.value("duration", 0.0);
                t.samples = request.value("samples", 2000);
                auto x = solveHarvesterTransient(d, t);
                if (!x)
                    return R::failure(x.message());
                auto instant = harvesterInstant(d, x.value(), request.value("time", 0.0));
                if (!instant)
                    return R::failure(instant.message());
                return finish(instant.value().toJson(), reduced);
            }
            auto x = solveHarvesterHarmonic(d, f, options);
            if (!x)
                return R::failure(x.message());
            const double phase = request.value("phaseDeg", 0.0) * std::numbers::pi / 180.0;
            return finish(harvesterInstant(d, x.value(), phase).toJson(), std::string(toString(x.value().fidelity)));
        }
        if (operation == "reference-study") {
            HarvesterStudyOptions o;
            o.startHz = request.value("startHz", o.startHz);
            o.endHz = request.value("endHz", o.endHz);
            o.points = request.value("points", o.points);
            o.optimizationEvaluations = request.value("optimizationEvaluations", o.optimizationEvaluations);
            o.robustSamples = request.value("robustSamples", o.robustSamples);
            o.optimizationPoints = request.value("optimizationPoints", o.optimizationPoints);
            auto study = runHarvesterStudy(d, o);
            if (!study)
                return R::failure(study.message());
            auto markdown = harvesterStudyReport(study.value(), "markdown");
            auto html = harvesterStudyReport(study.value(), "html");
            if (!markdown || !html)
                return R::failure(markdown ? html.message() : markdown.message());
            json exports = json::object();
            for (const char* what : {"frequency-response", "comparisons", "ledger"})
                exports[what] = harvesterStudyExport(study.value(), what).value();
            return finish({{"study", study.value().toJson()}, {"report", markdown.value()}, {"reportHtml", html.value()}, {"exports", exports}}, reduced);
        }
    } catch (const std::exception& e) {
        return R::failure(std::string("the request cannot be read: ") + e.what());
    }
    return R::failure("unknown operation '" + operation + "' (see the catalog)");
}

}  // namespace resonant::coupling
