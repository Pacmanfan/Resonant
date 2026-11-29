// The elements of a material architecture (REQ-CHAT-20261128-095, RES-FAM-030..032):
// features with a physical definition and a material assignment; values with their
// origin and conditions; revisions that never overwrite their source.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "matter/ArchitectureElements.h"
#include "matter/SolverCapability.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace matter_test;
using namespace resonant::matter;

namespace {

bool hasCode(const std::vector<Issue>& issues, const std::string& code, const std::string& severity = "error")
{
    for (const auto& i : issues)
        if (i.code == code && i.severity == severity)
            return true;
    return false;
}

SourcedValue metres(double v, const std::string& provenance = "assumed")
{
    SourcedValue s;
    s.value = v;
    s.unit = "m";
    s.provenance = provenance;
    return s;
}

// Ten aluminium spheres of 0.2 mm radius in the sensor's sub-volume (10 x 10 x 1 mm).
Feature spheres()
{
    Feature f;
    f.id = "particles";
    f.kind = "inclusion";
    f.region = "sensor";
    f.materialId = "mat-fam-al6061";
    f.shape = "sphere";
    f.dimensions["radius"] = metres(2e-4);
    f.count = 10;
    f.distribution = "random";
    return f;
}

struct Multi {
    std::unique_ptr<Project> project = example("f-multimaterial-structure.resonant");
    Architecture a = architecture(*project, "arch-multi");
};

}  // namespace

TEST(MatterElements, AFeatureHasAPhysicalDefinitionAndAMaterialAssignment)
{
    Multi m;
    ASSERT_TRUE(m.project);
    m.a.features.push_back(spheres());
    auto issues = validate(m.a, m.project.get());
    EXPECT_FALSE(hasErrors(issues));

    // The fraction is computed from the bodies and the host volume, independently:
    // 10 x 4/3 pi (2e-4)^3 / (0.01 x 0.01 x 0.001).
    const double expected = 10.0 * 4.0 / 3.0 * std::numbers::pi * 8e-12 / 1e-7;
    const FeatureFraction fraction = featureFraction(m.a, m.a.features[0]);
    ASSERT_TRUE(fraction.value);
    EXPECT_EQ(fraction.basis, "computed");
    EXPECT_NEAR(*fraction.value, expected, 1e-12);
    EXPECT_NEAR(*smallestDimension(m.a.features[0]), 4e-4, 1e-15);  // the diameter

    // It survives the round trip, in the architecture and through the project.
    auto back = Architecture::fromJson(m.a.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), m.a.toJson());
    ASSERT_EQ(back.value().features.size(), 1u);
    EXPECT_EQ(back.value().features[0].dimensions.at("radius").provenance, "assumed");

    // No material: refused. A void with a material: refused (it is an inclusion).
    Architecture bad = m.a;
    bad.features[0].materialId.clear();
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "feature-without-material"));
    bad = m.a;
    bad.features[0].kind = "void";
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "void-with-material"));
    // No dimension: refused. No such region, no such material: refused.
    bad = m.a;
    bad.features[0].dimensions.clear();
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "feature-without-dimension"));
    bad = m.a;
    bad.features[0].region = "nowhere";
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "unknown-region"));
    bad = m.a;
    bad.features[0].materialId = "mat-none";
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "unknown-material"));
    // More bodies than the host holds.
    bad = m.a;
    bad.features[0].count = 5000;
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "feature-larger-than-host"));
    // A kind's shapes: a coating is a layer, not a sphere.
    bad = m.a;
    bad.features[0].kind = "coating";
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "shape-not-of-kind"));
}

