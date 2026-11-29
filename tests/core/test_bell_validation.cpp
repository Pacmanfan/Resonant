// The validation report of the Electric Bell (Prompt 30, Part IX.1-IX.3; REQ-CHAT-20261128-064,
// RES-BELL-016, -017).

#include "coupling/ElectricBellValidation.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::coupling;

namespace {

const BellValidationCheck* find(const BellValidation& v, const std::string& id)
{
    for (const auto& c : v.checks)
        if (c.id == id)
            return &c;
    return nullptr;
}

}  // namespace

TEST(ElectricBellValidation, TheReferencePassesEveryCheckWithItsNumbers)
{
    auto v = validateBell(ElectricBellSystem::reference());
    ASSERT_TRUE(v.ok()) << v.message();
    for (const auto& c : v.value().checks)
        if (c.applicable)
            EXPECT_TRUE(c.passed) << c.id << ": expected " << c.expected << ", computed " << c.computed << ", error " << c.error << " " << c.note;
    EXPECT_TRUE(v.value().valid) << v.value().summary;
    EXPECT_EQ(v.value().failed, 0);
    // The three kinds the request names, and the conservation checks.
    for (const char* id : {"forced-response", "damped-oscillator", "charge-generation", "open-circuit-voltage", "open-short-resonance", "load-power",
                           "absorption-cross-section", "harmonic-balance", "coupling-convergence", "face-quadrature", "modal-truncation", "time-against-frequency",
                           "transient-balance", "time-step-refinement"})
        ASSERT_NE(find(v.value(), id), nullptr) << id;
    EXPECT_EQ(find(v.value(), "forced-response")->kind, "analytical");
    EXPECT_EQ(find(v.value(), "time-step-refinement")->kind, "convergence");
    EXPECT_EQ(find(v.value(), "coupling-convergence")->kind, "independent");
    EXPECT_EQ(find(v.value(), "transient-balance")->kind, "conservation");
    EXPECT_EQ(find(v.value(), "damped-oscillator")->kind, "analytical");
    EXPECT_EQ(find(v.value(), "face-quadrature")->kind, "convergence");
    EXPECT_FALSE(find(v.value(), "mesh-resolution")->applicable);  // no mesh in these models: named, not hidden
    // The reference is strongly coupled at resonance: the plain partitioned iteration would diverge, and the report says so.
    EXPECT_NE(find(v.value(), "coupling-convergence")->note.find("diverge"), std::string::npos);
    // Fourth order or better.
    EXPECT_GE(find(v.value(), "time-step-refinement")->computed, 12.0);
    const auto j = v.value().toJson();
    EXPECT_EQ(j["checks"].size(), v.value().checks.size());
    EXPECT_EQ(j["valid"], true);
}

TEST(ElectricBellValidation, ChecksThatDoNotApplyAreNamedAndOtherDesignsAreValidatedToo)
{
    // A short circuit: no resistor, no electrical state.
    ElectricBellSystem shorted = ElectricBellSystem::reference();
    shorted.circuit.kind = "short";
    BellValidationOptions quick;
    quick.transients = false;
    auto s = validateBell(shorted, quick);
    ASSERT_TRUE(s.ok()) << s.message();
    EXPECT_TRUE(s.value().valid) << s.value().summary;
    EXPECT_FALSE(find(s.value(), "load-power")->applicable);
    EXPECT_FALSE(find(s.value(), "coupling-convergence")->applicable);
    EXPECT_EQ(find(s.value(), "time-against-frequency"), nullptr);  // transients switched off
    EXPECT_EQ(find(s.value(), "damped-oscillator"), nullptr);       // a time-domain check
    EXPECT_EQ(s.value().notApplicable, 3);                          // load power, coupling, mesh
    // Off resonance, over a housing, a plane wave, a capacitor beside the resistor.
    ElectricBellSystem other = ElectricBellSystem::reference();
    other.source.model = "plane-wave";
    other.source.frequency = 180.0;
    other.resonator.mounting = "housing";
    other.circuit.kind = "resistive-capacitive";
    other.circuit.capacitance = 5e-9;
    auto o = validateBell(other, quick);
    ASSERT_TRUE(o.ok()) << o.message();
    for (const auto& c : o.value().checks)
        if (c.applicable)
            EXPECT_TRUE(c.passed) << c.id << ": error " << c.error;
    // A rectifier: the linear checks use its resistor, and its own balance is checked in time.
    ElectricBellSystem rect = ElectricBellSystem::reference();
    rect.source.amplitude = 20.0;
    rect.circuit.kind = "rectifier-storage";
    rect.circuit.resistance = 1e6;
    rect.circuit.storageCapacitance = 100e-9;
    rect.circuit.diodeDrop = 0.2;
    auto r = validateBell(rect);
    ASSERT_TRUE(r.ok()) << r.message();
    ASSERT_NE(find(r.value(), "rectifier-balance"), nullptr);
    EXPECT_TRUE(find(r.value(), "rectifier-balance")->passed) << find(r.value(), "rectifier-balance")->computed;
    EXPECT_FALSE(find(r.value(), "rectifier")->applicable);
    // An invalid design is refused, not validated.
    ElectricBellSystem bad = ElectricBellSystem::reference();
    bad.resonator.length = -1.0;
    EXPECT_FALSE(validateBell(bad).ok());
}
