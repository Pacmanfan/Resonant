// The Physical Computing Studio's core (REQ-CHAT-20261128-170, RES-PHC-072..077, ADR-000304).
#include "coupling/ComputingStudio.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingTopology.h"
#include "coupling/ComputingViews.h"
#include "programmable/Serialization.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iomanip>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;

namespace {

const std::set<std::string> kListSections = {"devices",         "configurations",    "encodings", "excitations", "readouts",   "calibrations",
                                             "noiseModels",     "uncertaintyModels", "references", "benchmarks", "validations"};
const std::set<std::string> kTaskLists = {"representations", "operations", "sequences"};

std::string str(const json& j, const char* k) { return j.is_object() && j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); }

std::string listText(const json& j)
{
    if (!j.is_array())
        return j.is_string() ? j.get<std::string>() : (j.is_null() ? std::string() : j.dump());
    std::string out;
    for (const json& x : j)
        out += (out.empty() ? "" : ", ") + (x.is_string() ? x.get<std::string>() : x.dump());
    return out;
}

std::string quantityText(const json& v)
{
    if (v.is_object() && v.contains("value"))
        return (v["value"].is_number() ? [&] {
            std::ostringstream o;
            o << v["value"].get<double>();
            return o.str();
        }()
                                        : v["value"].dump()) +
               (v.contains("unit") && v["unit"].is_string() && !v["unit"].get<std::string>().empty() ? " " + v["unit"].get<std::string>() : "");
    if (v.is_number()) {
        std::ostringstream o;
        o << v.get<double>();
        return o.str();
    }
    return v.is_string() ? v.get<std::string>() : v.dump();
}

std::string settingText(const json& s)
{
    std::string out;
    if (s.contains("shunt") && s["shunt"].is_object()) {
        const json& sh = s["shunt"];
        out = "shunt " + str(sh, "kind");
        if (sh.contains("capacitance") && sh["capacitance"].is_number() && sh["capacitance"].get<double>() != 0.0)
            out += " " + quantityText(sh["capacitance"]) + " F";
        if (sh.contains("resistance") && sh["resistance"].is_number() && sh["resistance"].get<double>() != 0.0)
            out += " " + quantityText(sh["resistance"]) + " ohm";
    }
    if (s.contains("controls") && s["controls"].is_object())
        for (const auto& [ch, v] : s["controls"].items())
            out += (out.empty() ? "" : "; ") + ch + " = " + quantityText(v);
    if (!str(s, "snapshot").empty())
        out += (out.empty() ? "" : "; ") + std::string("snapshot ") + str(s, "snapshot");
    return out;
}

const std::string& backendDomain(const std::string& backend)
{
    static const std::string acoustic = "acoustic", mechanical = "mechanical";
    return backend.rfind("acoustic.", 0) == 0 ? acoustic : mechanical;
}

}  // namespace

const std::vector<StudioModule>& computingStudioModules()
{
    static const std::vector<StudioModule> modules = {
        {"task", "A", "Computational Task Designer",
         "the task without any device: the representations (inputs and expected outputs with their ranges), the operations with their parameters, "
         "their precision requirement (metric and tolerance) and the references asked for; which devices can realize each operation, an "
         "operation's profile on a device with what each configuration performs and its feasibility before optimization",
         {"task"}, {"reference", "operation-profile"}, {}, {}},
        {"architecture", "B", "Physical Architecture Designer",
         "the devices: their backend (the existing solver that models them), nodes, couplings, input and output channels and declared encodings; a "
         "network imported from another design or project; the existing editors of the geometry, the materials, the resonators, the metamaterial "
         "unit cells and the programmable structures",
         {"devices"}, {"topology"}, {"geometry", "materials", "resonators", "metamaterials", "programmable-structures"}, {"import"}},
        {"material", "C", "Material Programming",
         "the programmable elements of each device and each configuration's material states - shunts across the cells' electrodes, channel "
         "voltages, commanded snapshots - computed stage by stage: control input, material state, constitutive response, element parameter; the "
         "electrical control field where channels drive electrodes; transitions between configurations; what the materials can change, "
         "reproducible switching sequences and adaptive runs in which a controller selects among material states",
         {"configurations"}, {"program", "transition", "programmability", "switching", "adaptive"}, {"material-state", "programmable-structures"},
         {"import-configuration"}},
        {"encoding", "D", "Input Encoding",
         "the encodings (amplitude, phase, frequency, time, spatial, multi-channel, material state) with their channels and limits, and the "
         "excitation signals (harmonic, multitone, sweep, noise): amplitude, phase, frequency, spatial distribution and timing as waveforms",
         {"encodings", "excitations"}, {"encode", "material-encoding"}, {}, {}},
        {"simulation", "E", "Physical Simulation",
         "an operation run end to end on the existing solvers, the transfer function H(omega; q, c), the wave field of a free-field device, the "
         "full-wave field of a Helmholtz network, a nonlinear characterization and the RAPN-1 study: the physical process, the internal state and "
         "the output response",
         {}, {"operation", "transfer", "field", "full-wave", "characterize", "nonlinear-response", "study"}, {}, {}},
        {"readout", "F", "Readout and Decoding",
         "the readouts (virtual sensors with noise, bandwidth, quantization, range, latency), their calibration profiles and noise models, and the "
         "decoding of recorded samples or of a material state",
         {"readouts", "calibrations", "noiseModels"}, {"decode", "material-encoding"}, {}, {}},
        {"reference", "G", "Digital Reference",
         "the conventional numerical references of the operations: computed digitally and labelled so, never presented as physical", {"references"},
         {"reference", "operation"}, {}, {}},
        {"benchmark", "H", "Benchmarking",
         "outputs, accuracy, latency, energy inside a stated system boundary, robustness under the uncertainty model, noise and uncertainty, and the "
         "numerical integrity of each configuration's model",
         {"benchmarks", "uncertaintyModels"}, {"benchmark", "integrity"}, {}, {}},
        {"comparison", "I", "Configuration Comparison",
         "several physical configurations of one structure on one operation, and their transfer functions", {"configurations"}, {"compare", "transfer"},
         {}, {}},
        {"validation", "J", "Experimental Validation",
         "the validation records of the design and the Experimental Laboratory: a study with its measurement plan for a configuration, a synthetic "
         "acquisition where no hardware is attached (labelled synthetic), and the experimental workflow",
         {"validations"}, {}, {"laboratory"}, {"experiment", "acquire", "workflow"}},
        {"provenance", "K", "Provenance",
         "every run of the session with what it rests on: the inputs, the design, device and configuration keys and revisions, the material "
         "revisions, the model and solver with its version and fidelity, the solver settings, the calibration profiles and the result",
         {}, {}, {}, {"export"}},
    };
    return modules;
}

