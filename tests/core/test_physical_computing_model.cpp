// The physical computing data model (REQ-CHAT-20261128-143, RES-PHC-002..006, ADR-000259):
// classes and labels kept apart, a task independent of its device, units, references, content
// keys and revisions, strict versioned documents, and the catalog's statement of what runs.
#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "computing/PhysicalComputing.h"
#include "foundation/Dimensions.h"
#include "project/Project.h"
#include "services/Services.h"
#include "services/Session.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <regex>
#include <set>

using namespace resonant;
using namespace resonant::computing;
using nlohmann::json;

namespace {

PhysicalComputingDesign example()
{
    auto d = designFromJson(exampleDesignJson());
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

bool hasIssue(const std::vector<DesignIssue>& issues, const std::string& fragment)
{
    return std::any_of(issues.begin(), issues.end(), [&](const DesignIssue& i) { return (i.path + ": " + i.message).find(fragment) != std::string::npos; });
}

std::string listed(const std::vector<DesignIssue>& issues)
{
    std::string s;
    for (const auto& i : issues)
        s += i.path + ": " + i.message + "\n";
    return s;
}

}  // namespace

TEST(PhysicalComputingModel, TheFiveComputationClassesAndTheDataLabelsAreDistinctAndNamed)
{
    ASSERT_EQ(allComputationClasses().size(), 5u);
    std::set<std::string> ids, meanings;
    for (ComputationClass c : allComputationClasses()) {
        ids.insert(std::string(toString(c)));
        meanings.insert(std::string(meaningOf(c)));
        ASSERT_TRUE(computationClassFromString(toString(c)));
        EXPECT_EQ(*computationClassFromString(toString(c)), c);
    }
    EXPECT_EQ(ids, (std::set<std::string>{"physical", "simulated", "reduced-order", "digital", "hybrid"}));
    EXPECT_EQ(meanings.size(), 5u);
    // The laboratory's six labels (section 17) and the reference label.
    std::set<std::string> labels;
    for (DataLabel l : allDataLabels()) {
        labels.insert(std::string(toString(l)));
        EXPECT_EQ(*dataLabelFromString(toString(l)), l);
        EXPECT_FALSE(meaningOf(l).empty());
    }
    EXPECT_EQ(labels, (std::set<std::string>{"synthetic", "simulated", "imported-experimental", "live-experimental", "calibrated-model",
                                             "independently-validated", "reference"}));
    EXPECT_EQ(allLayers().size(), 11u);  // with the material layer (Prompt 37, RES-PHC-054)
    EXPECT_FALSE(computationClassFromString("analog"));
}

TEST(PhysicalComputingModel, AComputationRecordClaimsOnlyWhatItsClassAllows)
{
    ComputationRecord simulated;
    simulated.computation = ComputationClass::Simulated;
    simulated.label = DataLabel::Simulated;
    simulated.producedBy = "mechanical.lumped-network";
    EXPECT_TRUE(validate(simulated));

    ComputationRecord r = simulated;
    r.producedBy.clear();
    EXPECT_FALSE(validate(r)) << "a simulation names its solver";

    // A physical computation is a measured one, with the data named.
    r = simulated;
    r.computation = ComputationClass::Physical;
    EXPECT_FALSE(validate(r)) << "a simulated result is never a physical computation";
    r.label = DataLabel::ImportedExperimental;
    EXPECT_FALSE(validate(r)) << "the measured data must be named";
    r.datasets = {"run-17"};
    EXPECT_TRUE(validate(r));

    // A reduced-order model states what it omits.
    r = simulated;
    r.computation = ComputationClass::ReducedOrder;
    EXPECT_FALSE(validate(r));
    r.omittedEffects = {"higher cavity modes"};
    EXPECT_TRUE(validate(r));

    // A digital computation is a reference, never "simulated physics".
    r = simulated;
    r.computation = ComputationClass::Digital;
    EXPECT_FALSE(validate(r));
    r.label = DataLabel::Reference;
    EXPECT_TRUE(validate(r));

    // A hybrid states its split; a calibrated label rests on measurements.
    r = simulated;
    r.computation = ComputationClass::Hybrid;
    EXPECT_FALSE(validate(r));
    r.hybridSplit = "the network filters; a digital routine decodes the band energies";
    EXPECT_TRUE(validate(r));
    r = simulated;
    r.label = DataLabel::CalibratedModel;
    EXPECT_FALSE(validate(r));
    r.datasets = {"calibration-run"};
    EXPECT_TRUE(validate(r));

    // The record survives JSON, and an invalid one is refused when read.
    auto back = computationRecordFromJson(toJson(r));
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value(), r);
    json bad = toJson(simulated);
    bad["computation"] = "physical";
    EXPECT_FALSE(computationRecordFromJson(bad));
}

