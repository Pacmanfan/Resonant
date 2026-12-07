// Process calibration (REQ-CHAT-20261206-027, RES-OFAB-008): test structures at the process's
// scale; measurements revise a calibration that keeps its history; applied, they become the
// demonstrated limits with their source (combined conservatively), the depth per pass and the
// spot; a calibration of one machine or material is refused for another.
#include "fabrication/ProcessCalibration.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::fabrication;

namespace {

const CalibrationArtifact* artifact(const std::vector<CalibrationArtifact>& list, const std::string& id)
{
    for (const CalibrationArtifact& a : list)
        if (a.id == id)
            return &a;
    return nullptr;
}

CalibrationProfile empty()
{
    CalibrationProfile c;
    c.id = "fiber-steel";
    c.name = "Fiber laser on stainless steel";
    c.device = "fiber-laser-20w-1064";
    c.process = "fiber-laser";
    c.material = "stainless steel";
    return c;
}

Measurement measured(const char* quantity, double value, const char* artifactId)
{
    Measurement m;
    m.quantity = quantity;
    m.value = value;
    m.artifact = artifactId;
    m.method = "optical microscope";
    return m;
}

}  // namespace

TEST(ProcessCalibration, TheArtifactsAreAtTheProcesssScaleAndAreReliefs)
{
    const ProcessProfile& uv = *findProcessProfile(genericProcessProfiles(), "uv-laser");  // 10 µm nominal
    const auto list = calibrationArtifacts(uv);
    ASSERT_EQ(list.size(), 11u);
    for (const char* id : {"line-ladder", "gap-ladder", "depth-ladder", "level-staircase", "period-ladder", "slope-wedge", "crossed-grating",
                           "position-grid", "repeated-posts", "roughness-pads", "zone-plate"}) {
        const CalibrationArtifact* a = artifact(list, id);
        ASSERT_NE(a, nullptr) << id;
        EXPECT_TRUE(validateRelief(a->relief)) << id;
        EXPECT_LE(a->relief.nx, 4096u) << id;
        EXPECT_LE(a->relief.nx * a->relief.ny, 2048u * 2048u) << id;
        EXPECT_FALSE(a->description.empty()) << id;
        // Every step says what it is and what to measure on it.
        EXPECT_EQ(a->stepLabels.size(), a->steps.size()) << id;
        EXPECT_FALSE(a->measure.empty()) << id;
        EXPECT_EQ(findArtifact(list, id), a);
    }
    EXPECT_EQ(findArtifact(list, "nothing"), nullptr);
    const CalibrationArtifact* lines = artifact(list, "line-ladder");
    EXPECT_NEAR(lines->steps.front(), 5e-6, 1e-15);
    EXPECT_NEAR(lines->steps.back(), 40e-6, 1e-15);
    // The narrowest raised line of the ladder is the narrowest step.
    const ReliefInspection in = inspectRelief(lines->relief);
    EXPECT_NEAR(in.smallestFeature, 5e-6, 0.5e-6);
    EXPECT_EQ(artifact(list, "depth-ladder")->stepUnit, "passes");
    EXPECT_EQ(artifact(list, "slope-wedge")->relief.levels.size(), 0u);
    EXPECT_TRUE(artifact(list, "line-ladder")->toJson()["inspection"].contains("depth"));

    // The fiber laser as delivered: no feature is known, so a wide ladder, and it says so.
    const auto unknown = calibrationArtifacts(*findProcessProfile(genericProcessProfiles(), "fiber-laser"),
                                              findDevice(deviceTemplates(), "fiber-laser-20w-1064"));
    EXPECT_NEAR(artifact(unknown, "line-ladder")->steps.front(), 15e-6, 1e-15);  // the family's 30 µm nominal halves
    ProcessProfile none = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    none.minFeature = ProcessLimit{};
    const auto wide = calibrationArtifacts(none);
    EXPECT_NEAR(artifact(wide, "line-ladder")->steps.front(), 5e-6, 1e-15);
    EXPECT_NE(artifact(wide, "line-ladder")->description.find("unknown"), std::string::npos);
}

