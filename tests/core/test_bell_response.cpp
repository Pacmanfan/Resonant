// The Electric Bell's coupled response (Prompt 30, Parts III and IV; REQ-CHAT-20261128-062;
// RES-BELL-011..013; ADR-000247). The reference configuration from acoustic excitation to the
// electrical load, at several frequencies and loads, in the frequency domain and in time.

#include "coupling/ElectricBell.h"
#include "coupling/ElectricBellResponse.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

ElectricBellSystem withCircuit(const char* kind, double r = 0.0, double c = 0.0)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    s.circuit.kind = kind;
    s.circuit.resistance = r;
    s.circuit.capacitance = c;
    return s;
}

}  // namespace

// The whole reduced-order chain written out by hand for the reference: the monopole's pressure at
// the face (uniform to a part in a thousand at half a metre), doubled by the baffle, times the
// displaced area 3/8 b L; the single-mode closed form with the radiation resistance added to the
// damping; the resistor's power.
TEST(ElectricBellResponse, TheReferenceMatchesTheChainWrittenOutByHand)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const BellDescription d = describeBell(s).value();
    auto solved = solveBellHarmonic(s);
    ASSERT_TRUE(solved.ok()) << solved.message();
    const BellHarmonicResult& r = solved.value();
    const double f = s.source.frequency, w = 2 * kPi * f, k = w / s.medium.soundSpeed;
    const double area = 0.375 * s.resonator.length * s.resonator.width;
    const double pressure = s.source.amplitude / 0.5;  // A / r at the middle of the face
    const double force = 2.0 * pressure * area;
    EXPECT_NEAR(std::abs(r.forces[0]), force, 2e-3 * force);  // the field is not quite uniform: integrated
    const double radiation = s.medium.impedance() * k * k * area * area / (2 * kPi);
    EXPECT_NEAR(r.radiation.resistance, radiation, 1e-9 * radiation);
    const auto& m = d.model;
    const Complex y = kJ * w * m.capacitance + 1.0 / s.circuit.resistance;
    const Complex x = r.forces[0] / (m.stiffness - w * w * m.mass + kJ * w * (m.damping + radiation) + kJ * w * m.theta * m.theta / y);
    const Complex v = kJ * w * m.theta * x / y;
    EXPECT_NEAR(std::abs(r.tipDisplacement - x), 0.0, 1e-9 * std::abs(x));
    EXPECT_NEAR(std::abs(r.voltage - v), 0.0, 1e-9 * std::abs(v));
    EXPECT_NEAR(r.loadPower, std::norm(v) / (2 * s.circuit.resistance), 1e-9 * r.loadPower);
    EXPECT_NEAR(std::abs(r.current - v / s.circuit.resistance), 0.0, 1e-9 * std::abs(r.current));
    EXPECT_NEAR(std::abs(r.charge - r.current / (kJ * w)), 0.0, 1e-9 * std::abs(r.charge));
    EXPECT_NEAR(r.peakLoadPower, 2 * r.loadPower, 1e-12 * r.loadPower);
    // Plausible magnitudes: micrometres, a fraction of a volt, nanowatts.
    EXPECT_GT(std::abs(r.tipDisplacement), 1e-7);
    EXPECT_LT(std::abs(r.tipDisplacement), 1e-4);
    EXPECT_GT(r.loadPower, 1e-11);
    EXPECT_LT(r.loadPower, 1e-5);
    // The label and its limits travel with the result.
    EXPECT_EQ(r.fidelity, BellFidelity::ReducedOrder);
    const json j = r.toJson();
    EXPECT_EQ(j["fidelity"], "reduced-order");
    EXPECT_EQ(j["electrical"]["averagePower"]["unit"], "W");
    EXPECT_FALSE(j["outsideBoundary"].empty());
    EXPECT_TRUE(r.warnings.empty()) << r.warnings[0];
}

