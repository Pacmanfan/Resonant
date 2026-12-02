// MatterService (RES-FAM-019): architectures set (validated), duplicated as
// alternatives, compared side by side, deleted - each one undo step - analyses,
// checks, exploration, manufacturability and pathways that change nothing, a
// stack added to the coupled engine, manufacturing records, reports and layer
// tables, and the permissions.
#include "LaboratoryFixture.h"

#include "matter/MatterArchitecture.h"

#include <gtest/gtest.h>

#include <fstream>

using namespace laboratory_test;

TEST(MatterServices, ArchitecturesAreSetValidatedDuplicatedAndUndone)
{
    Fixture f("b-energy-converter.resonant", "matter");
    auto list = f.s.matter.architectures(f.local());
    ASSERT_TRUE(list) << list.error().message;
    ASSERT_EQ(list.value().size(), 2u);
    EXPECT_EQ(list.value()[0]["errors"], 0);
    auto one = f.s.matter.architecture(f.local(), "arch-bonded");
    ASSERT_TRUE(one);
    json doc = one.value();
    doc.erase("revision");
    doc.erase("issues");
    // An invalid architecture is refused with the validation's reason.
    json bad = doc;
    bad["stacks"][0]["layers"][1]["thickness"] = -1.0;
    auto refused = f.s.matter.setArchitecture(f.local(), bad);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("positive thickness"), std::string::npos);
    // A valid change is one undo step.
    doc["stacks"][0]["layers"][3]["thickness"] = 3e-4;
    auto set = f.s.matter.setArchitecture(f.local(), doc);
    ASSERT_TRUE(set) << set.error().message;
    EXPECT_NE(set.value().result["revision"], one.value()["revision"]);
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(f.s.matter.architecture(f.local(), "arch-bonded").value()["revision"], one.value()["revision"]);
    // An alternative keeps its parent and loses the manufacturing history.
    auto alt = f.s.matter.duplicateArchitecture(f.local(), "arch-bonded", "arch-bonded-2", "");
    ASSERT_TRUE(alt) << alt.error().message;
    auto copy = f.s.matter.architecture(f.local(), "arch-bonded-2");
    ASSERT_TRUE(copy);
    EXPECT_EQ(copy.value()["parent"], "arch-bonded");
    EXPECT_TRUE(copy.value()["records"].empty());
    EXPECT_FALSE(f.s.matter.duplicateArchitecture(f.local(), "arch-bonded", "arch-bonded-2", ""));
    ASSERT_TRUE(f.s.matter.deleteArchitecture(f.local(), "arch-bonded-2"));
    EXPECT_FALSE(f.s.matter.architecture(f.local(), "arch-bonded-2"));
    EXPECT_FALSE(f.s.matter.deleteArchitecture(f.local(), "arch-none"));
    // Readers read; they do not change.
    EXPECT_TRUE(f.s.matter.architectures(f.reader()));
    EXPECT_FALSE(f.s.matter.setArchitecture(f.reader(), doc));
    auto v = f.s.matter.validate(f.local(), bad);
    ASSERT_TRUE(v);
    EXPECT_FALSE(v.value()["valid"].get<bool>());
}

TEST(MatterServices, AnalysesChecksExplorationAndPathwaysChangeNothing)
{
    Fixture f("b-energy-converter.resonant", "matter");
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto caps = f.s.matter.capabilities(f.local());
    ASSERT_TRUE(caps);
    EXPECT_GE(caps.value()["analyses"].size(), 7u);
    EXPECT_GE(caps.value()["interfaceModels"].size(), 10u);
    EXPECT_GE(caps.value()["processes"].size(), 19u);
    auto check = f.s.matter.check(f.local(), "arch-bonded", "st-beam", "electromagnetic");
    ASSERT_TRUE(check) << check.error().message;
    auto analysis = f.s.matter.analyze(f.local(), "arch-bonded", "st-beam", "harvester", {{"tipMass", 0.002}});
    ASSERT_TRUE(analysis) << analysis.error().message;
    EXPECT_GT(analysis.value()["metrics"]["power"].get<double>(), 0.0);
    auto refusedAnalysis = f.s.matter.analyze(f.local(), "arch-bonded", "st-beam", "quantum", json::object());
    EXPECT_FALSE(refusedAnalysis);
    auto props = f.s.matter.effectiveProperties(f.local(), "arch-bonded", "pzt");
    ASSERT_TRUE(props);
    EXPECT_TRUE(props.value()["anisotropic"].contains("piezoelectric"));
    auto make = f.s.matter.manufacturability(f.local(), "arch-film");
    ASSERT_TRUE(make);
    EXPECT_EQ(make.value()["status"], "infeasible");
    EXPECT_FALSE(make.value()["residualStresses"].empty());
    auto ex = f.s.matter.explore(f.local(), "arch-film");
    ASSERT_TRUE(ex);
    EXPECT_FALSE(ex.value()["findings"].empty());
    auto mech = f.s.matter.mechanisms(f.local(), "mechanical", "electrical", "arch-bonded");
    ASSERT_TRUE(mech);
    EXPECT_TRUE(mech.value()["modeled"].get<bool>());
    auto path = f.s.matter.pathway(f.local(), "arch-bonded", "f-harvest", json::object());
    ASSERT_TRUE(path) << path.error().message;
    EXPECT_TRUE(path.value()["complete"].get<bool>());
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision) << "nothing was changed";
}