TEST(ProcessCalibration, MeasurementsReviseTheCalibrationAndKeepItsHistory)
{
    auto r1 = addMeasurements(empty(), {measured("minFeature", 45e-6, "line-ladder"), measured("depthPerPass", 0.9e-6, "depth-ladder")},
                              "2026-12-07", "first coupon");
    ASSERT_TRUE(r1) << r1.message();
    EXPECT_EQ(r1.value().revision, 1);
    EXPECT_TRUE(r1.value().history.empty());
    EXPECT_EQ(r1.value().measurements[0].date, "2026-12-07");
    auto r2 = addMeasurements(r1.value(), {measured("minFeature", 50e-6, "line-ladder"), measured("depthPerPass", 1.1e-6, "depth-ladder")},
                              "2026-12-08", "second coupon");
    ASSERT_TRUE(r2);
    EXPECT_EQ(r2.value().revision, 2);
    ASSERT_EQ(r2.value().history.size(), 1u);
    EXPECT_EQ(r2.value().history[0]["revision"], 1);
    EXPECT_EQ(r2.value().measurements.size(), 4u);
    auto back = calibrationFromJson(r2.value().toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), r2.value().toJson());

    EXPECT_FALSE(addMeasurements(r2.value(), {}, "2026-12-09", "nothing"));
    EXPECT_FALSE(addMeasurements(r2.value(), {measured("luck", 1.0, "")}, "2026-12-09", ""));
    EXPECT_FALSE(addMeasurements(r2.value(), {measured("minFeature", -1.0, "")}, "2026-12-09", ""));
    CalibrationProfile orphan = empty();
    orphan.material.clear();
    EXPECT_FALSE(validateCalibration(orphan));
}

TEST(ProcessCalibration, AppliedTheMeasuredValuesBecomeDemonstratedWithTheirSource)
{
    const ProcessProfile& family = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    const DeviceProfile& fiber = *findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    const ProcessProfile onDevice = effectiveProcess(family, fiber).value().profile;
    auto c = addMeasurements(empty(),
                             {measured("minFeature", 45e-6, "line-ladder"), measured("minFeature", 50e-6, "line-ladder"),
                              measured("maxDepth", 60e-6, "depth-ladder"), measured("maxDepth", 55e-6, "depth-ladder"),
                              measured("depthPerPass", 0.9e-6, "depth-ladder"), measured("depthPerPass", 1.1e-6, "depth-ladder"),
                              measured("spotSize", 42e-6, "line-ladder")},
                             "2026-12-07", "coupon 1");
    ASSERT_TRUE(c);
    auto applied = applyCalibration(onDevice, fiber, c.value(), "stainless steel");
    ASSERT_TRUE(applied) << applied.message();
    const ProcessProfile& p = applied.value().profile;
    // The largest smallest-feature, the smallest maximum depth: what a part can rely on.
    EXPECT_EQ(p.minFeature.demonstrated.basis, "demonstrated");
    EXPECT_NEAR(p.minFeature.demonstrated.value, 50e-6, 1e-15);
    EXPECT_NEAR(p.maxDepth.demonstrated.value, 55e-6, 1e-15);
    EXPECT_NE(p.minFeature.demonstrated.source.find("calibration 'fiber-steel' revision 1"), std::string::npos);
    EXPECT_NE(p.minFeature.demonstrated.source.find("2 measurements"), std::string::npos);
    EXPECT_NEAR(applied.value().depthPerPass, 1.0e-6, 1e-15);
    EXPECT_NEAR(applied.value().depthPerPassSpread, std::sqrt(0.02) * 1e-6, 1e-12);
    EXPECT_EQ(p.calibrationStatus, "characterized");
    EXPECT_EQ(p.material, "stainless steel");
    EXPECT_EQ(p.measuredPerformance.size(), 7u);
    // The device carries its calibration and its demonstrated spot; the gap follows the spot.
    const DeviceProfile& d = applied.value().device;
    EXPECT_EQ(d.calibrationRevision, 1);
    EXPECT_EQ(findDeviceParameter(d, "spotSize")->value.basis, "demonstrated");
    EXPECT_NEAR(p.minGap.nominal.value, 42e-6, 1e-15);

    // A 60 µm relief is now judged on what was demonstrated: within it.
    MicroRelief r;
    r.nx = 120;
    r.ny = 8;
    r.dx = r.dy = 6e-6;
    r.levels = {0.0, 20e-6};
    r.height.resize(r.nx * r.ny);
    for (std::size_t k = 0; k < r.height.size(); ++k)
        r.height[k] = ((k % r.nx) / 10) % 2 ? 20e-6 : 0.0;
    const ProcessAssessment a = assessRelief(inspectRelief(r), p, genericProcessProfiles(), -1.0, {"stainless steel", 0.0});
    for (const FeasibilityCheck& check : a.checks) {
        if (check.id == "feature") {
            EXPECT_EQ(check.basis, "demonstrated");
        }
    }

    // Another machine, another process or another material: refused.
    DeviceProfile other = fiber;
    other.id = "another-fiber-laser";
    EXPECT_FALSE(applyCalibration(onDevice, other, c.value(), "stainless steel"));
    EXPECT_NE(applyCalibration(onDevice, other, c.value(), "").message().find("never reused for another"), std::string::npos);
    EXPECT_FALSE(applyCalibration(*findProcessProfile(genericProcessProfiles(), "uv-laser"), fiber, c.value(), "stainless steel"));
    EXPECT_NE(applyCalibration(onDevice, fiber, c.value(), "aluminium").message().find("material is never reused"), std::string::npos);
}

