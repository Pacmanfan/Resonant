// The analysis `acoustic.structure-focusing` (RES-META-026): the focusing measures of a designed rod lens
// through the analysis catalogue, with their definitions and regions in the result; sensitivity of the
// measures to a geometry parameter; refusals.
#include "coupling/EngineeredStructureAnalyses.h"
#include "functional/FunctionalStudy.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::functional;
using nlohmann::json;

namespace {

double metric(const json& d, const std::string& key)
{
    for (const json& m : d["metrics"])
        if (m["key"] == key)
            return m["value"].get<double>();
    ADD_FAILURE() << "no metric " << key;
    return 0.0;
}

// A graded-index lens of rigid rods (6 x 15, a = 10 mm) in air, a plane wave at 5 kHz, a target 40 mm behind it.
FunctionalStructure lensStructure(double maxRadius = 0.0035)
{
    FunctionalStructure s;
    s.id = "fs-lens";
    s.name = "Graded rod lens";
    s.domains = {"acoustic"};
    s.analysis.kind = coupling::kStructureFocusingAnalysis;
    s.analysis.settings = {
        {"lens", {{"kind", "graded-index"}, {"latticeConstant", 0.01}, {"rows", 15}, {"columns", 6}, {"maxRadius", "rmax"}, {"minRadius", 0.0015},
                  {"background", "mat-air"}, {"origin", {0.05, -0.075, 0.0}}}},
        {"frequencyHz", 5000.0},
        {"cellSize", 0.00125},
        {"regionMin", {0.0, -0.11, 0.0}},
        {"regionMax", {0.28, 0.11, 0.0}},
        {"source", "plane"},
        {"sourcePosition", {0.02, 0.0, 0.0}},
        {"target", {{"shape", "circle"}, {"centre", {0.15, 0.0}}, {"radius", 0.012}}},
        {"reference", {{"shape", "circle"}, {"centre", {0.15, 0.09}}, {"radius", 0.012}}}};
    Parameter r;
    r.id = "rmax";
    r.name = "Largest rod radius";
    r.kind = ParameterKind::Free;
    r.value = maxRadius;
    r.minimum = 0.002;
    r.maximum = 0.0048;
    r.unit = "m";
    s.parameters.push_back(r);
    return s;
}

}  // namespace

TEST(StructureFocusingAnalysis, MeasuresWithDefinitionsAndRegionsAndSensitivityToTheGeometry)
{
    const AnalysisKind* kind = AnalysisRegistry::instance().find(coupling::kStructureFocusingAnalysis);
    ASSERT_NE(kind, nullptr);
    EXPECT_EQ(toString(kind->category), "focusing");
    EXPECT_NE(kind->metric("focus.concentrationRatio"), nullptr);
    const auto project = Project::createNew("lens");
    auto result = analyzeDocument(lensStructure(), *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_TRUE(result) << result.message();
    const json& d = result.value();
    EXPECT_EQ(d["details"]["fidelity"], "transient spatial model");
    // The lens concentrates: more energy in the target than without it, and more than in the reference region.
    EXPECT_GT(metric(d, "focus.gain"), 1.6);
    EXPECT_GT(metric(d, "focus.concentrationRatio"), metric(d, "reference.concentrationRatio"));
    EXPECT_NEAR(metric(d, "focus.concentrationRatio"), metric(d, "focus.targetMean") / metric(d, "focus.referenceMean"), 1e-9);
    EXPECT_NEAR(metric(d, "focus.peakRatio"), metric(d, "focus.peak") / metric(d, "focus.referenceMean"), 1e-9);
    EXPECT_NEAR(metric(d, "focus.positionY"), 0.0, 0.004);  // on the axis
    EXPECT_GT(metric(d, "focus.spotWidthY"), 0.02);         // a diffraction-limited spot, not a point
    EXPECT_LT(metric(d, "focus.steadiness"), 0.05);
    EXPECT_GT(metric(d, "structure.rigidCells"), 0.0);
    // Every measure comes with its definition and with the regions it was taken on.
    EXPECT_GE(d["details"]["definitions"].size(), 9u);
    EXPECT_EQ(d["details"]["regions"]["target"]["shape"], "circle");
    EXPECT_NEAR(d["details"]["regions"]["target"]["area"].get<double>(), 3.14159265 * 0.012 * 0.012, 1e-9);
    EXPECT_EQ(d["details"]["design"]["kind"], "graded-index (sech)");
    EXPECT_EQ(d["details"]["design"]["radii"].size(), 15u);
    EXPECT_FALSE(d["details"]["focus"].contains("field"));
    // Curves: along the axis with and without the structure, across the focus, and (a designed lens) the design
    // index row by row (REQ-CHAT-20261128-049).
    ASSERT_EQ(d["curves"].size(), 4u);
    EXPECT_EQ(d["curves"][0]["id"], "alongAxis");
    EXPECT_EQ(d["curves"][1]["id"], "alongAxisReference");
    EXPECT_EQ(d["curves"][2]["id"], "acrossFocus");
    EXPECT_EQ(d["curves"][3]["id"], "designIndex");
    EXPECT_EQ(d["curves"][3]["x"], d["details"]["design"]["rowHeights"]);
    EXPECT_EQ(d["curves"][3]["y"], d["details"]["design"]["indices"]);

    // Sensitivity to geometry: thinner rods give a weaker index gradient and a weaker concentration.
    auto weaker = analyzeDocument(lensStructure(0.0025), *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_TRUE(weaker) << weaker.message();
    EXPECT_LT(metric(weaker.value(), "focus.gain"), metric(d, "focus.gain"));
    EXPECT_GT(metric(weaker.value(), "focus.gain"), 0.8);
}

TEST(StructureFocusingAnalysis, RefusesWhatItCannotMeasure)
{
    const auto project = Project::createNew("lens");
    FunctionalStructure s = lensStructure();
    s.analysis.settings.erase("target");
    auto r = analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("target"), std::string::npos);
    s = lensStructure();
    s.analysis.settings["reference"]["centre"] = {5.0, 5.0};  // outside the computed region
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s = lensStructure();
    s.analysis.settings["frequencyHz"] = 0.0;
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s = lensStructure(0.006);  // rods that would touch (and beyond the parameter's own range)
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s = lensStructure();
    s.analysis.settings["lens"]["minRadius"] = 0.0046;  // not below the largest rod
    r = analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("lens"), std::string::npos);
    s = lensStructure();
    s.analysis.settings["lens"]["background"] = "mat-unobtainium";
    EXPECT_FALSE(analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr));
    s = lensStructure();
    s.analysis.settings["lens"]["kind"] = "phase-gradient";
    s.analysis.settings["lens"]["focalDistance"] = 0.01;  // far too close for the rods' index range
    r = analyzeDocument(s, *project, AnalysisRegistry::instance(), "", nullptr);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("index range"), std::string::npos);
}
