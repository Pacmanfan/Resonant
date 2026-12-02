// Physical information processing: the classes, labels and layers, quantities, and the
// computation record (REQ-CHAT-20261128-143, RES-PHC-002..004, ADR-000259).
#include "computing/PhysicalComputing.h"

#include "foundation/Dimensions.h"

#include <algorithm>
#include <cmath>

namespace resonant::computing {

using nlohmann::json;

namespace {

template <typename E>
struct Named {
    E value;
    const char* id;
    const char* meaning;
};

const std::vector<Named<ComputationClass>>& classTable()
{
    static const std::vector<Named<ComputationClass>> t = {
        {ComputationClass::Physical, "physical",
         "an actual physical system performed the operation and its output was measured; claimed only with the measured data named"},
        {ComputationClass::Simulated, "simulated",
         "a numerical simulation of the physical system by a solver of the application performed the operation; no hardware was involved"},
        {ComputationClass::ReducedOrder, "reduced-order",
         "a reduced-order or analytical model of the physical system performed the operation; it states the physical effects it omits"},
        {ComputationClass::Digital, "digital",
         "conventional digital computation of the operation itself (a reference or an emulation); it predicts, it does not perform, a physical computation"},
        {ComputationClass::Hybrid, "hybrid",
         "physical dynamics (measured or simulated) perform part of the operation and digital computation the rest; the split is stated"},
    };
    return t;
}

const std::vector<Named<DataLabel>>& labelTable()
{
    static const std::vector<Named<DataLabel>> t = {
        {DataLabel::Synthetic, "synthetic", "generated data (a test signal, a synthetic data set): neither computed physics nor a measurement"},
        {DataLabel::Simulated, "simulated", "computed by a solver or model of the application"},
        {DataLabel::ImportedExperimental, "imported-experimental",
         "measured outside the application and read from a file whose original bytes are kept with their SHA-256"},
        {DataLabel::LiveExperimental, "live-experimental", "acquired by an instrument connected to the application in this session"},
        {DataLabel::CalibratedModel, "calibrated-model", "a model result after calibration of its parameters against measured data"},
        {DataLabel::IndependentlyValidated, "independently-validated",
         "a model result compared with measurements that were not used to calibrate it"},
        {DataLabel::Reference, "reference", "computed by a digital reference implementation of the operation"},
    };
    return t;
}

const std::vector<Named<Layer>>& layerTable()
{
    static const std::vector<Named<Layer>> t = {
        {Layer::Representation, "representation", "information representation: what the information is, its range, unit and resolution"},
        {Layer::Operation, "operation", "computational operation specification: the task, independent of any device"},
        {Layer::Network, "network", "physical network architecture: physical components, their couplings, input and output channels"},
        {Layer::Material, "material",
         "material and structural configuration: network parameters bound to field-programmable material regions, and the material state each "
         "configuration commands (referenced, never copied)"},
        {Layer::Model, "model", "physical model and simulation: the backend that turns a configuration into a solver's model"},
        {Layer::Encoding, "encoding", "excitation and input encoding: how information becomes a physical excitation"},
        {Layer::Propagation, "propagation", "wave propagation and interaction: computed by the backend's solver, never by this model"},
        {Layer::Readout, "readout", "physical readout and output decoding: sensors, sampling, decoding"},
        {Layer::Calibration, "calibration", "calibration and error characterization: calibration profiles, noise and uncertainty models"},
        {Layer::Reference, "reference", "digital reference computation: what the operation should give, computed conventionally"},
        {Layer::Evaluation, "evaluation", "comparative evaluation and validation: benchmarks, validation records, computation records"},
    };
    return t;
}

template <typename E>
std::string_view idOf(const std::vector<Named<E>>& table, E value)
{
    for (const auto& n : table)
        if (n.value == value)
            return n.id;
    return "";
}
template <typename E>
std::string_view meaningIn(const std::vector<Named<E>>& table, E value)
{
    for (const auto& n : table)
        if (n.value == value)
            return n.meaning;
    return "";
}
template <typename E>
std::optional<E> fromId(const std::vector<Named<E>>& table, std::string_view text)
{
    for (const auto& n : table)
        if (text == n.id)
            return n.value;
    return std::nullopt;
}
template <typename E>
std::vector<E> valuesOf(const std::vector<Named<E>>& table)
{
    std::vector<E> out;
    for (const auto& n : table)
        out.push_back(n.value);
    return out;
}

}  // namespace

std::string_view toString(ComputationClass value) { return idOf(classTable(), value); }
std::string_view toString(DataLabel value) { return idOf(labelTable(), value); }
std::string_view toString(Layer value) { return idOf(layerTable(), value); }
std::optional<ComputationClass> computationClassFromString(std::string_view text) { return fromId(classTable(), text); }
std::optional<DataLabel> dataLabelFromString(std::string_view text) { return fromId(labelTable(), text); }
std::optional<Layer> layerFromString(std::string_view text) { return fromId(layerTable(), text); }
const std::vector<ComputationClass>& allComputationClasses()
{
    static const std::vector<ComputationClass> v = valuesOf(classTable());
    return v;
}
const std::vector<DataLabel>& allDataLabels()
{
    static const std::vector<DataLabel> v = valuesOf(labelTable());
    return v;
}
const std::vector<Layer>& allLayers()
{
    static const std::vector<Layer> v = valuesOf(layerTable());
    return v;
}
std::string_view meaningOf(ComputationClass value) { return meaningIn(classTable(), value); }
std::string_view meaningOf(DataLabel value) { return meaningIn(labelTable(), value); }
std::string_view meaningOf(Layer value) { return meaningIn(layerTable(), value); }

Result<double> Quantity::si() const
{
    auto u = parseUnit(unit.empty() ? "1" : unit);
    if (!u)
        return Result<double>::failure("the unit '" + unit + "' is not understood: " + u.message());
    return value * u.value().factor;
}

namespace {
template <typename T>
const T* byId(const std::vector<T>& items, std::string_view id)
{
    for (const T& t : items)
        if (t.identity.id == id)
            return &t;
    return nullptr;
}
}  // namespace

const std::vector<std::string>& shuntKinds()
{
    static const std::vector<std::string> v = {"open", "short", "capacitance", "resistance", "resistance-capacitance"};
    return v;
}

const PhysicalComputingDevice* PhysicalComputingDesign::device(std::string_view id) const { return byId(devices, id); }
const Configuration* PhysicalComputingDesign::configuration(std::string_view id) const { return byId(configurations, id); }
const ComputationalOperation* PhysicalComputingDesign::operation(std::string_view id) const
{
    for (const auto& o : task.operations)
        if (o.id == id)
            return &o;
    return nullptr;
}
const InformationRepresentation* PhysicalComputingDesign::representation(std::string_view id) const
{
    for (const auto& r : task.representations)
        if (r.id == id)
            return &r;
    return nullptr;
}

// --- the computation record ------------------------------------------------------------------

Status validate(const ComputationRecord& r)
{
    const bool measured = r.label == DataLabel::ImportedExperimental || r.label == DataLabel::LiveExperimental;
    switch (r.computation) {
    case ComputationClass::Physical:
        if (!measured)
            return Status::failure("a physical computation is a measured one: its label must be imported-experimental or live-experimental, not " +
                                   std::string(toString(r.label)));
        if (r.datasets.empty())
            return Status::failure("a physical computation names the measured data it rests on (datasets)");
        break;
    case ComputationClass::Simulated:
        if (r.label != DataLabel::Simulated && r.label != DataLabel::CalibratedModel && r.label != DataLabel::IndependentlyValidated)
            return Status::failure("a simulated computation is labelled simulated (or calibrated-model / independently-validated), not " +
                                   std::string(toString(r.label)));
        if (r.producedBy.empty())
            return Status::failure("a simulated computation names the solver that computed it (producedBy)");
        break;
    case ComputationClass::ReducedOrder:
        if (r.label != DataLabel::Simulated && r.label != DataLabel::CalibratedModel && r.label != DataLabel::IndependentlyValidated)
            return Status::failure("a reduced-order computation is a model result, labelled simulated (or calibrated-model / independently-validated), not " +
                                   std::string(toString(r.label)));
        if (r.producedBy.empty())
            return Status::failure("a reduced-order computation names the model that computed it (producedBy)");
        if (r.omittedEffects.empty())
            return Status::failure("a reduced-order or analytical model states the physical effects it omits (omittedEffects)");
        break;
    case ComputationClass::Digital:
        if (r.label != DataLabel::Reference && r.label != DataLabel::Synthetic)
            return Status::failure("a digital computation is a reference (or synthetic data), never labelled " + std::string(toString(r.label)));
        if (r.producedBy.empty())
            return Status::failure("a digital computation names its implementation (producedBy)");
        break;
    case ComputationClass::Hybrid:
        if (r.hybridSplit.empty())
            return Status::failure("a hybrid computation states which part is physical and which digital (hybridSplit)");
        if (r.label == DataLabel::Reference || r.label == DataLabel::Synthetic)
            return Status::failure("a hybrid computation's physical part is simulated or measured: the label " + std::string(toString(r.label)) +
                                   " does not apply");
        if (measured && r.datasets.empty())
            return Status::failure("a hybrid computation with a measured physical part names the measured data (datasets)");
        break;
    }
    if ((r.label == DataLabel::CalibratedModel || r.label == DataLabel::IndependentlyValidated) && r.datasets.empty())
        return Status::failure("the label " + std::string(toString(r.label)) + " needs the measured data it rests on (datasets)");
    return Status::success();
}

json toJson(const ComputationRecord& r)
{
    return {{"format", kRecordFormat},
            {"computation", toString(r.computation)},
            {"computationMeaning", meaningOf(r.computation)},
            {"label", toString(r.label)},
            {"labelMeaning", meaningOf(r.label)},
            {"producedBy", r.producedBy},
            {"producedByVersion", r.producedByVersion},
            {"modelFidelity", r.modelFidelity},
            {"designKey", r.designKey},
            {"configurationKey", r.configurationKey},
            {"assumptions", r.assumptions},
            {"omittedEffects", r.omittedEffects},
            {"hybridSplit", r.hybridSplit},
            {"datasets", r.datasets}};
}

Result<ComputationRecord> computationRecordFromJson(const json& v)
{
    using R = Result<ComputationRecord>;
    if (!v.is_object())
        return R::failure("a computation record is an object");
    ComputationRecord r;
    auto c = computationClassFromString(v.value("computation", std::string()));
    if (!c)
        return R::failure("unknown computation class '" + v.value("computation", std::string()) + "'");
    auto l = dataLabelFromString(v.value("label", std::string()));
    if (!l)
        return R::failure("unknown data label '" + v.value("label", std::string()) + "'");
    r.computation = *c;
    r.label = *l;
    try {
        r.producedBy = v.value("producedBy", std::string());
        r.producedByVersion = v.value("producedByVersion", std::string());
        r.modelFidelity = v.value("modelFidelity", std::string());
        r.designKey = v.value("designKey", std::string());
        r.configurationKey = v.value("configurationKey", std::string());
        r.assumptions = v.value("assumptions", std::vector<std::string>());
        r.omittedEffects = v.value("omittedEffects", std::vector<std::string>());
        r.hybridSplit = v.value("hybridSplit", std::string());
        r.datasets = v.value("datasets", std::vector<std::string>());
    } catch (const std::exception& e) {
        return R::failure(std::string("the computation record is malformed: ") + e.what());
    }
    if (Status s = validate(r); !s)
        return R::failure(s.message());
    return r;
}

// --- the transfer relationship ---------------------------------------------------------------

Status validate(const TransferRelationship& t)
{
    if (t.device.empty() || t.configuration.empty() || t.input.empty() || t.output.empty())
        return Status::failure("a transfer relationship names its device, configuration, input and output channels");
    if (t.frequenciesHz.empty() || t.frequenciesHz.size() != t.values.size())
        return Status::failure("a transfer relationship has one value per frequency (" + std::to_string(t.frequenciesHz.size()) + " frequencies, " +
                               std::to_string(t.values.size()) + " values)");
    for (size_t i = 0; i < t.frequenciesHz.size(); ++i) {
        if (!(t.frequenciesHz[i] > 0.0) || !std::isfinite(t.frequenciesHz[i]))
            return Status::failure("a transfer relationship's frequencies are positive and finite");
        if (i > 0 && !(t.frequenciesHz[i] > t.frequenciesHz[i - 1]))
            return Status::failure("a transfer relationship's frequencies increase");
        if (!std::isfinite(t.values[i].real()) || !std::isfinite(t.values[i].imag()))
            return Status::failure("a transfer relationship's values are finite");
    }
    if (!t.configurationKey.empty() && !t.record.configurationKey.empty() && t.configurationKey != t.record.configurationKey)
        return Status::failure("the transfer relationship's configuration key differs from its record's");
    if (Status s = validate(t.record); !s)
        return s;
    if (t.record.computation == ComputationClass::Digital)
        return Status::failure("a transfer relationship is physical: computed by a model of the device or measured, never by a digital reference");
    return Status::success();
}

json toJson(const TransferRelationship& t)
{
    json re = json::array(), im = json::array();
    for (const auto& v : t.values) {
        re.push_back(v.real());
        im.push_back(v.imag());
    }
    return {{"format", kTransferFormat},
            {"device", t.device},
            {"configuration", t.configuration},
            {"configurationKey", t.configurationKey},
            {"input", t.input},
            {"output", t.output},
            {"unit", t.unit},
            {"frequenciesHz", t.frequenciesHz},
            {"real", re},
            {"imaginary", im},
            {"record", toJson(t.record)}};
}

Result<TransferRelationship> transferRelationshipFromJson(const json& v)
{
    using R = Result<TransferRelationship>;
    if (!v.is_object() || v.value("format", std::string()) != kTransferFormat)
        return R::failure(std::string("a transfer relationship is an object of the format ") + kTransferFormat);
    TransferRelationship t;
    try {
        t.device = v.value("device", std::string());
        t.configuration = v.value("configuration", std::string());
        t.configurationKey = v.value("configurationKey", std::string());
        t.input = v.value("input", std::string());
        t.output = v.value("output", std::string());
        t.unit = v.value("unit", std::string());
        t.frequenciesHz = v.value("frequenciesHz", std::vector<double>());
        const auto re = v.value("real", std::vector<double>());
        const auto im = v.value("imaginary", std::vector<double>());
        if (re.size() != im.size())
            return R::failure("a transfer relationship has as many imaginary parts as real ones");
        for (size_t i = 0; i < re.size(); ++i)
            t.values.emplace_back(re[i], im[i]);
    } catch (const std::exception& e) {
        return R::failure(std::string("the transfer relationship is malformed: ") + e.what());
    }
    auto record = computationRecordFromJson(v.value("record", json()));
    if (!record)
        return R::failure("the transfer relationship's record: " + record.message());
    t.record = record.take();
    if (Status s = validate(t); !s)
        return R::failure(s.message());
    return t;
}

}  // namespace resonant::computing