TEST(ProcessCalibration, TheSecondSetOfArtifactsIsTwoDimensionalAndKnown)
{
    const ProcessProfile& uv = *findProcessProfile(genericProcessProfiles(), "uv-laser");  // 10 µm nominal
    const auto list = calibrationArtifacts(uv, nullptr, 0.0, 633e-9);
    // The crossed grating: posts on a square lattice, two levels, periods along x and y.
    const CalibrationArtifact& crossed = *artifact(list, "crossed-grating");
    ASSERT_EQ(crossed.steps.size(), 2u);
    EXPECT_DOUBLE_EQ(crossed.steps[0], crossed.steps[1]);
    EXPECT_EQ(crossed.relief.levels.size(), 2u);
    EXPECT_GT(crossed.relief.ny, 8u);
    // The position grid: four crosses along x and four along y from the corner, a spacing apart.
    const CalibrationArtifact& grid = *artifact(list, "position-grid");
    ASSERT_EQ(grid.steps.size(), 8u);
    EXPECT_NEAR(grid.steps[3], 4.0 * grid.steps[0], 1e-15);
    EXPECT_EQ(grid.stepLabels[4], "y 1");
    // The posts: 25 identical heights.
    const CalibrationArtifact& posts = *artifact(list, "repeated-posts");
    EXPECT_EQ(posts.steps.size(), 25u);
    EXPECT_TRUE(std::all_of(posts.steps.begin(), posts.steps.end(), [&](double h) { return h == posts.steps.front(); }));
    // The zone plate: its focal length makes the outermost of 16 zones about twice the feature wide,
    // and its relief has the zones' radii.
    const CalibrationArtifact& zp = *artifact(list, "zone-plate");
    ASSERT_EQ(zp.steps.size(), 1u);
    const double f = zp.steps[0], lambda = 633e-9;
    const double r16 = std::sqrt(16 * lambda * f), r15 = std::sqrt(15 * lambda * f);
    EXPECT_NEAR(r16 - r15, 20e-6, 1e-6);
    EXPECT_NE(zp.description.find("633 nm"), std::string::npos);
    // At the plate's centre the first zone is clear; just outside r1 it is raised.
    const MicroRelief& r = zp.relief;
    const std::size_t c = r.nx / 2;
    EXPECT_EQ(r.at(c, c), 0.0);
    const double r1 = std::sqrt(lambda * f);
    const std::size_t i1 = c + static_cast<std::size_t>(std::ceil((r1 + 0.5 * (std::sqrt(2 * lambda * f) - r1)) / r.dx));
    EXPECT_GT(r.at(i1, c), 0.0);
    // Another wavelength, another focal length.
    EXPECT_GT(artifact(calibrationArtifacts(uv, nullptr, 0.0, 405e-9), "zone-plate")->steps[0], f);
}