TEST(PhysicalComputingModel, ADesignRoundTripsThroughJsonAndItsNormalizedFormIsValid)
{
    const PhysicalComputingDesign d = example();
    EXPECT_TRUE(validateDesign(d).empty()) << listed(validateDesign(d));
    auto again = designFromJson(toJson(d));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value(), d);

    auto n = normalizeDesign(d);
    ASSERT_TRUE(n) << n.message();
    const PhysicalComputingDesign& nd = n.value();
    EXPECT_TRUE(validateDesign(nd).empty()) << listed(validateDesign(nd));
    // Every parameter is a quantity with its unit; written units were converted.
    const json& r1 = nd.devices[0].network.nodes[0].parameters;
    EXPECT_EQ(r1["mass"], (json{{"value", 0.1}, {"unit", "kg"}}));
    EXPECT_EQ(r1["stiffness"]["unit"], "N/m");
    const json& cavity = nd.devices[1].network.nodes[1].parameters;
    EXPECT_NEAR(cavity["volume"]["value"].get<double>(), 120e-6, 1e-18);  // 120 cm^3
    EXPECT_EQ(cavity["volume"]["unit"], "m^3");
    EXPECT_NEAR(nd.configurations[2].nodeParameters["r2"]["stiffness"]["value"].get<double>(), 45000.0, 1e-9);  // 45 kN/m
    const json& sensor = nd.readouts[0].sensors[0].parameters;
    EXPECT_NEAR(sensor["noiseRms"]["value"].get<double>(), 1e-7, 1e-20);  // 0.1 um, in the channel's unit (m)
    EXPECT_EQ(sensor["noiseRms"]["unit"], "m");
    EXPECT_EQ(nd.excitations[0].parameters["amplitudes"]["unit"], "N");  // the channels' quantity: force
    // The backend's model fidelity is filled in and is one of the metastructure classes.
    EXPECT_EQ(nd.devices[0].modelFidelity, "reduced-order model");
    EXPECT_EQ(nd.devices[0].network.nodes[0].domain, "mechanical");
    // Normalizing twice changes nothing.
    auto twice = normalizeDesign(nd);
    ASSERT_TRUE(twice);
    EXPECT_EQ(toJson(twice.value()), toJson(nd));
}

TEST(PhysicalComputingModel, TheTaskDoesNotDependOnTheDeviceAndADeviceServesSeveralOperations)
{
    const PhysicalComputingDesign d = example();
    // One operation, two devices: both declare encodings and realize a band filter.
    const auto select = realizability(d, "select");
    ASSERT_EQ(select.size(), 2u);
    EXPECT_TRUE(select[0].possible) << select[0].reasons.front();
    EXPECT_TRUE(select[1].possible);
    // One device, two operations.
    const auto combine = realizability(d, "combine");
    EXPECT_TRUE(combine[0].possible);
    // The Helmholtz pair has one driven opening: two inputs need multiplexing, which it declares
    // (frequency encoding), so it is possible.
    EXPECT_TRUE(combine[1].possible);
    // A device whose backend does not realize the operation says so.
    PhysicalComputingDesign other = d;
    other.task.operations.push_back({"gate", "", "threshold", {"x"}, {"y"}, json::object(), {}, {}});
    const auto gate = realizability(other, "gate");
    EXPECT_FALSE(gate[0].possible);
    EXPECT_NE(gate[0].reasons.front().find("does not realize threshold"), std::string::npos);
    // The task's operations carry no device: removing every device leaves the task valid.
    PhysicalComputingDesign bare;
    bare.identity.id = "bare";
    bare.task = d.task;
    EXPECT_TRUE(validateDesign(bare).empty()) << listed(validateDesign(bare));
}