TEST(MatterServices, ComparisonsSystemsRecordsReportsAndLayerTables)
{
    Fixture f("b-energy-converter.resonant", "matter");
    auto cmp = f.s.matter.compare(f.local(), {{"architectures", json::array({"arch-bonded", "arch-film"})}, {"keep", true}});
    ASSERT_TRUE(cmp) << cmp.error().message;
    const json& m = cmp.value().result["metrics"];
    ASSERT_TRUE(m.contains("modes.f1"));
    EXPECT_TRUE(m["modes.f1"].contains("arch-bonded") && m["modes.f1"].contains("arch-film"));
    EXPECT_EQ(m["manufacturing.status"]["arch-film"], "infeasible");
    EXPECT_FALSE(cmp.value().result.contains("score"));
    EXPECT_TRUE(cmp.value().result["kept"].get<bool>());
    EXPECT_FALSE(f.s.matter.compare(f.local(), {{"architectures", json::array({"arch-bonded"})}}));
    // A stack in the coupled engine: the segmented electrode is refused (the slab cannot hold it) ...
    auto segmented = f.s.matter.createPhysicalSystem(f.local(), "arch-bonded", "st-beam", {{"id", "sys-beam"}});
    ASSERT_FALSE(segmented);
    EXPECT_NE(segmented.error().message.find("segmented"), std::string::npos) << segmented.error().message;
    // ... a uniform one is a physical system: one undo step, refused a second time unless replaced.
    json uniform = f.s.matter.architecture(f.local(), "arch-bonded").value();
    uniform.erase("revision");
    uniform.erase("issues");
    uniform["stacks"][0]["layers"][4]["pattern"] = {{"kind", "uniform"}};
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), uniform));
    auto sys = f.s.matter.createPhysicalSystem(f.local(), "arch-bonded", "st-beam", {{"id", "sys-beam"}});
    ASSERT_TRUE(sys) << sys.error().message;
    EXPECT_EQ(sys.value().result["system"]["id"], "sys-beam");
    auto systems = f.s.multiphysics.systems(f.local());
    ASSERT_TRUE(systems);
    EXPECT_EQ(systems.value().size(), 1u);
    EXPECT_FALSE(f.s.matter.createPhysicalSystem(f.local(), "arch-bonded", "st-beam", {{"id", "sys-beam"}}));
    EXPECT_TRUE(f.s.matter.createPhysicalSystem(f.local(), "arch-bonded", "st-beam", {{"id", "sys-beam"}, {"replace", true}}));
    // A manufacturing record.
    auto rec = f.s.matter.addRecord(f.local(), "arch-bonded",
                                    {{"id", "rec-b-002"}, {"process", "proc-lam"}, {"batch", "B2"}, {"measuredDatasets", json::array({"ds-frf-run1"})}});
    ASSERT_TRUE(rec) << rec.error().message;
    EXPECT_EQ(f.s.matter.architecture(f.local(), "arch-bonded").value()["records"].size(), 2u);
    EXPECT_FALSE(f.s.matter.addRecord(f.local(), "arch-bonded", {{"id", "rec-b-003"}, {"process", "proc-none"}}));
    // The report and the layer table.
    auto md = f.s.matter.report(f.local(), "arch-film", "markdown");
    ASSERT_TRUE(md) << md.error().message;
    EXPECT_NE(md.value().find("## Manufacturing: infeasible"), std::string::npos);
    EXPECT_NE(md.value().find("Hypotheses"), std::string::npos);
    auto html = f.s.matter.report(f.local(), "arch-bonded", "html");
    ASSERT_TRUE(html);
    EXPECT_NE(html.value().find("<h2>"), std::string::npos);
    EXPECT_FALSE(f.s.matter.report(f.local(), "arch-bonded", "pdf"));
    auto csv = f.s.matter.exportLayers(f.local(), "arch-bonded", "st-beam", "csv");
    ASSERT_TRUE(csv);
    EXPECT_NE(csv.value().find("pzt.0,pzt,transduction,mat-fam-pzt5a,0.0002"), std::string::npos) << csv.value();
    auto layersJson = f.s.matter.exportLayers(f.local(), "arch-bonded", "st-beam", "json");
    ASSERT_TRUE(layersJson);
    EXPECT_EQ(json::parse(layersJson.value())["layers"].size(), 6u);
}