// Open and short circuit are physically different: no power in either, a voltage only when open,
// a current only when shorted, and different resonances (the electrical boundary condition acts
// on the structure).
TEST(ElectricBellResponse, OpenAndShortCircuitDifferAndBoundTheLoadedResponse)
{
    const BellDescription d = describeBell(ElectricBellSystem::reference()).value();
    const ElectricBellSystem open = withCircuit("open"), shorted = withCircuit("short");
    auto peakFrequency = [](const ElectricBellSystem& s) {
        double best = 0.0, at = 0.0;
        for (double f = 215.0; f <= 240.0; f += 0.01) {
            const double a = std::abs(solveBellHarmonic(s, f).value().tipDisplacement);
            if (a > best) {
                best = a;
                at = f;
            }
        }
        return at;
    };
    const double fShort = peakFrequency(shorted), fOpen = peakFrequency(open);
    EXPECT_NEAR(fShort, d.model.shortCircuitHz, 0.05);
    EXPECT_NEAR(fOpen, d.model.openCircuitHz, 0.05);
    EXPECT_GT(fOpen - fShort, 4.0);
    auto o = solveBellHarmonic(open, fOpen), s = solveBellHarmonic(shorted, fShort);
    ASSERT_TRUE(o.ok() && s.ok());
    EXPECT_GT(std::abs(o.value().voltage), 0.0);
    EXPECT_EQ(std::abs(o.value().current), 0.0);
    EXPECT_EQ(o.value().loadPower, 0.0);
    EXPECT_EQ(std::abs(s.value().voltage), 0.0);
    EXPECT_GT(std::abs(s.value().current), 0.0);
    EXPECT_EQ(s.value().loadPower, 0.0);
    // Open circuit: V = theta x / C. Short circuit: I = j omega theta x, Q = theta x.
    EXPECT_NEAR(std::abs(o.value().voltage), std::abs(d.model.theta * o.value().tipDisplacement) / d.model.capacitance, 1e-9 * std::abs(o.value().voltage));
    EXPECT_NEAR(std::abs(s.value().charge), std::abs(d.model.theta * s.value().tipDisplacement), 1e-9 * std::abs(s.value().charge));
    // Both chains are verified: everything absorbed is lost in the structure.
    EXPECT_TRUE(o.value().verified);
    EXPECT_TRUE(s.value().verified);
    EXPECT_NEAR(s.value().absorbedPower, s.value().structuralLoss, 1e-9 * s.value().absorbedPower);
    // A resistor's resonance lies between; a capacitor shifts it without taking power.
    const double fLoaded = peakFrequency(ElectricBellSystem::reference());
    EXPECT_GT(fLoaded, fShort);
    EXPECT_LT(fLoaded, fOpen);
    const ElectricBellSystem capacitive = withCircuit("capacitive", 0.0, d.model.capacitance);
    const double fCap = peakFrequency(capacitive);
    EXPECT_GT(fCap, fShort + 1.0);
    EXPECT_LT(fCap, fOpen - 1.0);
    EXPECT_EQ(solveBellHarmonic(capacitive, fCap).value().loadPower, 0.0);
    EXPECT_GT(solveBellHarmonic(capacitive, fCap).value().loadState.storedPeak, 0.0);
    // Resistor and capacitor together.
    auto rc = solveBellHarmonic(withCircuit("resistive-capacitive", 36e3, 10e-9));
    ASSERT_TRUE(rc.ok());
    EXPECT_TRUE(rc.value().verified);
    EXPECT_GT(rc.value().loadPower, 0.0);
}

