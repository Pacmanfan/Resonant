// The energy harvester's coupled response (Prompt 33 stage 2, REQ-CHAT-20261128-115; RES-REH-009..016):
// the incident wave through the collector into the cantilevers, transducers and loads, in the frequency
// domain and in time, with every stage's balance and join, the coupled resonances, the load that gives the
// most power, a band of noise, and cantilevers coupled through one cavity.

#include "coupling/ElectricBellResponse.h"
#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/HandBell.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

HarvesterDevice withCollector(const HarvesterDevice& d, const char* kind)
{
    auto changed = withHarvesterStage(d, HarvesterStage::Collection, {{"kind", kind}});
    EXPECT_TRUE(changed.ok()) << changed.message();
    return changed.value();
}

// A second cantilever, identical to the first, in the same cavity's back wall.
HarvesterDevice twoIdenticalCantilevers()
{
    HarvesterDevice d = HarvesterDevice::reference();
    ElectricBellSystem second = d.system;
    second.id = "reh-1-second";
    d.cavityResonators.push_back(second);
    EXPECT_TRUE(d.validate().ok()) << d.validate().message();
    return d;
}

}  // namespace

TEST(EnergyHarvesterResponse, BehindTheHelmholtzResonatorItIsTheCavityChainsSteadyState)
{
    // With the resistances at the resonator's own resonance (as the hand bell's cavity chain takes them), the
    // device's solution is the cavity chain's steady state: the load's power per squared blocked pressure and
    // the tip's deflection per pascal agree to rounding.
    const HarvesterDevice d = HarvesterDevice::reference();
    HarvesterSolveOptions atResonance;
    atResonance.resistancesAtFrequency = false;
    for (double f : {205.0, 224.0, 240.0}) {
        auto r = solveHarvesterHarmonic(d, f, atResonance);
        ASSERT_TRUE(r.ok()) << r.message();
        auto h = cavityChainHarmonic(d.system, d.collector.helmholtz, f);
        ASSERT_TRUE(h.ok()) << h.message();
        const double pb = std::abs(r.value().blockedPressure);
        EXPECT_NEAR(pb, 2.0 * 2.0 * std::sqrt(2.0), 1e-12);  // twice the incident 2.83 Pa peak
        EXPECT_NEAR(r.value().loadPower / (pb * pb), h.value().loadPower, 1e-9 * h.value().loadPower) << f;
        EXPECT_NEAR(std::abs(r.value().resonators[0].tipDisplacement) / pb, h.value().tipPerPascal, 1e-9 * h.value().tipPerPascal) << f;
        EXPECT_NEAR(r.value().cavityGain, h.value().cavityGain * 2.0, 1e-9 * r.value().cavityGain) << f;  // the hand bell's is against the mouth's
    }
}

TEST(EnergyHarvesterResponse, EveryStageBalancesAndEveryJoinHolds)
{
    for (const char* collector : {"helmholtz", "baffle", "housing"}) {
        const HarvesterDevice d = withCollector(HarvesterDevice::reference(), collector);
        for (double f : {200.0, 212.0, 224.0, 239.0, 260.0}) {
            auto r = solveHarvesterHarmonic(d, f);
            ASSERT_TRUE(r.ok()) << r.message();
            const auto& x = r.value();
            EXPECT_TRUE(x.verified) << collector << " " << f << ": " << x.report.toJson().dump();
            ASSERT_EQ(x.report.links.size(), 3u);
            for (const auto& link : x.report.links)
                EXPECT_TRUE(link.joined) << collector << " " << f << ": " << link.from << " -> " << link.to;
            // The whole: what enters at the aperture leaves as re-radiated, viscous, structural, other electrical
            // and useful power (a steady state stores nothing over a period).
            const double out = x.reradiated + x.viscousLoss + x.structuralLoss + x.otherElectricalLoss + x.loadPower;
            EXPECT_NEAR(x.apertureWork, out, 1e-9 * x.apertureWork) << collector << " " << f;
            // The mechanical input is what the cantilevers do with it; the transfer is what the circuits receive.
            EXPECT_NEAR(x.mechanicalInput, x.structuralLoss + x.transferred, 1e-9 * x.mechanicalInput);
            EXPECT_NEAR(x.transferred, x.loadPower + x.otherElectricalLoss, 1e-9 * x.transferred);
            for (double p : {x.reradiated, x.viscousLoss, x.structuralLoss, x.loadPower})
                EXPECT_GE(p, 0.0);
        }
    }
}

