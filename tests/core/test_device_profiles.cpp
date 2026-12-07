// Fabrication devices (REQ-CHAT-20261206-027, RES-OFAB-001, -002): the 20 W 1064 nm fiber laser
// states only what its owner stated, and a design assessed on it is insufficiently characterized
// rather than borrowing the family's figures; profiles round-trip, are validated and revised.
#include "fabrication/DeviceProfile.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::fabrication;

namespace {

MicroRelief lines(double width, double depth)
{
    MicroRelief r;
    r.nx = 120;
    r.ny = 8;
    r.dx = r.dy = width / 10.0;
    r.levels = {0.0, depth};
    r.height.resize(r.nx * r.ny);
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i)
            r.height[i + r.nx * j] = (i / 10) % 2 ? depth : 0.0;
    return r;
}

}  // namespace

TEST(DeviceProfiles, TheFiberLaserStatesOnlyItsWavelengthAndPower)
{
    const DeviceProfile* fiber = findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    ASSERT_NE(fiber, nullptr);
    EXPECT_EQ(fiber->process, "fiber-laser");
    EXPECT_EQ(fiber->kind, "laser");
    ASSERT_TRUE(validateDeviceProfile(*fiber));
    for (const std::string& id : laserParameterIds())
        ASSERT_NE(findDeviceParameter(*fiber, id), nullptr) << id;
    const DeviceParameter* wavelength = findDeviceParameter(*fiber, "wavelength");
    EXPECT_EQ(wavelength->value.basis, "nominal");
    EXPECT_NEAR(wavelength->value.value, 1064e-9, 1e-15);
    EXPECT_NE(wavelength->value.source.find("not a measurement"), std::string::npos);
    EXPECT_NEAR(findDeviceParameter(*fiber, "averagePower")->max.value, 20.0, 1e-12);
    for (const char* id : {"spotSize", "pulseDuration", "repetitionRate", "pulseEnergy", "scanSpeed", "hatchSpacing"}) {
        const DeviceParameter* p = findDeviceParameter(*fiber, id);
        EXPECT_FALSE(p->value.known()) << id;
        EXPECT_FALSE(p->min.known() || p->max.known()) << id;
    }
    EXPECT_FALSE(fiber->workingX.known());
    EXPECT_FALSE(fiber->positioning.known());
    EXPECT_EQ(fiber->calibrationRevision, 0);
    EXPECT_TRUE(fiber->validatedFormat.empty());
    bool never = false;
    for (const std::string& s : fiber->safety)
        never = never || s.find("never sends") != std::string::npos;
    EXPECT_TRUE(never);
    // The others are empty profiles of their kind.
    for (const char* id : {"uv-laser-generic", "photolithography-generic", "two-photon-generic"}) {
        const DeviceProfile* d = findDevice(deviceTemplates(), id);
        ASSERT_NE(d, nullptr) << id;
        EXPECT_TRUE(validateDeviceProfile(*d)) << id;
        for (const DeviceParameter& p : d->parameters)
            EXPECT_FALSE(p.value.known()) << id << " " << p.id;
    }
}