const StudioModule* computingStudioModule(std::string_view id)
{
    for (const auto& m : computingStudioModules())
        if (m.id == id || m.letter == id)
            return &m;
    return nullptr;
}

json computingStudioModulesJson()
{
    json out = json::array();
    for (const auto& m : computingStudioModules())
        out.push_back({{"id", m.id},
                       {"letter", m.letter},
                       {"title", m.title},
                       {"purpose", m.purpose},
                       {"sections", m.sections},
                       {"requests", m.requests},
                       {"editors", m.editors},
                       {"actions", m.actions}});
    return out;
}

const std::vector<std::string>& computingDesignSections()
{
    static const std::vector<std::string> s = {"task",         "devices",     "configurations",    "encodings",  "excitations", "readouts",
                                               "calibrations", "noiseModels", "uncertaintyModels", "references", "benchmarks",  "validations"};
    return s;
}

json computingModuleTable(const json& d, std::string_view module)
{
    json out = {{"columns", json::array()}, {"rows", json::array()}};
    if (!d.is_object())
        return out;
    const std::string m(module);
    const json empty = json::array();
    auto list = [&](const char* k) -> const json& { return d.contains(k) && d[k].is_array() ? d[k] : empty; };
    if (m == "task") {
        const json task = d.value("task", json::object());
        const json reps = task.value("representations", json::array()), ops = task.value("operations", json::array());
        out["columns"] = {"kind", "id", "what", "inputs", "outputs", "precision", "references"};
        for (const json& r : reps) {
            std::string range;
            if (r.contains("minimum") || r.contains("maximum"))
                range = "[" + (r.contains("minimum") ? quantityText(r["minimum"]) : std::string()) + ", " +
                        (r.contains("maximum") ? quantityText(r["maximum"]) : std::string()) + "]";
            out["rows"].push_back({"representation", str(r, "id"), str(r, "kind") + (range.empty() ? "" : " " + range) +
                                                                       (str(r, "unit").empty() ? "" : " " + str(r, "unit")),
                                   "", "", "", ""});
        }
        for (const json& o : ops) {
            const json p = o.value("precision", json::object());
            std::string precision = str(p, "metric");
            if (p.contains("tolerance"))
                precision += " <= " + quantityText(p["tolerance"]);
            out["rows"].push_back({"operation", str(o, "id"), str(o, "kind"), listText(o.value("inputs", json::array())), listText(o.value("outputs", json::array())),
                                   precision, listText(o.value("references", json::array()))});
        }
    } else if (m == "architecture") {
        out["columns"] = {"device", "backend", "nodes", "couplings", "inputs", "outputs", "encodings", "programmable elements"};
        for (const json& dev : list("devices")) {
            const json net = dev.value("network", json::object());
            auto ids = [&](const char* k) {
                std::string s;
                for (const json& x : net.value(k, json::array()))
                    s += (s.empty() ? "" : ", ") + str(x, "id") + (str(x, "kind").empty() ? "" : " (" + str(x, "kind") + ")");
                return s;
            };
            std::string enc, prog;
            for (const json& e : dev.value("encodings", json::array()))
                enc += (enc.empty() ? "" : ", ") + str(e, "kind") + " on " + listText(e.value("channels", json::array()));
            for (const json& e : dev.value("programmableElements", json::array()))
                prog += (prog.empty() ? "" : ", ") + str(e, "id") + " -> " + str(e, "target") + "." + str(e, "parameter");
            out["rows"].push_back({str(dev, "id"), str(dev, "backend"), ids("nodes"), ids("couplings"), ids("inputs"), ids("outputs"), enc, prog});
        }
    } else if (m == "material") {
        out["columns"] = {"object", "id", "device", "region", "cells", "state or binding", "material revision"};
        for (const json& dev : list("devices"))
            for (const json& e : dev.value("programmableElements", json::array()))
                out["rows"].push_back({"programmable element", str(e, "id"), str(dev, "id"), str(e, "region"), listText(e.value("cells", json::array())),
                                       str(e, "target") + "." + str(e, "parameter") + " by " + str(e, "geometry"), str(e, "materialRevision")});
        for (const json& c : list("configurations"))
            for (const json& s : c.value("materialStates", json::array()))
                out["rows"].push_back({"material state", str(c, "id"), str(c, "device"), str(s, "region"),
                                       s.contains("cells") && !s["cells"].empty() ? listText(s["cells"]) : std::string("all"), settingText(s),
                                       str(s, "materialRevision")});
    } else if (m == "encoding") {
        out["columns"] = {"object", "id", "kind", "device", "channels", "carries", "parameters"};
        for (const json& e : list("encodings"))
            out["rows"].push_back({"encoding", str(e, "id"), str(e, "kind"), str(e, "device"), listText(e.value("channels", json::array())),
                                   str(e, "representation"), e.value("parameters", json::object()).dump()});
        for (const json& e : list("excitations"))
            out["rows"].push_back({"excitation", str(e, "id"), str(e, "kind"), str(e, "device"), listText(e.value("channels", json::array())), "",
                                   e.value("parameters", json::object()).dump()});
    } else if (m == "readout") {
        out["columns"] = {"object", "id", "device or readout", "sensors or sources", "decoding", "calibration"};
        for (const json& r : list("readouts")) {
            std::string sensors;
            for (const json& s : r.value("sensors", json::array()))
                sensors += (sensors.empty() ? "" : ", ") + str(s, "id") + " on " + str(s, "channel") + " (" + str(s, "kind") + ")";
            out["rows"].push_back({"readout", str(r, "id"), str(r, "device"), sensors, str(r, "decoding"), str(r, "calibration")});
        }
        for (const json& c : list("calibrations"))
            out["rows"].push_back({"calibration profile", str(c, "id"), str(c, "readout"), "", "", str(c, "validUntil")});
        for (const json& n : list("noiseModels")) {
            std::string sources;
            for (const json& s : n.value("sources", json::array()))
                sources += (sources.empty() ? "" : ", ") + str(s, "kind") + " on " + str(s, "target");
            out["rows"].push_back({"noise model", str(n, "id"), "", sources, "", ""});
        }
    } else if (m == "reference") {
        out["columns"] = {"reference", "operation", "method", "parameters"};
        for (const json& r : list("references"))
            out["rows"].push_back({str(r, "id"), str(r, "operation"), str(r, "method"), r.value("parameters", json::object()).dump()});
        if (d.contains("task") && d["task"].is_object())
            for (const json& o : d["task"].value("operations", json::array()))
                out["rows"].push_back({"(asked)", str(o, "id"), listText(o.value("references", json::array())), ""});
    } else if (m == "benchmark") {
        out["columns"] = {"object", "id", "operations", "configurations", "metrics", "boundary"};
        for (const json& b : list("benchmarks"))
            out["rows"].push_back({"benchmark", str(b, "id"), listText(b.value("operations", json::array())), listText(b.value("configurations", json::array())),
                                   listText(b.value("metrics", json::array())),
                                   listText(b.value("boundary", json::object()).value("included", json::array()))});
        for (const json& u : list("uncertaintyModels")) {
            std::string ps;
            for (const json& p : u.value("parameters", json::array()))
                ps += (ps.empty() ? "" : ", ") + str(p, "path");
            out["rows"].push_back({"uncertainty model", str(u, "id"), str(u, "method"), "", ps, ""});
        }
    } else if (m == "comparison") {
        out["columns"] = {"configuration", "device", "revision", "values set", "couplings off", "channels in use", "material states"};
        for (const json& c : list("configurations")) {
            std::string values;
            for (const char* k : {"nodeParameters", "couplingParameters"})
                if (c.contains(k) && c[k].is_object())
                    for (const auto& [id, ps] : c[k].items())
                        if (ps.is_object())
                            for (const auto& [name, v] : ps.items())
                                values += (values.empty() ? "" : ", ") + id + "." + name + " = " + quantityText(v);
            std::string states;
            for (const json& s : c.value("materialStates", json::array()))
                states += (states.empty() ? "" : "; ") + str(s, "region") + ": " + settingText(s);
            out["rows"].push_back({str(c, "id"), str(c, "device"), c.contains("revision") ? c["revision"].dump() : std::string("1"), values,
                                   listText(c.value("disabledCouplings", json::array())),
                                   listText(c.value("activeInputs", json::array())) + " / " + listText(c.value("activeOutputs", json::array())), states});
        }
    } else if (m == "validation") {
        out["columns"] = {"validation", "configuration", "datasets", "status"};
        for (const json& v : list("validations")) {
            std::string ds;
            for (const json& x : v.value("datasets", json::array()))
                ds += (ds.empty() ? "" : ", ") + str(x, "id") + " (" + str(x, "role") + ", " + str(x, "label") + ")";
            out["rows"].push_back({str(v, "id"), str(v, "configuration"), ds, str(v, "status")});
        }
    } else if (m == "provenance") {
        out["columns"] = {"object", "id", "revision", "parent key", "provenance"};
        auto row = [&](const char* what, const json& x) {
            out["rows"].push_back({what, str(x, "id"), x.contains("revision") ? x["revision"].dump() : std::string("1"), str(x, "parentKey"),
                                   x.contains("provenance") ? x["provenance"].dump() : std::string()});
        };
        row("design", d);
        for (const json& x : list("devices"))
            row("device", x);
        for (const json& x : list("configurations"))
            row("configuration", x);
        for (const json& x : list("calibrations"))
            row("calibration profile", x);
    }
    return out;
}