namespace {

CalibrationRun runOf(const CalibrationArtifact& a, std::vector<RunStep> steps)
{
    CalibrationRun r;
    r.id = "run-1";
    r.artifact = a.id;
    r.device = "uv-laser-355";
    r.process = "uv-laser";
    r.material = "pmma";
    r.date = "2026-12-07";
    r.by = "lab";
    r.method = "optical microscope";
    r.parameters = {{"power", 2.0}, {"speed", 0.1}, {"passes", 1}};
    r.steps = std::move(steps);
    return r;
}

RunStep stepOf(double measured, bool present = true)
{
    RunStep s;
    s.present = present;
    s.measured = measured;
    return s;
}

RunStep missing()
{
    RunStep s;
    s.present = false;
    return s;
}

double quantity(const DeviationAnalysis& d, const std::string& q)
{
    for (const Measurement& m : d.measurements)
        if (m.quantity == q)
            return m.value;
    return -1.0;
}

}  // namespace

TEST(ProcessCalibration, ARunsDeviationsGiveTheCalibrationValuesByTheirRules)
{
    const ProcessProfile& uv = *findProcessProfile(genericProcessProfiles(), "uv-laser");
    const auto list = calibrationArtifacts(uv);

    // Lines: the two narrowest did not stand; the rest came out 1 µm wider than drawn.
    const CalibrationArtifact& lines = *artifact(list, "line-ladder");  // 5, 7, 10, 14, 20, 28, 40 µm
    std::vector<RunStep> s = {missing(), missing()};
    for (std::size_t k = 2; k < lines.steps.size(); ++k)
        s.push_back(stepOf(lines.steps[k] + 1e-6));
    auto d = analyzeDeviations(lines, runOf(lines, s));
    ASSERT_TRUE(d) << d.message();
    EXPECT_NEAR(quantity(d.value(), "minFeature"), 11e-6, 1e-12);  // the 10 µm line, measured 11 µm
    EXPECT_NEAR(d.value().bias, 1e-6, 1e-12);
    EXPECT_EQ(d.value().presentSteps, 5u);
    EXPECT_TRUE(d.value().fitted);
    EXPECT_NEAR(d.value().scale, 1.0, 1e-9);
    EXPECT_NEAR(d.value().offset, 1e-6, 1e-12);
    bool wider = false;
    for (const std::string& t : d.value().statements)
        wider = wider || t.find("wider") != std::string::npos;
    EXPECT_TRUE(wider);
    // A line that stands below one that did not is not counted: the rule needs every wider one.
    s[0] = stepOf(5e-6);
    auto gap = analyzeDeviations(lines, runOf(lines, s));
    ASSERT_TRUE(gap);
    EXPECT_NEAR(quantity(gap.value(), "minFeature"), 11e-6, 1e-12);

    // Depth per pass: 0.8 µm a pass with a little scatter; the one-pass pad is the minimum depth.
    const CalibrationArtifact& ladder = *artifact(list, "depth-ladder");
    auto depth = analyzeDeviations(ladder, runOf(ladder, {stepOf(0.82e-6), stepOf(1.58e-6), stepOf(3.22e-6), stepOf(6.38e-6), stepOf(12.81e-6)}));
    ASSERT_TRUE(depth) << depth.message();
    EXPECT_NEAR(quantity(depth.value(), "depthPerPass"), 0.8e-6, 0.01e-6);
    EXPECT_GT(quantity(depth.value(), "depthRepeatability"), 0.0);
    EXPECT_LT(quantity(depth.value(), "depthRepeatability"), 0.1e-6);
    EXPECT_NEAR(quantity(depth.value(), "minDepth"), 0.82e-6, 1e-15);

    // The staircase: every level distinct, measured 10 % deeper than drawn.
    const CalibrationArtifact& stairs = *artifact(list, "level-staircase");
    std::vector<RunStep> treads;
    for (double h : stairs.steps)
        treads.push_back(stepOf(1.1 * h));
    auto st = analyzeDeviations(stairs, runOf(stairs, treads));
    ASSERT_TRUE(st);
    EXPECT_NEAR(quantity(st.value(), "depthStep"), 1.1 * (stairs.steps[1] - stairs.steps[0]), 1e-12);
    // Two treads at one height: no step is demonstrated.
    treads[3] = treads[2];
    auto flat = analyzeDeviations(stairs, runOf(stairs, treads));
    ASSERT_TRUE(flat);
    EXPECT_LT(quantity(flat.value(), "depthStep"), 0.0);

    // Wedges: up to 60° within 10 %, the 75° one came out at 62°.
    const CalibrationArtifact& wedges = *artifact(list, "slope-wedge");
    const double deg = 3.14159265358979 / 180.0;
    auto w = analyzeDeviations(wedges, runOf(wedges, {stepOf(29 * deg), stepOf(44 * deg), stepOf(57 * deg), stepOf(62 * deg), missing()}));
    ASSERT_TRUE(w);
    EXPECT_NEAR(quantity(w.value(), "maxSlope"), 57 * deg, 1e-12);

    // Gratings: the period ladder's shortest complete grating gives half its period.
    const CalibrationArtifact& periods = *artifact(list, "period-ladder");
    std::vector<RunStep> g = {missing()};
    for (std::size_t k = 1; k < periods.steps.size(); ++k)
        g.push_back(stepOf(periods.steps[k] * 1.002));
    auto pl = analyzeDeviations(periods, runOf(periods, g));
    ASSERT_TRUE(pl);
    EXPECT_NEAR(quantity(pl.value(), "minFeature"), 0.5 * periods.steps[1] * 1.002, 1e-12);

    // Crosses: the largest placement error.
    const CalibrationArtifact& grid = *artifact(list, "position-grid");
    std::vector<RunStep> crosses;
    for (std::size_t k = 0; k < grid.steps.size(); ++k)
        crosses.push_back(stepOf(grid.steps[k] + (k == 5 ? 3e-6 : 1e-6)));
    auto pg = analyzeDeviations(grid, runOf(grid, crosses));
    ASSERT_TRUE(pg);
    EXPECT_NEAR(quantity(pg.value(), "positioning"), 3e-6, 1e-12);

    // Posts: the spread of their heights.
    const CalibrationArtifact& posts = *artifact(list, "repeated-posts");
    std::vector<RunStep> heights;
    for (std::size_t k = 0; k < posts.steps.size(); ++k)
        heights.push_back(stepOf(posts.steps[k] + (k % 2 ? 0.1e-6 : -0.1e-6)));
    auto rp = analyzeDeviations(posts, runOf(posts, heights));
    ASSERT_TRUE(rp);
    EXPECT_NEAR(quantity(rp.value(), "depthRepeatability"), 0.1e-6, 0.01e-6);

    // Pads: the largest roughness.
    const CalibrationArtifact& pads = *artifact(list, "roughness-pads");
    auto ra = analyzeDeviations(pads, runOf(pads, {stepOf(0.05e-6), stepOf(0.2e-6), stepOf(0.4e-6)}));
    ASSERT_TRUE(ra);
    EXPECT_NEAR(quantity(ra.value(), "roughness"), 0.4e-6, 1e-15);

    // The crossed grating and the zone plate give no limit, only their scale errors.
    const CalibrationArtifact& crossed = *artifact(list, "crossed-grating");
    auto cg = analyzeDeviations(crossed, runOf(crossed, {stepOf(crossed.steps[0] * 1.01), stepOf(crossed.steps[1] * 0.995)}));
    ASSERT_TRUE(cg);
    EXPECT_TRUE(cg.value().measurements.empty());
    EXPECT_NE(cg.value().statements.front().find("anisotropy of 1.50 %"), std::string::npos);
    const CalibrationArtifact& zp = *artifact(list, "zone-plate");
    auto z = analyzeDeviations(zp, runOf(zp, {stepOf(zp.steps[0] * 1.02)}));
    ASSERT_TRUE(z);
    EXPECT_TRUE(z.value().measurements.empty());
    EXPECT_NE(z.value().statements.front().find("+2.00 %"), std::string::npos);
    EXPECT_NE(z.value().statements.front().find("+1.00 %"), std::string::npos);
}

