// Adaptive physical computing (Prompt 37, section 12; REQ-CHAT-20261128-166, RES-PHC-087): a resonator
// on shunted strips follows a drive whose frequency steps, its controller selecting among material
// states. Checked against independent values: the selection against the candidates' receptance peaks
// sqrt(k / m - c^2 / 2 m^2) of the closed-form strips' stiffness, the parametric work of each switch
// 1/2 (k_to - k_from) x^2, the settling time against the free decay R0 e^{-sigma t} of the transient
// the switch leaves (R0 from the state at the switch and the target's phasor solution), the stated
// stability criteria, the hybrid label - and a run without a controller, where nothing adapts.
#include "computing/ComputingDesign.h"
#include "coupling/ComputingAdaptive.h"
#include "coupling/ComputingRequests.h"
#include "coupling/FpcmMechanisms.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;
using namespace programmable_computing_test;
using C = std::complex<double>;

namespace {

constexpr double kPi = std::numbers::pi;

computing::PhysicalComputingDesign read(const json& j)
{
    auto d = computing::designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

// The strips' stiffness for a shunt capacitance (open: 0, short: infinity), closed form.
struct Strips {
    double Y = 0.0, k2 = 0.0, CT = 0.0;
    double geometry = 2.0 * 0.01 * 0.5e-3 / 0.015;
    double open() const { return Y / (1.0 - k2) * geometry; }
    double shorted() const { return Y * geometry; }
    double capacitive(double c) const { return Y / (1.0 - k2 * CT / (CT + c)) * geometry; }
};
Strips strips(const fpcm::Workspace& w)
{
    auto k = fpcmPiezoConstants(*w.material("pzt-shunted"));
    EXPECT_TRUE(k) << k.message();
    return {k.value().youngsModulus, k.value().k31Squared, k.value().eps33T * 0.015 * 0.01 / 0.5e-3};
}

double peakHz(double k) { return std::sqrt(k / kTunableMass - kTunableDamping * kTunableDamping / (2.0 * kTunableMass * kTunableMass)) / (2.0 * kPi); }

// The drive steps at 0.25 s from just above the short-circuited strips' peak to just below the open ones'.
struct Drive {
    double f1 = 0.0, f2 = 0.0;
    json schedule() const { return json::array({{0.0, f1}, {0.25, f1}, {0.2501, f2}}); }
    double phase(double t) const
    {
        if (t <= 0.25)
            return 2.0 * kPi * f1 * t;
        return 2.0 * kPi * (f1 * 0.25 + 0.5 * (f1 + f2) * 1e-4 + f2 * (t - 0.2501));
    }
};

json request(const Drive& drive, const char* controller)
{
    return {{"kind", "adaptive"},
            {"configurations", {"t-open", "t-c1", "t-short"}},
            {"schedule", drive.schedule()},
            {"duration", 0.5},
            {"controller", controller},
            {"sensing", "input"},
            {"noiseRms", 0.01},
            {"seed", 7},
            {"hysteresis", 2.0},
            {"dwell", 0.05},
            {"switchEnergyPerCell", 1e-6},
            {"settlingTolerance", 0.05}};
}

}  // namespace

TEST(ComputingAdaptive, AControllerSelectsTheConfigurationNearestTheTrackedToneAndIsLabelledHybrid)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    const auto d = read(tunableDesign(w));
    const Drive drive{peakHz(s.shorted()) + 2.0, peakHz(s.open()) - 3.0};
    auto r = runComputingRequest(d, request(drive, "nearest"), nullptr, &w);
    ASSERT_TRUE(r) << r.message();
    const json& a = r.value()["result"];
    // The candidates' peaks are their receptance peaks.
    const std::map<std::string, double> peaks = {{"t-open", peakHz(s.open())}, {"t-c1", peakHz(s.capacitive(4e-9))}, {"t-short", peakHz(s.shorted())}};
    for (const json& c : a["candidates"])
        EXPECT_NEAR(c["peakHz"].get<double>(), peaks.at(c["configuration"]), 1e-5 * peaks.at(c["configuration"])) << c["configuration"];
    // Two switches: to the short-circuited strips (nearest the first tone), then back to open (nearest the second).
    const json& sw = a["switches"];
    ASSERT_EQ(sw.size(), 2u) << sw.dump();
    EXPECT_EQ(sw[0]["from"], "t-open");
    EXPECT_EQ(sw[0]["to"], "t-short");
    EXPECT_EQ(sw[1]["from"], "t-short");
    EXPECT_EQ(sw[1]["to"], "t-open");
    EXPECT_GT(sw[1]["time"].get<double>(), 0.25);
    // Each switch: both strips' shunts, the stated energy, the parametric work 1/2 (k_to - k_from) x^2.
    EXPECT_EQ(sw[0]["cellCount"], 2);
    EXPECT_NEAR(sw[0]["controlEnergy"].get<double>(), 2e-6, 1e-18);
    for (int i = 0; i < 2; ++i) {
        const double x = sw[i]["state"]["displacement"][0].get<double>();
        const double dk = i == 0 ? s.shorted() - s.open() : s.open() - s.shorted();
        EXPECT_NEAR(sw[i]["parametricWork"].get<double>(), 0.5 * dk * x * x, 1e-9 * std::abs(dk) * x * x + 1e-30) << i;
    }
    // Lock, then adaptation within the tracker's lock time plus a control period of each change.
    EXPECT_GT(a["tracking"]["timeToLock"].get<double>(), 0.0);
    EXPECT_LT(a["tracking"]["timeToLock"].get<double>(), 0.1);
    EXPECT_EQ(a["adaptationLatency"][0]["nearest"], "t-open");
    EXPECT_LT(a["adaptationLatency"][0]["latency"].get<double>(), 0.15);
    // Passive, active and computational adaptation kept apart; a controller makes the run hybrid.
    EXPECT_FALSE(a["adaptation"]["passive"]["present"].get<bool>());
    EXPECT_TRUE(a["adaptation"]["active"]["present"].get<bool>());
    EXPECT_TRUE(a["adaptation"]["computational"]["present"].get<bool>());
    EXPECT_EQ(a["record"]["computation"], "hybrid");
    EXPECT_FALSE(a["record"]["hybridSplit"].get<std::string>().empty());
    EXPECT_EQ(a["records"]["digital"]["computation"], "digital");
    EXPECT_EQ(a["records"]["physical"]["computation"], "reduced-order");
    // The adapted output beats the best single configuration held throughout (both runs measured from rest).
    EXPECT_GT(a["performance"]["adaptiveMeanAmplitude"].get<double>(), a["performance"]["bestFixedMeanMeasuredAmplitude"].get<double>());
}