// REQ-CHAT-20261128-095 (RES-FAM-030..032): the reports about an architecture as a whole.
TEST(MatterServices, TheElementsOriginsAndHistoryOfAnArchitecture)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto caps = f.s.matter.capabilities(f.local());
    ASSERT_TRUE(caps);
    EXPECT_EQ(caps.value()["featureKinds"].size(), 8u);
    EXPECT_GE(caps.value()["evaluations"].size(), 3u);

    // A feature is part of the architecture document: set, validated, read back.
    json doc = f.s.matter.architecture(f.local(), "arch-multi").value();
    doc.erase("revision");
    doc.erase("issues");
    doc["features"] = json::array({{{"id", "pores"},
                                    {"kind", "void"},
                                    {"region", "core"},
                                    {"shape", "sphere"},
                                    {"dimensions", {{"radius", {{"value", 1e-3}, {"unit", "m"}, {"provenance", "measured"}, {"source", "CT scan ct-1"}}}}},
                                    {"volumeFraction", {{"value", 0.8}, {"provenance", "measured"}, {"uncertainty", 0.02}}},
                                    {"distribution", "random"}}});
    json bad = doc;
    bad["features"][0]["materialId"] = "mat-fam-al6061";
    auto refused = f.s.matter.setArchitecture(f.local(), bad);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("inclusion"), std::string::npos);
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    const auto after = f.s.project.get(f.local()).value().revision;

    auto elements = f.s.matter.evaluate(f.local(), "arch-multi", "elements", json::object());
    ASSERT_TRUE(elements) << elements.error().message;
    ASSERT_EQ(elements.value()["regions"].size(), 1u);
    EXPECT_NEAR(elements.value()["regions"][0]["hostFraction"].get<double>(), 0.2, 1e-12);
    auto origins = f.s.matter.evaluate(f.local(), "arch-multi", "origins", json::object());
    ASSERT_TRUE(origins) << origins.error().message;
    EXPECT_GE(origins.value()["byProvenance"]["measured"].get<int>(), 2);
    auto history = f.s.matter.evaluate(f.local(), "arch-multi", "history", json::object());
    ASSERT_TRUE(history);
    EXPECT_TRUE(history.value()["history"].empty());
    // An unknown operation is refused with the ones there are; nothing was changed by reading.
    auto unknown = f.s.matter.evaluate(f.local(), "arch-multi", "magic", json::object());
    ASSERT_FALSE(unknown);
    EXPECT_NE(unknown.error().message.find("elements"), std::string::npos);
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-none", "elements", json::object()));
    EXPECT_TRUE(f.s.matter.evaluate(f.reader(), "arch-multi", "origins", json::object()));
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, after);
    EXPECT_NE(after, revision);
}

TEST(MatterServices, ARevisionIsDerivedAndItsSourceIsProtected)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    const json source = f.s.matter.architecture(f.local(), "arch-multi").value();
    json changed = source;
    changed.erase("revision");
    changed.erase("issues");
    changed["regions"][0]["properties"]["mechanical.youngsModulus"] = {
        {"value", 6.6e10}, {"unit", "Pa"}, {"provenance", "calibrated"}, {"source", "calibration cal-1"}, {"uncertainty", 1.2e9}};

    // A calibrated revision names its basis; a reader cannot derive; the source's id is refused.
    json request{{"newId", "arch-multi-cal"}, {"reason", "calibrated"}};
    auto noBasis = f.s.matter.deriveRevision(f.local(), "arch-multi", changed, request);
    ASSERT_FALSE(noBasis);
    EXPECT_NE(noBasis.error().message.find("rests on"), std::string::npos);
    request["basis"] = "calibration cal-1";
    request["evidence"] = json::array({"dataset ds-1"});
    EXPECT_FALSE(f.s.matter.deriveRevision(f.reader(), "arch-multi", changed, request));
    json same = request;
    same["newId"] = "arch-multi";
    EXPECT_FALSE(f.s.matter.deriveRevision(f.local(), "arch-multi", changed, same));

    auto derived = f.s.matter.deriveRevision(f.local(), "arch-multi", changed, request);
    ASSERT_TRUE(derived) << derived.error().message;
    EXPECT_EQ(derived.value().result["parent"], "arch-multi");
    EXPECT_EQ(derived.value().result["record"]["from"], "arch-multi@" + source["revision"].get<std::string>());
    EXPECT_FALSE(derived.value().result["record"]["date"].get<std::string>().empty());
    // The source is unchanged, and both are in the project.
    EXPECT_EQ(f.s.matter.architecture(f.local(), "arch-multi").value()["revision"], source["revision"]);
    auto history = f.s.matter.evaluate(f.local(), "arch-multi-cal", "history", json::object());
    ASSERT_TRUE(history);
    ASSERT_EQ(history.value()["history"].size(), 2u);
    EXPECT_EQ(history.value()["history"][1]["reason"], "calibrated");
    auto of = f.s.matter.evaluate(f.local(), "arch-multi", "history", json::object());
    ASSERT_TRUE(of);
    EXPECT_EQ(of.value()["derived"], json::array({"arch-multi-cal"}));
    EXPECT_FALSE(f.s.matter.deriveRevision(f.local(), "arch-multi", changed, request));  // the id exists

    // The source of a revision is not replaced in place; setting it unchanged is allowed.
    json overwrite = changed;
    overwrite["description"] = "changed in place";
    auto refused = f.s.matter.setArchitecture(f.local(), overwrite);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("new revision"), std::string::npos);
    json unchanged = source;
    unchanged.erase("revision");
    unchanged.erase("issues");
    EXPECT_TRUE(f.s.matter.setArchitecture(f.local(), unchanged));
    // One undo step removes the derived revision.
    ASSERT_TRUE(f.s.project.undo(f.local()));
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_FALSE(f.s.matter.architecture(f.local(), "arch-multi-cal"));
}