TEST(PhysicalComputingModel, ParametersCarryUnitsAndAreConvertedOrRefused)
{
    const KindSpec* resonator = findKind(CatalogSection::Node, "mass-resonator");
    ASSERT_TRUE(resonator);
    auto ok = normalizeParameters(*resonator, {{"mass", {{"value", 250.0}, {"unit", "g"}}}, {"stiffness", 1000.0}}, "node");
    ASSERT_TRUE(ok) << ok.message();
    EXPECT_NEAR(ok.value()["mass"]["value"].get<double>(), 0.25, 1e-15);
    EXPECT_FALSE(normalizeParameters(*resonator, {{"mass", {{"value", 1.0}, {"unit", "Hz"}}}, {"stiffness", 1.0}}, "node"))
        << "a mass written in hertz is refused";
    EXPECT_FALSE(normalizeParameters(*resonator, {{"mass", 1.0}}, "node")) << "the stiffness is required";
    EXPECT_FALSE(normalizeParameters(*resonator, {{"mass", 1.0}, {"stiffness", 1.0}, {"stifness", 1.0}}, "node")) << "a misspelt name is refused";
    EXPECT_FALSE(normalizeParameters(*resonator, {{"mass", -1.0}, {"stiffness", 1.0}}, "node")) << "below the minimum";
    const KindSpec* filter = findKind(CatalogSection::Operation, "frequency-selective-filter");
    ASSERT_TRUE(filter);
    auto f = normalizeParameters(*filter, {{"filterType", "band-pass"}, {"centerFrequency", {{"value", 1.5}, {"unit", "kHz"}}}}, "op");
    ASSERT_TRUE(f);
    EXPECT_DOUBLE_EQ(f.value()["centerFrequency"]["value"].get<double>(), 1500.0);
    EXPECT_FALSE(normalizeParameters(*filter, {{"filterType", "comb"}, {"centerFrequency", 1.0}}, "op")) << "not one of the choices";
    // A unit of the context ("@channel") is resolved from the context, or only a plain number is accepted.
    const KindSpec* amplitude = findKind(CatalogSection::Encoding, "amplitude");
    ASSERT_TRUE(amplitude);
    auto withUnit = normalizeParameters(*amplitude, {{"referenceAmplitude", {{"value", 2.0}, {"unit", "kPa"}}}}, "enc", {{"@channel", "Pa"}});
    ASSERT_TRUE(withUnit) << withUnit.message();
    EXPECT_DOUBLE_EQ(withUnit.value()["referenceAmplitude"]["value"].get<double>(), 2000.0);
    EXPECT_FALSE(normalizeParameters(*amplitude, {{"referenceAmplitude", {{"value", 2.0}, {"unit", "kPa"}}}}, "enc"));
    EXPECT_FALSE(normalizeParameters(*amplitude, {{"referenceAmplitude", {{"value", 2.0}, {"unit", "N"}}}}, "enc", {{"@channel", "Pa"}}));
}