// The power against the load and against the frequency: a maximum in each, the most power and the
// best efficiency at different loads, and less power off resonance.
TEST(ElectricBellResponse, PowerPeaksInLoadAndFrequencyAndTheBestEfficiencyIsElsewhere)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    double bestPower = 0.0, powerLoad = 0.0, bestEfficiency = 0.0, efficiencyLoad = 0.0;
    for (double lg = 3.0; lg <= 7.0; lg += 0.02) {
        const double r = std::pow(10.0, lg);
        auto s = solveBellHarmonic(withCircuit("resistive", r));
        ASSERT_TRUE(s.ok());
        EXPECT_TRUE(s.value().verified);
        if (s.value().loadPower > bestPower) {
            bestPower = s.value().loadPower;
            powerLoad = r;
        }
        if (s.value().ratios[0].value > bestEfficiency) {
            bestEfficiency = s.value().ratios[0].value;
            efficiencyLoad = r;
        }
    }
    // An interior maximum, of the order of the matched resistance.
    EXPECT_GT(powerLoad, 3e3);
    EXPECT_LT(powerLoad, 3e6);
    EXPECT_LT(solveBellHarmonic(withCircuit("resistive", 1e3)).value().loadPower, 0.5 * bestPower);
    EXPECT_LT(solveBellHarmonic(withCircuit("resistive", 1e7)).value().loadPower, 0.5 * bestPower);
    // The efficiency's maximum is at a different load than the power's (at a fixed drive frequency
    // the load that damps the motion least is not the one that converts the largest share).
    EXPECT_GT(std::abs(std::log10(efficiencyLoad / powerLoad)), 0.05);
    EXPECT_LT(bestEfficiency, 1.0);
    // Off resonance the power falls by more than two orders of magnitude.
    const double onResonance = solveBellHarmonic(ref).value().loadPower;
    EXPECT_LT(solveBellHarmonic(ref, 0.5 * ref.source.frequency).value().loadPower, 1e-2 * onResonance);
    EXPECT_LT(solveBellHarmonic(ref, 2.0 * ref.source.frequency).value().loadPower, 1e-2 * onResonance);
    // Linear: twice the sound pressure, four times the power.
    ElectricBellSystem louder = ref;
    louder.source.amplitude = 2.0;
    EXPECT_NEAR(solveBellHarmonic(louder).value().loadPower, 4.0 * onResonance, 1e-9 * onResonance);
    // Twice the distance from a monopole: a quarter of the power (to the field's non-uniformity).
    ElectricBellSystem farther = ref;
    farther.source.position = Vec3(0.015, 0, 1.0);
    EXPECT_NEAR(solveBellHarmonic(farther).value().loadPower, 0.25 * onResonance, 2e-3 * onResonance);
    // Over a housing instead of in a baffle: half the pressure, and a simple source into all space.
    ElectricBellSystem housing = ref;
    housing.resonator.mounting = "housing";
    auto h = solveBellHarmonic(housing);
    ASSERT_TRUE(h.ok());
    EXPECT_NEAR(std::abs(h.value().forces[0]), 0.5 * std::abs(solveBellHarmonic(ref).value().forces[0]), 1e-12);
    EXPECT_NEAR(h.value().radiation.resistance, 0.5 * solveBellHarmonic(ref).value().radiation.resistance, 1e-15);
}