// REQ-CHAT-20261128-096 (RES-FAM-033, -034): the hierarchy through the service.
TEST(MatterServices, AComponentRefersToItsUnitCellAndTheCellIsNotDeletedUnderIt)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    auto caps = f.s.matter.capabilities(f.local());
    ASSERT_TRUE(caps);
    EXPECT_EQ(caps.value()["hierarchyLevels"].size(), 6u);
    EXPECT_EQ(caps.value()["constructionKinds"].size(), 6u);

    json component = f.s.matter.architecture(f.local(), "arch-multi").value();
    component.erase("revision");
    component.erase("issues");
    json cell = component;
    cell["id"] = "cell-core";
    cell["name"] = "Core unit cell";
    cell["level"] = "unit-cell";
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), cell));
    component["level"] = "component";
    component["references"] = json::array({{{"id", "ref-core"},
                                            {"kind", "architecture"},
                                            {"target", "cell-core"},
                                            {"regions", {"core"}},
                                            {"construction", "unit-cell-assembly"},
                                            {"placement", {{"counts", {8, 8, 2}}}}}});
    // A reference to a level that is not lower is refused with the reason.
    json bad = component;
    bad["level"] = "unit-cell";
    auto refused = f.s.matter.setArchitecture(f.local(), bad);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("lower level"), std::string::npos);
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), component));

    auto tree = f.s.matter.evaluate(f.local(), "arch-multi", "hierarchy", json::object());
    ASSERT_TRUE(tree) << tree.error().message;
    EXPECT_EQ(tree.value()["level"], "component");
    ASSERT_EQ(tree.value()["children"].size(), 1u);
    EXPECT_EQ(tree.value()["children"][0]["level"], "unit-cell");
    EXPECT_EQ(tree.value()["definitions"], 1);
    auto of = f.s.matter.evaluate(f.local(), "cell-core", "hierarchy", json::object());
    ASSERT_TRUE(of);
    EXPECT_EQ(of.value()["usedBy"], json::array({"arch-multi"}));

    // The cell cannot be deleted while the component refers to it.
    auto kept = f.s.matter.deleteArchitecture(f.local(), "cell-core");
    ASSERT_FALSE(kept);
    EXPECT_NE(kept.error().message.find("arch-multi"), std::string::npos);
    component.erase("references");
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), component));
    EXPECT_TRUE(f.s.matter.deleteArchitecture(f.local(), "cell-core"));
}

// REQ-CHAT-20261128-097 (RES-FAM-035..038): families, declared functions and the lamina estimate.
TEST(MatterServices, FamiliesFunctionsAndTheLaminaOfAComposition)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    auto caps = f.s.matter.capabilities(f.local());
    ASSERT_TRUE(caps);
    EXPECT_GE(caps.value()["families"].size(), 8u);
    EXPECT_GE(caps.value()["functionKinds"].size(), 12u);

    json doc = f.s.matter.architecture(f.local(), "arch-multi").value();
    doc.erase("revision");
    doc.erase("issues");
    const json metres = [](double v) { return json{{"value", v}, {"unit", "m"}, {"provenance", "assumed"}}; }(4e-3);
    doc["features"] = json::array({{{"id", "core-lattice"},
                                    {"kind", "lattice"},
                                    {"region", "core"},
                                    {"materialId", "mat-fam-al6061"},
                                    {"shape", "strut-network"},
                                    {"family", "cubic"},
                                    {"dimensions", {{"cellSize", metres}, {"strutDiameter", {{"value", 8e-4}, {"unit", "m"}, {"provenance", "assumed"}}}}},
                                    {"volumeFraction", {{"value", 0.2}, {"provenance", "assumed"}}},
                                    {"distribution", "periodic"}}});
    // The frame as a two-constituent composite, for the lamina estimate.
    doc["regions"][0]["composition"] = {{"kind", "composite"},
                                        {"basis", "volume"},
                                        {"constituents",
                                         {{{"id", "fibre"}, {"materialId", "mat-fam-pzt5a"}, {"fraction", 0.4}},
                                          {{"id", "matrix"}, {"materialId", "mat-fam-al6061"}, {"fraction", 0.6}}}}};
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    const auto revision = f.s.project.get(f.local()).value().revision;

    auto families = f.s.matter.evaluate(f.local(), "arch-multi", "families", json::object());
    ASSERT_TRUE(families) << families.error().message;
    ASSERT_EQ(families.value()["features"].size(), 1u);
    const json row = families.value()["features"][0];
    EXPECT_NEAR(row["relativeDensity"].get<double>(), 3.0 * 3.14159265358979 * 0.01 - 8.0 * std::sqrt(2.0) * 0.001, 1e-9);
    EXPECT_EQ(row["method"], "closed form (exact)");
    EXPECT_FALSE(row["statedAgrees"].get<bool>());  // 0.2 was stated; the geometry gives 0.083
    EXPECT_EQ(row["behaviour"], "direction-dependent");
    ASSERT_FALSE(row["relations"].empty());
    EXPECT_FALSE(row["relations"][0]["validity"].get<std::string>().empty());

    auto functions = f.s.matter.evaluate(f.local(), "arch-multi", "functions", json::object());
    ASSERT_TRUE(functions) << functions.error().message;
    ASSERT_EQ(functions.value()["functions"].size(), 2u);
    EXPECT_EQ(functions.value()["functions"][0]["status"], "label");

    auto lamina = f.s.matter.evaluate(f.local(), "arch-multi", "lamina", {{"region", "frame"}, {"fibre", "fibre"}});
    ASSERT_TRUE(lamina) << lamina.error().message;
    EXPECT_GT(lamina.value()["lamina"]["E1"].get<double>(), lamina.value()["lamina"]["E2"].get<double>() * 0.999);
    EXPECT_EQ(lamina.value()["elasticSet"]["values"]["E1"]["provenance"], "estimated");
    // A region without a two-constituent composition is refused, and so is a constituent that is not there.
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-multi", "lamina", {{"region", "core"}, {"fibre", "fibre"}}));
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-multi", "lamina", {{"region", "frame"}, {"fibre", "whisker"}}));
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
}