TEST(EnergyHarvesterResponse, NoPassiveDesignTakesMoreThanTheAvailablePower)
{
    // Over frequencies and loads, with and without the neck's viscous loss, the power absorbed at the aperture
    // stays below I lambda^2 / 2 pi; so do the capture and overall efficiencies referred to it.
    HarvesterDevice d = HarvesterDevice::reference();
    for (bool viscous : {true, false}) {
        d.collector.helmholtz.viscousLoss = viscous;
        for (double f : {150.0, 200.0, 212.0, 224.0, 239.0, 300.0})
            for (double resistance : {1e3, 1e4, 3.6e4, 1e5, 1e6}) {
                auto loaded = withHarvesterParameter(d, "circuit.resistance", resistance);
                ASSERT_TRUE(loaded.ok());
                auto r = solveHarvesterHarmonic(loaded.value(), f);
                ASSERT_TRUE(r.ok()) << r.message();
                ASSERT_TRUE(r.value().availableKnown);
                EXPECT_LE(r.value().absorbed, r.value().availablePower * (1.0 + 1e-12)) << f << " " << resistance;
                for (const auto& ratio : r.value().ratios)
                    if (ratio.efficiency) {
                        EXPECT_GE(ratio.value, 0.0) << ratio.id;
                        EXPECT_LE(ratio.value, 1.0 + 1e-12) << ratio.id;
                    }
            }
    }
}

TEST(EnergyHarvesterResponse, TheCollectorAndTheCantileverResonateTogetherNotAtTheirOwnFrequencies)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto nf = harvesterNaturalFrequencies(d);
    ASSERT_TRUE(nf.ok()) << nf.message();
    // Two coupled modes, one below and one above the two (nearly equal) uncoupled resonances: the air spring
    // couples the neck's air and the cantilever.
    ASSERT_EQ(nf.value().shorted.size(), 2u);
    const double fh = nf.value().helmholtz, fc = nf.value().cantileverShorted[0];
    EXPECT_LT(nf.value().shorted[0], std::min(fh, fc));
    EXPECT_GT(nf.value().shorted[1], std::max(fh, fc));
    // Two undamped coupled oscillators: the product of the squared coupled frequencies is that of the uncoupled
    // ones with the cavity's stiffness on each (k + a^2 / C for the cantilever), by hand.
    auto desc = describeHarvester(d);
    ASSERT_TRUE(desc.ok());
    const double a = 0.375 * 0.03 * 0.01, C = desc.value().helmholtz->compliance;
    const double m = desc.value().resonator.model.mass, k = desc.value().resonator.model.stiffness;
    const double w1 = 2 * kPi * nf.value().shorted[0], w2 = 2 * kPi * nf.value().shorted[1], wh = 2 * kPi * fh;
    EXPECT_NEAR(w1 * w1 * w2 * w2, wh * wh * (k + a * a / C) / m - wh * wh * (a * a / C) / m, 1e-9 * w1 * w1 * w2 * w2);
    // Open terminals stiffen the cantilever: both coupled modes rise.
    EXPECT_GT(nf.value().open[0], nf.value().shorted[0]);
    EXPECT_GT(nf.value().open[1], nf.value().shorted[1]);
    // The load's power peaks at the coupled modes, not at the cantilever's own resonance, and the tip moves most there.
    auto fr = harvesterFrequencyResponse(d, 180.0, 270.0, 91);
    ASSERT_TRUE(fr.ok()) << fr.message();
    ASSERT_EQ(fr.value().powerPeaks.size(), 2u);
    EXPECT_GT(std::abs(fr.value().powerResonance - fc), 5.0);
    for (double peak : fr.value().powerPeaks) {
        const double nearest = std::min(std::abs(peak - nf.value().shorted[0]), std::abs(peak - nf.value().shorted[1]));
        EXPECT_LT(nearest, 3.0) << peak;
    }
    auto atPeak = solveHarvesterHarmonic(d, fr.value().powerResonance);
    auto atCantilever = solveHarvesterHarmonic(d, fc);
    ASSERT_TRUE(atPeak.ok() && atCantilever.ok());
    EXPECT_GT(atPeak.value().loadPower, 2.0 * atCantilever.value().loadPower);
    EXPECT_NEAR(fr.value().peakPower, atPeak.value().loadPower, 1e-9 * fr.value().peakPower);
    // Behind a baffle there is one mode, the cantilever's.
    auto baffle = harvesterNaturalFrequencies(withCollector(d, "baffle"));
    ASSERT_TRUE(baffle.ok());
    EXPECT_EQ(baffle.value().shorted.size(), 1u);
    EXPECT_NEAR(baffle.value().shorted[0], fc, 1e-9);
}