json computingModuleSections(const json& design, std::string_view module)
{
    json out = json::object();
    const StudioModule* m = computingStudioModule(module);
    if (!m || !design.is_object())
        return out;
    for (const auto& s : m->sections)
        out[s] = design.contains(s) ? design[s] : (s == "task" ? json::object() : json::array());
    return out;
}

Result<json> withComputingModuleSections(const json& design, std::string_view module, const json& sections)
{
    using R = Result<json>;
    const StudioModule* m = computingStudioModule(module);
    if (!m)
        return R::failure("there is no Studio module '" + std::string(module) + "'");
    if (!design.is_object() || !sections.is_object())
        return R::failure("a design and its sections are JSON objects");
    json out = design;
    for (const auto& [k, v] : sections.items()) {
        if (std::find(m->sections.begin(), m->sections.end(), k) == m->sections.end())
            return R::failure("'" + k + "' is not a section of the module " + m->title + " (it edits " + listText(json(m->sections)) + ")");
        if (k == "task" ? !v.is_object() : !v.is_array())
            return R::failure("the section '" + k + "' is " + std::string(k == "task" ? "an object" : "a list"));
        out[k] = v;
    }
    return out;
}

Result<std::vector<json>> computingDesignsIn(const json& document)
{
    using R = Result<std::vector<json>>;
    if (!document.is_object())
        return R::failure("the file is not a JSON object");
    if (document.value("format", std::string()) == "resonant.physical-computing")
        return std::vector<json>{document};
    if (document.contains("extensions") && document["extensions"].is_object() && document["extensions"].contains("physical-computing")) {
        const json designs = document["extensions"]["physical-computing"].value("designs", json::array());
        if (!designs.empty())
            return designs.get<std::vector<json>>();
    }
    return R::failure("the file holds no physical computing design (a design document, or a project with designs kept in it)");
}