// REQ-CHAT-20261128-098 (RES-FAM-040): the anisotropy of a region in the stack's frame.
TEST(MatterServices, TheAnisotropyOfARegionIsReported)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    json doc = f.s.matter.architecture(f.local(), "arch-multi").value();
    doc.erase("revision");
    doc.erase("issues");
    // The frame's conductivity: 10, 20, 30 W/(m K) along material axes turned 0.3 rad about z.
    doc["regions"][0]["orientation"] = {{"phi1", 0.3}, {"Phi", 0.0}, {"phi2", 0.0}, {"frame", "stack"}};
    doc["regions"][0]["anisotropic"]["thermal"] = {{"values",
                                                    {{"k1", {{"value", 10.0}, {"unit", "W/(m K)"}, {"provenance", "assumed"}}},
                                                     {"k2", {{"value", 20.0}, {"unit", "W/(m K)"}, {"provenance", "assumed"}}},
                                                     {"k3", {{"value", 30.0}, {"unit", "W/(m K)"}, {"provenance", "assumed"}}}}},
                                                   {"poling", ""}};
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    auto report = f.s.matter.evaluate(f.local(), "arch-multi", "anisotropy", {{"region", "frame"}});
    ASSERT_TRUE(report) << report.error().message;
    ASSERT_EQ(report.value()["regions"].size(), 1u);
    const json thermal = report.value()["regions"][0]["sets"]["thermal"];
    EXPECT_TRUE(thermal["valid"].get<bool>());
    EXPECT_EQ(thermal["principal"]["symmetry"], "orthotropic");
    EXPECT_NEAR(thermal["principal"]["values"][0].get<double>(), 10.0, 1e-9);
    EXPECT_NEAR(thermal["principal"]["values"][2].get<double>(), 30.0, 1e-9);
    // The first principal direction is the material's 1 axis: (cos 0.3, sin 0.3, 0), up to its sign.
    const json d = thermal["principal"]["directions"][0];
    EXPECT_NEAR(std::abs(d[0].get<double>()), std::cos(0.3), 1e-9);
    EXPECT_NEAR(std::abs(d[1].get<double>()), std::sin(0.3), 1e-9);
    // In the stack's frame the tensor has the off-diagonal term (k1 - k2) sin cos.
    EXPECT_NEAR(thermal["tensor"][0][1].get<double>(), (10.0 - 20.0) * std::sin(0.3) * std::cos(0.3), 1e-9);
    // A conductivity that is not positive is refused when the architecture is set, with the reason.
    doc["regions"][0]["anisotropic"]["thermal"]["values"]["k2"]["value"] = -1.0;
    auto refused = f.s.matter.setArchitecture(f.local(), doc);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("second law"), std::string::npos);
}

