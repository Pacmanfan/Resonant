// Load circuits across a transducer's terminals (Prompt 30, Part III.3; REQ-CHAT-20261128-061,
// RES-BELL-010, ADR-000242). References calculated here: the admittances, the RC charging
// curve and the classical rectifier voltage.

#include "conversion/LoadCircuit.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::conversion;

namespace {

constexpr double kPi = std::numbers::pi;
const std::complex<double> kJ(0.0, 1.0);

LoadCircuit load(LoadCircuit::Kind kind, double r = 0.0, double c = 0.0)
{
    LoadCircuit l;
    l.kind = kind;
    l.resistance = r;
    l.capacitance = c;
    return l;
}

}  // namespace

TEST(LoadCircuit, LinearLoadsFollowTheirAdmittance)
{
    const double w = 2 * kPi * 200.0, cp = 20e-9;
    const std::complex<double> is(1e-6, 0.0);
    // Open: the source charges its own capacitance, V = I / (j omega C_p).
    EXPECT_NEAR(std::abs(loadVoltage(load(LoadCircuit::Kind::Open), w, cp, is) - is / (kJ * w * cp)), 0.0, 1e-15);
    // Short: no voltage.
    EXPECT_EQ(loadVoltage(load(LoadCircuit::Kind::Short), w, cp, is), 0.0);
    // Resistor: V = I R / (1 + j omega R C_p); its power is largest at R = 1 / (omega C_p), where |V|^2 / 2R = |I|^2 / (4 omega C_p).
    const double rOpt = 1 / (w * cp);
    const auto v = loadVoltage(load(LoadCircuit::Kind::Resistive, rOpt), w, cp, is);
    EXPECT_NEAR(std::abs(v - is * rOpt / (1.0 + kJ)), 0.0, 1e-12);
    const LoadPhasors p = loadPhasors(load(LoadCircuit::Kind::Resistive, rOpt), w, v);
    EXPECT_NEAR(p.averagePower, std::norm(is) / (4 * w * cp), 1e-20);
    EXPECT_NEAR(p.peakPower, 2 * p.averagePower, 1e-20);
    EXPECT_NEAR(std::abs(p.current - v / rOpt), 0.0, 1e-18);
    EXPECT_NEAR(std::abs(p.charge - p.current / (kJ * w)), 0.0, 1e-20);
    for (double r : {0.5 * rOpt, 2.0 * rOpt}) {
        const auto vr = loadVoltage(load(LoadCircuit::Kind::Resistive, r), w, cp, is);
        EXPECT_LT(loadPhasors(load(LoadCircuit::Kind::Resistive, r), w, vr).averagePower, p.averagePower);
    }
    // Capacitor: a capacitive divider, V = I / (j omega (C_p + C_L)); no power, stored energy C |V|^2 / 2 at the peak.
    const auto vc = loadVoltage(load(LoadCircuit::Kind::Capacitive, 0, 30e-9), w, cp, is);
    EXPECT_NEAR(std::abs(vc - is / (kJ * w * 50e-9)), 0.0, 1e-12);
    const LoadPhasors pc = loadPhasors(load(LoadCircuit::Kind::Capacitive, 0, 30e-9), w, vc);
    EXPECT_EQ(pc.averagePower, 0.0);
    EXPECT_NEAR(pc.storedPeak, 0.5 * 30e-9 * std::norm(vc), 1e-24);
    EXPECT_NEAR(pc.storedAverage, 0.5 * pc.storedPeak, 1e-24);
    EXPECT_NEAR(pc.reactivePower, 0.5 * w * 30e-9 * std::norm(vc), 1e-20);
    // Resistor and capacitor in parallel.
    const LoadCircuit rc = load(LoadCircuit::Kind::ResistiveCapacitive, 1e5, 30e-9);
    EXPECT_NEAR(std::abs(loadVoltage(rc, w, cp, is) - is / (1e-5 + kJ * w * 50e-9)), 0.0, 1e-12);
    // What is incomplete is refused; the names round-trip.
    EXPECT_FALSE(load(LoadCircuit::Kind::Resistive).validate().ok());
    EXPECT_FALSE(load(LoadCircuit::Kind::Capacitive, 1e3).validate().ok());
    EXPECT_FALSE(load(LoadCircuit::Kind::RectifierStorage, 1e3).validate().ok());
    for (auto k : {LoadCircuit::Kind::Open, LoadCircuit::Kind::Short, LoadCircuit::Kind::Resistive, LoadCircuit::Kind::Capacitive,
                   LoadCircuit::Kind::ResistiveCapacitive, LoadCircuit::Kind::RectifierStorage})
        EXPECT_EQ(loadKindFromString(std::string(toString(k))).value(), k);
    EXPECT_FALSE(loadKindFromString("inductive").ok());
}

