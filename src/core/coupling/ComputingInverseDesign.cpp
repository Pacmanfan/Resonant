// Inverse design of physical computation (Prompt 37, REQ-CHAT-20261128-167, RES-PHC-064..068): see the
// header for the configuration, the bindings and the quantities.
#include "coupling/ComputingInverseDesign.h"

#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingMaterialState.h"
#include "coupling/ComputingOperations.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/FpcmMechanisms.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
namespace opt = optimization;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr const char* kExtension = "physical-computing";
constexpr const char* kVersion = "1";

std::string num(double v)
{
    std::ostringstream s;
    s << v;
    return s.str();
}

double valueOf(const json& params, const std::string& name, double fallback)
{
    if (!params.is_object() || !params.contains(name))
        return fallback;
    const json& v = params[name];
    if (v.is_object() && v.contains("value") && v["value"].is_number())
        return v["value"].get<double>();
    return v.is_number() ? v.get<double>() : fallback;
}

// The accuracy each operation kind is judged by: the operation library's own comparison with the
// operation's digital (or analytical) reference.
const std::map<std::string, std::string>& accuracyDefinitions()
{
    static const std::map<std::string, std::string> d = {
        {"frequency-selective-filter", "the relative RMS difference of the normalized magnitude |H(f)| / |H|max from the second-order band-pass of the "
                                       "operation's centre and bandwidth over the operation's grid"},
        {"weighted-combination", "max |y - r| / max |r| of the decoded output against sum w_i x_i of the operation's weights"},
        {"cancellation", "max |y - r| / max |r| of the decoded output against the anti-phase sum of the inputs"},
        {"linear-transform", "the relative RMS difference of the realized transform applied to the inputs from the same matrix applied numerically"},
        {"phase-shift", "|arg H - phase| / pi at the operation's frequency"},
        {"convolution", "the relative RMS difference of the network's output in time from the digital convolution with its impulse response"},
    };
    return d;
}

double accuracyOf(const std::string& kind, const json& run)
{
    const json comparison = run.value("comparison", json::object());
    if (kind == "frequency-selective-filter")
        return comparison.value("magnitude", json::object()).value("relativeRms", std::numeric_limits<double>::quiet_NaN());
    if (kind == "weighted-combination" || kind == "cancellation")
        return comparison.value("relativeError", std::numeric_limits<double>::quiet_NaN());
    if (kind == "linear-transform")
        return comparison.value("relativeRms", std::numeric_limits<double>::quiet_NaN());
    if (kind == "phase-shift")
        return std::abs(comparison.value("phaseError", std::numeric_limits<double>::quiet_NaN())) / kPi;
    if (kind == "convolution")
        return comparison.value("relativeRms", std::numeric_limits<double>::quiet_NaN());
    return std::numeric_limits<double>::quiet_NaN();
}

// The operating frequency an operation states.
double operatingFrequency(const computing::ComputationalOperation& op)
{
    for (const char* name : {"centerFrequency", "frequency"})
        if (const double f = valueOf(op.parameters, name, 0.0); f > 0.0)
            return f;
    if (op.parameters.contains("frequencies")) {
        const json& f = op.parameters["frequencies"];
        const json& list = f.is_object() && f.contains("value") ? f["value"] : f;
        if (list.is_array() && !list.empty() && list[0].is_number())
            return list[0].get<double>();
    }
    return 0.0;
}

// The commanded state of one cell of a programmable region.
struct CellSetting {
    std::optional<computing::MaterialShunt> shunt;
    std::map<std::string, double> controls;
    std::string revision;
};

// A cell whose state the adapter offers: the element and region it belongs to.
struct OfferedCell {
    std::string element, region, material;
    int cell = 0;
};

std::string cellKey(const std::string& region, int cell) { return region + "#" + std::to_string(cell); }

class InverseDesignAdapter final : public opt::DesignEvaluator {
public:
    const opt::Capabilities& capabilities() const override { return caps_; }
    const std::string& snapshotKey() const override { return key_; }

    // The candidate configuration (and device) of a point.
    Result<computing::Configuration> candidate(const std::map<std::string, double, std::less<>>& bindings, const std::string& id,
                                               computing::PhysicalComputingDevice& device, std::string* output = nullptr) const
    {
        using R = Result<computing::Configuration>;
        computing::Configuration c = base_;
        c.identity = {id, 1, ""};
        c.provenance = {};
        c.provenance.origin = "derived";
        c.provenance.tool = std::string(kInverseDesignAdapterId) + " " + kVersion;
        c.provenance.derivedFrom = {baseKey_};
        c.provenance.note = "a configuration found by inverse design for the operation " + operation_.id + ": a prediction of the model, not a validated device";
        device = device_;
        std::map<std::string, CellSetting> cells = baseCells_;
        std::set<std::string> disabled(c.disabledCouplings.begin(), c.disabledCouplings.end());
        std::map<std::string, std::string> shuntChoice;  // cell key -> kind chosen by a shunt binding
        std::map<std::string, double> capacitance;        // cell key -> F
        for (const auto& [key, value] : bindings) {
            if (key == "memoryBudgetBytes")
                continue;
            const opt::DesignVariable* v = caps_.variable(key);
            if (!v)
                return R::failure("the inverse design changes no '" + key + "': only the physical variables it offers (never an output, a weight, a "
                                  "transfer function or a programmed parameter)");
            if (!std::isfinite(value))
                return R::failure(key + " is not a finite number");
            const std::vector<std::string> part = split(key);
            if (part[0] == "cell") {
                const OfferedCell& oc = offered_.at(part[1] + "/" + part[2]);
                const std::string ck = cellKey(oc.region, oc.cell);
                if (part[3] == "shunt") {
                    const long i = std::lround(value);
                    if (i < 0 || i >= static_cast<long>(shunts_.size()))
                        return R::failure(key + " = " + num(value) + " is not one of the offered shunts");
                    shuntChoice[ck] = shunts_[static_cast<size_t>(i)];
                } else {
                    if (value < 0.0)
                        return R::failure(key + " = " + num(value) + " F: a negative capacitance is an active circuit, not a shunt the cells can take");
                    capacitance[ck] = value;
                }
            } else if (part[0] == "element") {
                for (auto& e : device.programmableElements)
                    if (e.id == part[1])
                        e.geometryParameters["axis"] = std::lround(value) == 1 ? "y" : "x";
            } else if (part[0] == "node" && part[2] == "flanged") {
                c.nodeParameters[part[1]]["flanged"] = std::lround(value) != 0;
            } else if (part[0] == "node") {
                c.nodeParameters[part[1]][part[2]] = {{"value", value}, {"unit", v->unit.empty() ? "1" : v->unit}};
            } else if (part[0] == "coupling" && part[2] == "active") {
                if (std::lround(value) != 0)
                    disabled.erase(part[1]);
                else
                    disabled.insert(part[1]);
            } else if (part[0] == "coupling") {
                c.couplingParameters[part[1]][part[2]] = {{"value", value}, {"unit", v->unit.empty() ? "1" : v->unit}};
            } else if (part[0] == "io") {
                const long i = std::lround(value);
                if (i < 0 || i >= static_cast<long>(v->choices.size()))
                    return R::failure(key + " = " + num(value) + " is not one of its channels");
                const std::string& channel = v->choices[static_cast<size_t>(i)];
                if (part[1] == "input")
                    c.activeInputs = {channel};
                else {
                    c.activeOutputs = {channel};
                    if (output)
                        *output = channel;
                }
            }
        }
        c.disabledCouplings.assign(disabled.begin(), disabled.end());
        // The cells' shunts: a shunt binding chooses the kind; a capacitance binding sets the value and,
        // without a shunt binding of the same cell, closes the cell by that capacitance.
        for (auto& [ck, s] : cells) {
            const auto kind = shuntChoice.find(ck);
            const auto cap = capacitance.find(ck);
            if (kind == shuntChoice.end() && cap == capacitance.end())
                continue;
            computing::MaterialShunt shunt = s.shunt.value_or(computing::MaterialShunt{});
            if (kind != shuntChoice.end())
                shunt.kind = kind->second;
            else
                shunt.kind = "capacitance";
            if (shunt.kind == "capacitance") {
                if (cap != capacitance.end())
                    shunt.capacitance = cap->second;
            } else {
                shunt.capacitance = 0.0;
            }
            shunt.resistance = 0.0;
            s.shunt = shunt;
        }
        // The material states: the base's settings the adapter does not vary (snapshots), and one
        // setting per cell of the elements' regions.
        c.materialStates.clear();
        for (const computing::MaterialStateSetting& s : base_.materialStates)
            if (!elementRegions_.contains(s.region) || !s.snapshot.empty())
                c.materialStates.push_back(s);
        for (const auto& [ck, s] : cells) {
            computing::MaterialStateSetting setting;
            setting.region = ck.substr(0, ck.rfind('#'));
            setting.cells = {std::stoi(ck.substr(ck.rfind('#') + 1))};
            setting.shunt = s.shunt;
            setting.controls = s.controls;
            setting.materialRevision = s.revision;
            c.materialStates.push_back(setting);
        }
        return c;
    }