TEST(MatterElements, EveryKindOfFeatureIsDescribedAndNothingIsAssumedAboutItsFraction)
{
    Multi m;
    ASSERT_TRUE(m.project);
    for (const char* kind : {"inclusion", "void", "channel", "lattice", "cellular", "resonator", "reinforcement", "coating"})
        EXPECT_NE(findFeatureKind(kind), nullptr) << kind;

    // A lattice in the core: struts in cells. Its fraction is not derived from its kind.
    Feature lattice;
    lattice.id = "core-lattice";
    lattice.kind = "lattice";
    lattice.region = "core";
    lattice.materialId = "mat-fam-al6061";
    lattice.shape = "strut-network";
    lattice.dimensions["cellSize"] = metres(4e-3);
    lattice.dimensions["strutDiameter"] = metres(6e-4);
    lattice.distribution = "periodic";
    m.a.features.push_back(lattice);
    auto issues = validate(m.a, m.project.get());
    EXPECT_FALSE(hasErrors(issues));
    EXPECT_TRUE(hasCode(issues, "fraction-unknown", "info"));
    EXPECT_FALSE(featureFraction(m.a, m.a.features[0]).value);
    EXPECT_NEAR(*smallestDimension(m.a.features[0]), 6e-4, 1e-15);  // the strut, not the cell

    // Struts thicker than the cell: refused.
    Architecture bad = m.a;
    bad.features[0].dimensions["strutDiameter"] = metres(5e-3);
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "bad-dimension"));

    // A custom feature names the unit cell or the geometry that defines it.
    Feature custom;
    custom.id = "tpms";
    custom.kind = "cellular";
    custom.region = "core";
    custom.materialId = "mat-fam-al6061";
    custom.shape = "custom";
    bad = m.a;
    bad.features = {custom};
    EXPECT_TRUE(hasCode(validate(bad, m.project.get()), "feature-without-definition"));
    bad.features[0].unitCell = "cell-gyroid";
    EXPECT_FALSE(hasCode(validate(bad, m.project.get()), "feature-without-definition"));

    // An empty channel is allowed and said to be empty.
    Feature duct;
    duct.id = "duct";
    duct.kind = "channel";
    duct.region = "channel";
    duct.shape = "cylinder";
    duct.dimensions["radius"] = metres(1e-3);
    duct.dimensions["length"] = metres(0.08);
    duct.count = 1;
    duct.distribution = "single";
    Architecture withDuct = m.a;
    withDuct.features = {duct};
    issues = validate(withDuct, m.project.get());
    EXPECT_FALSE(hasErrors(issues));
    EXPECT_TRUE(hasCode(issues, "empty-channel", "info"));
    // pi r^2 L / (0.08 x 0.004 x 0.004)
    EXPECT_NEAR(*featureFraction(withDuct, withDuct.features[0]).value, std::numbers::pi * 1e-6 * 0.08 / (0.08 * 0.004 * 0.004), 1e-12);
}

TEST(MatterElements, VoidsAreComparedWithTheStatedPorosity)
{
    Multi m;
    ASSERT_TRUE(m.project);
    Feature pores;
    pores.id = "pores";
    pores.kind = "void";
    pores.region = "core";  // its microstructure states a porosity of 0.8
    pores.shape = "sphere";
    pores.dimensions["radius"] = metres(1e-3);
    SourcedValue fraction;
    fraction.value = 0.6;
    fraction.provenance = "measured";
    pores.volumeFraction = fraction;
    m.a.features.push_back(pores);
    EXPECT_TRUE(hasCode(validate(m.a, m.project.get()), "porosity-disagrees", "warning"));
    m.a.features[0].volumeFraction->value = 0.8;
    auto issues = validate(m.a, m.project.get());
    EXPECT_FALSE(hasCode(issues, "porosity-disagrees", "warning"));
    EXPECT_FALSE(hasErrors(issues));

    // Two features cannot take more than the region.
    Feature more = pores;
    more.id = "more";
    more.volumeFraction->value = 0.3;
    m.a.features.push_back(more);
    EXPECT_TRUE(hasCode(validate(m.a, m.project.get()), "features-exceed-host"));

    const json report = elementsReport(m.a);
    ASSERT_EQ(report["regions"].size(), 1u);
    EXPECT_EQ(report["regions"][0]["region"], "core");
    EXPECT_NEAR(report["regions"][0]["featureFraction"].get<double>(), 1.1, 1e-12);
    EXPECT_EQ(report["regions"][0]["features"][0]["material"], "void");
    EXPECT_EQ(report["regions"][0]["features"][0]["fractionBasis"], "stated");
}