TEST(PhysicalComputingModel, EveryReferenceResolvesAndEveryEncodingIsOneTheDeviceDeclares)
{
    // Each mutation of the valid example gives exactly the issue it should.
    auto issuesOf = [](const std::function<void(json&)>& change) {
        json j = exampleDesignJson();
        change(j);
        auto d = designFromJson(j);
        EXPECT_TRUE(d) << d.message();
        return d ? validateDesign(d.value()) : std::vector<DesignIssue>{};
    };
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["devices"][0]["network"]["couplings"][0]["to"] = "r9"; }), "not a node of the device"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["devices"][0]["network"]["nodes"][1]["id"] = "r1"; }), "used twice"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) {
                             j["encodings"][0]["kind"] = "frequency";
                             j["encodings"][0]["channels"] = {"in2"};
                             j["encodings"][0]["parameters"] = {{"frequencies", {100.0, 120.0}}};
                         }),
                         "does not declare frequency encoding on the channel 'in2'"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["encodings"][0]["kind"] = "time"; j["encodings"][0]["parameters"] = {{"slotDuration", 0.01}, {"pulseDuration", 0.002}}; }),
                         "does not declare time encoding"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["encodings"][0]["parameters"]["referenceAmplitude"] = 50.0; }), "exceeds the device's maximum amplitude"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["encodings"][0]["parameters"]["carrierFrequency"] = 5000.0; }), "above the device's usable band"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["readouts"][0]["sensors"][0]["channel"] = "in1"; }), "not an output channel"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["calibrations"][0]["readout"] = "elsewhere"; }), "is not part of the design"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["calibrations"][0]["label"] = "reference"; }), "a calibration is made from"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["configurations"][1]["disabledCouplings"] = {"k99"}; }), "not a coupling of mech-pair"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["configurations"][2]["nodeParameters"]["r2"]["stiffness"] = {{"value", 1.0}, {"unit", "kg"}}; }),
                         "is not a unit of N/m"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["task"]["operations"][1]["inputs"] = {"a"}; }), "needs two or more inputs"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["task"]["operations"][0]["references"] = {"analytical", "experimental", "telepathic"}; }), "unknown reference"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["task"]["sequences"][0]["steps"][0]["bindings"] = {{{"input", "x"}, {"from", "y"}}}; }),
                         "not an output of an earlier step"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["uncertaintyModels"][0]["parameters"][0]["path"] = "node:r1.colour"; }), "is not a parameter of the design"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["references"][1]["method"] = "analytical"; j["references"][1]["operation"] = "select"; j["task"]["operations"][0]["kind"] = "correlation"; j["task"]["operations"][0]["inputs"] = {"x", "x"}; j["task"]["operations"][0]["parameters"] = json::object(); j["task"]["operations"][0]["references"] = json::array(); }),
                         "correlation has no analytical reference"));
    // A benchmark figure carries its source and is a power or an energy inside the boundary.
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["benchmarks"][0]["boundary"]["figures"] = {{"sensing", {{"value", 0.2}, {"unit", "W"}}}}; }),
                         "a number without its source is not counted"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["benchmarks"][0]["boundary"]["figures"] = {{"control", {{"value", 0.2}, {"unit", "W"}, {"source", "datasheet"}}}}; }),
                         "which the boundary does not include"));
    EXPECT_TRUE(issuesOf([](json& j) { j["benchmarks"][0]["boundary"]["figures"] = {{"sensing", {{"value", 0.2}, {"unit", "W"}, {"source", "datasheet"}}}}; }).empty());
    // Independent validation: one measurement cannot both calibrate and validate.
    const std::string sha(64, 'a');
    EXPECT_TRUE(hasIssue(issuesOf([&](json& j) {
                             j["validations"][0]["datasets"] = {{{"id", "fit"}, {"role", "calibration"}, {"label", "imported-experimental"}, {"sha256", sha}},
                                                                {{"id", "check"}, {"role", "validation"}, {"label", "imported-experimental"}, {"sha256", sha}}};
                         }),
                         "both to calibrate and to validate"));
    EXPECT_TRUE(hasIssue(issuesOf([](json& j) { j["validations"][0]["datasets"][0]["label"] = "imported-experimental"; }), "carries the SHA-256"));
}

TEST(PhysicalComputingModel, AGraphEdgeIsNotAWavePathUnlessThePhysicalModelMakesOne)
{
    json j = exampleDesignJson();
    // An acoustic neck between two masses: a relation of the graph, not an element of either domain.
    j["devices"][0]["network"]["couplings"].push_back(
        {{"id", "fake-neck"}, {"kind", "acoustic-neck"}, {"from", "r1"}, {"to", "r2"}, {"parameters", {{"radius", 0.01}, {"length", 0.02}}}});
    auto d = designFromJson(j);
    ASSERT_TRUE(d);
    const auto issues = validateDesign(d.value());
    EXPECT_TRUE(hasIssue(issues, "a graph edge does not make a physical path")) << listed(issues);
    // Abstract connectivity is accepted, and the catalog says no element is built from it.
    j = exampleDesignJson();
    j["devices"][0]["network"]["couplings"].push_back({{"id", "same-board"}, {"kind", "abstract"}, {"from", "r1"}, {"to", "r2"}});
    auto a = designFromJson(j);
    ASSERT_TRUE(a);
    EXPECT_TRUE(validateDesign(a.value()).empty()) << listed(validateDesign(a.value()));
    const KindSpec* abstract = findKind(CatalogSection::Coupling, "abstract");
    ASSERT_TRUE(abstract);
    EXPECT_FALSE(abstract->extra.value("physical", true));
    for (const KindSpec& b : kinds(CatalogSection::Backend))
        EXPECT_FALSE(b.extra.contains("couplings") && std::count(b.extra["couplings"].begin(), b.extra["couplings"].end(), "abstract"))
            << b.id << " would build an element from an abstract edge";
}