TEST(ProcessCalibration, ARunIsRecordedWithItsParametersAndFeedsTheNextRevision)
{
    const ProcessProfile& uv = *findProcessProfile(genericProcessProfiles(), "uv-laser");
    const auto list = calibrationArtifacts(uv);
    const CalibrationArtifact& ladder = *artifact(list, "depth-ladder");
    CalibrationRun run = runOf(ladder, {stepOf(0.8e-6), stepOf(1.6e-6), missing(), stepOf(6.4e-6), stepOf(12.8e-6)});
    run.files = {"measurements/run-1/profile.csv"};
    run.job = "job-uv-depth-ladder";
    // It round-trips through JSON, with the parameters as set and the missing pad.
    auto back = calibrationRunFromJson(run.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().parameters["power"], 2.0);
    EXPECT_FALSE(back.value().steps[2].present);
    EXPECT_TRUE(std::isnan(back.value().steps[2].measured));
    EXPECT_EQ(back.value().files.size(), 1u);
    // Steps may be written as numbers (measured) and null (did not come out).
    auto shorthand = calibrationRunFromJson({{"artifact", "depth-ladder"}, {"device", "d"}, {"process", "p"}, {"material", "m"},
                                             {"steps", {0.8e-6, 1.6e-6, nullptr, 6.4e-6, 12.8e-6}}});
    ASSERT_TRUE(shorthand) << shorthand.message();
    EXPECT_FALSE(shorthand.value().steps[2].present);

    // Refused: another artifact, the wrong number of steps, a value for a step that did not come out.
    EXPECT_FALSE(analyzeDeviations(*artifact(list, "line-ladder"), run));
    CalibrationRun shortRun = run;
    shortRun.steps.pop_back();
    EXPECT_FALSE(analyzeDeviations(ladder, shortRun));
    CalibrationRun contradiction = run;
    contradiction.steps[0].present = false;
    EXPECT_FALSE(analyzeDeviations(ladder, contradiction));
    EXPECT_FALSE(calibrationRunFromJson({{"artifact", "depth-ladder"}}));

    // Its measurements become the calibration's next revision, with the run as their source.
    auto d = analyzeDeviations(ladder, run);
    ASSERT_TRUE(d);
    CalibrationProfile c;
    c.id = "uv-pmma";
    c.device = "uv-laser-355";
    c.process = "uv-laser";
    c.material = "pmma";
    auto r1 = addMeasurements(c, d.value().measurements, run.date, "from run-1");
    ASSERT_TRUE(r1) << r1.message();
    EXPECT_EQ(r1.value().revision, 1);
    EXPECT_NE(r1.value().measurements.front().note.find("run-1"), std::string::npos);
    EXPECT_EQ(r1.value().measurements.front().method, "optical microscope");
}