TEST(EnergyHarvesterResponse, TwoCantileversInOneCavityAreCoupledThroughItsAir)
{
    // Two identical cantilevers in the back wall: their antisymmetric motion (one in, one out) displaces no net
    // volume, so it does not load the cavity and keeps the cantilever's own frequency exactly; their symmetric
    // motion couples to the neck's air.
    const HarvesterDevice d = twoIdenticalCantilevers();
    auto nf = harvesterNaturalFrequencies(d);
    ASSERT_TRUE(nf.ok()) << nf.message();
    ASSERT_EQ(nf.value().shorted.size(), 3u);
    const double fc = nf.value().cantileverShorted[0];
    const double nearest = *std::min_element(nf.value().shorted.begin(), nf.value().shorted.end(),
                                             [&](double x, double y) { return std::abs(x - fc) < std::abs(y - fc); });
    EXPECT_NEAR(nearest, fc, 1e-9 * fc);
    // Driven by the wave, both move alike and share the power; the chain balances with both.
    auto r = solveHarvesterHarmonic(d, 215.0);
    ASSERT_TRUE(r.ok()) << r.message();
    ASSERT_EQ(r.value().resonators.size(), 2u);
    EXPECT_TRUE(r.value().verified);
    EXPECT_NEAR(std::abs(r.value().resonators[0].tipDisplacement - r.value().resonators[1].tipDisplacement), 0.0,
                1e-12 * std::abs(r.value().resonators[0].tipDisplacement));
    EXPECT_NEAR(r.value().loadPower, r.value().resonators[0].loadPower + r.value().resonators[1].loadPower, 1e-15);
    // A cantilever outside a Helmholtz cavity is refused; so are faces larger than the back wall together.
    HarvesterDevice baffle = withCollector(HarvesterDevice::reference(), "baffle");
    baffle.cavityResonators = d.cavityResonators;
    EXPECT_FALSE(baffle.validate().ok());
    HarvesterDevice crowded = d;
    for (int i = 0; i < 12; ++i) {
        ElectricBellSystem s = d.system;
        s.id = "extra-" + std::to_string(i);
        crowded.cavityResonators.push_back(s);
    }
    EXPECT_FALSE(crowded.validate().ok());
    // The JSON form keeps them.
    auto back = HarvesterDevice::fromJson(d.toJson());
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value().cavityResonators.size(), 1u);
}

TEST(EnergyHarvesterResponse, TheMostPowerfulLoadIsFoundAndItsValidityIsStated)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    std::vector<double> resistances;
    for (int i = 0; i <= 40; ++i)
        resistances.push_back(1e3 * std::pow(10.0, i * 0.075));
    auto sweep = harvesterLoadSweep(d, 212.0, resistances);
    ASSERT_TRUE(sweep.ok()) << sweep.message();
    const auto& s = sweep.value();
    ASSERT_GT(s.best, 0);
    ASSERT_LT(s.best, int(resistances.size()) - 1);
    // The refined optimum gives at least the best swept power, and no swept load gives more.
    for (const auto& p : s.points)
        EXPECT_LE(p.loadPower, s.optimalPower * (1.0 + 1e-9));
    EXPECT_GE(s.optimalResistance, s.points[size_t(s.best - 1)].resistance);
    EXPECT_LE(s.optimalResistance, s.points[size_t(s.best + 1)].resistance);
    // Open and short circuit deliver nothing: the power has an interior maximum.
    EXPECT_LT(s.points.front().loadPower, 0.2 * s.optimalPower);
    EXPECT_LT(s.points.back().loadPower, 0.2 * s.optimalPower);
    EXPECT_NE(s.validity.find("does not depend on the incident level"), std::string::npos);
    // Linear: the optimum does not depend on the level, and the power goes with its square.
    auto louder = withHarvesterParameter(d, "source.amplitude", 2.0 * d.system.source.amplitude);
    ASSERT_TRUE(louder.ok());
    auto sweep2 = harvesterLoadSweep(louder.value(), 212.0, resistances);
    ASSERT_TRUE(sweep2.ok());
    EXPECT_NEAR(sweep2.value().optimalResistance, s.optimalResistance, 1e-3 * s.optimalResistance);
    EXPECT_NEAR(sweep2.value().optimalPower, 4.0 * s.optimalPower, 1e-6 * s.optimalPower);
    // A rectifier has no steady load sweep.
    HarvesterDevice stored = withCollector(d, "baffle");
    auto rectified = withHarvesterStage(stored, HarvesterStage::Conditioning, {{"kind", "rectifier-storage"}, {"storageCapacitance", 1e-6}, {"diodeDrop", 0.2}});
    ASSERT_TRUE(rectified.ok()) << rectified.message();
    EXPECT_FALSE(harvesterLoadSweep(rectified.value(), 0.0, resistances).ok());
}