Result<json> importComputingNetwork(const json& design, const json& source, const std::vector<std::string>& devices)
{
    using R = Result<json>;
    if (!design.is_object() || !source.is_object())
        return R::failure("a design and its source are JSON objects");
    json out = design;
    std::set<std::string> taken, wanted(devices.begin(), devices.end());
    for (const char* k : {"devices", "configurations", "encodings", "excitations", "readouts", "calibrations"})
        for (const json& x : design.value(k, json::array()))
            taken.insert(std::string(k) + "/" + str(x, "id"));
    std::set<std::string> imported;
    for (const json& d : source.value("devices", json::array()))
        if (wanted.empty() || wanted.count(str(d, "id")))
            imported.insert(str(d, "id"));
    for (const auto& w : wanted)
        if (!imported.count(w))
            return R::failure("the source has no device '" + w + "'");
    if (imported.empty())
        return R::failure("the source has no device to import");
    std::set<std::string> readouts;
    json added = json::array();
    auto take = [&](const char* section, const json& x) -> Status {
        if (taken.count(std::string(section) + "/" + str(x, "id")))
            return Status::failure(std::string("the design already has ") + section + " '" + str(x, "id") + "': rename it in the source first");
        if (!out.contains(section) || !out[section].is_array())
            out[section] = json::array();
        out[section].push_back(x);
        added.push_back(std::string(section) + "/" + str(x, "id"));
        return Status::success();
    };
    for (const json& d : source.value("devices", json::array()))
        if (imported.count(str(d, "id")))
            if (Status s = take("devices", d); !s)
                return R::failure(s.message());
    for (const char* k : {"configurations", "encodings", "excitations", "readouts"})
        for (const json& x : source.value(k, json::array()))
            if (imported.count(str(x, "device"))) {
                if (Status s = take(k, x); !s)
                    return R::failure(s.message());
                if (std::string(k) == "readouts")
                    readouts.insert(str(x, "id"));
            }
    for (const json& x : source.value("calibrations", json::array()))
        if (readouts.count(str(x, "readout")))
            if (Status s = take("calibrations", x); !s)
                return R::failure(s.message());
    return json{{"design", out}, {"added", added}};
}

