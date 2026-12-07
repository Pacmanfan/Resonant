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
    ASSERT_EQ(list.size(), 6u);
    for (const char* id : {"line-ladder", "gap-ladder", "depth-ladder", "level-staircase", "period-ladder", "slope-wedge"}) {
        const CalibrationArtifact* a = artifact(list, id);
        ASSERT_NE(a, nullptr) << id;
        EXPECT_TRUE(validateRelief(a->relief)) << id;
        EXPECT_LE(a->relief.nx, 4096u) << id;
        EXPECT_FALSE(a->description.empty()) << id;
    }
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
    for (const FeasibilityCheck& check : a.checks)
        if (check.id == "feature")
            EXPECT_EQ(check.basis, "demonstrated");

    // Another machine, another process or another material: refused.
    DeviceProfile other = fiber;
    other.id = "another-fiber-laser";
    EXPECT_FALSE(applyCalibration(onDevice, other, c.value(), "stainless steel"));
    EXPECT_NE(applyCalibration(onDevice, other, c.value(), "").message().find("never reused for another"), std::string::npos);
    EXPECT_FALSE(applyCalibration(*findProcessProfile(genericProcessProfiles(), "uv-laser"), fiber, c.value(), "stainless steel"));
    EXPECT_NE(applyCalibration(onDevice, fiber, c.value(), "aluminium").message().find("material is never reused"), std::string::npos);
}