TEST(MatterElements, ArchitecturesWithoutTheNewElementsAreUnchanged)
{
    Multi m;
    ASSERT_TRUE(m.project);
    const json j = m.a.toJson();
    EXPECT_FALSE(j.contains("features"));
    EXPECT_FALSE(j.contains("history"));
    // A value without conditions is written as before.
    SourcedValue v = metres(1.0);
    EXPECT_FALSE(v.toJson().contains("conditions"));
}

TEST(MatterElements, ValuesKeepTheirOriginAndConditions)
{
    SourcedValue v;
    v.value = 2.1e9;
    v.unit = "Pa";
    v.provenance = "calibrated";
    v.source = "calibration cal-1";
    v.uncertainty = 5e7;
    v.conditions.temperature = 353.15;
    v.conditions.frequency = 1000.0;
    v.conditions.orientation = "1 (fibre direction)";
    v.conditions.state = "dry";
    auto back = SourcedValue::fromJson(v.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), v.toJson());
    EXPECT_NEAR(*back.value().conditions.temperature, 353.15, 1e-12);
    EXPECT_EQ(back.value().conditions.orientation, "1 (fibre direction)");

    // Every origin of the request is a provenance.
    for (const char* p : {"measured", "manufacturer", "literature", "calibrated", "computed", "homogenized", "estimated", "assumed"})
        EXPECT_TRUE(isProvenance(p)) << p;
    // A temperature below absolute zero and an unknown provenance are refused.
    json bad = v.toJson();
    bad["conditions"]["temperature"] = -5.0;
    EXPECT_FALSE(SourcedValue::fromJson(bad));
    bad = v.toJson();
    bad["provenance"] = "guessed";
    EXPECT_FALSE(SourcedValue::fromJson(bad));

    // The origins of an architecture: every value, and those that state none.
    Multi m;
    ASSERT_TRUE(m.project);
    m.a.region("frame")->properties["mechanical.youngsModulus"] = v;
    SourcedValue bare;
    bare.value = 2700.0;
    bare.unit = "kg/m^3";
    m.a.region("frame")->properties["mechanical.density"] = bare;
    const json origins = propertyOrigins(m.a);
    bool found = false;
    for (const json& row : origins["values"]) {
        if (row["element"] == "frame" && row["key"] == "mechanical.youngsModulus") {
            found = true;
            EXPECT_EQ(row["provenance"], "calibrated");
            EXPECT_NEAR(row["conditions"]["temperature"].get<double>(), 353.15, 1e-12);
            EXPECT_NEAR(row["uncertainty"].get<double>(), 5e7, 1e-3);
        }
        if (row["element"] == "frame" && row["key"] == "mechanical.density") {
            EXPECT_EQ(row["provenance"], "unstated");  // listed as unstated, not given an origin
        }
    }
    EXPECT_TRUE(found);
    EXPECT_GE(origins["unstated"].get<int>(), 1);
    EXPECT_EQ(origins["byProvenance"]["calibrated"].get<int>(), 1);
}