    opt::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId, JobContext* job) const override
    {
        using clock = std::chrono::steady_clock;
        const auto start = clock::now();
        opt::Evaluation e;
        auto fail = [&](opt::Evaluation::Status status, const std::string& message) {
            e.status = status;
            e.message = message;
            e.seconds = std::chrono::duration<double>(clock::now() - start).count();
            return e;
        };
        if (modelId != device_.backend)
            return fail(opt::Evaluation::Status::Refused, "the device is computed by " + device_.backend + ", not '" + modelId + "'");
        computing::PhysicalComputingDevice device;
        std::string output = request_.outputChannel;
        auto c = candidate(bindings, "candidate", device, &output);
        if (!c)
            return fail(opt::Evaluation::Status::InvalidDesign, c.message());
        // A design of the device and the candidate alone: the physical checks run on it.
        computing::PhysicalComputingDesign d = reduced_;
        d.devices = {device};
        d.configurations = {c.value()};
        if (const auto issues = computing::validateDesign(d); !issues.empty())
            return fail(opt::Evaluation::Status::InvalidDesign, "not a physical configuration: " + issues.front().path + ": " + issues.front().message);
        int outsideValidated = 0;
        computing::PhysicalComputingDesign resolved = d;
        json materials = json::object();
        if (programmed_ || computing::hasMaterialConfiguration(d)) {
            const auto report = computing::checkMaterialReferences(d, workspace_);
            if (!report.ok())
                return fail(opt::Evaluation::Status::InvalidDesign,
                            "the materials cannot take this state: " + report.issues.front().path + ": " + report.issues.front().message);
            outsideValidated = static_cast<int>(report.warnings.size());
            for (const auto& wv : report.warnings)
                e.warnings.push_back(wv.path + ": " + wv.message);
            auto r = resolveMaterialConfiguration(d, workspace_);
            if (!r)
                return fail(opt::Evaluation::Status::InvalidDesign, r.message());
            if (r.value().unresolved.contains("candidate"))
                return fail(opt::Evaluation::Status::Refused, "a frequency-dependent material state (a resistive shunt) has no network for an operation");
            resolved = r.value().design;
            materials = r.value().materials.value("candidate", json::object());
            // The strips are quasi-static: nothing above half their first longitudinal resonance.
            for (const json& el : materials.value("elements", json::array())) {
                const double fL = el.value("longitudinalResonanceHz", 0.0);
                if (fL > 0.0 && topFrequency_ > 0.5 * fL)
                    return fail(opt::Evaluation::Status::InvalidDesign, "the element " + el.value("id", std::string()) + "'s strips resonate at " + num(fL) +
                                                                            " Hz: the quasi-static strip does not hold up to " + num(topFrequency_) + " Hz");
            }
        }
        if (Status path = physicalPath(device, c.value(), output); !path)
            return fail(opt::Evaluation::Status::InvalidDesign, path.message());
        // The backend's own geometric checks (a neck narrower than its cavity, a piston narrower than the
        // cavities it sits between): a model it cannot build is not a physical configuration.
        auto model = buildComputingModel(resolved, "candidate");
        if (!model)
            return fail(opt::Evaluation::Status::InvalidDesign, "not a physical configuration: " + model.message());
        const ComputingModel& m = model.value();
        OperationRequest request = request_;
        request.configuration = "candidate";
        request.outputChannel = output;
        auto run = runComputingOperation(resolved, request, job);
        if (!run)
            return fail(opt::Evaluation::Status::Failed, run.message());
        const double accuracy = accuracyOf(operation_.kind, run.value());
        if (!std::isfinite(accuracy))
            return fail(opt::Evaluation::Status::InvalidDesign, "the output does not respond to the input in this configuration: the operation has no finite "
                                                                "error (no physical path from the input to the output)");
        e.quantities["accuracy.error"] = accuracy;
        if (operation_.kind == "frequency-selective-filter") {
            const json cmp = run.value().value("comparison", json::object());
            e.quantities["filter.centerErrorHz"] = cmp.value("centerErrorHz", 0.0);
            if (cmp.contains("bandwidthErrorHz") && cmp["bandwidthErrorHz"].is_number())
                e.quantities["filter.bandwidthErrorHz"] = cmp["bandwidthErrorHz"].get<double>();
        }
        // The response at the operating frequency and its half-power band.
        const size_t out = outputIndex(m, output), in = 0;
        auto gainAt = [&](double f) {
            auto t = computingTransfer(m, {f}, job);
            return t ? std::abs(t.value().H[0](static_cast<long>(out), static_cast<long>(in))) : 0.0;
        };
        auto gainsAt = [&](const std::vector<double>& f) {
            std::vector<double> g(f.size(), 0.0);
            if (auto t = computingTransfer(m, f, job))
                for (size_t i = 0; i < f.size(); ++i)
                    g[i] = std::abs(t.value().H[i](static_cast<long>(out), static_cast<long>(in)));
            return g;
        };
        const double gain = gainAt(frequency_);
        e.quantities["response.gain"] = gain;
        if (auto band = halfPowerBand(gainAt, gainsAt); band.width > 0.0) {
            e.quantities["bandwidth.hz"] = band.width;
            if (!band.closed)
                e.warnings.push_back("the half-power band reaches the edge of the evaluation range: bandwidth.hz is a lower bound");
        } else {
            e.warnings.push_back("no half-power band around the response's peak in " + num(frequency_ / 4.0) + " to " + num(4.0 * frequency_) + " Hz");
        }
        // The output's signal-to-noise ratio through its sensor.
        if (const auto noise = noise_.find(m.outputs.at(out)); noise != noise_.end() && noise->second > 0.0 && gain > 0.0)
            e.quantities["snr.db"] = 20.0 * std::log10(inputAmplitude_ * gain / std::sqrt(2.0) / noise->second);
        // Size: the moving mass of a mechanical network, the cavities of an acoustic one.
        double mass = 0.0, volume = 0.0;
        for (const auto& n : device.network.nodes) {
            const json p = computing::effectiveNodeParameters(device, c.value(), n.id);
            if (n.kind == "mass-resonator" || n.kind == "mass")
                mass += valueOf(p, "mass", 0.0);
            else if (n.kind == "helmholtz-resonator")
                volume += kPi * std::pow(valueOf(p, "cavityRadius", 0.0), 2) * valueOf(p, "cavityLength", 0.0);
            else if (n.kind == "acoustic-cavity")
                volume += valueOf(p, "volume", 0.0);
        }
        for (const auto& k : device.network.couplings)
            if (k.kind == "acoustic-piston" && computing::couplingActive(c.value(), k.id))
                mass += valueOf(computing::effectiveCouplingParameters(device, c.value(), k.id), "mass", 0.0);
        for (const json& el : materials.value("elements", json::array()))
            mass += el.value("stripMass", 0.0);
        if (domain_ == "mechanical")
            e.quantities["size.mass"] = mass;
        else
            e.quantities["size.volume"] = volume;
        // Control: the cells switched from the base configuration's state, and the parts they need.
        int switched = 0, connected = 0;
        std::set<std::string> parts;
        for (const auto& s : c.value().materialStates) {
            if (!elementRegions_.contains(s.region) || s.cells.size() != 1)
                continue;
            const CellSetting& was = baseCells_.at(cellKey(s.region, s.cells.front()));
            const computing::MaterialShunt now = s.shunt.value_or(computing::MaterialShunt{}), then = was.shunt.value_or(computing::MaterialShunt{});
            if (now.kind != then.kind || now.capacitance != then.capacitance)
                ++switched;
            if (now.kind != "open") {
                ++connected;
                parts.insert(now.kind == "capacitance" ? "C=" + num(now.capacitance) : now.kind);
            }
        }
        // A passive shunt draws nothing from a supply (no charge is moved at rest); switching it costs the
        // switch's own energy, which is the stated figure.
        e.quantities["control.energy"] = switched * switchEnergy_;
        e.quantities["control.switchedCells"] = switched;
        // Switching: a shunt switches at once (quasi-static, RES-PHC-058), then the network settles to the
        // settling tolerance from the slowest mode's decay.
        if (auto modes = computingModes(m); modes && !modes.value().empty()) {
            double slowest = std::numeric_limits<double>::infinity();
            for (const auto& md : modes.value())
                if (md.decayRate > 0.0)
                    slowest = std::min(slowest, md.decayRate);
            if (std::isfinite(slowest))
                e.quantities["switching.time"] = std::log(1.0 / settlingTolerance_) / slowest;
            else
                e.warnings.push_back("an undamped mode never settles: switching.time is not computed");
        } else {
            e.warnings.push_back("the network's modes are not computed (" + (modes ? std::string("none") : modes.message()) + "): switching.time is not computed");
        }
        // Robustness: the largest normalized sensitivity of the operation's headline to a parameter.
        if (sensitivity_) {
            double worst = 0.0;
            for (const json& s : run.value().value("sensitivity", json::object()).value("parameters", json::array()))
                worst = std::max(worst, std::abs(s.value("normalized", 0.0)));
            e.quantities["robustness.sensitivity"] = worst;
        }
        // Repeatability: the headline's relative deviation from the controls' stated setting repeatability.
        if (repeatability_ > 0.0) {
            auto spread = repeatabilitySpread(bindings, run.value().value("headline", 0.0), job);
            if (spread)
                e.quantities["repeatability.spread"] = spread.value();
            else
                e.warnings.push_back("repeatability.spread is not computed: " + spread.message());
        }
        // Manufacturing and readout counts.
        int components = static_cast<int>(device.network.nodes.size());
        for (const auto& k : device.network.couplings) {
            const computing::KindSpec* kind = computing::findKind(computing::CatalogSection::Coupling, k.kind);
            if (computing::couplingActive(c.value(), k.id) && kind && kind->extra.value("physical", false))
                ++components;
        }
        e.quantities["manufacturing.components"] = components;
        e.quantities["manufacturing.connectedCells"] = connected;
        e.quantities["manufacturing.distinctParts"] = static_cast<double>(parts.size());
        e.quantities["manufacturing.complexity"] = components + connected + static_cast<double>(parts.size());
        e.quantities["readout.channels"] = static_cast<double>(m.outputs.size());
        e.quantities["material.outsideValidated"] = outsideValidated;
        // The record.
        e.warnings.insert(e.warnings.end(), m.warnings.begin(), m.warnings.end());
        e.warnings.push_back("an inverse-designed configuration is a prediction of the model, not a validated device");
        e.notes = notes_;
        e.model.modelId = device_.backend;
        e.model.modelName = modelName_;
        e.model.version = kComputingBackendsVersion;
        e.model.fidelity = opt::Fidelity::Reduced;
        e.model.assumptions = m.record.assumptions;
        e.model.settings = {{"operation", operation_.id}, {"operatingFrequency", frequency_}, {"settlingTolerance", settlingTolerance_}};
        e.model.adapterId = kInverseDesignAdapterId;
        e.model.adapterVersion = kVersion;
        e.model.snapshotKey = key_;
        json cfg = computing::toJson(d)["configurations"][0];
        e.details = {{"configuration", cfg},
                     {"configurationKey", computing::configurationKey(computing::normalizeDesign(d).value(), d.configurations.front())},
                     {"output", m.outputs.at(out)},
                     {"comparison", run.value().value("comparison", json::object())},
                     {"headline", run.value().value("headline", 0.0)},
                     {"programmed", materials}};
        e.seconds = std::chrono::duration<double>(clock::now() - start).count();
        return e;
    }

    Status apply(const std::map<std::string, double, std::less<>>& bindings, Project& project) const override
    {
        json w = project.extensions.value(kExtension, json::object());
        if (!w.is_object() || !w.contains("designs") || !w["designs"].is_array())
            return Status::failure("the project holds no physical computing designs");
        json& designs = w["designs"];
        auto slot = std::find_if(designs.begin(), designs.end(), [&](const json& d) { return d.value("id", std::string()) == designId_; });
        if (slot == designs.end())
            return Status::failure("the project holds no physical computing design '" + designId_ + "'");
        auto read = computing::designFromJson(*slot);
        if (!read)
            return Status::failure(read.message());
        computing::PhysicalComputingDesign d = read.take();
        computing::PhysicalComputingDevice device;
        auto c = candidate(bindings, resultId_, device);
        if (!c)
            return Status::failure(c.message());
        for (auto& dev : d.devices) {
            if (dev.identity.id != device.identity.id)
                continue;
            // The strips' orientation is the device's: a changed axis is a new revision of the device.
            computing::PhysicalComputingDevice changed = dev;
            for (auto& e : changed.programmableElements)
                for (const auto& chosen : device.programmableElements)
                    if (chosen.id == e.id && chosen.geometryParameters.value("axis", std::string("x")) != e.geometryParameters.value("axis", std::string("x")))
                        e.geometryParameters["axis"] = chosen.geometryParameters.value("axis", std::string("x"));
            if (!(changed == dev)) {
                auto revised = computing::reviseDevice(dev, changed);
                if (!revised)
                    return Status::failure(revised.message());
                dev = revised.take();
            }
        }
        bool replaced = false;
        for (auto& existing : d.configurations)
            if (existing.identity.id == resultId_) {
                auto revised = computing::reviseConfiguration(existing, c.value());
                if (revised)
                    existing = revised.take();
                replaced = true;
            }
        if (!replaced)
            d.configurations.push_back(c.value());
        if (const auto issues = computing::validateDesign(d); !issues.empty())
            return Status::failure("the designed configuration is not valid: " + issues.front().path + ": " + issues.front().message);
        if (const auto report = computing::checkMaterialReferences(d, workspace_); !report.ok())
            return Status::failure("the designed configuration's materials: " + report.issues.front().path + ": " + report.issues.front().message);
        *slot = computing::toJson(d);
        project.extensions[kExtension] = w;
        return Status::success();
    }