// A current step into C_p with a resistor: V(t) = I R (1 - e^{-t / (R C_p)}). The energy the source
// delivered equals what the resistor took plus what the capacitance holds.
TEST(LoadCircuit, AStepChargesTheCapacitanceExponentially)
{
    const double cp = 20e-9, r = 1e5, i0 = 1e-6, tau = r * cp;
    auto trace = simulateLoad(load(LoadCircuit::Kind::Resistive, r), cp, [&](double) { return i0; }, tau / 200, 6 * tau);
    ASSERT_TRUE(trace.ok()) << trace.message();
    for (size_t i = 0; i < trace.value().time.size(); i += 100) {
        const double t = trace.value().time[i];
        EXPECT_NEAR(trace.value().voltage[i], i0 * r * (1 - std::exp(-t / tau)), 1e-9 * i0 * r) << t;
    }
    EXPECT_NEAR(trace.value().storedEnergy, 0.5 * cp * std::pow(trace.value().voltage.back(), 2), 1e-24);
    EXPECT_LT(std::abs(trace.value().residual), 1e-9 * trace.value().sourceEnergy);
    // Open: the charge stays, V = I t / C_p. Short: nothing builds up.
    auto open = simulateLoad(load(LoadCircuit::Kind::Open), cp, [&](double) { return i0; }, 1e-5, 1e-3);
    ASSERT_TRUE(open.ok());
    EXPECT_NEAR(open.value().voltage.back(), i0 * 1e-3 / cp, 1e-9);
    auto shorted = simulateLoad(load(LoadCircuit::Kind::Short), cp, [&](double) { return i0; }, 1e-5, 1e-3);
    ASSERT_TRUE(shorted.ok());
    EXPECT_EQ(shorted.value().voltage.back(), 0.0);
    EXPECT_EQ(shorted.value().current.back(), i0);
}

// The classical rectified voltage of a piezoelectric current source: per half cycle the source
// moves the charge 2 I_0 / omega, of which 2 C_p V_s swings its own capacitance from -V_s to +V_s
// and the rest feeds the load: V_s = I_0 R / (omega C_p R + pi / 2). With a diode drop the swing is
// 2 C_p (V_s + 2 V_d): V_s = (I_0 - 2 omega C_p V_d) R / (omega C_p R + pi / 2).
TEST(LoadCircuit, ARectifierSettlesAtTheClassicalVoltage)
{
    const double f = 200.0, w = 2 * kPi * f, cp = 20e-9, i0 = 50e-6;  // open-circuit swing 2 V, well above the drops
    for (double vd : {0.0, 0.3}) {
        LoadCircuit c = load(LoadCircuit::Kind::RectifierStorage, 2e5);
        c.storageCapacitance = 2e-6;  // R C_s = 0.4 s, 80 periods: the ripple is about 1 %
        c.diodeDrop = vd;
        auto trace = simulateLoad(c, cp, [&](double t) { return i0 * std::sin(w * t); }, 1.0 / (f * 2000), 3.0);
        ASSERT_TRUE(trace.ok()) << trace.message();
        const double expected = (i0 - 2 * w * cp * vd) * c.resistance / (w * cp * c.resistance + kPi / 2);
        // The mean over the last ten periods.
        double mean = 0.0;
        const size_t n = trace.value().storage.size(), span = 20000;
        for (size_t i = n - span; i < n; ++i)
            mean += trace.value().storage[i] / span;
        EXPECT_NEAR(mean, expected, 0.01 * expected) << "diode drop " << vd;
        EXPECT_GT(trace.value().switches, 1000);  // twice per period, conducting and blocking
        // The balance: source = resistor + diodes + stored, to the switching resolution (under 1 %).
        EXPECT_LT(std::abs(trace.value().residual), 1e-2 * trace.value().sourceEnergy);
        if (vd > 0.0)
            EXPECT_GT(trace.value().diodeEnergy, 0.0);
        else
            EXPECT_EQ(trace.value().diodeEnergy, 0.0);
    }
}