Result<json> importProgrammableConfiguration(const json& document, const std::string& device, const json& structure, const std::string& configuration,
                                             const std::string& id)
{
    using R = Result<json>;
    auto design = computing::designFromJson(document);
    if (!design)
        return R::failure(design.message());
    auto st = programmable::structureFromJson(structure);
    if (!st)
        return R::failure("the programmable structure cannot be read: " + st.message());
    if (design.value().configuration(id))
        return R::failure("the design already has a configuration '" + id + "'");
    auto made = configurationFromProgrammable(design.value(), device, st.value(), configuration, id);
    if (!made)
        return R::failure(made.message());
    computing::PhysicalComputingDesign d = design.take();
    d.configurations.push_back(made.take());
    return json{{"design", computing::toJson(d)}, {"added", {"configurations/" + id}}};
}

Result<json> editComputingDesign(const json& document, const json& edit, const fpcm::Workspace* materials)
{
    using R = Result<json>;
    auto before = computing::designFromJson(document);
    if (!before)
        return R::failure(before.message());
    if (!edit.is_object())
        return R::failure("an edit is an object with its op");
    const std::string op = str(edit, "op");
    json d = computing::toJson(before.value());
    json changed = json::array();
    if (op == "set" || op == "remove") {
        const std::string section = str(edit, "section");
        static const std::set<std::string> known = {"op", "section", "item", "id"};
        for (const auto& [k, ignored] : edit.items())
            if (!known.count(k))
                return R::failure("'" + k + "' is not a field of a " + op + " edit");
        if (section == "task") {
            if (op != "set" || !edit.contains("item") || !edit["item"].is_object())
                return R::failure("the task is set as a whole: {\"op\": \"set\", \"section\": \"task\", \"item\": {...}}");
            d["task"] = edit["item"];
            changed.push_back("task");
        } else if (kListSections.count(section) || kTaskLists.count(section)) {
            json& list = kTaskLists.count(section) ? d["task"][section] : d[section];
            if (!list.is_array())
                list = json::array();
            if (op == "set") {
                if (!edit.contains("item") || !edit["item"].is_object() || str(edit["item"], "id").empty())
                    return R::failure("a set edit carries the item with its id");
                const std::string id = str(edit["item"], "id");
                bool replaced = false;
                for (json& x : list)
                    if (str(x, "id") == id) {
                        x = edit["item"];
                        replaced = true;
                    }
                if (!replaced)
                    list.push_back(edit["item"]);
                changed.push_back(section + "/" + id);
            } else {
                const std::string id = str(edit, "id");
                json kept = json::array();
                for (const json& x : list)
                    if (str(x, "id") != id)
                        kept.push_back(x);
                if (kept.size() == list.size())
                    return R::failure("the section '" + section + "' has no '" + id + "'");
                list = kept;
                changed.push_back(section + "/" + id);
            }
        } else {
            return R::failure("'" + section + "' is not a section of a design (task, representations, operations, sequences, " +
                              listText(json(std::vector<std::string>(kListSections.begin(), kListSections.end()))) + ")");
        }
    } else if (op == "material-state") {
        static const std::set<std::string> known = {"op", "configuration", "setting"};
        for (const auto& [k, ignored] : edit.items())
            if (!known.count(k))
                return R::failure("'" + k + "' is not a field of a material-state edit");
        if (!materials)
            return R::failure("a material state is set against the project's field-programmable materials");
        const std::string cfg = str(edit, "configuration");
        if (!edit.contains("setting") || !edit["setting"].is_object())
            return R::failure("a material-state edit carries the setting {\"region\", \"cells\", \"shunt\" | \"controls\" | \"snapshot\"}");
        json setting = edit["setting"];
        const std::string region = str(setting, "region");
        const fpcm::ProgrammableRegion* r = materials->region(region);
        if (!r)
            return R::failure("the project's field-programmable materials have no region '" + region + "'");
        const fpcm::FieldResponsiveMaterial* mat = materials->material(r->material);
        if (!mat)
            return R::failure("the region '" + region + "' names no material of the project");
        setting["materialRevision"] = mat->revision();  // set at the material's current revision
        if (!setting.contains("cells"))
            setting["cells"] = json::array();
        bool found = false;
        for (json& c : d["configurations"]) {
            if (str(c, "id") != cfg)
                continue;
            found = true;
            json& states = c["materialStates"];
            if (!states.is_array())
                states = json::array();
            bool replaced = false;
            for (json& s : states)
                if (str(s, "region") == region && s.value("cells", json::array()) == setting["cells"]) {
                    s = setting;
                    replaced = true;
                }
            if (!replaced)
                states.push_back(setting);
        }
        if (!found)
            return R::failure("the design has no configuration '" + cfg + "'");
        changed.push_back("configurations/" + cfg);
    } else {
        return R::failure("an edit's op is set, remove or material-state");
    }
    // Read the edited document strictly, then chain the revisions of what changed physically.
    auto after = computing::designFromJson(d);
    if (!after)
        return R::failure(after.message());
    computing::PhysicalComputingDesign next = after.take();
    json revisions = json::array();
    for (auto& dev : next.devices)
        if (const auto* old = before.value().device(dev.identity.id)) {
            auto revised = computing::reviseDevice(*old, dev);
            if (revised) {
                dev = revised.take();
                revisions.push_back({{"object", "device/" + dev.identity.id}, {"revision", dev.identity.revision}, {"parentKey", dev.identity.parentKey}});
            } else {
                dev.identity = old->identity;  // nothing physical changed: it keeps its revision
            }
        }
    for (auto& c : next.configurations)
        if (const auto* old = before.value().configuration(c.identity.id)) {
            auto revised = computing::reviseConfiguration(*old, c);
            if (revised) {
                c = revised.take();
                revisions.push_back({{"object", "configuration/" + c.identity.id}, {"revision", c.identity.revision}, {"parentKey", c.identity.parentKey}});
            } else {
                c.identity = old->identity;
            }
        }
    const std::string previousKey = computing::contentKey(before.value());
    next.identity.revision = before.value().identity.revision;
    next.identity.parentKey = before.value().identity.parentKey;
    if (computing::contentKey(next) != previousKey) {
        next.identity.revision = before.value().identity.revision + 1;
        next.identity.parentKey = previousKey;
        revisions.push_back({{"object", "design/" + next.identity.id}, {"revision", next.identity.revision}, {"parentKey", previousKey}});
    }
    if (const auto issues = computing::validateDesign(next); !issues.empty())
        return R::failure("the edited design is not valid: " + issues.front().path + ": " + issues.front().message);
    if (computing::hasMaterialConfiguration(next)) {
        if (!materials)
            return R::failure("the edited design has a material configuration: it is checked against the project's field-programmable materials");
        const auto report = computing::checkMaterialReferences(next, *materials);
        if (!report.ok())
            return R::failure("the edited material configuration is not valid: " + report.issues.front().path + ": " + report.issues.front().message);
    }
    return json{{"design", computing::toJson(next)}, {"changed", changed}, {"revisions", revisions}, {"designKey", computing::contentKey(next)}};
}