private:
    struct Band {
        double width = 0.0;
        bool closed = false;
    };

    InverseDesignAdapter() = default;

    static std::vector<std::string> split(const std::string& key)
    {
        std::vector<std::string> out;
        size_t from = 0;
        for (size_t at = key.find('/'); at != std::string::npos; at = key.find('/', from)) {
            out.push_back(key.substr(from, at - from));
            from = at + 1;
        }
        out.push_back(key.substr(from));
        while (out.size() < 4)
            out.emplace_back();
        return out;
    }

    // Every input in use reaches the output read through couplings that are built: otherwise the
    // configuration computes nothing from its input (no physical path), whatever a solver returns.
    static Status physicalPath(const computing::PhysicalComputingDevice& device, const computing::Configuration& c, const std::string& output)
    {
        auto nodeOf = [](const auto& channels, const std::string& id) {
            for (const auto& ch : channels)
                if (ch.id == id)
                    return ch.node;
            return std::string();
        };
        std::string outId = output;
        if (outId.empty())
            outId = c.activeOutputs.empty() ? (device.network.outputs.empty() ? "" : device.network.outputs.front().id) : c.activeOutputs.front();
        const std::string target = nodeOf(device.network.outputs, outId);
        std::vector<std::string> inputs = c.activeInputs;
        if (inputs.empty())
            for (const auto& i : device.network.inputs)
                inputs.push_back(i.id);
        for (const std::string& in : inputs) {
            std::set<std::string> reached = {nodeOf(device.network.inputs, in)};
            for (bool grew = true; grew;) {
                grew = false;
                for (const auto& k : device.network.couplings) {
                    const computing::KindSpec* kind = computing::findKind(computing::CatalogSection::Coupling, k.kind);
                    if (k.to.empty() || !computing::couplingActive(c, k.id) || !kind || !kind->extra.value("physical", false))
                        continue;
                    if (reached.contains(k.from) != reached.contains(k.to)) {
                        reached.insert(k.from);
                        reached.insert(k.to);
                        grew = true;
                    }
                }
            }
            if (!reached.contains(target))
                return Status::failure("no physical path from the input " + in + " to the output " + outId + " in this configuration: its output does not "
                                       "respond to its input");
        }
        return Status::success();
    }

    static size_t outputIndex(const ComputingModel& m, const std::string& channel)
    {
        if (channel.empty())
            return 0;
        const auto it = std::find(m.outputs.begin(), m.outputs.end(), channel);
        return it == m.outputs.end() ? 0 : static_cast<size_t>(it - m.outputs.begin());
    }

    // The half-power band around the largest response in [f/4, 4 f] (f the operating frequency): the
    // peak by golden section from the best of a logarithmic grid, the edges by bisection.
    Band halfPowerBand(const std::function<double(double)>& gain, const std::function<std::vector<double>(const std::vector<double>&)>& gains) const
    {
        Band b;
        const double lo = frequency_ / 4.0, hi = 4.0 * frequency_;
        const int n = 401;
        std::vector<double> f(n);
        for (int i = 0; i < n; ++i)
            f[static_cast<size_t>(i)] = lo * std::pow(hi / lo, double(i) / (n - 1));
        const std::vector<double> g = gains(f);
        const size_t k = static_cast<size_t>(std::max_element(g.begin(), g.end()) - g.begin());
        if (!(g[k] > 0.0))
            return b;
        double a = f[k > 0 ? k - 1 : k], z = f[std::min(k + 1, f.size() - 1)];
        const double phi = (std::sqrt(5.0) - 1.0) / 2.0;
        double x1 = z - phi * (z - a), x2 = a + phi * (z - a), g1 = gain(x1), g2 = gain(x2);
        for (int it = 0; it < 60 && z - a > 1e-11 * z; ++it) {
            if (g1 < g2) {
                a = x1, x1 = x2, g1 = g2, x2 = a + phi * (z - a), g2 = gain(x2);
            } else {
                z = x2, x2 = x1, g2 = g1, x1 = z - phi * (z - a), g1 = gain(x1);
            }
        }
        const double peak = 0.5 * (a + z), half = std::max(gain(peak), g[k]) / std::sqrt(2.0);
        auto edge = [&](double inside, double outside) {
            for (int it = 0; it < 50 && std::abs(outside - inside) > 1e-12 * inside; ++it) {
                const double mid = 0.5 * (inside + outside);
                (gain(mid) > half ? inside : outside) = mid;
            }
            return 0.5 * (inside + outside);
        };
        size_t i = k, j = k;
        while (i > 0 && g[i] > half)
            --i;
        while (j + 1 < f.size() && g[j] > half)
            ++j;
        const bool lower = g[i] <= half, upper = g[j] <= half;
        const double fl = lower ? edge(peak, f[i]) : f.front(), fu = upper ? edge(peak, f[j]) : f.back();
        b.width = fu - fl;
        b.closed = lower && upper;
        return b;
    }

    // The relative standard deviation of the headline from the stated setting repeatability of every
    // continuous control the candidate commands (each cell's shunt capacitance), independent,
    // propagated to first order (one forward step of the stated size each).
    Result<double> repeatabilitySpread(const std::map<std::string, double, std::less<>>& bindings, double headline, JobContext* job) const
    {
        using R = Result<double>;
        if (headline == 0.0)
            return R::failure("the headline is zero");
        computing::PhysicalComputingDevice device;
        auto c = candidate(bindings, "candidate", device);
        if (!c)
            return R::failure(c.message());
        std::string output = request_.outputChannel;
        if (const auto it = bindings.find("io/output"); it != bindings.end())
            output = caps_.variable("io/output")->choices.at(static_cast<size_t>(std::lround(it->second)));
        double sum = 0.0;
        auto rerun = [&](const computing::Configuration& changed) -> Result<double> {
            computing::PhysicalComputingDesign d = reduced_;
            d.devices = {device};
            d.configurations = {changed};
            auto r = resolveMaterialConfiguration(d, workspace_);
            if (!r)
                return Result<double>::failure(r.message());
            OperationRequest q = request_;
            q.configuration = "candidate";
            q.outputChannel = output;
            q.sensitivity = false;
            auto run = runComputingOperation(r.value().design, q, job);
            if (!run)
                return Result<double>::failure(run.message());
            return run.value().value("headline", 0.0);
        };
        for (size_t i = 0; i < c.value().materialStates.size(); ++i) {
            const auto& s = c.value().materialStates[i];
            if (s.shunt && s.shunt->kind == "capacitance" && s.shunt->capacitance > 0.0) {
                computing::Configuration changed = c.value();
                changed.materialStates[i].shunt->capacitance *= 1.0 + repeatability_;
                auto h = rerun(changed);
                if (!h)
                    return R::failure(h.message());
                sum += std::pow((h.value() - headline) / headline, 2);
            }
        }
        return std::sqrt(sum);
    }

    Status bind(const computing::PhysicalComputingDesign& source, const fpcm::Workspace& w, const json& config)
    {
        if (!config.is_object())
            return Status::failure("the inverse design's configuration is a JSON object");
        static const std::set<std::string> known = {"design", "configuration", "operation", "inputs", "frequencies", "frequency", "shunts", "bounds",
                                                    "inputAmplitude", "switchEnergy", "settlingTolerance", "sensitivity", "repeatability", "result",
                                                    "outputChannel"};
        for (const auto& [name, value] : config.items())
            if (!known.contains(name))
                return Status::failure("the inverse design takes no '" + name + "': the optimizer is given physical variables only, never an output to "
                                       "assign (its keys are design, configuration, operation, inputs, frequencies, frequency, shunts, bounds, inputAmplitude, "
                                       "switchEnergy, settlingTolerance, sensitivity, repeatability, result, outputChannel)");
        if (const auto issues = computing::validateDesign(source); !issues.empty())
            return Status::failure("the design is not valid: " + issues.front().path + ": " + issues.front().message);
        auto normalized = computing::normalizeDesign(source);
        if (!normalized)
            return Status::failure(normalized.message());
        const computing::PhysicalComputingDesign& d = normalized.value();
        designId_ = d.identity.id;
        workspace_ = w;
        const std::string baseId = config.value("configuration", std::string());
        const computing::Configuration* base = d.configuration(baseId);
        if (!base)
            return Status::failure("the design has no configuration '" + baseId + "' to start from");
        base_ = *base;
        device_ = *d.device(base_.device);
        baseKey_ = computing::configurationKey(d, base_);
        const computing::ComputationalOperation* op = d.operation(config.value("operation", std::string()));
        if (!op)
            return Status::failure("the task has no operation '" + config.value("operation", std::string()) + "'");
        operation_ = *op;
        // The operation's feasibility on the device, before any search (RES-PHC-002).
        for (const auto& r : computing::realizability(d, op->id))
            if (r.device == device_.identity.id && !r.possible) {
                std::string why;
                for (const auto& x : r.reasons)
                    why += (why.empty() ? "" : "; ") + x;
                return Status::failure("the device " + device_.identity.id + " cannot realize " + op->id + ": " + why);
            }
        if (device_.backend != "mechanical.lumped-network" && device_.backend != "acoustic.helmholtz-network")
            return Status::failure("inverse design runs on the lumped networks (mechanical.lumped-network, acoustic.helmholtz-network); the device's backend " +
                                   device_.backend + " is not offered");
        if (!accuracyDefinitions().contains(op->kind))
            return Status::failure("the operation kind " + op->kind + " has no accuracy against a reference that inverse design could minimize");
        const auto& executed = executedOperations(device_.backend);
        if (std::find(executed.begin(), executed.end(), op->kind) == executed.end())
            return Status::failure("the backend " + device_.backend + " does not execute " + op->kind);
        domain_ = device_.backend == "mechanical.lumped-network" ? "mechanical" : "acoustic";
        programmed_ = !device_.programmableElements.empty();
        if (programmed_) {
            const auto report = computing::checkMaterialReferences(d, w);
            if (!report.ok())
                return Status::failure("the design's material configuration is not valid: " + report.issues.front().path + ": " + report.issues.front().message);
        }
        // The operation's request.
        request_.operation = op->id;
        request_.timeDomain = false;
        request_.sensitivity = config.value("sensitivity", false);
        sensitivity_ = request_.sensitivity;
        request_.outputChannel = config.value("outputChannel", std::string());
        const json inputs = config.value("inputs", json::object());  // named: items() of a temporary would dangle
        if (!inputs.is_object())
            return Status::failure("inputs maps the operation's representations to their values");
        for (const auto& [rep, values] : inputs.items())
            request_.inputs[rep] = values.get<std::vector<double>>();
        request_.frequenciesHz = config.value("frequencies", std::vector<double>{});
        frequency_ = config.value("frequency", operatingFrequency(*op));
        if (!(frequency_ > 0.0))
            return Status::failure("the operation states no frequency: give the operating frequency (\"frequency\")");
        topFrequency_ = request_.frequenciesHz.empty() ? 4.0 * frequency_ : *std::max_element(request_.frequenciesHz.begin(), request_.frequenciesHz.end());
        topFrequency_ = std::max(topFrequency_, 4.0 * frequency_);
        settlingTolerance_ = config.value("settlingTolerance", op->precision.tolerance > 0.0 ? op->precision.tolerance : 1e-3);
        if (!(settlingTolerance_ > 0.0 && settlingTolerance_ < 1.0))
            return Status::failure("the settling tolerance is a fraction between 0 and 1");
        const json se = config.value("switchEnergy", json::object());
        switchEnergy_ = se.value("value", 0.0);
        if (switchEnergy_ < 0.0 || (switchEnergy_ > 0.0 && se.value("source", std::string()).empty()))
            return Status::failure("a switch energy is a stated figure: a non-negative value with its source");
        const json rp = config.value("repeatability", json::object());
        repeatability_ = rp.value("relative", 0.0);
        if (repeatability_ < 0.0 || (repeatability_ > 0.0 && rp.value("source", std::string()).empty()))
            return Status::failure("a control repeatability is a stated figure: a non-negative relative deviation with its source");
        resultId_ = config.value("result", base_.identity.id + "-designed");
        // The design the candidates are evaluated in: the task, this device and what refers to it.
        reduced_ = d;
        reduced_.benchmarks.clear();
        reduced_.validations.clear();
        // (A material-state encoding carries information into a configuration's state: it is not the operation's.)
        reduced_.encodings.erase(std::remove_if(reduced_.encodings.begin(), reduced_.encodings.end(),
                                                [&](const auto& x) { return x.device != device_.identity.id || x.kind == "material-state"; }),
                                 reduced_.encodings.end());
        reduced_.excitations.erase(std::remove_if(reduced_.excitations.begin(), reduced_.excitations.end(),
                                                  [&](const auto& x) { return x.device != device_.identity.id; }),
                                   reduced_.excitations.end());
        reduced_.readouts.erase(std::remove_if(reduced_.readouts.begin(), reduced_.readouts.end(), [&](const auto& x) { return x.device != device_.identity.id; }),
                                reduced_.readouts.end());
        std::set<std::string> readouts;
        for (const auto& r : reduced_.readouts)
            readouts.insert(r.id);
        reduced_.calibrations.erase(std::remove_if(reduced_.calibrations.begin(), reduced_.calibrations.end(),
                                                   [&](const auto& x) { return !readouts.contains(x.readout); }),
                                    reduced_.calibrations.end());
        // The noise and uncertainty models, kept to what refers to this device.
        std::set<std::string> own;
        for (const auto& n : device_.network.nodes)
            own.insert("node:" + n.id);
        for (const auto& k : device_.network.couplings)
            own.insert("coupling:" + k.id);
        std::set<std::string> targets;
        for (const auto& r : reduced_.readouts)
            for (const auto& s : r.sensors) {
                own.insert("sensor:" + s.id);
                targets.insert(s.id);
                targets.insert(s.channel);
            }
        for (const auto& i : device_.network.inputs)
            targets.insert(i.id);
        for (const auto& o : device_.network.outputs)
            targets.insert(o.id);
        for (auto& u : reduced_.uncertaintyModels)
            u.parameters.erase(std::remove_if(u.parameters.begin(), u.parameters.end(),
                                              [&](const auto& x) { return !own.contains(x.path.substr(0, x.path.find('.'))); }),
                               u.parameters.end());
        reduced_.uncertaintyModels.erase(std::remove_if(reduced_.uncertaintyModels.begin(), reduced_.uncertaintyModels.end(),
                                                        [](const auto& u) { return u.parameters.empty(); }),
                                         reduced_.uncertaintyModels.end());
        for (auto& n : reduced_.noiseModels)
            n.sources.erase(std::remove_if(n.sources.begin(), n.sources.end(), [&](const auto& x) { return !targets.contains(x.target); }), n.sources.end());
        reduced_.noiseModels.erase(std::remove_if(reduced_.noiseModels.begin(), reduced_.noiseModels.end(), [](const auto& n) { return n.sources.empty(); }),
                                   reduced_.noiseModels.end());
        // The sensors' noise on the outputs (white noise and the quantizer's, in quadrature).
        for (const auto& r : reduced_.readouts)
            for (const auto& s : r.sensors) {
                const double rms = valueOf(s.parameters, "noiseRms", 0.0), range = valueOf(s.parameters, "range", 0.0);
                const int bits = static_cast<int>(valueOf(s.parameters, "bits", 0.0));
                const double q = bits > 0 && range > 0.0 ? 2.0 * range / std::pow(2.0, bits) : 0.0;
                const double total = std::sqrt(rms * rms + q * q / 12.0);
                if (total > 0.0)
                    noise_[s.channel] = total;
            }
        const computing::InputChannel* input = nullptr;
        for (const auto& i : device_.network.inputs)
            if (base_.activeInputs.empty() || base_.activeInputs.front() == i.id) {
                input = &i;
                break;
            }
        inputAmplitude_ = config.value("inputAmplitude", input ? valueOf(input->limits, "maximumAmplitude", 1.0) : 1.0);
        offerVariables(d, w, config.value("bounds", json::object()));
        offerQuantities();
        opt::ModelInfo model;
        model.id = device_.backend;
        const computing::KindSpec* backend = computing::findKind(computing::CatalogSection::Backend, device_.backend);
        modelName_ = backend ? backend->title : device_.backend;
        model.name = modelName_;
        model.version = kComputingBackendsVersion;
        model.fidelity = opt::Fidelity::Reduced;
        model.assumptions = {"the device's lumped network, its programmed elements computed from their material states (quasi-static strips)",
                             "the operation and its digital reference from the operation library"};
        model.typicalSeconds = 0.05;
        caps_.models = {model};
        caps_.adapterId = kInverseDesignAdapterId;
        caps_.domain = domain_;
        caps_.version = kVersion;
        caps_.threadSafe = true;
        opt::DesignConstraint validated;
        validated.id = "material-validated";
        validated.label = "Every control inside its material's validated range";
        validated.quantity = "material.outsideValidated";
        validated.relation = opt::Relation::AtMost;
        validated.limit = 0.0;
        validated.category = opt::ConstraintCategory::Physical;
        caps_.requiredConstraints.push_back({validated, "a material state outside the range its model was validated over is not a realizable configuration"});
        caps_.limitations = {
            "candidates change only physical variables: material states on the device's declared capacitor bank, structural "
            "parameters within their bounds, couplings built or left out, the channels used; outputs, weights, transfer functions and programmed "
            "parameters are computed, never assigned",
            "electrode voltages are not a variable: no implemented mechanism gives a stiffness from a voltage (induced strain changes strain and "
            "prestress), so no programmable element is made of a voltage-driven region; electrode activation is the shunt connected or open",
            "resistive shunts are not offered: their frequency-dependent stiffness has no network for an operation (RES-PHC-063)",
            "orientation: the axial strips' axis (x or y); the implemented mechanisms are transversely isotropic in plane (d31 = d32), so the "
            "orientation changes the strips' length and width only; no continuous orientation field of an anisotropic material is modelled",
            "lumped networks only: the free-field and full-wave backends are not offered; the lumped mechanical network has no geometry, so its "
            "size is its moving mass",
            "the switch's own energy is the stated switchEnergy (not modelled); repeatability propagates the stated setting repeatability to first order",
            "an optimized configuration is a prediction of the model, not a validated device"};
        caps_.constants = {{"operatingFrequency", frequency_}};
        key_ = opt::contentKey(json{{"design", computing::toJson(reduced_)}, {"materials", w.toJson()}, {"configuration", config}});
        return Status::success();
    }

    void addVariable(opt::DesignVariable v)
    {
        if (v.binding.empty())
            v.binding = v.id;
        caps_.variables.push_back(std::move(v));
    }

    // Structural variables of the device (nodes and couplings), never a programmed parameter.
    void offerVariables(const computing::PhysicalComputingDesign& d, const fpcm::Workspace& w, const json& bounds)
    {
        std::set<std::string> programmedParams;
        for (const auto& e : device_.programmableElements)
            programmedParams.insert(e.target + "/" + e.parameter);
        auto structural = [&](const std::string& prefix, const std::string& id, const json& params, const computing::KindSpec* spec) {
            if (!spec)
                return;
            for (const computing::ParameterSpec& p : spec->parameters) {
                const std::string binding = prefix + "/" + id + "/" + p.name;
                if (programmedParams.contains(id + "/" + p.name))
                    continue;
                if (p.type == "boolean" && p.name == "flanged") {
                    opt::DesignVariable v;
                    v.id = binding;
                    v.label = id + " mouth flanged (in a baffle)";
                    v.kind = opt::VariableKind::Integer;
                    v.role = opt::VariableRole::Configuration;
                    v.lower = 0.0;
                    v.upper = 1.0;
                    v.initial = params.value(p.name, true) ? 1.0 : 0.0;
                    v.group = "boundary conditions";
                    addVariable(v);
                    continue;
                }
                if (p.type != "quantity")
                    continue;
                const double value = valueOf(params, p.name, 0.0);
                double lower = 0.5 * value, upper = 2.0 * value;
                if (bounds.contains(binding)) {
                    const json& b = bounds[binding];
                    if (!b.is_array() || b.size() != 2 || !b[0].is_number() || !b[1].is_number())
                        continue;
                    lower = b[0].get<double>();
                    upper = b[1].get<double>();
                } else if (!(value > 0.0)) {
                    continue;  // no value to scale a range from: offered only with stated bounds
                }
                if (!(upper > lower))
                    continue;
                opt::DesignVariable v;
                v.id = binding;
                v.label = id + " " + p.name;
                v.unit = p.unit == "1" ? "" : p.unit;
                v.kind = opt::VariableKind::Continuous;
                v.lower = lower;
                v.upper = upper;
                v.initial = std::clamp(value, lower, upper);
                const bool damping = p.name == "damping";
                v.role = damping || p.name == "mass" || p.name == "stiffness" ? opt::VariableRole::MaterialParameter
                         : p.name == "radius" || p.name.find("Radius") != std::string::npos ? opt::VariableRole::Radius
                                                                                              : opt::VariableRole::Dimension;
                v.group = damping ? "damping" : prefix == "node" ? "resonators" : "couplings";
                addVariable(v);
            }
        };
        for (const auto& n : device_.network.nodes)
            structural("node", n.id, computing::effectiveNodeParameters(device_, base_, n.id), computing::findKind(computing::CatalogSection::Node, n.kind));
        for (const auto& k : device_.network.couplings) {
            const computing::KindSpec* spec = computing::findKind(computing::CatalogSection::Coupling, k.kind);
            if (!spec || !spec->extra.value("physical", false))
                continue;
            structural("coupling", k.id, computing::effectiveCouplingParameters(device_, base_, k.id), spec);
            opt::DesignVariable v;
            v.id = "coupling/" + k.id + "/active";
            v.label = k.id + (k.to.empty() ? " (to the ground) attached" : " built");
            v.kind = opt::VariableKind::Integer;
            v.role = opt::VariableRole::Activation;
            v.lower = 0.0;
            v.upper = 1.0;
            v.initial = computing::couplingActive(base_, k.id) ? 1.0 : 0.0;
            v.group = k.to.empty() ? "boundary conditions" : "topology";
            addVariable(v);
        }
        // The channels in use, when the operation reads one input and one output.
        auto channelChoice = [&](const std::string& which, const std::vector<std::string>& ids, const std::vector<std::string>& active, size_t needed) {
            if (ids.size() < 2 || needed != 1)
                return;
            opt::DesignVariable v;
            v.id = "io/" + which;
            v.label = "The " + which + " channel";
            v.kind = opt::VariableKind::Categorical;
            v.role = opt::VariableRole::Layout;
            v.choices = ids;
            v.choiceLabels = ids;
            v.lower = 0.0;
            v.upper = double(ids.size() - 1);
            const auto it = active.empty() ? ids.begin() : std::find(ids.begin(), ids.end(), active.front());
            v.initial = it == ids.end() ? 0.0 : double(it - ids.begin());
            v.group = "input and output locations";
            addVariable(v);
        };
        std::vector<std::string> ins, outs;
        for (const auto& i : device_.network.inputs)
            ins.push_back(i.id);
        for (const auto& o : device_.network.outputs)
            outs.push_back(o.id);
        channelChoice("input", ins, base_.activeInputs, operation_.inputs.size());
        channelChoice("output", outs, base_.activeOutputs, operation_.outputs.size());
        // The material state of every cell of every programmable element, and the strips' orientation.
        shunts_.clear();
        for (const json& s : shuntConfig_)
            shunts_.push_back(s.get<std::string>());
        for (const auto& e : device_.programmableElements) {
            const fpcm::ProgrammableRegion* region = w.region(e.region);
            const fpcm::FieldResponsiveMaterial* m = region ? w.material(region->material) : nullptr;
            if (!m)
                continue;
            elementRegions_.insert(e.region);
            const bool takesShunt = std::any_of(m->controls.begin(), m->controls.end(), [](const fpcm::ControlInput& c) { return c.kind == "shunt-impedance"; });
            auto support = materialSupport(d, w, device_.identity.id, e.id);
            const bool bank = support && support.value().control == "shunt-capacitance";
            std::vector<int> cells = e.cells;
            if (cells.empty())
                for (int i = 0; i < region->cellCount(); ++i)
                    cells.push_back(i);
            for (int i = 0; i < region->cellCount(); ++i) {
                // The base's setting of the cell.
                const computing::MaterialStateSetting* s = nullptr;
                for (const auto& x : base_.materialStates)
                    if (x.region == e.region && (x.cells.empty() || std::find(x.cells.begin(), x.cells.end(), i) != x.cells.end()))
                        s = &x;
                if (!s || !s->snapshot.empty())
                    continue;
                baseCells_[cellKey(e.region, i)] = {s->shunt, s->controls, s->materialRevision};
            }
            for (int i : cells) {
                const auto baseCell = baseCells_.find(cellKey(e.region, i));
                if (baseCell == baseCells_.end()) {
                    notes_.push_back("cell " + std::to_string(i) + " of " + e.region + " is commanded by a state snapshot: its state is not varied");
                    continue;
                }
                OfferedCell oc{e.id, e.region, m->id, i};
                offered_[e.id + "/" + std::to_string(i)] = oc;
                const std::string prefix = "cell/" + e.id + "/" + std::to_string(i) + "/";
                if (takesShunt && !shunts_.empty()) {
                    opt::DesignVariable v;
                    v.id = prefix + "shunt";
                    v.label = e.id + " cell " + std::to_string(i) + " shunt";
                    v.kind = opt::VariableKind::Categorical;
                    v.role = opt::VariableRole::Configuration;
                    v.choices = shunts_;
                    v.choiceLabels = shunts_;
                    v.lower = 0.0;
                    v.upper = double(shunts_.size() - 1);
                    const std::string now = baseCell->second.shunt ? baseCell->second.shunt->kind : "open";
                    const auto it = std::find(shunts_.begin(), shunts_.end(), now);
                    v.initial = it == shunts_.end() ? 0.0 : double(it - shunts_.begin());
                    v.group = "material state";
                    addVariable(v);
                }
                if (takesShunt && bank) {
                    const MaterialSupport& b = support.value();
                    opt::DesignVariable v;
                    v.id = prefix + "capacitance";
                    v.label = e.id + " cell " + std::to_string(i) + " shunt capacitance";
                    v.unit = "F";
                    v.kind = opt::VariableKind::Continuous;
                    v.role = opt::VariableRole::MaterialParameter;
                    v.lower = b.minimum;
                    v.upper = b.maximum;
                    v.step = b.resolution;
                    const auto& sh = baseCell->second.shunt;
                    v.initial = b.quantize(sh && sh->kind == "capacitance" ? sh->capacitance : b.minimum);
                    v.group = "material state";
                    addVariable(v);
                } else if (takesShunt) {
                    notes_.push_back("the device declares no capacitor bank (a material-state support) on " + e.id +
                                     ": its cells' capacitances are not varied");
                }
            }
            if (region->length != region->width) {
                opt::DesignVariable v;
                v.id = "element/" + e.id + "/axis";
                v.label = e.id + " strips' axis";
                v.kind = opt::VariableKind::Categorical;
                v.role = opt::VariableRole::Orientation;
                v.choices = {"x", "y"};
                v.choiceLabels = {"along x", "along y"};
                v.lower = 0.0;
                v.upper = 1.0;
                v.initial = e.geometryParameters.value("axis", std::string("x")) == "y" ? 1.0 : 0.0;
                v.group = "orientation";
                addVariable(v);
            }
        }
    }

    void offerQuantities()
    {
        auto quantity = [&](std::string key, std::string label, std::string unit, std::string definition) {
            opt::QuantityInfo q;
            q.key = std::move(key);
            q.label = std::move(label);
            q.unit = std::move(unit);
            q.definition = std::move(definition);
            caps_.quantities.push_back(q);
        };
        quantity("accuracy.error", "Output accuracy (error against the reference)", "", accuracyDefinitions().at(operation_.kind));
        if (operation_.kind == "frequency-selective-filter") {
            quantity("filter.centerErrorHz", "Centre error", "Hz", "the response's peak frequency minus the operation's centre");
            quantity("filter.bandwidthErrorHz", "Bandwidth error", "Hz", "the response's -3 dB width minus the operation's bandwidth");
        }
        quantity("response.gain", "Gain at the operating frequency", "", "|H(f_op)| from the input to the output channel in use, in the output's unit per the input's");
        quantity("bandwidth.hz", "Frequency bandwidth", "Hz", "the width of the half-power (-3 dB) band around the largest response in f_op / 4 to 4 f_op");
        if (!noise_.empty())
            quantity("snr.db", "Signal-to-noise ratio", "dB",
                     "20 log10(A_in |H(f_op)| / sqrt(2) / sigma): the output's RMS over its sensor's noise (white noise and quantization 2 range / 2^bits / "
                     "sqrt(12), in quadrature); A_in = " + num(inputAmplitude_) + " in the input's unit");
        if (domain_ == "mechanical")
            quantity("size.mass", "Physical size (moving mass)", "kg",
                     "the nodes' masses, the pistons' and the programmed strips': the lumped network has no geometry, its mass is its size");
        else
            quantity("size.volume", "Physical size (cavity volume)", "m^3", "the sum of the cavities' volumes (necks and walls left out), as the benchmark's size");
        quantity("control.energy", "Electrical control energy", "J",
                 "the stated switch energy (" + num(switchEnergy_) + " J) per cell switched from the base configuration's state: a passive shunt "
                 "draws nothing from a supply, and the switch itself is not modelled");
        quantity("control.switchedCells", "Switched cells", "", "the cells whose shunt differs from the base configuration's");
        quantity("switching.time", "Switching time", "s",
                 "a shunt switches at once (quasi-static), then the network settles: ln(1 / tol) / sigma_min to the tolerance " + num(settlingTolerance_) +
                     " (sigma_min the slowest mode's decay rate, as the benchmark's settling)");
        if (sensitivity_)
            quantity("robustness.sensitivity", "Robustness (largest normalized sensitivity)", "",
                     "max over the network's parameters of |(dh / h) / (dp / p)| of the operation's headline h for a +1 % change of p");
        if (repeatability_ > 0.0)
            quantity("repeatability.spread", "Repeatability (relative deviation of the headline)", "",
                     "sqrt(sum_i ((h(c_i (1 + r)) - h) / h)^2) over the commanded continuous controls c_i, r = " + num(repeatability_) +
                         " the stated setting repeatability: the first-order relative standard deviation of the headline");
        quantity("manufacturing.components", "Components", "", "the nodes and the physical couplings built");
        quantity("manufacturing.connectedCells", "Connected cells", "", "programmable cells whose electrodes are connected (not open)");
        quantity("manufacturing.distinctParts", "Distinct shunt parts", "", "distinct shunts among the connected cells (each capacitance a part)");
        quantity("manufacturing.complexity", "Manufacturing complexity", "", "components + connected cells + distinct shunt parts (a count, no cost model)");
        quantity("readout.channels", "Readout complexity (channels read)", "", "the output channels in use: one sensor and one converter each");
        quantity("material.outsideValidated", "Controls outside the validated range", "", "controls whose value lies outside the material's validated range");
    }

    std::string designId_, baseKey_, resultId_, domain_, modelName_;
    computing::PhysicalComputingDesign reduced_;
    computing::PhysicalComputingDevice device_;
    computing::Configuration base_;
    computing::ComputationalOperation operation_;
    fpcm::Workspace workspace_;
    OperationRequest request_;
    bool programmed_ = false, sensitivity_ = false;
    double frequency_ = 0.0, topFrequency_ = 0.0, settlingTolerance_ = 1e-3, switchEnergy_ = 0.0, repeatability_ = 0.0, inputAmplitude_ = 1.0;
    json shuntConfig_ = json::array({"open", "short", "capacitance"});
    std::vector<std::string> shunts_;
    std::map<std::string, OfferedCell> offered_;
    std::map<std::string, CellSetting> baseCells_;
    std::set<std::string> elementRegions_;
    std::map<std::string, double> noise_;
    std::vector<std::string> notes_;
    opt::Capabilities caps_;
    std::string key_;

