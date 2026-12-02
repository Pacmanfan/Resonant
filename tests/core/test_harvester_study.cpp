// The reference engineering study (Prompt 33 stage 8, REQ-CHAT-20261128-121; RES-REH-043..045): REH-1's baseline and
// optimization study runs from a clean state, is reproducible (the same inputs, the same run id and the same numbers),
// verifies its optimum by a separate code path, prepares a measurement the laboratory can take, and reports with the
// device revision and the run in every export - calculated results apart from assumptions, nothing presented as
// observed.

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/HarvesterLaboratory.h"
#include "coupling/HarvesterStudy.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <sstream>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

HarvesterStudyOptions quick()
{
    HarvesterStudyOptions o;
    o.startHz = 150.0;
    o.endHz = 320.0;
    o.points = 41;
    o.optimizationEvaluations = 64;
    o.robustSamples = 6;
    o.optimizationPoints = 25;
    return o;
}

// One study for the tests of this file (a run takes seconds).
const HarvesterStudy& reference()
{
    static const HarvesterStudy study = [] {
        auto s = runHarvesterStudy(HarvesterDevice::reference(), quick());
        EXPECT_TRUE(s.ok()) << s.message();
        return s.ok() ? s.value() : HarvesterStudy{};
    }();
    return study;
}

double val(const json& q)
{
    return q.is_number() ? q.get<double>() : q.value("value", 0.0);
}

}  // namespace

TEST(HarvesterStudy, TheReferenceStudyRunsAndIsReproducible)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const HarvesterStudy& s = reference();
    ASSERT_FALSE(s.runId.empty());
    EXPECT_EQ(s.title, "REH-1: Resonant Acoustic Energy Harvester - Baseline and Optimization Study");
    for (const char* part : {"environment", "resonator", "transducer", "load", "ledger", "frequencyResponse", "materials", "structures", "optimization",
                             "sensitivity", "measurement", "limitations"})
        EXPECT_TRUE(s.parts.contains(part)) << part;
    // Reproducible: the same inputs give the same run id and the same numbers (two small runs); other inputs another id.
    HarvesterStudyOptions tiny;
    tiny.points = 21;
    tiny.optimizationEvaluations = 8;
    tiny.robustSamples = 4;
    tiny.optimizationPoints = 21;
    auto one = runHarvesterStudy(reh, tiny), two = runHarvesterStudy(reh, tiny);
    ASSERT_TRUE(one.ok() && two.ok());
    EXPECT_EQ(one.value().runId, two.value().runId);
    for (const char* part : {"frequencyResponse", "materials", "structures", "optimization", "sensitivity"})
        EXPECT_EQ(one.value().parts[part], two.value().parts[part]) << part;
    EXPECT_EQ(harvesterStudyRunId(reh, quick()), s.runId);
    HarvesterStudyOptions other = quick();
    other.points = 43;
    EXPECT_NE(harvesterStudyRunId(reh, other), s.runId);
    HarvesterDevice louder = reh;
    louder.system.source.amplitude *= 2.0;
    EXPECT_NE(harvesterStudyRunId(louder, quick()), s.runId);
    // The ledger balances and may be presented.
    EXPECT_TRUE(s.parts["ledger"]["diagnostics"]["presentable"].get<bool>()) << s.parts["ledger"]["diagnostics"].dump().substr(0, 600);
    EXPECT_TRUE(s.parts["ledger"]["steadyState"]["verified"].get<bool>());
    // The comparisons: every design verified; the engineered channel and the resonator against the bare face.
    for (const char* c : {"materials", "structures"})
        for (const json& d : s.parts[c]["designs"])
            EXPECT_TRUE(d["verified"].get<bool>()) << c << " " << d["id"];
    std::map<std::string, double> power;
    for (const json& d : s.parts["structures"]["designs"])
        power[d["id"]] = val(d["loadPower"]);
    EXPECT_GT(power["quarter-wave"], power["helmholtz"]);
    EXPECT_GT(power["helmholtz"], power["face"]);
    // The architected substrates change the mechanical response: another power resonance.
    std::map<std::string, double> resonance;
    for (const json& d : s.parts["materials"]["designs"])
        resonance[d["id"]] = val(d["powerResonance"]);
    EXPECT_GT(std::abs(resonance["lattice"] - resonance["homogeneous"]), 1.0);
    EXPECT_GT(std::abs(resonance["graded"] - resonance["homogeneous"]), 0.1);
    // The optimum: feasible and rejected candidates, verified by a direct load sweep within 5 %, and not worse than the baseline.
    const json& op = s.parts["optimization"];
    EXPECT_GT(op["run"]["feasible"].get<int>(), 0);
    // The load power is flat near its optimum resistor: the engine's power within 1 % of the sweep's optimum, the resistor within 10 %.
    EXPECT_GE(op["verification"]["enginePower"].get<double>(), 0.99 * op["verification"]["optimalPower"].get<double>()) << op["verification"].dump();
    EXPECT_LT(op["verification"]["agreement"].get<double>(), 0.1) << op["verification"].dump();
    const json& versus = op["comparison"]["designs"];
    ASSERT_EQ(versus.size(), 2u);
    EXPECT_GE(val(versus[1]["loadPower"]), val(versus[0]["loadPower"]));
    // Sensitivities of every free variable, and the spread of the optimum over the tolerances around its nominal power.
    // Sensitivities of every free variable, at the baseline and at the optimum; at the baseline the beam's length matters.
    const size_t variables = op["problem"]["designSpace"]["variables"].size();
    EXPECT_EQ(variables, 5u);
    EXPECT_EQ(s.parts["sensitivity"]["local"]["baseline"]["entries"].size(), variables);
    EXPECT_EQ(s.parts["sensitivity"]["local"]["optimum"]["entries"].size(), variables);
    bool lengthMatters = false;
    for (const json& e : s.parts["sensitivity"]["local"]["baseline"]["entries"])
        if (e["variable"] == "resonator.length")
            lengthMatters = std::abs(e["normalized"].get<double>()) > 0.01;
    EXPECT_TRUE(lengthMatters) << s.parts["sensitivity"]["local"]["baseline"].dump();
    const json& u = s.parts["sensitivity"]["uncertainty"]["optimized"];
    EXPECT_EQ(u["samples"], 6);
    EXPECT_LE(u["minimum"].get<double>(), u["nominal"].get<double>());
    EXPECT_GE(u["maximum"].get<double>(), u["nominal"].get<double>());
    EXPECT_GT(u["stddev"].get<double>(), 0.0);
    // The measurement configuration names outputs the laboratory model predicts.
    const json& m = s.parts["measurement"];
    EXPECT_EQ(m["laboratoryModel"], kHarvesterLabModel);
    EXPECT_NE(m["status"].get<std::string>().find("unvalidated"), std::string::npos);
    auto project = Project::createNew("check");
    for (const json& sensor : m["sensors"]) {
        json cfg = {{"inline", reh.toJson()}, {"output", sensor["output"]}};
        EXPECT_TRUE(predictHarvesterLaboratory(cfg, {}, {m["powerResonance"].get<double>()}, *project).ok()) << sensor.dump();
    }
}