Result<json> computingExperimentStudy(const computing::PhysicalComputingDesign& design, const json& spec)
{
    using R = Result<json>;
    static const std::set<std::string> known = {"designId", "configuration", "excitation", "readout", "input", "output", "id", "name", "objective"};
    if (!spec.is_object())
        return R::failure("an experiment is an object");
    for (const auto& [k, ignored] : spec.items())
        if (!known.count(k))
            return R::failure("'" + k + "' is not a field of a physical computing experiment");
    auto normalized = computing::normalizeDesign(design);
    if (!normalized)
        return R::failure(normalized.message());
    const computing::PhysicalComputingDesign& d = normalized.value();
    const std::string cfgId = str(spec, "configuration");
    const computing::Configuration* cfg = d.configuration(cfgId);
    if (!cfg)
        return R::failure("the design has no configuration '" + cfgId + "'");
    const computing::PhysicalComputingDevice* dev = d.device(cfg->device);
    const computing::ExcitationProtocol* exc = nullptr;
    for (const auto& e : d.excitations)
        if (e.id == str(spec, "excitation"))
            exc = &e;
    if (!exc)
        return R::failure("the design has no excitation '" + str(spec, "excitation") + "'");
    if (exc->device != dev->identity.id)
        return R::failure("the excitation '" + exc->id + "' drives the device " + exc->device + ", not " + dev->identity.id);
    const computing::Readout* ro = nullptr;
    for (const auto& r : d.readouts)
        if (r.id == str(spec, "readout"))
            ro = &r;
    if (!ro)
        return R::failure("the design has no readout '" + str(spec, "readout") + "'");
    if (ro->device != dev->identity.id)
        return R::failure("the readout '" + ro->id + "' reads the device " + ro->device + ", not " + dev->identity.id);
    const std::string input = str(spec, "input").empty() ? (exc->channels.empty() ? std::string() : exc->channels.front()) : str(spec, "input");
    if (std::find(exc->channels.begin(), exc->channels.end(), input) == exc->channels.end())
        return R::failure("the input '" + input + "' is not a channel the excitation '" + exc->id + "' drives");
    std::string output = str(spec, "output"), sensor;
    for (const auto& s : ro->sensors)
        if (output.empty() ? sensor.empty() : s.channel == output) {
            sensor = s.id;
            output = s.channel;
        }
    if (sensor.empty())
        return R::failure("no sensor of the readout '" + ro->id + "' reads the output '" + output + "'");
    const bool programmed = !dev->programmableElements.empty();
    const std::string id = str(spec, "id").empty() ? "st-" + d.identity.id + "-" + cfg->identity.id : str(spec, "id");
    json materialStates = json::array();
    for (const auto& s : cfg->materialStates) {
        json controls = json::object();
        for (const auto& [ch, v] : s.controls)
            controls[ch] = v;
        json m = {{"region", s.region}, {"cells", s.cells}, {"controls", controls}, {"snapshot", s.snapshot}, {"materialRevision", s.materialRevision}};
        if (s.shunt)
            m["shunt"] = {{"kind", s.shunt->kind}, {"capacitance", s.shunt->capacitance}, {"resistance", s.shunt->resistance}};
        materialStates.push_back(m);
    }
    json plan = json::array();
    plan.push_back({{"step", "network-identification"}, {"what", "the resonances of the estimated transfer against the model's modes"}});
    plan.push_back({{"step", "excitation"}, {"what", "drive " + input + " with the excitation " + exc->id + " (" + exc->kind + ")"}});
    plan.push_back({{"step", "sensors"}, {"what", "read " + output + " with the sensor " + sensor + " of the readout " + ro->id}});
    if (!ro->calibration.empty())
        plan.push_back({{"step", "calibration"}, {"what", "the readout's calibration profile " + ro->calibration}});
    plan.push_back({{"step", "acquisition"}, {"what", "record the drive as applied and the response in one file (one run); where no hardware is attached, a "
                                                      "synthetic acquisition (labelled synthetic) stands in"}});
    plan.push_back({{"step", "transfer-function-estimation"}, {"what", "H1 of " + output + " against " + input + " with its coherence, within the band the excitation covers"}});
    plan.push_back({{"step", "input-output-comparison"}, {"what", "the estimate against the laboratory model computing.network-transfer of this configuration"}});
    plan.push_back({{"step", "repeatability"}, {"what", "repeated runs estimated against each other where both coherences are at least 0.9"}});
    plan.push_back({{"step", "uncertainty"}, {"what", "the estimate's uncertainty from its coherence and the number of averages"}});
    plan.push_back({{"step", "model-calibration"}, {"what", programmed ? "the material or network parameters fitted to one run, kept as a new revision" :
                                                                        "the network parameters fitted to one run, kept as a new revision"}});
    plan.push_back({{"step", "independent-validation"}, {"what", "the calibrated model against a run the calibration did not consume"}});
    json conditions = {{"configuration", cfg->identity.id},
                       {"configurationKey", computing::configurationKey(d, *cfg)},
                       {"designKey", computing::contentKey(d)},
                       {"excitation", exc->id},
                       {"readout", ro->id},
                       {"input", input},
                       {"output", output},
                       {"sensor", sensor},
                       {"plan", plan}};
    if (programmed)
        conditions["materialStates"] = materialStates;
    json study = {{"id", id},
                  {"name", str(spec, "name").empty() ? d.name.empty() ? d.identity.id + " " + cfg->identity.id : d.name + " - " + cfg->identity.id
                                                     : str(spec, "name")},
                  {"objective", str(spec, "objective").empty() ? "measure the transfer from " + input + " to " + output + " of configuration " +
                                                                     cfg->identity.id + " and validate the model on held-out data"
                                                               : str(spec, "objective")},
                  {"domain", backendDomain(dev->backend)},
                  {"status", "planned"},
                  {"models", {{{"kind", "physical-computing-design"}, {"id", d.identity.id}, {"label", d.name.empty() ? d.identity.id : d.name}}}},
                  {"conditions", conditions},
                  {"notes", {"planned from the Physical Computing Studio: nothing is measured yet; a synthetic acquisition is labelled synthetic"}}};
    return json{{"study", study}, {"plan", plan}, {"programmed", programmed}};
}