public:
    // The shunts a cell may take: the configuration's, never a resistive one (RES-PHC-063).
    Status setShunts(const json& config)
    {
        if (!config.contains("shunts"))
            return Status::success();
        const json& s = config["shunts"];
        if (!s.is_array())
            return Status::failure("shunts is a list of shunt kinds");
        for (const json& k : s) {
            if (!k.is_string())
                return Status::failure("shunts is a list of shunt kinds");
            const std::string kind = k.get<std::string>();
            const auto& kinds = computing::shuntKinds();
            if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end())
                return Status::failure("'" + kind + "' is not a shunt kind");
            if (kind == "resistance" || kind == "resistance-capacitance")
                return Status::failure("a resistive shunt is not offered: its frequency-dependent stiffness has no network for an operation (RES-PHC-063)");
        }
        shuntConfig_ = s;
        return Status::success();
    }

    friend Result<std::shared_ptr<const opt::DesignEvaluator>> makeAdapter(const computing::PhysicalComputingDesign&, const fpcm::Workspace&, const json&);
};

Result<std::shared_ptr<const opt::DesignEvaluator>> makeAdapter(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& w, const json& config)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    auto a = std::shared_ptr<InverseDesignAdapter>(new InverseDesignAdapter());
    if (Status s = a->setShunts(config.is_object() ? config : json::object()); !s)
        return R::failure(s.message());
    if (Status s = a->bind(design, w, config); !s)
        return R::failure(s.message());
    return R(std::static_pointer_cast<const opt::DesignEvaluator>(a));
}