// The modal solution: its first resonance is the exact beam frequency (1.5 % below the lumped
// one), a second resonance appears near 6.27 times that, and at the first resonance the two
// fidelities agree in power to the difference of their shapes.
TEST(ElectricBellResponse, TheModalSolutionAddsHigherResonancesAndConvergesWithItsModes)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    const BellDescription d = describeBell(ref).value();
    BellSolveOptions modal;
    modal.fidelity = BellFidelity::Modal;
    modal.modes = 3;
    const ElectricBellSystem shorted = withCircuit("short");
    auto peak = [&](double lo, double hi, double step, const BellSolveOptions& o) {
        double best = 0.0, at = 0.0;
        for (double f = lo; f <= hi; f += step) {
            auto s = solveBellHarmonic(shorted, f, o);
            const double a = s.ok() ? std::abs(s.value().tipDisplacement) : 0.0;
            if (a > best) {
                best = a;
                at = f;
            }
        }
        return at;
    };
    const double f1 = peak(210.0, 235.0, 0.01, modal);
    EXPECT_NEAR(f1, d.model.eulerBernoulliHz, 0.05);
    const double f2 = peak(6.0 * f1, 6.5 * f1, 0.1, modal);
    EXPECT_NEAR(f2 / f1, 6.267, 0.01);
    // At its own first resonance each fidelity delivers nearly the same power.
    ElectricBellSystem atModal = ref;
    atModal.source.frequency = std::round(f1);
    const double lumpedPower = solveBellHarmonic(ref).value().loadPower;
    auto m = solveBellHarmonic(atModal, 0.0, modal);
    ASSERT_TRUE(m.ok()) << m.message();
    EXPECT_EQ(m.value().fidelity, BellFidelity::Modal);
    EXPECT_EQ(m.value().modes, 3);
    EXPECT_TRUE(m.value().verified);
    EXPECT_NEAR(m.value().loadPower / lumpedPower, 1.0, 0.25);
    EXPECT_NE(m.value().toJson()["fidelityStatement"].get<std::string>().find("several bending modes"), std::string::npos);
    // Modal truncation: below the second resonance, two modes already carry the response; the
    // third and fourth change the tip deflection by less than a percent.
    double previous = 0.0;
    std::vector<double> change;
    for (int count : {1, 2, 3, 4}) {
        BellSolveOptions o = modal;
        o.modes = count;
        const double tip = std::abs(solveBellHarmonic(atModal, 100.0, o).value().tipDisplacement);
        if (count > 1)
            change.push_back(std::abs(tip - previous) / tip);
        previous = tip;
    }
    EXPECT_LT(change[1], change[0]);
    EXPECT_LT(change[2], change[1]);
    EXPECT_LT(change[2], 0.01);
    // At the third mode's frequency the face is no longer short against the wavelength: the
    // radiation is left out, said so, and the acoustic stage is reported as incomplete.
    const double f3 = 17.55 * f1;
    auto high = solveBellHarmonic(ref, f3, modal);
    ASSERT_TRUE(high.ok()) << high.message();
    ASSERT_FALSE(high.value().warnings.empty());
    EXPECT_FALSE(high.value().chain.stages[0].missing.empty());
    EXPECT_FALSE(high.value().verified);
    // What does not exist is refused.
    BellSolveOptions spatial;
    spatial.fidelity = BellFidelity::FullyCoupledSpatial;
    auto refused = solveBellHarmonic(ref, 0.0, spatial);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("does not exist"), std::string::npos);
    ElectricBellSystem rect = withCircuit("rectifier-storage", 1e6);
    rect.circuit.storageCapacitance = 1e-6;
    auto nonlinear = solveBellHarmonic(rect);
    ASSERT_FALSE(nonlinear.ok());
    EXPECT_NE(nonlinear.message().find("transient"), std::string::npos);
}

// The transient from silence: nothing before the sound arrives, a ring-up over 1 / (zeta omega),
// and a steady state equal to the harmonic solution; the energies over the run close in the chain.
TEST(ElectricBellResponse, TheTransientRingsUpToTheHarmonicSolutionWithAClosedLedger)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto harmonic = solveBellHarmonic(s);
    ASSERT_TRUE(harmonic.ok());
    BellTransientOptions o;
    o.duration = 1.2;
    o.stepsPerPeriod = 100;
    o.samples = 12000;
    auto run = solveBellTransient(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const BellTransientResult& r = run.value();
    EXPECT_NEAR(r.arrival, 0.5 / s.medium.soundSpeed, 1e-5);
    for (const auto& p : r.samples)
        if (p.time < 0.999 * r.arrival) {
            EXPECT_EQ(p.tipDisplacement, 0.0);
            EXPECT_EQ(p.voltage, 0.0);
        }
    // The envelope of the last 20 ms against the harmonic amplitudes.
    double tip = 0.0, volt = 0.0;
    for (const auto& p : r.samples)
        if (p.time > o.duration - 0.02) {
            tip = std::max(tip, std::abs(p.tipDisplacement));
            volt = std::max(volt, std::abs(p.voltage));
        }
    EXPECT_NEAR(tip, std::abs(harmonic.value().tipDisplacement), 2e-3 * tip);
    EXPECT_NEAR(volt, std::abs(harmonic.value().voltage), 2e-3 * volt);
    // Halfway up the ring-up after about ln 2 / (zeta_total omega): the amplitude grows monotonically.
    double early = 0.0;
    for (const auto& p : r.samples)
        if (p.time < 0.02)
            early = std::max(early, std::abs(p.tipDisplacement));
    EXPECT_LT(early, 0.6 * tip);
    // The ledger over the run: work = radiated + structural loss + load + stored.
    EXPECT_TRUE(r.balanced) << r.relativeResidual;
    EXPECT_NEAR(r.work, r.radiated + r.structuralLoss + r.useful + r.circuitLoss + r.storedMechanical + r.storedElectrical, 1e-6 * r.work);
    EXPECT_FALSE(r.chain.rate);
    ASSERT_EQ(r.chain.stages.size(), 3u);
    EXPECT_EQ(r.report.status, accounting::CheckStatus::Verified);
    EXPECT_TRUE(r.verified);
    // Time-dependent values: the cumulative terms never decrease where they cannot.
    for (size_t i = 1; i < r.samples.size(); ++i) {
        EXPECT_GE(r.samples[i].useful, r.samples[i - 1].useful);
        EXPECT_GE(r.samples[i].structuralLoss, r.samples[i - 1].structuralLoss);
    }
    // Instantaneous, average and peak power are different numbers: the average over the run is
    // below the steady average (the ring-up), which is half the steady peak.
    EXPECT_LT(r.averageLoadPower, harmonic.value().loadPower);
    double latePeak = 0.0;
    for (const auto& p : r.samples)
        if (p.time > o.duration - 0.02)
            latePeak = std::max(latePeak, p.loadPower);
    EXPECT_NEAR(latePeak, harmonic.value().peakLoadPower, 5e-3 * latePeak);
    // The drive sits at the short-circuit resonance, a few hertz below the loaded one: the ring-up
    // beats and overshoots the steady peak by a few percent before it settles.
    EXPECT_GT(r.peakLoadPower, harmonic.value().peakLoadPower);
    EXPECT_LT(r.peakLoadPower, 1.1 * harmonic.value().peakLoadPower);
    EXPECT_NE(r.ratios[0].interval.find("from t = 0"), std::string::npos);
    const json j = r.toJson();
    EXPECT_EQ(j["series"]["voltage"]["unit"], "V");
    EXPECT_EQ(j["series"]["time"]["values"].size(), r.samples.size());
    EXPECT_FALSE(r.toJson(false).contains("series"));
}