json computingProvenance(const json& result, const computing::PhysicalComputingDesign* design)
{
    json p = {{"designKey", result.value("designKey", std::string())},
              {"request", result.value("request", json::object())},
              {"kind", result.value("kind", std::string())}};
    const json inner = result.value("result", json::object());
    if (inner.contains("configuration"))
        p["configuration"] = inner["configuration"];
    // The model and the solver of each computation record in the result.
    json records = json::array();
    std::function<void(const json&, const std::string&)> walk = [&](const json& j, const std::string& at) {
        if (j.is_object()) {
            if (j.contains("computation") && j.contains("producedBy") && j.contains("label"))
                records.push_back({{"at", at}, {"record", j}});
            for (const auto& [k, v] : j.items())
                if (k != "chain")
                    walk(v, at.empty() ? k : at + "." + k);
        } else if (j.is_array() && j.size() <= 64) {
            for (size_t i = 0; i < j.size(); ++i)
                walk(j[i], at + "[" + std::to_string(i) + "]");
        }
    };
    walk(inner, "");
    p["records"] = records;
    json settings = json::object();
    for (const char* k : {"backend", "cellSize", "sampleRate", "duration", "frequency", "frequencies", "seed", "samples", "monteCarloSamples"})
        if (p["request"].contains(k))
            settings[k] = p["request"][k];
    p["solverSettings"] = settings;
    if (inner.contains("materialState"))
        p["materialState"] = {{"configurationKey", inner["materialState"].value("configurationKey", std::string())},
                              {"controlConditions", inner["materialState"].value("controlConditions", json::array())}};
    if (inner.contains("materialStates"))
        p["materialStates"] = inner["materialStates"];
    if (design) {
        json devices = json::object(), configurations = json::object(), materials = json::object(), calibrations = json::array();
        for (const auto& d : design->devices) {
            devices[d.identity.id] = {{"revision", d.identity.revision}, {"key", computing::contentKey(d)}, {"backend", d.backend}, {"modelFidelity", d.modelFidelity}};
            for (const auto& e : d.programmableElements)
                materials[e.region] = e.materialRevision;
        }
        for (const auto& c : design->configurations) {
            configurations[c.identity.id] = {{"revision", c.identity.revision}, {"key", computing::configurationKey(*design, c)}};
            for (const auto& s : c.materialStates)
                materials[s.region] = s.materialRevision;
        }
        for (const auto& c : design->calibrations)
            calibrations.push_back({{"id", c.id}, {"readout", c.readout}, {"validUntil", c.validUntil}});
        p["design"] = {{"id", design->identity.id}, {"revision", design->identity.revision}, {"parentKey", design->identity.parentKey}};
        p["devices"] = devices;
        p["configurations"] = configurations;
        p["materialRevisions"] = materials;
        p["calibrationProfiles"] = calibrations;
    }
    return p;
}