// The design a configuration names, from a project's physical computing workspace.
Result<computing::PhysicalComputingDesign> designOfProject(const Project& project, const std::string& id)
{
    using R = Result<computing::PhysicalComputingDesign>;
    const json w = project.extensions.value(kExtension, json::object());
    const json designs = w.is_object() ? w.value("designs", json::array()) : json::array();
    for (const json& d : designs)
        if (id.empty() || d.value("id", std::string()) == id)
            return computing::designFromJson(d);
    return R::failure(id.empty() ? "the project holds no physical computing design" : "the project holds no physical computing design '" + id + "'");
}

}  // namespace

Result<std::shared_ptr<const opt::DesignEvaluator>> bindInverseDesign(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                                      const json& configuration)
{
    return makeAdapter(design, workspace, configuration);
}

Result<std::shared_ptr<const opt::DesignEvaluator>> bindInverseDesignAdapter(const json& snapshot, const json& configuration)
{
    using R = Result<std::shared_ptr<const opt::DesignEvaluator>>;
    auto loaded = deserializeProject(snapshot);
    if (!loaded)
        return R::failure("the design snapshot cannot be read: " + loaded.message());
    const Project& project = *loaded.value().project;
    auto design = designOfProject(project, configuration.is_object() ? configuration.value("design", std::string()) : std::string());
    if (!design)
        return R::failure(design.message());
    auto w = fpcm::workspaceOf(project);
    if (!w)
        return R::failure("the project's field-programmable materials cannot be read: " + w.message());
    return makeAdapter(design.value(), w.value(), configuration);
}