TEST(MatterElements, ARevisionNamesItsSourceAndNeverOverwritesIt)
{
    Multi m;
    ASSERT_TRUE(m.project);
    const std::string sourceRevision = revision(m.a);
    ASSERT_FALSE(m.a.interfaces.empty());

    Architecture changed = m.a;
    SourcedValue modulus;
    modulus.value = 6.6e10;
    modulus.unit = "Pa";
    modulus.provenance = "calibrated";
    modulus.source = "calibration cal-frame-1";
    modulus.uncertainty = 1.2e9;
    changed.region("frame")->properties["mechanical.youngsModulus"] = modulus;

    RevisionRequest request;
    request.newId = "arch-multi-cal1";
    request.reason = "calibrated";
    request.basis = "calibration cal-frame-1";
    request.evidence = {"dataset ds-modal-1", "validation val-frame-1"};
    request.date = "2026-11-28T00:00:00Z";

    // Refused: the source's own id; no basis; an unknown reason; nothing changed.
    RevisionRequest bad = request;
    bad.newId = m.a.id;
    EXPECT_FALSE(deriveRevision(m.a, changed, bad));
    bad = request;
    bad.basis.clear();
    EXPECT_FALSE(deriveRevision(m.a, changed, bad));
    bad = request;
    bad.reason = "improved";
    EXPECT_FALSE(deriveRevision(m.a, changed, bad));
    EXPECT_FALSE(deriveRevision(m.a, m.a, request));

    auto derived = deriveRevision(m.a, changed, request);
    ASSERT_TRUE(derived) << derived.message();
    const Architecture& d = derived.value();
    EXPECT_EQ(d.id, "arch-multi-cal1");
    EXPECT_EQ(d.parent, "arch-multi");
    ASSERT_EQ(d.history.size(), 2u);
    EXPECT_EQ(d.history[0].reason, "original");
    EXPECT_EQ(d.history[0].revision, sourceRevision);
    EXPECT_EQ(d.history[1].reason, "calibrated");
    EXPECT_EQ(d.history[1].from, "arch-multi@" + sourceRevision);
    EXPECT_EQ(d.history[1].revision, revision(d));
    EXPECT_EQ(d.history[1].basis, "calibration cal-frame-1");
    ASSERT_EQ(d.history[1].changes.size(), 1u);
    EXPECT_EQ(d.history[1].changes[0], "regions: 'frame' changed (properties)");
    EXPECT_EQ(d.history[1].evidence.size(), 2u);
    // The source is as it was, and the two are distinct revisions.
    EXPECT_EQ(revision(m.a), sourceRevision);
    EXPECT_NE(revision(d), sourceRevision);
    EXPECT_TRUE(m.a.history.empty());
    EXPECT_FALSE(hasErrors(validate(d, m.project.get())));

    // The history is a record about the content, not content: it does not change the revision.
    Architecture bare = d;
    bare.history.clear();
    EXPECT_EQ(revision(bare), revision(d));

    // It survives the round trip, and a further revision continues the lineage.
    auto back = Architecture::fromJson(d.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), d.toJson());
    Architecture optimized = d;
    optimized.features.push_back(spheres());
    RevisionRequest second;
    second.newId = "arch-multi-opt1";
    second.reason = "optimized";
    second.basis = "optimization run run-7";
    auto next = deriveRevision(d, optimized, second);
    ASSERT_TRUE(next) << next.message();
    ASSERT_EQ(next.value().history.size(), 3u);
    EXPECT_EQ(next.value().history[2].from, "arch-multi-cal1@" + revision(d));
    EXPECT_EQ(next.value().history[2].changes[0], "features: 'particles' added");

    // Both live beside the source in the project.
    put(*m.project, d);
    put(*m.project, next.value());
    auto w = workspaceOf(*m.project);
    ASSERT_TRUE(w);
    ASSERT_NE(w.value().find("arch-multi"), nullptr);
    EXPECT_EQ(revision(*w.value().find("arch-multi")), sourceRevision);
    EXPECT_EQ(w.value().find("arch-multi-opt1")->history.size(), 3u);
}

TEST(MatterElements, AStackAnalysisSaysThatItDoesNotResolveFeatures)
{
    auto project = example("b-energy-converter.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-bonded");
    const Stack* stack = a.stack("st-beam");
    ASSERT_NE(stack, nullptr);
    const SolverCapability* laminate = coupling::findMatterCapability("laminate");
    ASSERT_NE(laminate, nullptr);
    const Compatibility before = checkStack(a, *stack, *laminate, project->materials);

    Feature pores;
    pores.id = "pores";
    pores.kind = "void";
    pores.region = "substrate";
    pores.shape = "sphere";
    pores.dimensions["radius"] = metres(2e-5);
    SourcedValue fraction;
    fraction.value = 0.05;
    fraction.provenance = "assumed";
    pores.volumeFraction = fraction;
    a.features.push_back(pores);
    const Compatibility after = checkStack(a, *a.stack("st-beam"), *laminate, project->materials);
    EXPECT_EQ(after.compatible, before.compatible);  // a warning, not a refusal
    bool said = false;
    for (const auto& i : after.issues)
        if (i.code == "features-not-resolved") {
            said = true;
            EXPECT_EQ(i.severity, "warning");
            EXPECT_NE(i.message.find("substrate"), std::string::npos);
        }
    EXPECT_TRUE(said);
    for (const auto& i : before.issues)
        EXPECT_NE(i.code, "features-not-resolved");
}