TEST(PhysicalComputingModel, ContentKeysIdentifyThePhysicalContentAndRevisionsAreChained)
{
    const PhysicalComputingDesign d = example();
    const Configuration& coupled = *d.configuration("coupled");
    const std::string key = contentKey(coupled);
    EXPECT_EQ(key.size(), 16u);
    // Who wrote it, when, and what it is called do not change the key.
    Configuration renamed = coupled;
    renamed.name = "another name";
    renamed.provenance.author = "someone else";
    renamed.provenance.created = "2026-01-01T00:00:00Z";
    EXPECT_EQ(contentKey(renamed), key);
    // A physical change does.
    Configuration changed = coupled;
    changed.couplingParameters["k12"] = {{"stiffness", 2500.0}};
    EXPECT_NE(contentKey(changed), key);
    // The configuration key includes its device: the same overrides on another device differ.
    PhysicalComputingDesign other = d;
    other.devices[0].network.nodes[0].parameters["damping"] = 0.6;
    EXPECT_NE(configurationKey(other, coupled), configurationKey(d, coupled));
    EXPECT_EQ(configurationKey(d, coupled), configurationKey(d, renamed));
    // Revisions: one higher, parented by the previous key; nothing changed or another id is refused.
    auto r = reviseConfiguration(coupled, changed);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().identity.revision, coupled.identity.revision + 1);
    EXPECT_EQ(r.value().identity.parentKey, key);
    EXPECT_FALSE(reviseConfiguration(coupled, renamed));
    Configuration moved = changed;
    moved.identity.id = "elsewhere";
    EXPECT_FALSE(reviseConfiguration(coupled, moved));
    auto dev = reviseDevice(d.devices[0], other.devices[0]);
    ASSERT_TRUE(dev);
    EXPECT_EQ(dev.value().identity.revision, 2);
    // The design key is reproducible: the same document gives the same key on every reading.
    EXPECT_EQ(contentKey(designFromJson(toJson(d)).value()), contentKey(d));
    // Effective parameters: the device's, with the configuration's values over them.
    const Configuration& detuned = *d.configuration("detuned");
    const json eff = effectiveNodeParameters(d.devices[0], detuned, "r2");
    EXPECT_EQ(eff["mass"], 0.1);
    EXPECT_EQ(eff["stiffness"]["value"], 45.0);  // as written; normalizeDesign converts it
    EXPECT_FALSE(couplingActive(*d.configuration("uncoupled"), "k12"));
    EXPECT_TRUE(couplingActive(coupled, "k12"));
}

TEST(PhysicalComputingModel, DocumentsAreVersionedAndReadStrictly)
{
    json j = exampleDesignJson();
    j["version"] = kDesignVersion + 1;
    auto later = designFromJson(j);
    ASSERT_FALSE(later);
    EXPECT_NE(later.message().find("version 2"), std::string::npos) << later.message();
    EXPECT_NE(later.message().find("later application"), std::string::npos);
    j = exampleDesignJson();
    j.erase("version");
    EXPECT_FALSE(designFromJson(j));
    j = exampleDesignJson();
    j["format"] = "resonant.adaptive";
    EXPECT_FALSE(designFromJson(j));
    // A misspelt field is refused with its place, never ignored.
    j = exampleDesignJson();
    j["devices"][0]["network"]["nodes"][0]["paramters"] = json::object();
    auto misspelt = designFromJson(j);
    ASSERT_FALSE(misspelt);
    EXPECT_NE(misspelt.message().find("devices[0].network.nodes[0]: unknown field 'paramters'"), std::string::npos) << misspelt.message();
    j = exampleDesignJson();
    j["devices"][0]["network"]["nodes"][0]["parameters"]["mass"] = {{"value", 0.1}, {"units", "kg"}};
    auto d = designFromJson(j);
    ASSERT_TRUE(d);  // parameters are checked by the validation, against the catalog
    EXPECT_TRUE(hasIssue(validateDesign(d.value()), "a quantity has a value and a unit, not 'units'"));
}