Result<computing::Configuration> inverseDesignConfiguration(const opt::DesignEvaluator& adapter, const std::map<std::string, double, std::less<>>& bindings,
                                                            const std::string& id, computing::PhysicalComputingDevice* device)
{
    const auto* a = dynamic_cast<const InverseDesignAdapter*>(&adapter);
    if (!a)
        return Result<computing::Configuration>::failure("the evaluator is not the inverse design's");
    computing::PhysicalComputingDevice d;
    auto c = a->candidate(bindings, id, d);
    if (c && device)
        *device = d;
    return c;
}

void registerInverseDesignOptimization(opt::AdapterRegistry& registry)
{
    registry.add(kInverseDesignAdapterId, "Physical computing: inverse design of a configuration for an operation", bindInverseDesignAdapter);
    // A starting point: the material state of the first programmable device of the project's first
    // design that realizes an operation of its task, for the least error against the operation's reference.
    registry.addTemplate(
        {"computing.inverse-design.material-state", "Physical computing: material states for an operation",
         "Search the shunts of a programmable device's cells (on its declared capacitor bank) for the configuration whose computed operation is "
         "closest to its digital reference; every candidate is computed from its material state, and states outside the material's validated "
         "range are rejected.",
         kInverseDesignAdapterId, [](const Project& project) -> Result<json> {
             using R = Result<json>;
             auto design = designOfProject(project, "");
             if (!design)
                 return R::failure(design.message());
             auto w = fpcm::workspaceOf(project);
             if (!w)
                 return R::failure(w.message());
             const computing::PhysicalComputingDesign& d = design.value();
             for (const auto& dev : d.devices) {
                 if (dev.programmableElements.empty())
                     continue;
                 const auto config = std::find_if(d.configurations.begin(), d.configurations.end(), [&](const auto& c) { return c.device == dev.identity.id; });
                 if (config == d.configurations.end())
                     continue;
                 for (const auto& op : d.task.operations) {
                     const json cfg = {{"design", d.identity.id}, {"configuration", config->identity.id}, {"operation", op.id}};
                     auto ev = makeAdapter(d, w.value(), cfg);
                     if (!ev)
                         continue;
                     opt::OptimizationProblem p;
                     p.id = "computing-inverse-design";
                     p.name = "Material states of " + dev.identity.id + " for " + op.id;
                     p.adapterId = kInverseDesignAdapterId;
                     p.adapterConfig = cfg;
                     p.modelId = dev.backend;
                     for (const auto& v : ev.value()->capabilities().variables)
                         if (v.group == "material state" && v.id.ends_with("/capacitance"))
                             p.space.variables.push_back(v);
                     if (p.space.variables.empty())
                         for (const auto& v : ev.value()->capabilities().variables)
                             if (v.group == "material state")
                                 p.space.variables.push_back(v);
                     if (p.space.variables.empty())
                         continue;
                     opt::Objective o;
                     o.id = "accuracy";
                     o.label = "Error against the reference";
                     o.quantity = "accuracy.error";
                     o.sense = opt::Sense::Minimize;
                     o.scale = op.precision.tolerance > 0.0 ? op.precision.tolerance : 0.05;
                     p.objectives = {o};
                     p.algorithm.algorithm = "differential-evolution";
                     p.algorithm.maxEvaluations = 150;
                     p.fillUnits(ev.value()->capabilities());
                     return R(opt::toJson(p));
                 }
             }
             return R::failure("the project's physical computing designs hold no programmable device with an operation inverse design can search for");
         }});
}

}  // namespace resonant::coupling