// REQ-CHAT-20261128-100 (RES-FAM-043, RES-MSC-018): the explicit microstructure of a feature.
TEST(MatterServices, AFeaturesMicrostructureIsResolvedOrSaidNotToBe)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    json doc = f.s.matter.architecture(f.local(), "arch-multi").value();
    doc.erase("revision");
    doc.erase("issues");
    doc["features"] = json::array({{{"id", "core-lattice"},
                                    {"kind", "lattice"},
                                    {"region", "core"},
                                    {"materialId", "mat-fam-al6061"},
                                    {"shape", "strut-network"},
                                    {"family", "cubic"},
                                    {"dimensions",
                                     {{"cellSize", {{"value", 4e-3}, {"unit", "m"}, {"provenance", "assumed"}}},
                                      {"strutDiameter", {{"value", 8e-4}, {"unit", "m"}, {"provenance", "assumed"}}}}},
                                    {"distribution", "periodic"}}});
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    const auto revision = f.s.project.get(f.local()).value().revision;

    // 10 voxels per cell: the 0.8 mm struts span 2 voxels. Not resolved, and said so.
    auto coarse = f.s.matter.evaluate(f.local(), "arch-multi", "microstructure", {{"feature", "core-lattice"}, {"voxels", 10}});
    ASSERT_TRUE(coarse) << coarse.error().message;
    EXPECT_FALSE(coarse.value()["resolved"].get<bool>());
    EXPECT_FALSE(coarse.value()["nominalFeature"]["resolved"].get<bool>());
    EXPECT_NEAR(coarse.value()["nominalFeature"]["voxelsAcross"].get<double>(), 2.0, 1e-9);
    EXPECT_FALSE(coarse.value()["warnings"].empty());
    EXPECT_NE(coarse.value()["fidelity"].get<std::string>().find("resolved"), std::string::npos);

    // 40 voxels per cell: 8 across a strut. Resolved; the local conduction fields with air in the pores.
    const json options{{"feature", "core-lattice"}, {"voxels", 40}, {"solve", "thermal"}, {"voidConductivity", 0.026}};
    auto fine = f.s.matter.evaluate(f.local(), "arch-multi", "microstructure", options);
    ASSERT_TRUE(fine) << fine.error().message;
    EXPECT_TRUE(fine.value()["resolved"].get<bool>());
    EXPECT_NEAR(fine.value()["resolution"]["meshResolution"][0].get<double>(), 1e-4, 1e-12);
    const json fields = fine.value()["localFields"];
    EXPECT_EQ(fields["largestFluxPhase"], "mat-fam-al6061");  // the heat runs in the struts
    EXPECT_GT(fields["concentration"].get<double>(), 5.0);    // far above the mean flux of the cell
    EXPECT_EQ(fields["sampling"].get<std::string>().substr(0, 9), "per voxel");
    // The mean flux along x is the aligned strut's share: its cross-section times the metal's conductivity, a little more.
    double metal = 0.0;
    for (const json& c : fields["conductivities"])
        if (c["phase"] == "mat-fam-al6061")
            metal = c["conductivity"].get<double>();
    ASSERT_GT(metal, 10.0);
    const double section = 3.14159265358979 * 0.01;  // pi (r / a)^2 with r / a = 0.1
    EXPECT_GT(fields["meanFlux"][0].get<double>(), 0.9 * section * metal);
    EXPECT_LT(fields["meanFlux"][0].get<double>(), 1.3 * section * metal);

    // Empty pores have no conductivity: the solve is refused until one is stated.
    auto singular = f.s.matter.evaluate(f.local(), "arch-multi", "microstructure", {{"feature", "core-lattice"}, {"voxels", 20}, {"solve", "thermal"}});
    ASSERT_FALSE(singular);
    EXPECT_NE(singular.error().message.find("voidConductivity"), std::string::npos);
    // A region without an explicit representation has nothing to resolve.
    auto none = f.s.matter.evaluate(f.local(), "arch-multi", "microstructure", {{"region", "frame"}});
    ASSERT_FALSE(none);
    EXPECT_NE(none.error().message.find("nothing explicit"), std::string::npos);
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
}

// REQ-CHAT-20261128-101 (RES-FAM-044): the effective properties of a feature's cell.
TEST(MatterServices, AFeaturesCellIsHomogenizedAndComparedWithItsFamilysRelation)
{
    Fixture f("f-multimaterial-structure.resonant", "matter");
    json doc = f.s.matter.architecture(f.local(), "arch-multi").value();
    doc.erase("revision");
    doc.erase("issues");
    doc["features"] = json::array({{{"id", "core-lattice"},
                                    {"kind", "lattice"},
                                    {"region", "core"},
                                    {"materialId", "mat-fam-al6061"},
                                    {"shape", "strut-network"},
                                    {"family", "cubic"},
                                    {"dimensions",
                                     {{"cellSize", {{"value", 4e-3}, {"unit", "m"}, {"provenance", "assumed"}}},
                                      {"strutDiameter", {{"value", 9.9e-4}, {"unit", "m"}, {"provenance", "assumed"}}}}},
                                    {"distribution", "periodic"}}});
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    const auto revision = f.s.project.get(f.local()).value().revision;

    auto elastic = f.s.matter.evaluate(f.local(), "arch-multi", "homogenize", {{"feature", "core-lattice"}, {"property", "elastic"}, {"voxels", 16}});
    ASSERT_TRUE(elastic) << elastic.error().message;
    EXPECT_NE(elastic.value()["fidelity"].get<std::string>().find("homogenized"), std::string::npos);
    EXPECT_EQ(elastic.value()["derivation"]["symmetry"]["class"], "cubic");
    EXPECT_EQ(elastic.value()["derivation"]["tensor"].size(), 6u);
    // The family's relation E / Es = rho / 3 beside the computed value, with its validity.
    ASSERT_FALSE(elastic.value()["familyRelations"].empty());
    const json relation = elastic.value()["familyRelations"][0];
    EXPECT_NEAR(relation["computed"].get<double>(), relation["value"].get<double>(), 0.35 * relation["value"].get<double>());
    EXPECT_FALSE(relation["validity"].get<std::string>().empty());

    // Conduction needs the pores' conductivity; with it, the tensor is cubic (one principal value).
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-multi", "homogenize", {{"feature", "core-lattice"}, {"property", "thermal"}, {"voxels", 16}}));
    auto thermal = f.s.matter.evaluate(f.local(), "arch-multi", "homogenize",
                                       {{"feature", "core-lattice"}, {"property", "thermal"}, {"voxels", 16}, {"voidConductivity", 0.026}});
    ASSERT_TRUE(thermal) << thermal.error().message;
    EXPECT_EQ(thermal.value()["principal"]["symmetry"], "isotropic");
    EXPECT_NEAR(thermal.value()["tensor"][0][0].get<double>(), thermal.value()["tensor"][2][2].get<double>(), 1e-6 * thermal.value()["tensor"][0][0].get<double>());
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-multi", "homogenize", {{"feature", "core-lattice"}, {"property", "magic"}}));
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
}