// On the device, the limits it sets are its own: unknown here, so the assessment says so instead
// of judging against the fiber-laser family's 30 µm.
TEST(DeviceProfiles, TheDeviceMakesTheProcessConcreteAndUnknownStaysUnknown)
{
    const ProcessProfile& family = *findProcessProfile(genericProcessProfiles(), "fiber-laser");
    DeviceProfile fiber = *findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    auto e = effectiveProcess(family, fiber);
    ASSERT_TRUE(e) << e.message();
    EXPECT_FALSE(e.value().profile.minFeature.nominal.known());
    EXPECT_FALSE(e.value().profile.positioning.nominal.known());
    EXPECT_FALSE(e.value().profile.workingArea.nominal.known());
    EXPECT_EQ(e.value().profile.device, "fiber-laser-20w-1064");
    EXPECT_NE(e.value().profile.name.find("20 W 1064 nm"), std::string::npos);
    bool notAssumed = false;
    for (const std::string& s : e.value().statements)
        notAssumed = notAssumed || s.find("30 µm, is not assumed") != std::string::npos;
    EXPECT_TRUE(notAssumed);

    const ReliefInspection in = inspectRelief(lines(100e-6, 20e-6));
    const ProcessAssessment onFamily = assessRelief(in, family, genericProcessProfiles());
    EXPECT_EQ(onFamily.classification, "feasible") << onFamily.summary;
    const ProcessAssessment onDevice = assessRelief(in, e.value().profile, genericProcessProfiles());
    EXPECT_EQ(onDevice.classification, "insufficient-data") << onDevice.summary;

    // Once its owner states the spot and the field, the device's figures are judged.
    findDeviceParameter(fiber, "spotSize")->value = {40e-6, "nominal", "the machine's manual"};
    fiber.workingX = fiber.workingY = {110e-3, "nominal", "the machine's manual"};
    e = effectiveProcess(family, fiber);
    ASSERT_TRUE(e);
    EXPECT_NEAR(e.value().profile.minFeature.nominal.value, 40e-6, 1e-15);
    EXPECT_NEAR(e.value().profile.workingArea.nominal.value, 110e-3, 1e-15);
    const ProcessAssessment stated = assessRelief(in, e.value().profile, genericProcessProfiles());
    EXPECT_EQ(stated.classification, "feasible") << stated.summary;
    const ProcessAssessment fine = assessRelief(inspectRelief(lines(30e-6, 20e-6)), e.value().profile, genericProcessProfiles());
    EXPECT_EQ(fine.classification, "not-supported") << fine.summary;

    // A device of another process is refused.
    EXPECT_FALSE(effectiveProcess(*findProcessProfile(genericProcessProfiles(), "photolithography"), fiber));
}

TEST(DeviceProfiles, ProfilesRoundTripAreValidatedAndRevisedWithTheirHistory)
{
    DeviceProfile fiber = *findDevice(deviceTemplates(), "fiber-laser-20w-1064");
    auto back = deviceProfileFromJson(fiber.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), fiber.toJson());

    nlohmann::json bad = fiber.toJson();
    bad["kind"] = "teleporter";
    EXPECT_FALSE(deviceProfileFromJson(bad));
    bad = fiber.toJson();
    bad.erase("id");
    EXPECT_FALSE(deviceProfileFromJson(bad));
    DeviceProfile range = fiber;
    findDeviceParameter(range, "scanSpeed")->min = {2.0, "nominal", "manual"};
    findDeviceParameter(range, "scanSpeed")->max = {1.0, "nominal", "manual"};
    EXPECT_FALSE(validateDeviceProfile(range));
    range = fiber;
    findDeviceParameter(range, "scanSpeed")->max = {5.0, "nominal", "manual"};
    findDeviceParameter(range, "scanSpeed")->value = {7.0, "nominal", "manual"};
    EXPECT_FALSE(validateDeviceProfile(range));
    range = fiber;
    range.validatedFormat = "gcode";
    EXPECT_FALSE(validateDeviceProfile(range));

    DeviceProfile updated = fiber;
    findDeviceParameter(updated, "spotSize")->value = {40e-6, "nominal", "the machine's manual"};
    auto v2 = reviseDevice(fiber, updated, "spot size from the manual", "2026-12-07");
    ASSERT_TRUE(v2) << v2.message();
    EXPECT_EQ(v2.value().version, "2");
    EXPECT_EQ(v2.value().changed, "spot size from the manual");
    ASSERT_EQ(v2.value().history.size(), 1u);
    EXPECT_EQ(v2.value().history[0]["version"], "1");
    EXPECT_FALSE(reviseDevice(v2.value(), v2.value(), "nothing", "2026-12-07"));  // nothing changed
    DeviceProfile other = updated;
    other.id = "another";
    EXPECT_FALSE(reviseDevice(fiber, other, "renamed", "2026-12-07"));
    DeviceProfile v3in = v2.value();
    findDeviceParameter(v3in, "scanSpeed")->value = {1.0, "demonstrated", "timed job 2026-12-07"};
    auto v3 = reviseDevice(v2.value(), v3in, "scan speed measured", "2026-12-07");
    ASSERT_TRUE(v3);
    EXPECT_EQ(v3.value().version, "3");
    EXPECT_EQ(v3.value().history.size(), 2u);
    auto reread = deviceProfileFromJson(v3.value().toJson());
    ASSERT_TRUE(reread) << reread.message();
    EXPECT_EQ(reread.value().history.size(), 2u);
}