TEST(PhysicalComputingModel, TheCatalogStatesWhatRunsAndEveryUnitParses)
{
    const std::regex requestId("REQ-CHAT-[0-9]{8}-[0-9]{3}");
    std::set<std::string> operationIds, nodeIds, couplingIds, quantityIds;
    for (const auto& k : kinds(CatalogSection::Operation))
        operationIds.insert(k.id);
    for (const auto& k : kinds(CatalogSection::Node))
        nodeIds.insert(k.id);
    for (const auto& k : kinds(CatalogSection::Coupling))
        couplingIds.insert(k.id);
    for (const auto& k : kinds(CatalogSection::ChannelQuantity)) {
        quantityIds.insert(k.id);
        EXPECT_TRUE(parseUnit(k.extra.value("unit", std::string("?")))) << k.id;
    }
    for (CatalogSection s : allCatalogSections())
        for (const KindSpec& k : kinds(s)) {
            EXPECT_TRUE(k.status == "implemented" || k.status == "specified") << k.id;
            EXPECT_TRUE(std::regex_match(k.stage, requestId)) << k.id << ": " << k.stage;
            EXPECT_FALSE(k.description.empty()) << k.id;
            if (k.status == "implemented") {
                EXPECT_FALSE(k.reference.empty()) << k.id << " runs and names no independent reference";
            }
            for (const ParameterSpec& p : k.parameters) {
                // Placeholders ("@channel") are the context's unit; "dB" is a level ratio, not a dimension.
                if ((p.type == "quantity" || p.type == "list") && p.unit.rfind("@", 0) != 0 && p.unit != "dB") {
                    EXPECT_TRUE(parseUnit(p.unit)) << k.id << "." << p.name << ": " << p.unit;
                }
            }
        }
    // Each backend names only kinds of the catalog.
    for (const KindSpec& b : kinds(CatalogSection::Backend)) {
        for (const auto& o : b.extra.value("operations", json::array()))
            EXPECT_TRUE(operationIds.count(o.get<std::string>())) << b.id << ": " << o;
        for (const auto& n : b.extra.value("nodes", json::array()))
            EXPECT_TRUE(nodeIds.count(n.get<std::string>())) << b.id << ": " << n;
        for (const auto& c : b.extra.value("couplings", json::array()))
            EXPECT_TRUE(couplingIds.count(c.get<std::string>())) << b.id << ": " << c;
        for (const char* key : {"inputs", "outputs"})
            for (const auto& q : b.extra.value(key, json::array()))
                EXPECT_TRUE(quantityIds.count(q.get<std::string>())) << b.id << ": " << q;
        EXPECT_FALSE(b.extra.value("modelFidelity", std::string()).empty()) << b.id;
    }
    const json c = catalogJson();
    EXPECT_EQ(c["computationClasses"].size(), 5u);
    EXPECT_EQ(c["sections"].size(), allCatalogSections().size());
}

TEST(PhysicalComputingModel, TheExampleFillsEveryLayer)
{
    const json layers = layerMap(example());
    ASSERT_EQ(layers.size(), 11u);
    for (const json& l : layers)
        EXPECT_FALSE(l["objects"].empty()) << l["layer"];
    EXPECT_EQ(layers[3]["layer"], "material");
    EXPECT_EQ(layers[6]["layer"], "propagation");
    EXPECT_EQ(layers[6]["objects"][0], "computed by the backend's solver");
}

TEST(PhysicalComputingService, DescribesTheCatalogAndValidatesADesign)
{
    services::OwnedProjectHost host(Project::createNew("computing"));
    services::Session session(host);
    auto& svc = session.services().computing;
    auto catalog = svc.describe(services::CallContext{});
    ASSERT_TRUE(catalog);
    EXPECT_EQ(catalog.value()["designFormat"], kDesignFormat);
    EXPECT_EQ(catalog.value()["example"]["id"], "example-two-resonator-filter");

    auto valid = svc.validate(services::CallContext{}, exampleDesignJson());
    ASSERT_TRUE(valid);
    EXPECT_TRUE(valid.value()["valid"].get<bool>()) << valid.value()["issues"].dump();
    EXPECT_EQ(valid.value()["design"]["devices"][0]["modelFidelity"], "reduced-order model");
    EXPECT_EQ(valid.value()["keys"]["configurations"]["coupled"].get<std::string>().size(), 16u);
    EXPECT_EQ(valid.value()["layers"].size(), 11u);
    EXPECT_EQ(valid.value()["realizability"]["select"].size(), 2u);

    json broken = exampleDesignJson();
    broken["devices"][0]["network"]["couplings"][0]["to"] = "nowhere";
    auto invalid = svc.validate(services::CallContext{}, broken);
    ASSERT_TRUE(invalid);  // an invalid design is a result with its issues, not an error
    EXPECT_FALSE(invalid.value()["valid"].get<bool>());
    EXPECT_FALSE(invalid.value()["issues"].empty());
    EXPECT_FALSE(svc.validate(services::CallContext{}, json{{"format", "something else"}})) << "not a design at all is an error";
}