TEST(ComputingAdaptive, SettlingSwitchingCostAndStabilityAreAssessedFromTheRun)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    const auto d = read(tunableDesign(w));
    const Drive drive{peakHz(s.shorted()) + 2.0, peakHz(s.open()) - 3.0};
    auto r = runComputingRequest(d, request(drive, "nearest"), nullptr, &w);
    ASSERT_TRUE(r) << r.message();
    const json& a = r.value()["result"];
    const double sigma = kTunableDamping / (2.0 * kTunableMass);
    const double fs = a["tracking"]["sampleRateHz"].get<double>();
    // After the second switch the open strips are driven at f2: the transient the switch leaves
    // decays as R0 e^{-sigma t}, R0 from the state at the switch less the target's phasor solution.
    const json& sw = a["switches"][1];
    const double ts = sw["time"].get<double>(), k = s.open(), om = 2.0 * kPi * drive.f2;
    const C X = 1.0 / C(k - om * om * kTunableMass, om * kTunableDamping);  // per newton of the 1 N drive
    const C e = std::exp(C(0.0, drive.phase(ts)));
    const double xss = (X * e).real(), vss = (C(0.0, om) * X * e).real();
    const double x0 = sw["state"]["displacement"][0].get<double>() - xss, v0 = sw["state"]["velocity"][0].get<double>() - vss;
    const double wd = std::sqrt(k / kTunableMass - sigma * sigma);
    const double R0 = std::hypot(x0, (v0 + sigma * x0) / wd);
    const double target = std::abs(X);
    EXPECT_NEAR(sw["steadyTarget"].get<double>(), target, 1e-6 * target);
    // The per-period peak is read from samples: up to 1 - cos(pi f / fs) low at steady state.
    const double band = 0.05 - (1.0 - std::cos(kPi * drive.f2 / fs));
    ASSERT_TRUE(sw["settling"]["settled"].get<bool>()) << sw.dump();
    const double settling = sw["settling"]["time"].get<double>();
    if (R0 > band * target)
        EXPECT_LE(settling, std::log(R0 / (band * target)) / sigma + 2.0 / drive.f2);
    // The stated criteria: the dwell covers ln(1 / tol) / sigma, the hysteresis twice the estimates' uncertainty.
    const json& st = a["stability"];
    EXPECT_NEAR(st["settlingBound"].get<double>(), std::log(20.0) / sigma, 1e-9);
    EXPECT_TRUE(st["dwellCoversSettling"].get<bool>());  // 0.05 s against ln 20 / 62.5 s^-1 = 0.0479 s
    EXPECT_TRUE(st["hysteresisCoversUncertainty"].get<bool>());
    EXPECT_EQ(st["reversals"], 0);
    EXPECT_EQ(st["verdict"], "stable by the stated criteria");
    // The overhead: two switches of two cells, and the time spent settling.
    EXPECT_EQ(a["overhead"]["switches"], 2);
    EXPECT_NEAR(a["overhead"]["controlEnergy"].get<double>(), 4e-6, 1e-18);
    EXPECT_GT(a["overhead"]["settlingTime"].get<double>(), 0.0);
}

TEST(ComputingAdaptive, WithoutAControllerNothingAdaptsAndThePhysicalRecordIsNotHybrid)
{
    const fpcm::Workspace w = programmableMaterials();
    const Strips s = strips(w);
    const auto d = read(tunableDesign(w));
    const Drive drive{peakHz(s.shorted()) + 2.0, peakHz(s.open()) - 3.0};
    auto r = runComputingRequest(d, request(drive, "none"), nullptr, &w);
    ASSERT_TRUE(r) << r.message();
    const json& a = r.value()["result"];
    EXPECT_TRUE(a["switches"].empty());
    EXPECT_FALSE(a["adaptation"]["computational"]["present"].get<bool>());
    EXPECT_FALSE(a["adaptation"]["active"]["present"].get<bool>());
    EXPECT_EQ(a["record"]["computation"], "reduced-order");
    EXPECT_TRUE(a["records"]["digital"].is_null());
    // Candidates that differ in more than their material state are refused: only what the materials change adapts.
    json j = tunableDesign(w);
    for (json& c : j["configurations"])
        if (c["id"] == "t-short")
            c["nodeParameters"] = {{"r", {{"mass", 2.0}}}};
    auto refused = runComputingRequest(read(j), request(drive, "nearest"), nullptr, &w);
    EXPECT_FALSE(refused);
    // A fixed device adapts nothing physically, and the materials are required.
    EXPECT_FALSE(runComputingRequest(d, request(drive, "nearest")));
}