// REQ-CHAT-20261128-102 (RES-FAM-045, -046): validity, finite cells and the transfer through the service.
TEST(MatterServices, AnEffectiveDescriptionIsTransferredOnlyAsAnAcceptedRevision)
{
    Fixture f("c-thermal-barrier.resonant", "matter");
    json doc = f.s.matter.architecture(f.local(), "arch-tbc").value();
    doc.erase("revision");
    doc.erase("issues");
    std::string topcoatMaterial;
    for (const json& r : doc["regions"])
        if (r["id"] == "topcoat")
            topcoatMaterial = r["materialId"];
    doc["features"] = json::array({{{"id", "pores"},
                                    {"kind", "cellular"},
                                    {"region", "topcoat"},
                                    {"materialId", topcoatMaterial},
                                    {"shape", "sheet-network"},
                                    {"family", "closed-cell-cubic"},
                                    {"dimensions",
                                     {{"cellSize", {{"value", 50e-6}, {"unit", "m"}, {"provenance", "assumed"}}},
                                      {"wallThickness", {{"value", 10e-6}, {"unit", "m"}, {"provenance", "assumed"}}}}},
                                    {"distribution", "periodic"}}});
    ASSERT_TRUE(f.s.matter.setArchitecture(f.local(), doc));
    const auto revision = f.s.project.get(f.local()).value().revision;
    const json options{{"feature", "pores"}, {"property", "thermal"}, {"voxels", 10}, {"voidConductivity", 0.026}};

    auto validity = f.s.matter.evaluate(f.local(), "arch-tbc", "scale-separation", {{"feature", "pores"}});
    ASSERT_TRUE(validity) << validity.error().message;
    EXPECT_EQ(validity.value()["verdict"], "marginal");  // six cells across the coat
    auto finite = f.s.matter.evaluate(f.local(), "arch-tbc", "finite-cells", {{"feature", "pores"}, {"voxels", 5}, {"voidConductivity", 0.026}, {"counts", {1, 2}}});
    ASSERT_TRUE(finite) << finite.error().message;
    EXPECT_GT(finite.value()["finite"][0]["relativeGap"].get<double>(), finite.value()["finite"][1]["relativeGap"].get<double>());

    // The plan changes nothing; accepting it is deriving a revision.
    auto plan = f.s.matter.evaluate(f.local(), "arch-tbc", "transfer", options);
    ASSERT_TRUE(plan) << plan.error().message;
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
    json request = plan.value()["request"];
    request["newId"] = "arch-tbc-porous";
    auto derived = f.s.matter.deriveRevision(f.local(), "arch-tbc", plan.value()["architecture"], request);
    ASSERT_TRUE(derived) << derived.error().message;
    auto status = f.s.matter.evaluate(f.local(), "arch-tbc-porous", "transfers", json::object());
    ASSERT_TRUE(status);
    ASSERT_EQ(status.value()["transfers"].size(), 1u);
    EXPECT_TRUE(status.value()["transfers"][0]["current"].get<bool>());
    EXPECT_EQ(status.value()["transfers"][0]["validity"], "marginal");
    // The source has no transfer and no field.
    auto source = f.s.matter.evaluate(f.local(), "arch-tbc", "transfers", json::object());
    ASSERT_TRUE(source);
    EXPECT_TRUE(source.value()["transfers"].empty());
    auto history = f.s.matter.evaluate(f.local(), "arch-tbc-porous", "history", json::object());
    ASSERT_TRUE(history);
    EXPECT_NE(history.value()["history"][1]["basis"].get<std::string>().find("homogenization"), std::string::npos);
}

// REQ-CHAT-20261128-103, -104 (RES-FAM-047..049): process descriptions, the process-induced state
// and the manufacturability report through the service.
TEST(MatterServices, TheManufacturabilityReportAndTheProcessState)
{
    Fixture f("b-energy-converter.resonant", "matter");
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto caps = f.s.matter.capabilities(f.local());
    ASSERT_TRUE(caps);
    EXPECT_GE(caps.value()["processes"].size(), 25u);
    EXPECT_GE(caps.value()["processConstraints"].size(), 20u);
    auto state = f.s.matter.evaluate(f.local(), "arch-film", "process-state", json::object());
    ASSERT_TRUE(state) << state.error().message;
    EXPECT_GE(state.value()["counts"]["simulated"].get<int>(), 2);
    auto report = f.s.matter.evaluate(f.local(), "arch-film", "manufacturability", json::object());
    ASSERT_TRUE(report) << report.error().message;
    // The sol-gel film's mismatch stress is a violation of the layer check here as it is there.
    auto check = f.s.matter.manufacturability(f.local(), "arch-film");
    ASSERT_TRUE(check);
    EXPECT_EQ(report.value()["layers"]["status"], check.value()["status"]);
    EXPECT_EQ(report.value()["status"], "infeasible");
    EXPECT_GT(report.value()["questions"]["layers"]["violated"].get<int>(), 0);
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
}

// REQ-CHAT-20261128-106: the multiphysics coverage of a stack, read-only.
TEST(MatterServices, TheMultiphysicsCoverageOfAStack)
{
    Fixture f("b-energy-converter.resonant", "matter");
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto coverage = f.s.matter.evaluate(f.local(), "arch-bonded", "multiphysics", {{"stack", "st-beam"}});
    ASSERT_TRUE(coverage) << coverage.error().message;
    EXPECT_GE(coverage.value()["behaviours"].size(), 37u);
    bool coupled = false;
    for (const json& row : coverage.value()["behaviours"])
        coupled = coupled || (row["id"] == "piezoelectric-response" && row["coupling"] == "coupled" && row["status"] == "available");
    EXPECT_TRUE(coupled);
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
}

