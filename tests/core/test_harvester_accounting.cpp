// The energy harvester's ledger, conservation diagnostics, operating band and arrays (Prompt 33 stage 4,
// REQ-CHAT-20261128-117; RES-REH-024..029).

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/HarvesterAccounting.h"
#include "coupling/HarvesterArrays.h"
#include "coupling/HarvesterComparison.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

const HarvesterDiagnostic* find(const HarvesterDiagnostics& d, const std::string& id)
{
    for (const auto& c : d.checks)
        if (c.id == id)
            return &c;
    return nullptr;
}

}  // namespace

TEST(HarvesterAccounting, TheLedgerHasOneInputAndEveryTransferOnce)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto r = solveHarvesterHarmonic(d, 212.0);
    ASSERT_TRUE(r.ok()) << r.message();
    const accounting::Ledger l = harvesterLedger(r.value());
    ASSERT_TRUE(l.validate().ok()) << l.validate().message();
    EXPECT_EQ(l.sourceKind, "conversion.energy-harvester");
    EXPECT_EQ(l.basis, accounting::Basis::Rate);
    // One exchange from outside into the first stage; every join exactly once.
    int fromOutside = 0;
    for (const auto& x : l.exchanges)
        if (x.to == "helmholtz-resonator" && x.from != "resonator")
            ++fromOutside;
    EXPECT_EQ(fromOutside, 1);
    auto dg = harvesterDiagnostics(d, r.value());
    EXPECT_TRUE(dg.presentable) << dg.toJson().dump();
    for (const char* id : {"energy-imbalance", "stage-joins", "missing-pathways", "double-counting", "negative-dissipation", "interval", "units", "stability"}) {
        const auto* c = find(dg, id);
        ASSERT_NE(c, nullptr) << id;
        EXPECT_EQ(c->status, "pass") << id << ": " << c->detail;
        EXPECT_FALSE(c->basis.empty()) << id;
    }
    EXPECT_LT(dg.relativeResidual, 1e-9);
    EXPECT_NEAR(dg.input, r.value().apertureWork, 1e-15);
}

TEST(HarvesterAccounting, AFailingCheckStopsTheResultBeingPresented)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto r = solveHarvesterHarmonic(d, 212.0);
    ASSERT_TRUE(r.ok());
    // A loss that creates energy, a stage reporting what it does not compute, an input counted twice: each is caught.
    HarvesterHarmonicResult negative = r.value();
    negative.chain.stages[1].dissipated = -0.1 * negative.apertureWork;
    negative.report = conversion::evaluateChain(negative.chain);
    auto dn = harvesterDiagnostics(d, negative);
    EXPECT_FALSE(dn.presentable);
    EXPECT_EQ(find(dn, "negative-dissipation")->status, "fail");
    EXPECT_EQ(find(dn, "energy-imbalance")->status, "fail");
    EXPECT_NE(dn.statement.find("must not be presented"), std::string::npos);
    HarvesterHarmonicResult missing = r.value();
    missing.chain.stages[0].missing.push_back("the mouth's radiation (not compact)");
    auto dm = harvesterDiagnostics(d, missing);
    EXPECT_EQ(find(dm, "missing-pathways")->status, "warning");
    EXPECT_FALSE(dm.presentable);
    HarvesterHarmonicResult twice = r.value();
    twice.chain.stages[2].otherInputs.push_back({"the transfer counted again as an input", conversion::EnergyForm::Mechanical, twice.mechanicalInput});
    auto dt = harvesterDiagnostics(d, twice);
    EXPECT_EQ(find(dt, "double-counting")->status, "fail");
    // A transient whose run is not the boundary's interval.
    HarvesterDevice interval = d;
    interval.boundary.interval = 0.5;
    HarvesterTransientOptions o;
    o.duration = 0.2;
    o.samples = 800;
    auto t = solveHarvesterTransient(interval, o);
    ASSERT_TRUE(t.ok()) << t.message();
    auto di = harvesterDiagnostics(interval, t.value(), 0.2);
    EXPECT_EQ(find(di, "interval")->status, "fail");
    auto ok = harvesterDiagnostics(d, t.value(), 0.2);
    EXPECT_TRUE(ok.presentable) << ok.toJson().dump();
}