TEST(EnergyHarvesterResponse, ABandOfNoiseDeliversTheSpectrumWeightedPower)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    HarvesterBand band;
    band.startHz = 150.0;
    band.endHz = 300.0;
    band.pressureRms = 2.0;
    band.points = 301;
    auto r = harvesterBandResponse(d, band);
    ASSERT_TRUE(r.ok()) << r.message();
    // The band's intensity is that of a plane wave of the same RMS pressure.
    EXPECT_NEAR(r.value().intensity, 4.0 / (1.204 * 343.2), 1e-12);
    // The average power is the trapezoid sum of the steady responses, each line carrying its share of the
    // pressure's mean square: checked against tones of that share, by hand, at three lines.
    const double psd = 4.0 / 150.0, df = 150.0 / 300.0;
    for (int i : {50, 124, 200}) {
        const double f = 150.0 + df * i;
        HarvesterDevice line = d;
        line.system.source.amplitude = std::sqrt(2.0 * psd);  // a line of RMS sqrt(psd): peak sqrt(2 psd), per hertz
        auto tone = solveHarvesterHarmonic(line, f);
        ASSERT_TRUE(tone.ok());
        EXPECT_NEAR(r.value().loadPowerDensity[size_t(i)], tone.value().loadPower, 1e-9 * tone.value().loadPower);
    }
    // Spread over the band the same pressure delivers far less than as one tone at the power resonance.
    auto fr = harvesterFrequencyResponse(d, 180.0, 270.0, 91);
    ASSERT_TRUE(fr.ok());
    EXPECT_LT(r.value().loadPower, 0.5 * fr.value().peakPower);
    EXPECT_GT(r.value().captureEfficiency, 0.0);
    EXPECT_LT(r.value().captureEfficiency, 1.0);
    EXPECT_LT(r.value().overallEfficiency, r.value().captureEfficiency);
    // Only a plane wave makes a band of noise here.
    HarvesterDevice monopole = withCollector(d, "baffle");
    monopole.system.source.model = "monopole";
    monopole.system.source.amplitude = 1.0;
    monopole.system.source.position = monopole.system.resonator.faceCentre() + 0.5 * monopole.system.resonator.normal;
    ASSERT_TRUE(monopole.validate().ok()) << monopole.validate().message();
    EXPECT_FALSE(harvesterBandResponse(monopole, band).ok());
}