// REQ-CHAT-20261128-107: the atomistic bridge from a representation of the project to a
// transfer plan, accepted only as a derived revision.
TEST(MatterServices, TheAtomisticBridgeEndsInADerivedRevision)
{
    Fixture f("a-homogeneous-plate.resonant", "matter");
    std::ifstream in(std::string(RESONANT_SOURCE_DIR) + "/examples/multiscale/a-crystalline-argon.resonant");
    ASSERT_TRUE(in.good());
    const json argon = json::parse(in);
    json representation;
    for (const json& r : argon["extensions"]["multiscale"]["representations"])
        if (r["scale"] == "atomistic" && r["data"].contains("structure"))
            representation = r;
    ASSERT_FALSE(representation.is_null());
    representation["materialId"] = "";  // the argon of that example is not in this project's library
    auto stored = f.s.multiscale.setRepresentation(f.local(), representation);
    ASSERT_TRUE(stored) << stored.error().message;
    const std::string rep = representation["id"].get<std::string>();
    auto arch = f.s.matter.architecture(f.local(), "arch-plate");
    ASSERT_TRUE(arch);
    const std::string region = arch.value()["regions"][0]["id"].get<std::string>();
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto bridge = f.s.matter.evaluate(f.local(), "arch-plate", "atomistic-bridge", {{"representation", rep}, {"region", region}});
    ASSERT_TRUE(bridge) << bridge.error().message;
    ASSERT_TRUE(bridge.value()["complete"].get<bool>()) << bridge.value()["steps"].dump(1);
    ASSERT_TRUE(bridge.value().contains("plan")) << bridge.value().value("planRefused", std::string());
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);  // nothing changed
    // An engine that is not here gives no plan.
    auto absent = f.s.matter.evaluate(f.local(), "arch-plate", "atomistic-bridge", {{"representation", rep}, {"region", region}, {"engine", "gromacs"}});
    ASSERT_TRUE(absent);
    EXPECT_FALSE(absent.value()["complete"].get<bool>());
    EXPECT_FALSE(absent.value().contains("plan"));
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-plate", "atomistic-bridge", {{"representation", "none"}}));
    // Accepted: a derived revision holds the transfer; the source is as it was.
    const json& plan = bridge.value()["plan"];
    json request = plan["request"];
    request["newId"] = "arch-plate-argon";
    auto derived = f.s.matter.deriveRevision(f.local(), "arch-plate", plan["architecture"], request);
    ASSERT_TRUE(derived) << derived.error().message;
    auto status = f.s.matter.evaluate(f.local(), "arch-plate-argon", "transfers", json::object());
    ASSERT_TRUE(status) << status.error().message;
    ASSERT_EQ(status.value()["transfers"].size(), 1u);
    EXPECT_EQ(status.value()["transfers"][0]["sourceKind"], "atomistic");
    EXPECT_EQ(status.value()["stale"], 0);
    auto source = f.s.matter.architecture(f.local(), "arch-plate");
    ASSERT_TRUE(source);
    EXPECT_FALSE(source.value().contains("transfers"));
}

// REQ-CHAT-20261128-108: the laboratory's view of an architecture, read-only.
TEST(MatterServices, TheCharacterizationOfAnArchitecture)
{
    Fixture f("b-energy-converter.resonant", "matter");
    const json arch = f.s.matter.architecture(f.local(), "arch-bonded").value();
    const json& stack = arch["stacks"][0];
    const std::string layer = "layer." + stack["id"].get<std::string>() + "." + stack["layers"][0]["id"].get<std::string>() + ".thickness";
    json study{{"id", "study-built"},
               {"specimen", "MM-3"},
               {"models", {{{"kind", "matter-architecture"}, {"id", "arch-bonded"}}}},
               {"specimenRecord", {{"id", "MM-3"}, {"materialRevision", arch["revision"]}, {"calibrationStatus", "calibrated"}}},
               {"deviations", {{{"id", "d1"}, {"parameter", layer}, {"unit", "m"}, {"measured", 1.1 * stack["layers"][0]["thickness"].get<double>()}}}}};
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), study));
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto view = f.s.matter.evaluate(f.local(), "arch-bonded", "characterization", {{"asBuilt", "study-built"}});
    ASSERT_TRUE(view) << view.error().message;
    EXPECT_EQ(view.value()["measurements"].size(), 12u);
    ASSERT_EQ(view.value()["specimens"].size(), 1u);
    EXPECT_EQ(view.value()["specimens"][0]["models"][0]["revision"], "current");
    EXPECT_EQ(view.value()["asBuilt"]["applied"].size(), 1u);
    EXPECT_EQ(view.value()["asBuilt"]["architecture"]["representation"], "as-built");
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
    EXPECT_FALSE(f.s.matter.evaluate(f.local(), "arch-bonded", "characterization", {{"asBuilt", "no-study"}}));
    // The study keeps its specimen record.
    auto kept = f.s.laboratory.study(f.local(), "study-built");
    ASSERT_TRUE(kept);
    EXPECT_EQ(kept.value()["specimenRecord"]["id"], "MM-3");
}