// A tone burst: the resonator rings on after the sound has stopped and gives its stored energy to
// the damping and the load. A sweep through the resonance: the response peaks when the
// instantaneous frequency passes it.
TEST(ElectricBellResponse, ABurstRingsDownAndASweepFindsTheResonance)
{
    ElectricBellSystem burst = ElectricBellSystem::reference();
    burst.source.waveform = "tone-burst";
    burst.source.duration = 0.1;
    burst.source.phase = -kPi / 2;
    BellTransientOptions o;
    o.duration = 0.6;
    o.stepsPerPeriod = 100;
    o.samples = 6000;
    auto run = solveBellTransient(burst, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& r = run.value();
    EXPECT_TRUE(r.verified);
    // After the burst has passed no more work is done; the stored energy decays.
    const double end = r.arrival + 0.1 + 1e-3;
    double workAtEnd = 0.0, storedAtEnd = 0.0;
    for (const auto& p : r.samples)
        if (p.time >= end && workAtEnd == 0.0) {
            workAtEnd = p.work;
            storedAtEnd = p.kinetic + p.elastic + p.electricalStored;
        }
    EXPECT_GT(storedAtEnd, 0.0);
    EXPECT_NEAR(r.samples.back().work, workAtEnd, 1e-9 * workAtEnd);
    EXPECT_LT(r.storedMechanical + r.storedElectrical, 1e-3 * storedAtEnd);
    EXPECT_NEAR(r.work, r.radiated + r.structuralLoss + r.useful, 2e-3 * r.work);

    ElectricBellSystem sweep = ElectricBellSystem::reference();
    const double f0 = sweep.source.frequency;
    sweep.source.waveform = "sweep";
    sweep.source.frequency = f0 - 40.0;
    sweep.source.endFrequency = f0 + 40.0;
    sweep.source.duration = 4.0;
    o.duration = 4.0;
    o.samples = 20000;
    auto swept = solveBellTransient(sweep, o);
    ASSERT_TRUE(swept.ok()) << swept.message();
    double best = 0.0, at = 0.0;
    for (const auto& p : swept.value().samples)
        if (std::abs(p.voltage) > best) {
            best = std::abs(p.voltage);
            at = p.time;
        }
    // The loaded resonance lies a few hertz above the short-circuit one; the sweep rate delays the peak slightly.
    const double instantaneous = sweep.source.frequency + 80.0 * (at - swept.value().arrival) / 4.0;
    EXPECT_GT(instantaneous, f0);
    EXPECT_LT(instantaneous, f0 + 8.0);
    EXPECT_TRUE(swept.value().balanced);
}

// A support of finite stiffness: the reduced-order model is clamped and refuses it; the modal
// solution includes it, and its resonance is lower.
TEST(ElectricBellResponse, ACompliantSupportNeedsTheModalSolution)
{
    ElectricBellSystem soft = withBellParameter(ElectricBellSystem::reference(), "resonator.rootStiffness", 2.0).value();
    auto reduced = solveBellHarmonic(soft);
    ASSERT_FALSE(reduced.ok());
    EXPECT_NE(reduced.message().find("modal"), std::string::npos);
    BellSolveOptions modal;
    modal.fidelity = BellFidelity::Modal;
    modal.modes = 2;
    const double softHz = bellModalModel(soft, 1).value().shortCircuitHz[0];
    soft.source.frequency = softHz;
    auto solved = solveBellHarmonic(soft, 0.0, modal);
    ASSERT_TRUE(solved.ok()) << solved.message();
    EXPECT_TRUE(solved.value().verified);
    EXPECT_GT(solved.value().loadPower, 0.0);
    // At the clamped beam's resonance the soft-mounted one is far off its own: much less power.
    EXPECT_LT(solveBellHarmonic(soft, 221.0, modal).value().loadPower, 0.05 * solved.value().loadPower);
}

// A pressure given in time drives the same chain (REQ-CHAT-20261129-006): a plane wave at normal
// incidence is uniform over the face, so its blocked pressure, handed over as samples, gives the
// response the prescribed source gives; the energy ledger closes, and what belongs to the
// prescribed source (its power, the incident sound, the capture ratio) is not claimed.
TEST(ElectricBellResponse, AGivenPressureDrivesTheChainAsTheSourceWould)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    s.source.model = "plane-wave";
    s.source.direction = Vec3(0, 0, -1);
    s.source.position = Vec3(0.0, 0.0, 0.1);
    s.source.amplitude = 1.0;
    BellTransientOptions o;
    o.duration = 0.1;
    o.stepsPerPeriod = 100;
    o.samples = 2000000;  // every step, so that the handed-over samples are the solver's own
    auto direct = solveBellTransient(s, o);
    ASSERT_TRUE(direct.ok()) << direct.message();
    BellPressureInput blocked;
    blocked.origin = "the plane wave's blocked pressure, sampled";
    for (const auto& p : direct.value().samples) {
        blocked.time.push_back(p.time);
        blocked.pressure.push_back(2.0 * p.pressure);  // a rigid baffle doubles the incident pressure
    }
    auto driven = solveBellTransient(s, o, blocked);
    ASSERT_TRUE(driven.ok()) << driven.message();
    const auto& a = direct.value();
    const auto& b = driven.value();
    ASSERT_EQ(a.samples.size(), b.samples.size());
    double largest = 0.0, difference = 0.0;
    for (size_t i = 0; i < a.samples.size(); ++i) {
        largest = std::max(largest, std::abs(a.samples[i].voltage));
        difference = std::max(difference, std::abs(a.samples[i].voltage - b.samples[i].voltage));
    }
    EXPECT_LT(difference, 1e-3 * largest);
    EXPECT_NEAR(b.useful, a.useful, 2e-3 * a.useful);
    EXPECT_TRUE(b.balanced) << b.relativeResidual;
    EXPECT_TRUE(b.verified);
    for (const auto& r : b.ratios)
        EXPECT_TRUE(r.id != "capture-ratio" && r.id != "source-fraction") << r.id;
    for (const auto& p : b.pathways)
        if (p.id == "source" || p.id == "incident")
            EXPECT_FALSE(p.represented) << p.id;
    bool stated = false;
    for (const auto& x : b.assumptions)
        stated = stated || x.find("given in time") != std::string::npos;
    EXPECT_TRUE(stated);
    // Refused: samples that do not advance.
    BellPressureInput bad;
    bad.time = {0.0, 0.0};
    bad.pressure = {1.0, 1.0};
    EXPECT_FALSE(solveBellTransient(s, o, bad).ok());
}
