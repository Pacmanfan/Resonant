// The material configuration of a physical computing design (Prompt 37, REQ-CHAT-20261128-163,
// RES-PHC-053..056): programmable elements bind network parameters to the cells of
// field-programmable regions and configurations state their material state; both are references
// to the project's field-programmable materials (never copies), checked against them, versioned
// by the material's revision; a transfer relationship is computed or measured, never written.
#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "computing/PhysicalComputing.h"
#include "coupling/ComputingBackends.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "project/Project.h"
#include "services/Services.h"
#include "services/Session.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <algorithm>

using namespace resonant;
using namespace resonant::computing;
using nlohmann::json;
using namespace programmable_computing_test;

namespace {

PhysicalComputingDesign read(const json& j)
{
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

bool has(const std::vector<DesignIssue>& issues, const std::string& fragment)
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

json& element(json& d) { return d["devices"].back()["programmableElements"][0]; }
json& setting(json& d, int configuration = 0) { return d["configurations"][d["configurations"].size() - 2 + configuration]["materialStates"][0]; }

}  // namespace

TEST(ProgrammableComputingModel, TheMaterialConfigurationIsAVersionedReferenceToTheProjectsMaterials)
{
    const fpcm::Workspace w = programmableMaterials();
    ASSERT_TRUE(w.validate().ok()) << w.validate().message();
    const PhysicalComputingDesign d = read(programmableDesign(w));
    const auto issues = validateDesign(d);
    ASSERT_TRUE(issues.empty()) << listed(issues);
    const auto report = checkMaterialReferences(d, w);
    EXPECT_TRUE(report.ok()) << listed(report.issues);
    EXPECT_TRUE(report.stale.empty()) << listed(report.stale);
    EXPECT_TRUE(hasMaterialConfiguration(d));
    EXPECT_FALSE(hasMaterialConfiguration(read(exampleDesignJson())));

    // Read strictly and written completely: the document round-trips.
    const json once = toJson(d);
    EXPECT_EQ(toJson(read(once)), once);
    EXPECT_EQ(once["devices"].back()["programmableElements"][0]["region"], "strips");
    EXPECT_EQ(once["configurations"].back()["materialStates"][0]["shunt"]["kind"], "short");

    // The material state is part of what a result depends on: the two configurations differ only
    // in their shunts and have different keys; the element's binding is part of the device's key.
    auto n = normalizeDesign(d);
    ASSERT_TRUE(n) << n.message();
    const auto& cfgs = n.value().configurations;
    EXPECT_NE(configurationKey(n.value(), cfgs[cfgs.size() - 2]), configurationKey(n.value(), cfgs.back()));
    PhysicalComputingDevice moved = n.value().devices.back();
    const std::string before = contentKey(moved);
    moved.programmableElements[0].cells = {0};
    EXPECT_NE(contentKey(moved), before);

    // The material layer of the architecture lists the elements and the settings.
    const json layers = layerMap(n.value());
    ASSERT_EQ(layers.size(), allLayers().size());
    const auto material = std::find_if(layers.begin(), layers.end(), [](const json& l) { return l["layer"] == "material"; });
    ASSERT_NE(material, layers.end());
    EXPECT_NE(std::find((*material)["objects"].begin(), (*material)["objects"].end(), "mech-programmable/k12-strips"), (*material)["objects"].end());
    EXPECT_NE(std::find((*material)["objects"].begin(), (*material)["objects"].end(), "prog-short/strips"), (*material)["objects"].end());
    EXPECT_EQ(layerMap(read(exampleDesignJson()))[3]["objects"][0], "fixed: no device has programmable elements");

    // The catalog names the geometry, the property it needs and the stage that executes it.
    const KindSpec* strip = findKind(CatalogSection::ProgrammableGeometry, "axial-strip");
    ASSERT_NE(strip, nullptr);
    EXPECT_EQ(strip->extra["property"], "mechanical.stiffness");
    EXPECT_EQ(catalogJson()["sections"]["programmableGeometries"].size(), kinds(CatalogSection::ProgrammableGeometry).size());
}

TEST(ProgrammableComputingModel, ADesignIsRefusedWhatItsMaterialsCannotDo)
{
    const fpcm::Workspace w = programmableMaterials();
    const json base = programmableDesign(w);
    auto selfIssues = [](const json& j) { return validateDesign(read(j)); };
    auto refIssues = [&](const json& j) { return checkMaterialReferences(read(j), w).issues; };

    // The programmed parameter is computed: neither the device nor a configuration states it.
    json d = base;
    d["devices"].back()["network"]["couplings"][0]["parameters"] = {{"stiffness", 1.0e4}};
    EXPECT_TRUE(has(selfIssues(d), "computed from the material state: the device does not state it")) << listed(selfIssues(d));
    d = base;
    d["configurations"].back()["couplingParameters"] = {{"k12", {{"stiffness", 1.0e4}}}};
    EXPECT_TRUE(has(selfIssues(d), "a configuration does not set it")) << listed(selfIssues(d));
    // A geometry determines only its targets' parameters; a parameter is determined once.
    d = base;
    element(d)["target"] = "m1";
    element(d)["parameter"] = "mass";
    EXPECT_TRUE(has(selfIssues(d), "does not determine the mass of a mass-resonator")) << listed(selfIssues(d));
    d = base;
    const json copy = element(d);
    d["devices"].back()["programmableElements"].push_back(copy);
    d["devices"].back()["programmableElements"][1]["id"] = "again";
    EXPECT_TRUE(has(selfIssues(d), "determined by two programmable elements")) << listed(selfIssues(d));
    d = base;
    element(d)["geometry"] = "wishful";
    EXPECT_TRUE(has(selfIssues(d), "unknown programmable geometry 'wishful'"));

    // Every configuration states the whole material state: a configuration without one, overlapping
    // settings, a setting that is both a snapshot and controls, an incomplete shunt.
    d = base;
    d["configurations"].back().erase("materialStates");
    EXPECT_TRUE(has(selfIssues(d), "states no material state of the region 'strips'")) << listed(selfIssues(d));
    d = base;
    const json twice = setting(d, 1);
    d["configurations"].back()["materialStates"].push_back(twice);
    EXPECT_TRUE(has(selfIssues(d), "has two settings in one configuration"));
    d = base;
    setting(d)["snapshot"] = "commanded-1";
    EXPECT_TRUE(has(selfIssues(d), "not both"));
    d = base;
    setting(d)["shunt"] = {{"kind", "capacitance"}};
    EXPECT_TRUE(has(selfIssues(d), "states a positive capacitance"));
    d = base;
    setting(d)["cells"] = {0};
    EXPECT_TRUE(selfIssues(d).empty()) << listed(selfIssues(d));  // the cell count is the workspace's
    EXPECT_TRUE(has(refIssues(d), "no material state of cell 1 of 'strips'")) << listed(refIssues(d));

    // Against the workspace: the region and its cells exist, the mechanism is implemented and
    // changes the property the geometry needs.
    d = base;
    element(d)["region"] = "nowhere";
    setting(d)["region"] = "nowhere";
    setting(d, 1)["region"] = "nowhere";
    EXPECT_TRUE(has(refIssues(d), "'nowhere' is not in the project's field-programmable materials"));
    d = base;
    element(d)["cells"] = {0, 5};
    EXPECT_TRUE(has(refIssues(d), "has 2 cells: there is no cell 5")) << listed(refIssues(d));
    d = base;
    element(d)["region"] = "film";
    element(d)["materialRevision"] = revisionOf(w, "elastomer");
    EXPECT_TRUE(has(refIssues(d), "electroactive.dielectric-elastomer of elastomer is an interface, not implemented")) << listed(refIssues(d));
    d = base;
    element(d)["region"] = "actuator";
    element(d)["materialRevision"] = revisionOf(w, "pzt-driven");
    for (int c : {0, 1})
        setting(d, c) = {{"region", "actuator"}, {"controls", {{"v-drive", 50.0}}}, {"materialRevision", revisionOf(w, "pzt-driven")}};
    EXPECT_TRUE(has(refIssues(d), "piezoelectric.induced-strain does not change mechanical.stiffness")) << listed(refIssues(d));
    // A shunt only where the material takes one; channels of the region within their range and the
    // material's hard limit; a value outside the validated range is reported with its class.
    setting(d)["shunt"] = {{"kind", "short"}};
    EXPECT_TRUE(has(refIssues(d), "pzt-driven takes no shunt"));
    setting(d).erase("shunt");
    setting(d)["controls"]["v-drive"] = 350.0;
    EXPECT_TRUE(has(refIssues(d), "outside the channel's range"));
    setting(d)["controls"]["v-drive"] = 150.0;
    const auto report = checkMaterialReferences(read(d), w);
    EXPECT_TRUE(has(report.warnings, "documented but unvalidated")) << listed(report.warnings);
    setting(d)["controls"] = {{"v-missing", 1.0}};
    EXPECT_TRUE(has(refIssues(d), "'v-missing' is not a control channel"));
    // The revision is recorded.
    d = base;
    element(d).erase("materialRevision");
    EXPECT_TRUE(has(refIssues(d), "records the revision of the material pzt-shunted"));
}

TEST(ProgrammableComputingModel, AChangedMaterialMakesTheMaterialConfigurationStale)
{
    fpcm::Workspace w = programmableMaterials();
    const PhysicalComputingDesign d = read(programmableDesign(w));
    ASSERT_TRUE(checkMaterialReferences(d, w).stale.empty());
    w.materials[0].parameters["d31"] = {-1.9e-10, "C/N", "illustrative", "a changed constant", std::nullopt, {}};
    const auto report = checkMaterialReferences(d, w);
    EXPECT_TRUE(report.ok()) << listed(report.issues);  // reported, not refused: the design is recomputed
    EXPECT_EQ(report.stale.size(), 3u) << listed(report.stale);  // the element and the two settings
    EXPECT_TRUE(has(report.stale, "recompute before using it"));
}

TEST(ProgrammableComputingModel, ATransferRelationshipIsComputedOrMeasuredNeverWritten)
{
    TransferRelationship t;
    t.device = "mech-programmable";
    t.configuration = "prog-open";
    t.configurationKey = "0123456789abcdef";
    t.input = "f1";
    t.output = "x2";
    t.unit = "m/N";
    t.frequenciesHz = {50.0, 100.0, 150.0};
    t.values = {{1e-5, 0.0}, {2e-4, -1e-4}, {-3e-6, 1e-7}};
    t.record.computation = ComputationClass::Simulated;
    t.record.label = DataLabel::Simulated;
    t.record.producedBy = "mechanical.lumped-network";
    t.record.configurationKey = t.configurationKey;
    ASSERT_TRUE(validate(t).ok()) << validate(t).message();
    auto again = transferRelationshipFromJson(toJson(t));
    ASSERT_TRUE(again) << again.message();
    EXPECT_EQ(again.value(), t);

    TransferRelationship bad = t;
    bad.record.label = DataLabel::ImportedExperimental;  // a computed one is never labelled measured
    EXPECT_FALSE(validate(bad).ok());
    bad = t;
    bad.record.computation = ComputationClass::Digital;
    bad.record.label = DataLabel::Reference;
    EXPECT_FALSE(validate(bad).ok());
    bad = t;
    bad.frequenciesHz = {50.0, 40.0, 150.0};
    EXPECT_FALSE(validate(bad).ok());
    bad = t;
    bad.values.pop_back();
    EXPECT_FALSE(validate(bad).ok());
    bad = t;
    bad.record.configurationKey = "fedcba9876543210";
    EXPECT_FALSE(validate(bad).ok());
    // Measured: a physical computation names its datasets.
    TransferRelationship measured = t;
    measured.record.computation = ComputationClass::Physical;
    measured.record.label = DataLabel::ImportedExperimental;
    EXPECT_FALSE(validate(measured).ok());
    measured.record.datasets = {"dataset-1"};
    EXPECT_TRUE(validate(measured).ok()) << validate(measured).message();
}

TEST(ProgrammableComputingModel, NoBackendComputesAProgrammedDeviceExceptThroughItsMaterialState)
{
    const fpcm::Workspace w = programmableMaterials();
    const PhysicalComputingDesign d = read(programmableDesign(w));
    const KindSpec* strip = findKind(CatalogSection::ProgrammableGeometry, "axial-strip");
    ASSERT_NE(strip, nullptr);
    EXPECT_EQ(strip->status, "implemented");
    EXPECT_EQ(strip->stage, "REQ-CHAT-20261128-165");
    auto model = coupling::buildComputingModel(d, "prog-open");
    ASSERT_FALSE(model);
    EXPECT_NE(model.message().find("REQ-CHAT-20261128-165"), std::string::npos) << model.message();
    // The fixed devices of the same design still run.
    EXPECT_TRUE(coupling::buildComputingModel(d, "coupled")) << coupling::buildComputingModel(d, "coupled").message();
}

TEST(ProgrammableComputingModel, TheServiceChecksADesignAgainstTheProjectsMaterials)
{
    fpcm::Workspace w = programmableMaterials();
    auto project = Project::createNew("programmable-computing");
    fpcm::storeWorkspace(*project, w);
    services::OwnedProjectHost host(std::move(project));
    services::Session session(host);
    auto& svc = session.services().computing;
    const json design = programmableDesign(w);

    auto valid = svc.validate(services::CallContext{}, design);
    ASSERT_TRUE(valid);
    EXPECT_TRUE(valid.value()["valid"].get<bool>()) << valid.value()["issues"].dump();
    EXPECT_TRUE(valid.value()["stale"].empty());
    EXPECT_EQ(valid.value()["layers"][3]["layer"], "material");
    ASSERT_TRUE(svc.setDesign(services::CallContext{}, design));

    // Refused when the project does not have the materials it refers to.
    services::OwnedProjectHost empty(Project::createNew("no-materials"));
    services::Session other(empty);
    auto refused = other.services().computing.validate(services::CallContext{}, design);
    ASSERT_TRUE(refused);
    EXPECT_FALSE(refused.value()["valid"].get<bool>());
    EXPECT_NE(refused.value()["issues"].dump().find("is not in the project's field-programmable materials"), std::string::npos);
    EXPECT_FALSE(other.services().computing.setDesign(services::CallContext{}, design));
}