TEST(HarvesterAccounting, TheUsefulBandSaysItsThresholdAndTheTwoModesCount)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto fr = harvesterFrequencyResponse(d, 180.0, 270.0, 181);
    ASSERT_TRUE(fr.ok()) << fr.message();
    const HarvesterBandwidth half = harvesterBandwidth(fr.value(), 0.5);
    const HarvesterBandwidth tenth = harvesterBandwidth(fr.value(), 0.1);
    EXPECT_NEAR(half.peakFrequency, fr.value().powerResonance, 1e-9);
    EXPECT_LT(half.lower, half.peakFrequency);
    EXPECT_GT(half.upper, half.peakFrequency);
    EXPECT_FALSE(half.truncated);
    // A lower threshold is a wider band; the two coupled modes both lie above a tenth of the peak.
    EXPECT_GT(tenth.width, half.width);
    EXPECT_GT(half.total, half.width);  // the second mode adds band beyond the contiguous one
    // At the band's edges the power is the threshold (linear between the grid points).
    auto at = solveHarvesterHarmonic(d, half.lower);
    ASSERT_TRUE(at.ok());
    EXPECT_NEAR(at.value().loadPower, 0.5 * half.peakPower, 0.05 * half.peakPower);
}

TEST(HarvesterArrays, CloseAperturesShadowEachOtherAndDistantOnesDoNot)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto single = solveHarvesterHarmonic(d, 212.0);
    ASSERT_TRUE(single.ok());
    double previous = 0.0;
    for (double spacing : {0.02, 0.1, 0.4, 3.2}) {
        auto a = regularHarvesterArray(d, 1, 2, spacing);
        ASSERT_TRUE(a.ok()) << a.message();
        auto r = solveHarvesterArray(a.value(), 212.0);
        ASSERT_TRUE(r.ok()) << r.message();
        const auto& x = r.value();
        EXPECT_TRUE(x.verified);
        // Each element alone is the single device.
        EXPECT_NEAR(x.elements[0].isolatedLoadPower, single.value().loadPower, 1e-9 * single.value().loadPower);
        // The array's balance: the work at the apertures is what they re-radiate together and what the devices absorb.
        EXPECT_NEAR(x.balance, 0.0, 1e-9 * x.apertureWork);
        // Symmetric pair: both elements alike.
        EXPECT_NEAR(x.elements[0].loadPower, x.elements[1].loadPower, 1e-9 * x.elements[0].loadPower);
        if (spacing < 0.05) {
            EXPECT_LT(x.interaction, 0.9);  // close: they share the incident field
        }
        if (spacing > 3.0) {
            EXPECT_NEAR(x.interaction, 1.0, 0.01);  // many wavelengths apart: independent
        }
        EXPECT_GT(x.interaction, previous - 0.05);
        previous = x.interaction;
    }
    // A 3 x 3 array a tenth of a wavelength apart delivers well below nine times one device, and the centre receives least.
    auto planar = regularHarvesterArray(d, 3, 3, 0.1);
    ASSERT_TRUE(planar.ok());
    auto r = solveHarvesterArray(planar.value(), 212.0);
    ASSERT_TRUE(r.ok());
    EXPECT_LT(r.value().loadPower, 0.8 * 9.0 * single.value().loadPower);
    EXPECT_NEAR(r.value().loadPower, 9.0 * r.value().meanElement, 1e-12);
    EXPECT_GE(r.value().maximumElement, r.value().minimumElement);
    EXPECT_NEAR(r.value().mass, 9.0 * (8500.0 + 7750.0) * 0.2e-3 * 0.03 * 0.01, 1e-12);
}

TEST(HarvesterArrays, AnArrayRefusesWhatItCannotRepresent)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto a = regularHarvesterArray(d, 1, 2, 0.1);
    ASSERT_TRUE(a.ok());
    HarvesterArray housed = a.value();
    for (auto& e : housed.elements)
        e.device = withHarvesterStage(e.device, HarvesterStage::Collection, {{"kind", "housing"}}).value();
    EXPECT_FALSE(housed.validate().ok());
    HarvesterArray offPlane = a.value();
    offPlane.elements[1].position += 0.05 * d.system.resonator.normal;
    EXPECT_FALSE(offPlane.validate().ok());
    HarvesterArray louder = a.value();
    louder.elements[1].device.system.source.amplitude *= 2.0;
    EXPECT_FALSE(louder.validate().ok());
    EXPECT_FALSE(regularHarvesterArray(d, 1, 1, 0.1).ok());
    EXPECT_FALSE(regularHarvesterArray(d, 1, 2, 0.0).ok());
}