TEST(HarvesterStudy, TheReportAndTheExportsNameTheRevisionAndTheRun)
{
    const HarvesterStudy& s = reference();
    ASSERT_FALSE(s.runId.empty());
    auto md = harvesterStudyReport(s, "markdown");
    ASSERT_TRUE(md.ok());
    for (const std::string& needle : {std::string("# REH-1: Resonant Acoustic Energy Harvester"), s.runId, std::string("revision 1"),
                                      std::string("unvalidated"), std::string("calculated"), std::string("nothing is an experimental observation"),
                                      std::string("## 11. Optimization"), std::string("## 14. Known limitations")})
        EXPECT_NE(md.value().find(needle), std::string::npos) << needle;
    for (const char* section : {"Device description", "Geometry and material architecture", "Acoustic environment", "Mechanical, piezoelectric and electrical",
                                "Solver configuration and model fidelity", "Assumptions and exclusions", "Frequency response", "Electrical output and energy accounting",
                                "Material architecture comparison", "Engineered propagation comparison", "Optimization", "Sensitivity and uncertainty",
                                "Validation status", "Known limitations"})
        EXPECT_NE(md.value().find(section), std::string::npos) << section;
    auto html = harvesterStudyReport(s, "html");
    ASSERT_TRUE(html.ok());
    EXPECT_NE(html.value().find("<table"), std::string::npos);
    EXPECT_NE(html.value().find("<h1>"), std::string::npos);
    EXPECT_FALSE(harvesterStudyReport(s, "pdf").ok());
    for (const char* what : {"frequency-response", "comparisons", "ledger"}) {
        auto e = harvesterStudyExport(s, what);
        ASSERT_TRUE(e.ok()) << what;
        EXPECT_NE(e.value().find("# study run: " + s.runId), std::string::npos) << what;
        EXPECT_NE(e.value().find("revision 1"), std::string::npos) << what;
        EXPECT_NE(e.value().find("nothing measured"), std::string::npos) << what;
    }
    // The sweep's rows: one per frequency, each with every column.
    std::istringstream rows(harvesterStudyExport(s, "frequency-response").value());
    std::string line;
    int data = 0;
    while (std::getline(rows, line))
        if (!line.empty() && line[0] != '#' && line.find('[') == std::string::npos) {
            ++data;
            EXPECT_EQ(std::count(line.begin(), line.end(), ','), 6) << line;
        }
    EXPECT_EQ(data, 41);
    auto whole = harvesterStudyExport(s, "study");
    ASSERT_TRUE(whole.ok());
    EXPECT_EQ(json::parse(whole.value())["runId"], s.runId);
    EXPECT_FALSE(harvesterStudyExport(s, "everything").ok());
}
