#include "matter/Manufacturing.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <sstream>

namespace resonant::matter {

using nlohmann::json;

namespace {

std::string number(double v)
{
    std::ostringstream s;
    s.precision(4);
    s << v;
    return s.str();
}

std::string micro(double metres)
{
    return number(metres * 1e6) + " um";
}

std::optional<double> constraint(const Process& p, const char* key)
{
    if (p.constraints.contains(key) && p.constraints[key].is_number())
        return p.constraints[key].get<double>();
    return std::nullopt;
}

std::optional<double> limit(const FunctionalRegion& r, const char* key)
{
    if (r.limits.contains(key) && r.limits[key].is_number())
        return r.limits[key].get<double>();
    return std::nullopt;
}

}  // namespace

const std::vector<ProcessKind>& processKinds()
{
    // Additive, layer by layer: what applies to making internal geometry (REQ-CHAT-20261128-103).
    static const std::vector<std::string> printed{"minLayerThickness", "minFeatureSize", "minWallThickness", "minStrutDiameter", "maxAspectRatio",
                                                  "maxDimension", "temperature", "materialClasses", "roughness", "repeatability", "dimensionalTolerance",
                                                  "minSelfSupportingAngle", "maxBridgeLength", "supportsAllowed", "emptiesEnclosedVoids", "featureKinds"};
    static const std::vector<std::string> cast{"minWallThickness", "minFeatureSize", "maxDimension", "temperature", "materialClasses", "roughness",
                                               "dimensionalTolerance", "emptiesEnclosedVoids", "featureKinds"};
    static const std::vector<std::string> layup{"minLayerThickness", "maxLayerThickness", "temperature", "materialClasses", "substrateClasses",
                                                "maxResidualStress", "layerOrientations", "repeatability", "dimensionalTolerance", "maxDimension"};
    static const std::vector<std::string> any{};
    static const std::vector<std::string> deposition{"minLayerThickness", "maxLayerThickness", "temperature",       "materialClasses", "substrateClasses",
                                                     "maxResidualStress", "roughness",         "repeatability"};
    static const std::vector<std::string> patterning{"minFeatureSize", "maxAspectRatio", "maxDimension", "materialClasses", "repeatability"};
    static const std::vector<std::string> joining{"minLayerThickness", "maxLayerThickness", "temperature", "materialClasses", "substrateClasses", "maxResidualStress"};
    static const std::vector<std::string> thermal{"temperature", "maxDimension"};
    static const std::vector<std::string> subtractive{"minFeatureSize", "minWallThickness", "maxAspectRatio", "maxDimension", "roughness", "repeatability",
                                                      "dimensionalTolerance", "minToolDiameter", "maxToolDepthRatio", "emptiesEnclosedVoids", "featureKinds"};
    static const std::vector<ProcessKind> kinds{
        {"metal-additive", "Metal additive manufacturing", "additive", printed, "layer-wise fusion of metal feedstock"},
        {"polymer-additive", "Polymer additive manufacturing", "additive", printed, "extrusion, photopolymerization or sintering of polymers"},
        {"ceramic-additive", "Ceramic additive manufacturing", "additive", printed, "shaping of ceramic slurries or powders, then debinding and sintering"},
        {"multi-material-printing", "Multi-material printing", "additive", printed, "several materials deposited in one build"},
        {"directed-energy-deposition", "Directed-energy deposition", "additive", printed, "feedstock melted by a focused energy source as it is deposited"},
        {"powder-bed-fusion", "Powder-bed fusion", "additive", printed, "a laser or electron beam fusing a powder bed layer by layer"},
        {"sputter-deposition", "Sputter deposition", "deposition", deposition, "physical vapour deposition by sputtering a target"},
        {"atomic-layer-deposition", "Atomic layer deposition", "deposition", deposition, "self-limiting surface reactions, one monolayer per cycle"},
        {"chemical-vapor-deposition", "Chemical vapour deposition", "deposition", deposition, "a film grown from gaseous precursors"},
        {"physical-vapor-deposition", "Physical vapour deposition", "deposition", deposition, "evaporation or sputtering in vacuum"},
        {"thin-film-processing", "Thin-film processing", "deposition", deposition, "spin coating, sol-gel and similar solution processes, with their anneal"},
        {"thermal-spray", "Thermal spraying", "deposition", deposition, "plasma or high-velocity oxy-fuel spraying of molten particles (coatings)"},
        {"lithography", "Lithography", "patterning", patterning, "patterning through a mask or a direct write"},
        {"patterned-electrode-fabrication", "Patterned electrode fabrication", "patterning", patterning, "electrodes deposited through a mask or etched"},
        {"lamination", "Lamination", "joining", joining, "layers bonded under pressure, with an adhesive or a cure"},
        {"diffusion-bonding", "Diffusion bonding", "joining", joining, "solid-state joining under pressure at a high temperature"},
        {"sintering", "Sintering", "thermal", thermal, "densification of a powder compact at a high temperature"},
        {"heat-treatment", "Heat treatment", "thermal", thermal, "a temperature history that changes the microstructure"},
        {"machining", "Machining and finishing", "subtractive", subtractive, "material removed to shape and to the surface finish"},
        {"composite-fabrication", "Composite fabrication", "composite", joining, "lay-up, infusion and cure of fibre composites"},
        {"material-extrusion", "Material extrusion", "additive", printed, "a filament or paste extruded through a nozzle, bead by bead"},
        {"vat-photopolymerization", "Vat photopolymerization", "additive", printed, "a liquid resin cured layer by layer by light"},
        {"casting", "Casting", "casting", cast, "a melt or slurry poured into a mould and solidified"},
        {"composite-layup", "Composite layup", "composite", layup, "plies placed at stated orientations, consolidated and cured"},
        {"user-defined", "User-defined process", "other", any, "a process described only by the constraints it states"},
    };
    return kinds;
}

const std::vector<ConstraintKey>& constraintKeys()
{
    static const std::vector<ConstraintKey> keys{
        {"minLayerThickness", "m", "number", "Minimum layer thickness", "the thinnest layer the process makes"},
        {"maxLayerThickness", "m", "number", "Maximum layer thickness", "the thickest layer the process makes in one step"},
        {"minFeatureSize", "m", "number", "Minimum feature size", "the smallest feature of any kind"},
        {"minWallThickness", "m", "number", "Minimum wall thickness", "the thinnest free-standing wall or sheet"},
        {"minStrutDiameter", "m", "number", "Minimum strut diameter", "the thinnest strut of a lattice"},
        {"maxAspectRatio", "1", "number", "Maximum aspect ratio", "the height of a feature over its width"},
        {"maxDimension", "m", "number", "Maximum dimension", "the largest part the process makes"},
        {"temperature", "K", "number", "Process temperature", "the temperature the part sees while it is made"},
        {"maxResidualStress", "Pa", "number", "Residual stress limit", "the built-in stress the process tolerates"},
        {"roughness", "m", "number", "Surface finish", "the roughness (Ra) of the surface as made"},
        {"repeatability", "1", "number", "Repeatability", "the relative standard deviation of a dimension the process makes"},
        {"dimensionalTolerance", "m", "number", "Dimensional tolerance", "the absolute deviation (plus or minus) of a dimension as made"},
        {"minSelfSupportingAngle", "rad", "number", "Overhang limit", "the smallest inclination from the build plane that needs no support"},
        {"maxBridgeLength", "m", "number", "Bridge length", "the longest horizontal span made without support"},
        {"minToolDiameter", "m", "number", "Tool access: diameter", "the smallest tool, and so the narrowest pocket or channel"},
        {"maxToolDepthRatio", "1", "number", "Tool access: depth", "the depth a tool reaches over its diameter"},
        {"supportsAllowed", "", "flag", "Support requirements", "whether support structures can be built and removed"},
        {"emptiesEnclosedVoids", "", "flag", "Enclosed voids", "whether a closed void can be emptied of powder, resin or core material"},
        {"materialClasses", "", "list", "Material compatibility", "the material classes the process makes"},
        {"substrateClasses", "", "list", "Substrate compatibility", "the material classes the process can be applied onto"},
        {"layerOrientations", "rad", "list", "Layer orientation", "the in-plane orientations the process places layers at"},
        {"featureKinds", "", "list", "Geometry", "the kinds of internal feature the process can make"},
    };
    return keys;
}

const ConstraintKey* findConstraintKey(const std::string& key)
{
    for (const auto& k : constraintKeys())
        if (k.key == key)
            return &k;
    return nullptr;
}

std::optional<std::array<double, 3>> buildDirectionOf(const Process& process)
{
    if (!process.parameters.contains("buildDirection"))
        return std::nullopt;
    const json& d = process.parameters["buildDirection"];
    if (!d.is_array() || d.size() != 3 || !d[0].is_number() || !d[1].is_number() || !d[2].is_number())
        return std::nullopt;
    const double x = d[0].get<double>(), y = d[1].get<double>(), z = d[2].get<double>();
    const double norm = std::sqrt(x * x + y * y + z * z);
    if (!(norm > 0.0))
        return std::nullopt;
    return std::array<double, 3>{x / norm, y / norm, z / norm};
}

json ProcessDescription::toJson() const
{
    json list = json::array();
    for (const auto& i : issues)
        list.push_back(i.toJson());
    return {{"process", process}, {"kind", kind}, {"category", category}, {"stated", stated}, {"notStated", notStated}, {"issues", list},
            {"source", source}, {"buildDirection", buildDirection}};
}

ProcessDescription describeProcess(const Process& p)
{
    ProcessDescription out;
    out.process = p.id;
    out.kind = p.kind;
    const ProcessKind* kind = findProcessKind(p.kind);
    if (!kind) {
        out.issues.push_back({"error", "unknown-process", p.id, "the process '" + p.id + "' has an unknown kind '" + p.kind + "'"});
        return out;
    }
    out.category = kind->category;
    if (p.constraints.contains("source") && p.constraints["source"].is_string())
        out.source = p.constraints["source"].get<std::string>();
    const json constraints = p.constraints.is_object() ? p.constraints : json::object();
    for (const auto& [key, value] : constraints.items()) {
        if (key == "source")
            continue;
        const ConstraintKey* def = findConstraintKey(key);
        if (!def) {
            out.issues.push_back({"warning", "unknown-process-constraint", p.id,
                                  "'" + key + "' is not a constraint a process description states: it is kept and never checked"});
            continue;
        }
        bool ok = true;
        if (def->type == "number") {
            ok = value.is_number() && value.get<double>() > 0.0;
            if (ok && key == "minSelfSupportingAngle")
                ok = value.get<double>() < 1.5708;
            if (!ok)
                out.issues.push_back({"error", "bad-process-constraint", p.id,
                                      "the " + def->title + " of '" + p.id + "' must be a positive number" + (def->unit.empty() ? std::string() : " in " + def->unit) +
                                          (key == "minSelfSupportingAngle" ? " below a right angle" : "")});
        } else if (def->type == "flag") {
            ok = value.is_boolean();
            if (!ok)
                out.issues.push_back({"error", "bad-process-constraint", p.id, "'" + key + "' of '" + p.id + "' is true or false"});
        } else {
            ok = value.is_array();
            if (!ok)
                out.issues.push_back({"error", "bad-process-constraint", p.id, "'" + key + "' of '" + p.id + "' is a list"});
        }
        if (ok)
            out.stated.push_back({{"key", key}, {"value", value}, {"unit", def->unit}, {"title", def->title}});
    }
    for (const auto& key : kind->constraints)
        if (!constraints.contains(key))
            out.notStated.push_back(key);
    if (p.parameters.contains("buildDirection")) {
        if (const auto d = buildDirectionOf(p))
            out.buildDirection = {(*d)[0], (*d)[1], (*d)[2]};
        else
            out.issues.push_back({"error", "bad-build-direction", p.id, "the build direction of '" + p.id + "' is three numbers that are not all zero"});
    }
    if (out.source.empty() && !out.stated.empty())
        out.issues.push_back({"info", "process-without-source", p.id, "the constraints of '" + p.id + "' state no source"});
    return out;
}

void validateProcesses(const Architecture& a, std::vector<Issue>& out)
{
    for (const auto& p : a.processes) {
        const ProcessDescription d = describeProcess(p);
        for (const auto& i : d.issues)
            if (i.code != "unknown-process")  // reported by the manufacturing check, as before
                out.push_back(i);
    }
}

const ProcessKind* findProcessKind(const std::string& id)
{
    for (const auto& k : processKinds())
        if (k.id == id)
            return &k;
    return nullptr;
}

json ManufacturingCheck::toJson() const
{
    auto list = [](const std::vector<Issue>& v) {
        json out = json::array();
        for (const auto& i : v)
            out.push_back(i.toJson());
        return out;
    };
    json out{{"status", status}, {"violations", list(violations)}, {"unassessed", list(unassessed)}, {"notes", list(notes)}};
    json margins = json::object();
    if (residualStressMargin)
        margins["residualStress"] = *residualStressMargin;
    if (interfaceMargin)
        margins["interface"] = *interfaceMargin;
    out["margins"] = margins;
    return out;
}

std::vector<ProcessTolerance> processTolerances(const Architecture& a, const std::string& stack)
{
    std::vector<ProcessTolerance> out;
    const Stack* s = a.stack(stack);
    if (!s)
        return out;
    for (size_t i = 0; i < s->layers.size(); ++i) {
        const FunctionalRegion* r = a.region(s->layers[i].region);
        if (!r || r->process.empty())
            continue;
        const Process* p = a.process(r->process);
        if (!p)
            continue;
        if (const auto rep = constraint(*p, "repeatability"); rep && *rep > 0.0) {
            std::string source = "the repeatability of " + p->name + " (" + number(*rep * 100.0) + " %)";
            if (p->constraints.contains("source") && p->constraints["source"].is_string())
                source += ", " + p->constraints["source"].get<std::string>();
            out.push_back({static_cast<int>(i), s->layers[i].id, p->id, *rep, source});
        }
    }
    return out;
}

ManufacturingCheck checkManufacturing(const Architecture& a, const std::vector<ResidualStress>& residual)
{
    ManufacturingCheck out;
    auto violation = [&](const std::string& code, const std::string& element, const std::string& message) {
        out.violations.push_back({"error", code, element, message});
    };
    auto unassessed = [&](const std::string& code, const std::string& element, const std::string& message) {
        out.unassessed.push_back({"warning", code, element, message});
    };
    auto note = [&](const std::string& code, const std::string& element, const std::string& message) { out.notes.push_back({"info", code, element, message}); };
    for (const auto& p : a.processes)
        if (!findProcessKind(p.kind))
            violation("unknown-process", p.id, "the process '" + p.id + "' has an unknown kind '" + p.kind + "'");
    std::set<std::string> noProcess, noLimit;
    for (const auto& r : a.regions) {
        if (r.process.empty()) {
            noProcess.insert(r.id);
            continue;
        }
        const Process* p = a.process(r.process);
        if (!p)
            continue;
        if (p->constraints.contains("materialClasses") && p->constraints["materialClasses"].is_array()) {
            const json& classes = p->constraints["materialClasses"];
            if (r.materialClass.empty())
                unassessed("no-material-class", r.id, "the material class of '" + r.id + "' is not stated: its compatibility with " + p->name + " is not assessed");
            else if (std::none_of(classes.begin(), classes.end(), [&](const json& c) { return c.is_string() && c.get<std::string>() == r.materialClass; }))
                violation("incompatible-material", r.id, p->name + " does not process " + r.materialClass + " (the region '" + r.id + "')");
        }
        if (r.extent == "subvolume") {
            const json mn = r.subvolume.value("min", json::array()), mx = r.subvolume.value("max", json::array());
            if (mn.size() == 3 && mx.size() == 3) {
                double size[3];
                for (size_t k = 0; k < 3; ++k)
                    size[k] = mx[k].get<double>() - mn[k].get<double>();
                const double smallest = std::min({size[0], size[1], size[2]});
                if (const auto f = constraint(*p, "minFeatureSize"); f && smallest < *f)
                    violation("feature-too-small", r.id,
                              "the region '" + r.id + "' is " + micro(smallest) + " across, below the minimum feature of " + p->name + " (" + micro(*f) + ")");
                // The aspect ratio: the feature's height (z) over its narrower in-plane width.
                const double lateral = std::min(size[0], size[1]);
                if (const auto ar = constraint(*p, "maxAspectRatio"); ar && lateral > 0.0 && size[2] / lateral > *ar)
                    violation("aspect-ratio-too-high", r.id,
                              "the region '" + r.id + "' is " + number(size[2] / lateral) + " times as tall as it is wide, beyond what " + p->name + " makes (" +
                                  number(*ar) + ")");
            }
        }
    }
    for (const auto& s : a.stacks) {
        for (size_t i = 0; i < s.layers.size(); ++i) {
            const Layer& l = s.layers[i];
            const FunctionalRegion* r = a.region(l.region);
            if (!r || r->process.empty())
                continue;
            const Process* p = a.process(r->process);
            if (!p)
                continue;
            if (const auto mn = constraint(*p, "minLayerThickness"); mn && l.thickness < *mn)
                violation("layer-too-thin", l.id, "the layer '" + l.id + "' is " + micro(l.thickness) + " thick, below the minimum of " + p->name + " (" + micro(*mn) + ")");
            if (const auto mx = constraint(*p, "maxLayerThickness"); mx && l.thickness > *mx)
                violation("layer-too-thick", l.id, "the layer '" + l.id + "' is " + micro(l.thickness) + " thick, above the maximum of " + p->name + " (" + micro(*mx) + ")");
            if (const auto f = constraint(*p, "minFeatureSize")) {
                if (l.pattern.featureSize > 0.0 && l.pattern.featureSize < *f)
                    violation("feature-too-small", l.id,
                              "the pattern of '" + l.id + "' has " + micro(l.pattern.featureSize) + " features, below the minimum of " + p->name + " (" + micro(*f) + ")");
                if (l.pattern.gap > 0.0 && l.pattern.gap < *f)
                    violation("feature-too-small", l.id,
                              "the gaps of '" + l.id + "' are " + micro(l.pattern.gap) + ", below the minimum feature of " + p->name + " (" + micro(*f) + ")");
            }
            if (const auto ar = constraint(*p, "maxAspectRatio")) {
                // A patterned layer's lines and trenches: the layer's thickness over their width.
                if (l.pattern.featureSize > 0.0 && l.thickness / l.pattern.featureSize > *ar)
                    violation("aspect-ratio-too-high", l.id,
                              "the pattern lines of '" + l.id + "' are " + number(l.thickness / l.pattern.featureSize) + " times as tall as they are wide, beyond what " +
                                  p->name + " makes (" + number(*ar) + ")");
                if (l.pattern.gap > 0.0 && l.thickness / l.pattern.gap > *ar)
                    violation("aspect-ratio-too-high", l.id,
                              "the gaps of '" + l.id + "' are " + number(l.thickness / l.pattern.gap) + " times as deep as they are wide, beyond what " + p->name +
                                  " makes (" + number(*ar) + ")");
            }
            if (const auto d = constraint(*p, "maxDimension"); d && std::max(s.length, s.width) > *d)
                violation("too-large", l.id, "the stack '" + s.id + "' is larger than " + p->name + " can make (" + number(*d) + " m)");
            // A stated tolerance tighter than the process holds cannot be met: a violation, not a remark.
            if (const auto rep = constraint(*p, "repeatability"); rep && l.thicknessUncertainty && *l.thicknessUncertainty < *rep * l.thickness)
                violation("tolerance-not-achievable", l.id,
                          "the stated thickness tolerance of '" + l.id + "' (" + micro(*l.thicknessUncertainty) + ") is tighter than " + p->name + " holds (" +
                              number(*rep * 100.0) + " % repeatability, " + micro(*rep * l.thickness) + ")");
            // What the process can be applied onto: the material class of the layer below.
            if (i > 0 && p->constraints.contains("substrateClasses") && p->constraints["substrateClasses"].is_array()) {
                const json& classes = p->constraints["substrateClasses"];
                const FunctionalRegion* below = a.region(s.layers[i - 1].region);
                if (below && below->materialClass.empty())
                    unassessed("no-substrate-class", s.layers[i - 1].id,
                               "the material class of '" + below->id + "' is not stated: whether " + p->name + " can be applied onto it is not assessed");
                else if (below && std::none_of(classes.begin(), classes.end(), [&](const json& c) { return c.is_string() && c.get<std::string>() == below->materialClass; }))
                    violation("incompatible-substrate", l.id,
                              p->name + " cannot be applied onto " + below->materialClass + " (the layer '" + s.layers[i - 1].id + "' below '" + l.id + "')");
            }
            if (const auto t = constraint(*p, "temperature")) {
                // The process temperature against the region it makes and every layer made before it.
                for (size_t k = 0; k <= i; ++k) {
                    const FunctionalRegion* earlier = a.region(s.layers[k].region);
                    if (!earlier)
                        continue;
                    if (const auto lim = limit(*earlier, "maxTemperature")) {
                        if (*t > *lim)
                            violation("process-too-hot", s.layers[k].id,
                                      p->name + " at " + number(*t) + " K exceeds the limit of '" + earlier->id + "' (" + number(*lim) + " K)" +
                                          (k < i ? ", which is made before it" : ""));
                    } else if (noLimit.insert(earlier->id).second) {
                        unassessed("no-temperature-limit", earlier->id,
                                   "the region '" + earlier->id + "' states no temperature limit: " + p->name + " at " + number(*t) + " K is not checked against it");
                    }
                }
            }
            if (i > 0)
                if (const FunctionalRegion* below = a.region(s.layers[i - 1].region); below && !below->process.empty())
                    if (const Process* bp = a.process(below->process))
                        if (const auto rough = constraint(*bp, "roughness"); rough && *rough > 0.1 * l.thickness)
                            note("rough-substrate", l.id,
                                 "the layer '" + l.id + "' (" + micro(l.thickness) + ") is less than ten times the roughness of the surface below it (" + micro(*rough) +
                                     "): its continuity is at risk (a screening rule)");
        }
    }
    for (const auto& rs : residual) {
        const Interface* in = nullptr;
        for (const auto& i : a.interfaces)
            if (i.id == rs.interface)
                in = &i;
        if (!in)
            continue;
        const FunctionalRegion* made = nullptr;
        for (const auto& s : a.stacks)
            for (const auto& l : s.layers)
                if (l.id == rs.layer)
                    made = a.region(l.region);
        const double magnitude = std::abs(rs.stress);
        const auto margin = [&](double limitValue) { return magnitude > 0.0 ? limitValue / magnitude : std::numeric_limits<double>::infinity(); };
        if (made && !made->process.empty())
            if (const Process* p = a.process(made->process))
                if (const auto lim = constraint(*p, "maxResidualStress")) {
                    out.residualStressMargin = std::min(out.residualStressMargin.value_or(std::numeric_limits<double>::infinity()), margin(*lim));
                    if (magnitude > *lim)
                        violation("residual-stress", in->id,
                                  "the mismatch stress next to '" + in->id + "' after " + p->name + " (" + number(rs.stress / 1e6) + " MPa) exceeds its limit of " +
                                      number(*lim / 1e6) + " MPa");
                }
        if (const InterfaceModel* m = in->model("cohesive-zone"))
            if (const SourcedValue* st = m->parameter("strength")) {
                out.interfaceMargin = std::min(out.interfaceMargin.value_or(std::numeric_limits<double>::infinity()), margin(st->value));
                if (magnitude > st->value)
                    violation("delamination-risk", in->id,
                              "the mismatch stress next to '" + in->id + "' (" + number(rs.stress / 1e6) + " MPa) exceeds the interface strength (" + number(st->value / 1e6) +
                                  " MPa): a delamination risk (" + rs.basis + ")");
            }
    }
    for (const auto& r : noProcess)
        unassessed("no-process", r, "the region '" + r + "' names no process: how it is made is not assessed");
    for (const auto& f : a.fields)
        if (!f.realizable)
            unassessed("idealized-field", f.id, "the field '" + f.id + "' is an idealized distribution: no process is shown to produce it");
    if (a.representation == "idealized")
        note("idealized", a.id, "the architecture is an idealized model; feasibility here means only that the stated constraints hold");
    out.status = !out.violations.empty() ? "infeasible" : !out.unassessed.empty() ? "not-assessed" : "feasible";
    return out;
}

}  // namespace resonant::matter