TEST(EnergyHarvesterResponse, InTimeTheDeviceSettlesOnItsSteadyStateAndKeepsItsLedger)
{
    // From rest, a tone switched on at t = 0: after the transient has decayed (Q about 25 at 224 Hz: a few tenths
    // of a second), the load's average power over the last 0.2 s is the steady one; the run's energies balance.
    const HarvesterDevice d = HarvesterDevice::reference();
    HarvesterTransientOptions options;
    options.duration = 1.0;
    options.samples = 4000;
    options.stepsPerPeriod = 100.0;
    auto t = solveHarvesterTransient(d, options);
    ASSERT_TRUE(t.ok()) << t.message();
    const auto& x = t.value();
    EXPECT_TRUE(x.verified);
    EXPECT_LT(std::abs(x.residual), 1e-6 * x.apertureWork);
    double energy = 0.0, span = 0.0;
    for (size_t i = 1; i < x.time.size(); ++i)
        if (x.time[i] > 0.8) {
            energy += 0.5 * (x.loadPower[i] + x.loadPower[i - 1]) * (x.time[i] - x.time[i - 1]);
            span += x.time[i] - x.time[i - 1];
        }
    HarvesterSolveOptions atResonance;
    atResonance.resistancesAtFrequency = false;  // as the transient takes them
    auto steady = solveHarvesterHarmonic(d, 0.0, atResonance);
    ASSERT_TRUE(steady.ok());
    EXPECT_NEAR(energy / span, steady.value().loadPower, 0.01 * steady.value().loadPower);
    // Behind a baffle the bell's transient runs, the rectifier into storage included.
    HarvesterDevice stored = withCollector(d, "baffle");
    auto rectified = withHarvesterStage(stored, HarvesterStage::Conditioning, {{"kind", "rectifier-storage"}, {"storageCapacitance", 1e-6}, {"diodeDrop", 0.2}});
    ASSERT_TRUE(rectified.ok());
    options.duration = 0.2;
    auto tr = solveHarvesterTransient(rectified.value(), options);
    ASSERT_TRUE(tr.ok()) << tr.message();
    EXPECT_GT(tr.value().apertureWork, 0.0);
    EXPECT_LT(std::abs(tr.value().residual), 0.02 * tr.value().apertureWork);
    // Several cantilevers in one cavity are solved in the frequency domain only.
    EXPECT_FALSE(solveHarvesterTransient(twoIdenticalCantilevers(), options).ok());
}

TEST(EnergyHarvesterResponse, TheHelmholtzCollectorDeliversMoreThanTheBareFaceAndTheRatiosSayOfWhat)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    auto fr = harvesterFrequencyResponse(reh, 180.0, 270.0, 91);
    ASSERT_TRUE(fr.ok());
    auto helmholtz = solveHarvesterHarmonic(reh, fr.value().powerResonance);
    auto bare = solveHarvesterHarmonic(withCollector(reh, "baffle"), 0.0);
    ASSERT_TRUE(helmholtz.ok() && bare.ok());
    // The same cantilever, the same wave: behind the tuned resonator the load receives several times more than
    // flush in the wall at its own resonance.
    EXPECT_GT(helmholtz.value().loadPower, 5.0 * bare.value().loadPower);
    // Every ratio names its numerator and denominator; the capture and overall ones are efficiencies against
    // the available power, the effective area is not.
    std::set<std::string> ids;
    for (const auto& r : helmholtz.value().ratios) {
        ids.insert(r.id);
        EXPECT_FALSE(r.numerator.empty());
        EXPECT_FALSE(r.denominator.empty());
    }
    for (const char* id : {"capture", "conversion", "delivery", "overall", "effective-area"})
        EXPECT_TRUE(ids.count(id)) << id;
    double capture = 0, conversion = 0, delivery = 0, overall = 0;
    for (const auto& r : helmholtz.value().ratios) {
        if (r.id == "capture")
            capture = r.value;
        if (r.id == "conversion")
            conversion = r.value;
        if (r.id == "delivery")
            delivery = r.value;
        if (r.id == "overall")
            overall = r.value;
        if (r.id == "effective-area") {
            EXPECT_FALSE(r.efficiency);
        }
    }
    EXPECT_NEAR(capture * conversion * delivery, overall, 1e-12);
    // Referred to the physical aperture instead, the same numbers are ratios, not efficiencies, and exceed one.
    auto aperture = withHarvesterStage(reh, HarvesterStage::Boundary, {{"inflow", "aperture"}, {"incidentReference", "aperture"}, {"interval", 0.0}});
    ASSERT_TRUE(aperture.ok());
    auto ra = solveHarvesterHarmonic(aperture.value(), fr.value().powerResonance);
    ASSERT_TRUE(ra.ok());
    bool found = false;
    for (const auto& r : ra.value().ratios) {
        if (r.id == "capture") {
            found = true;
            EXPECT_FALSE(r.efficiency);
            EXPECT_GT(r.value, 1.0);
        }
    }
    EXPECT_TRUE(found);
}