Result<std::string> exportComputingResult(const json& result, std::string_view format, const computing::PhysicalComputingDesign* design)
{
    using R = Result<std::string>;
    if (!result.is_object() || result.value("format", std::string()) != "resonant.physical-computing-result" || !result.contains("result"))
        return R::failure("an export is made of a result of a physical computing request (format resonant.physical-computing-result)");
    if (format == "json") {
        const json out = {{"format", "resonant.physical-computing-export"},
                          {"version", 1},
                          {"provenance", computingProvenance(result, design)},
                          {"result", result}};
        return out.dump(2) + "\n";
    }
    if (format == "csv") {
        std::ostringstream o;
        o << std::setprecision(12);
        o << "# Resonant physical computing result: kind " << result.value("kind", std::string()) << ", design key " << result.value("designKey", std::string())
          << "\n";
        o << "# request: " << result.value("request", json::object()).dump() << "\n";
        const auto views = computingViews(result["result"]);
        if (views.empty())
            return R::failure("the result has no views to write as CSV: export it as JSON");
        o << "view,curve,x,y,x_unit,y_unit\n";
        auto quoted = [](const std::string& s) {
            std::string q = "\"";
            for (char ch : s)
                q += ch == '"' ? std::string("\"\"") : std::string(1, ch);
            return q + "\"";
        };
        for (const auto& v : views) {
            o << "# " << v.id << ": " << v.title << " - " << v.note << "\n";
            for (const auto& c : v.curves)
                for (size_t k = 0; k < c.x.size() && k < c.y.size(); ++k)
                    o << quoted(v.id) << "," << quoted(c.label) << "," << c.x[k] << "," << c.y[k] << "," << quoted(v.xUnit) << "," << quoted(v.yUnit) << "\n";
        }
        return o.str();
    }
    return R::failure("an export is json or csv, not '" + std::string(format) + "'");
}

}  // namespace resonant::coupling
