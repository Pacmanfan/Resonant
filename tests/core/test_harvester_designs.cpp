// Acoustic structures, architected layers and design comparisons of the energy harvester (Prompt 33 stage 3,
// REQ-CHAT-20261128-116; RES-REH-017..023).

#include "acoustics/LayeredAcoustics.h"
#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/HarvesterComparison.h"
#include "coupling/HarvesterMaterials.h"
#include "coupling/HarvesterStructures.h"
#include "manipulators/Horn.h"
#include "mechanics/Laminate.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

HarvesterDevice withStage(const HarvesterDevice& d, HarvesterStage stage, const json& form)
{
    auto changed = withHarvesterStage(d, stage, form);
    EXPECT_TRUE(changed.ok()) << changed.message();
    return changed.value();
}

HarvesterDevice bareFace()
{
    return withStage(HarvesterDevice::reference(), HarvesterStage::Collection, {{"kind", "baffle"}});
}

// The face closing a rigid channel a quarter of a wavelength long near the cantilever's resonance.
HarvesterDevice quarterWave()
{
    return withStage(bareFace(), HarvesterStage::Structure, {{"kind", "duct"}, {"parameters", {{"radius", 0.02}, {"length", 0.38}}}});
}

json resonatorDuct(int cells)
{
    return {{"kind", "resonator-duct"},
            {"parameters",
             {{"radius", 0.02},
              {"spacing", 0.05},
              {"cells", cells},
              {"resonator", {{"neckRadius", 0.004}, {"neckLength", 0.006}, {"cavityRadius", 0.015}, {"cavityLength", 0.03}}}}}};
}

json gradedSubstrate(int sublayers)
{
    return json::array({{{"layer", 0},
                         {"kind", "graded"},
                         {"basis", "aluminium at the back face to brass at the transducer, illustrative"},
                         {"parameters",
                          {{"constituents",
                            {{{"name", "aluminium"}, {"youngsModulus", 70e9}, {"poissonRatio", 0.33}, {"density", 2700.0}},
                             {{"name", "brass"}, {"youngsModulus", 100e9}, {"poissonRatio", 0.33}, {"density", 8500.0}}}},
                           {"fraction", {{"kind", "power-law"}, {"from", 0.0}, {"to", 1.0}, {"exponent", 2.0}}},
                           {"sublayers", sublayers},
                           {"method", "hill"},
                           {"lossFactor", 0.002}}}},
                        {{"layer", 1}, {"kind", "homogeneous"}}});
}

json latticeSubstrate(double relativeDensity, const char* family = "octet-truss")
{
    return json::array({{{"layer", 0},
                         {"kind", "lattice"},
                         {"basis", "a brass lattice, illustrative"},
                         {"parameters",
                          {{"family", family},
                           {"relativeDensity", relativeDensity},
                           {"solid", {{"name", "brass"}, {"youngsModulus", 100e9}, {"density", 8500.0}}},
                           {"poissonRatio", 0.3},
                           {"cellSize", 20e-6},
                           {"lossFactor", 0.002}}}},
                        {{"layer", 1}, {"kind", "homogeneous"}}});
}

}  // namespace

TEST(HarvesterStructures, EachTwoPortIsTheAcousticModelsOwn)
{
    // The horn: looking from the throat out of its mouth (a baffled piston) it presents manipulators/Horn's throat impedance.
    HarvesterStructure horn;
    horn.kind = "horn";
    horn.parameters = {{"profile", "exponential"}, {"mouthRadius", 0.15}, {"throatRadius", 0.02}, {"length", 0.4}};
    auto net = structureNetwork(horn, BellMedium::air20C());
    ASSERT_TRUE(net.ok()) << net.message();
    for (double f : {150.0, 212.0, 400.0}) {
        const TwoPort T = structureTransfer(net.value(), f);
        const auto& spec = net.value().elements[0].horn;
        const Complex zr = manipulators::bafflePistonImpedance(spec.mouthRadius, f, spec.density, spec.soundSpeed);
        const Complex zout = (T[1] + zr * T[3]) / (T[0] + zr * T[2]);
        auto a = manipulators::analyzeHorn(spec, f);
        ASSERT_TRUE(a.ok());
        EXPECT_NEAR(std::abs(zout - a.value().throatImpedance), 0.0, 1e-9 * std::abs(a.value().throatImpedance)) << f;
        EXPECT_NEAR(std::abs(T[0] * T[3] - T[1] * T[2] - 1.0), 0.0, 1e-9);  // reciprocal
        const StructureFlow flow = structureFlow(net.value(), f, Complex(1.0), Complex(1e-3, 2e-4));
        EXPECT_NEAR(flow.inflow, flow.outflow, 1e-12 * flow.inflow);  // lossless
    }
    // The duct: the layered model's matrix on the channel's area, exact by hand.
    HarvesterStructure duct;
    duct.kind = "duct";
    duct.parameters = {{"radius", 0.02}, {"length", 0.38}};
    auto dn = structureNetwork(duct, BellMedium::air20C());
    ASSERT_TRUE(dn.ok());
    const double f = 212.0, k = 2 * kPi * f / 343.2, S = kPi * 4e-4, Zc = 1.204 * 343.2 / S;
    const TwoPort T = structureTransfer(dn.value(), f);
    EXPECT_NEAR(std::abs(T[0] - std::cos(k * 0.38)), 0.0, 1e-12);
    EXPECT_NEAR(std::abs(T[1] - Complex(0.0, Zc * std::sin(k * 0.38))), 0.0, 1e-9 * Zc);
    EXPECT_NEAR(std::abs(T[2] - Complex(0.0, std::sin(k * 0.38) / Zc)), 0.0, 1e-12 / Zc);
}

TEST(HarvesterStructures, TheSideBranchesLossesAreWhatTheStructureDoesNotPassOn)
{
    HarvesterStructure rd;
    rd.kind = "resonator-duct";
    rd.parameters = resonatorDuct(4)["parameters"];
    auto net = structureNetwork(rd, BellMedium::air20C());
    ASSERT_TRUE(net.ok()) << net.message();
    ASSERT_EQ(net.value().elements.size(), 4u);
    for (double f : {200.0, 400.0, 600.0, 900.0}) {
        const StructureFlow flow = structureFlow(net.value(), f, Complex(1.0), Complex(1e-3, 2e-4));
        // Each branch's loss from its own pressure, against the flux the structure does not pass on.
        EXPECT_NEAR(flow.inflow - flow.outflow, flow.dissipated, 1e-9 * flow.inflow) << f;
        for (double loss : flow.elementLoss)
            EXPECT_GT(loss, 0.0);
    }
    // A graded duct: each cell's cavity its own.
    json graded = resonatorDuct(4)["parameters"];
    graded["cavityLengthScale"] = {1.0, 1.2, 1.4, 1.6};
    rd.parameters = graded;
    auto gn = structureNetwork(rd, BellMedium::air20C());
    ASSERT_TRUE(gn.ok()) << gn.message();
    EXPECT_NEAR(gn.value().elements[3].resonator.resonator.cavityLength, 0.048, 1e-15);
    graded["cavityLengthScale"] = {1.0, 1.2};
    rd.parameters = graded;
    EXPECT_FALSE(structureNetwork(rd, BellMedium::air20C()).ok());
}

TEST(HarvesterStructures, EveryStageAndJoinBalancesThroughAStructure)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const std::vector<HarvesterDevice> devices = {
        quarterWave(), withStage(reh, HarvesterStage::Structure, resonatorDuct(4)),
        withStage(reh, HarvesterStage::Structure, {{"kind", "horn"}, {"parameters", {{"mouthRadius", 0.1}, {"throatRadius", 0.01}, {"length", 0.3}}}}),
        withStage(reh, HarvesterStage::Structure,
                  {{"kind", "layered"},
                   {"parameters", {{"radius", 0.02}, {"repeat", 3}, {"layers", {{{"thickness", 0.02}, {"density", 1.204}, {"soundSpeed", 343.2}},
                                                                                {{"thickness", 0.005}, {"density", 50.0}, {"soundSpeed", 100.0}}}}}}})};
    for (const auto& d : devices)
        for (double f : {180.0, 207.0, 230.0}) {
            auto r = solveHarvesterHarmonic(d, f);
            ASSERT_TRUE(r.ok()) << r.message();
            const auto& x = r.value();
            EXPECT_TRUE(x.verified) << d.structure.kind << " " << f << ": " << x.report.toJson().dump();
            EXPECT_GE(x.report.links.size(), 4u);
            const double out = x.reradiated + x.structureLoss + x.viscousLoss + x.structuralLoss + x.otherElectricalLoss + x.loadPower;
            EXPECT_NEAR(x.apertureWork, out, 1e-9 * x.apertureWork) << d.structure.kind << " " << f;
            EXPECT_LE(x.absorbed, x.availablePower * (1.0 + 1e-12));
        }
    // A structure is solved in the frequency domain only, and a collector must fit its end.
    HarvesterTransientOptions t;
    t.duration = 0.1;
    EXPECT_FALSE(solveHarvesterTransient(quarterWave(), t).ok());
    auto narrow = withHarvesterStage(bareFace(), HarvesterStage::Structure, {{"kind", "duct"}, {"parameters", {{"radius", 0.01}, {"length", 0.38}}}});
    EXPECT_FALSE(narrow.ok());
}

TEST(HarvesterStructures, AStructureRefusesWhatItCannotRepresent)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Structure, {{"kind", "metasurface"}}).ok());
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Structure, {{"kind", "duct"}, {"parameters", {{"radius", 0.02}}}}).ok());
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Structure,
                                    {{"kind", "horn"}, {"parameters", {{"mouthRadius", 0.01}, {"throatRadius", 0.05}, {"length", 0.3}}}})
                     .ok());  // a horn that widens towards the collector
    // A channel wider than a plane wave allows at the frequency is reported.
    auto wide = withHarvesterStage(bareFace(), HarvesterStage::Structure, {{"kind", "duct"}, {"parameters", {{"radius", 0.6}, {"length", 0.38}}}});
    ASSERT_TRUE(wide.ok()) << wide.message();
    auto r = solveHarvesterHarmonic(wide.value(), 212.0);
    ASSERT_TRUE(r.ok());
    bool warned = false;
    for (const auto& w : r.value().warnings)
        warned = warned || w.find("first cross mode") != std::string::npos;
    EXPECT_TRUE(warned);
}

TEST(HarvesterStructures, AQuarterWaveChannelMatchesTheFaceButAHornNeedsRetuning)
{
    // The same cantilever: flush in the wall, closing a quarter-wave channel, behind the tuned Helmholtz resonator, and
    // behind the resonator with a horn in front that has not been retuned.
    const HarvesterDevice reh = HarvesterDevice::reference();
    auto peak = [](const HarvesterDevice& d) {
        auto fr = harvesterFrequencyResponse(d, 120.0, 400.0, 281);
        EXPECT_TRUE(fr.ok()) << fr.message();
        return fr.value();
    };
    const auto a = peak(reh), face = peak(bareFace()), quarter = peak(quarterWave());
    const auto horn = peak(withStage(reh, HarvesterStage::Structure, {{"kind", "horn"}, {"parameters", {{"mouthRadius", 0.1}, {"throatRadius", 0.01}, {"length", 0.3}}}}));
    EXPECT_GT(quarter.peakPower, 5.0 * a.peakPower);
    EXPECT_GT(a.peakPower, 5.0 * face.peakPower);
    EXPECT_LT(horn.peakPower, a.peakPower);  // the horn adds mass to the neck's air: the pair detunes
    // The quarter-wave channel absorbs about half of what is available at its mouth: nearly matched.
    auto q = solveHarvesterHarmonic(quarterWave(), quarter.powerResonance);
    ASSERT_TRUE(q.ok());
    EXPECT_GT(q.value().absorbed / q.value().availablePower, 0.3);
    EXPECT_LT(q.value().absorbed / q.value().availablePower, 1.0);
}

TEST(HarvesterMaterials, AGradedLayerConvergesWithItsSublayersAndKeepsItsMass)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    // The section's bending stiffness per width against the graded layer's integral by hand: E(z) by Hill at each depth,
    // converging as the sublayers grow (second order: halving the sublayer quarters the error).
    std::vector<double> errors;
    double exact = 0.0;
    {
        // The reference by a fine sublayering (2000 points in the layer by the same mixing law).
        auto fine = withStage(reh, HarvesterStage::Material, gradedSubstrate(400));
        auto s = harvesterSystem(fine);
        ASSERT_TRUE(s.ok()) << s.message();
        std::vector<mechanics::Ply> plies;
        for (const auto& l : s.value().resonator.layers)
            plies.push_back(mechanics::Ply::isotropic(l.name, l.thickness, l.youngsModulus, l.poissonRatio, l.density, 0.0, l.lossFactor));
        exact = mechanics::beamSection(plies).bendingStiffness;
    }
    double previous = -1.0;
    for (int n : {5, 10, 20, 40}) {
        auto d = withStage(reh, HarvesterStage::Material, gradedSubstrate(n));
        auto s = harvesterSystem(d);
        ASSERT_TRUE(s.ok()) << s.message();
        ASSERT_EQ(s.value().resonator.layers.size(), size_t(n + 1));
        // The transducer keeps its own layer, re-indexed after the sublayers.
        EXPECT_EQ(s.value().transducers[0].layer, n);
        double mass = 0.0;
        for (int i = 0; i < n; ++i)
            mass += s.value().resonator.layers[size_t(i)].density * s.value().resonator.layers[size_t(i)].thickness;
        // The mass per area: rho = 2700 + 5800 s^2 sampled at the sublayers' mid-depths (the exact volume average there), whose
        // sum is (2700 + 5800 (1/3 - 1 / (12 n^2))) t by hand, converging to the integral (2700 + 5800 / 3) t.
        const double t = reh.system.resonator.layers[0].thickness;
        const double midpoint = (2700.0 + 5800.0 * (1.0 / 3.0 - 1.0 / (12.0 * n * n))) * t;
        EXPECT_NEAR(mass, midpoint, 1e-9 * midpoint);
        std::vector<mechanics::Ply> plies;
        for (const auto& l : s.value().resonator.layers)
            plies.push_back(mechanics::Ply::isotropic(l.name, l.thickness, l.youngsModulus, l.poissonRatio, l.density, 0.0, l.lossFactor));
        const double error = std::abs(mechanics::beamSection(plies).bendingStiffness - exact) / exact;
        if (previous > 1e-9) {
            EXPECT_LT(error, 0.35 * previous) << n;
        }
        previous = error;
    }
    EXPECT_LT(previous, 1e-3);
    // The graded substrate is lighter and softer than brass: the cantilever resonates elsewhere, and the device says so.
    auto graded = withStage(reh, HarvesterStage::Material, gradedSubstrate(20));
    auto d = describeHarvester(graded);
    ASSERT_TRUE(d.ok()) << d.message();
    EXPECT_NE(d.value().resonator.model.shortCircuitHz, describeHarvester(reh).value().resonator.model.shortCircuitHz);
    // A transducer layer stays homogeneous; a graded layer states its loss factor.
    json onTransducer = gradedSubstrate(10);
    onTransducer[0]["layer"] = 1;
    onTransducer[1]["layer"] = 0;
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Material, onTransducer).ok());
    json noLoss = gradedSubstrate(10);
    noLoss[0]["parameters"].erase("lossFactor");
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Material, noLoss).ok());
}

TEST(HarvesterMaterials, ALatticeLayerIsHomogenizedByItsFamilysLawAndSaysSo)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    auto d = withStage(reh, HarvesterStage::Material, latticeSubstrate(0.3));
    auto s = harvesterSystem(d);
    ASSERT_TRUE(s.ok()) << s.message();
    // The octet truss: E*/Es = rho/9 along a cell edge (Deshpande, Fleck and Ashby), the density rho times the solid's.
    EXPECT_NEAR(s.value().resonator.layers[0].youngsModulus, 100e9 * 0.3 / 9.0, 1.0);
    EXPECT_NEAR(s.value().resonator.layers[0].density, 0.3 * 8500.0, 1e-9);
    auto arch = architectedLayer(reh.system.resonator.layers[0], d.architecture[0]);
    ASSERT_TRUE(arch.ok());
    EXPECT_EQ(arch.value().fidelity, HarvesterFidelity::Homogenized);
    bool scale = false;
    for (const auto& v : arch.value().validity)
        scale = scale || v.find("scale separation") != std::string::npos;
    EXPECT_TRUE(scale);
    // A family without a stiffness law, and cells as large as the layer, are refused.
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Material, latticeSubstrate(0.3, "tetrahedral")).ok());
    json coarse = latticeSubstrate(0.3);
    coarse[0]["parameters"]["cellSize"] = 0.2e-3;
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Material, coarse).ok());
    EXPECT_FALSE(withHarvesterStage(reh, HarvesterStage::Material, json::array({{{"layer", 0}, {"kind", "foam"}}})).ok());
}

TEST(HarvesterComparison, DesignsAreComparedUnderOneWaveWithTheSameOutputs)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const std::vector<HarvesterDesign> designs = {{"A", "REH-1, conventional", "conventional", reh},
                                                  {"B", "graded substrate", "architected", withStage(reh, HarvesterStage::Material, gradedSubstrate(20))},
                                                  {"C", "face closing a quarter-wave channel", "metamaterial-assisted", quarterWave()}};
    HarvesterComparisonOptions o;
    o.startHz = 120.0;
    o.endHz = 400.0;
    o.points = 281;
    o.bandwidthFraction = 0.5;
    o.interval = 10.0;
    auto c = compareHarvesterDesigns(designs, o);
    ASSERT_TRUE(c.ok()) << c.message();
    ASSERT_EQ(c.value().designs.size(), 3u);
    for (const auto& d : c.value().designs) {
        EXPECT_TRUE(d.verified) << d.id;
        EXPECT_GT(d.loadPower, 0.0);
        EXPECT_LE(d.captureEfficiency, 1.0);
        EXPECT_LE(d.overallEfficiency, d.captureEfficiency);
        EXPECT_GT(d.bandwidth, 0.0);
        EXPECT_GE(d.bandAboveThreshold, d.bandwidth - 1e-9);
        EXPECT_GT(d.mass, 0.0);
        EXPECT_GT(d.peakStress, 0.0);
        EXPECT_NEAR(d.usefulEnergy, 10.0 * d.loadPower, 1e-15);
        EXPECT_EQ(d.fidelity.size(), 9u);
        EXPECT_NE(d.bandwidthBasis.find("0.50 of the peak"), std::string::npos);
    }
    // The conventional design's mass by hand: the brass and PZT-5A layers, 30 mm x 10 mm.
    EXPECT_NEAR(c.value().designs[0].mass, (8500.0 + 7750.0) * 0.2e-3 * 0.03 * 0.01, 1e-12);
    // Another incident wave is refused.
    std::vector<HarvesterDesign> louder = designs;
    louder[1].device.system.source.amplitude *= 2.0;
    EXPECT_FALSE(compareHarvesterDesigns(louder, o).ok());
}

TEST(HarvesterComparison, TheGainsFactorsMultiplyToTheGainAndNameTheirStage)
{
    const HarvesterDevice reh = HarvesterDevice::reference();
    const std::vector<HarvesterDesign> designs = {{"A", "REH-1", "conventional", reh}, {"C", "quarter-wave", "metamaterial-assisted", quarterWave()},
                                                  {"F", "bare face", "other", bareFace()}};
    HarvesterComparisonOptions o;
    o.startHz = 120.0;
    o.endHz = 400.0;
    o.points = 281;
    auto c = compareHarvesterDesigns(designs, o);
    ASSERT_TRUE(c.ok()) << c.message();
    for (const auto& d : c.value().designs) {
        const double product = d.availabilityGain * d.collectionGain * d.couplingGain * d.conversionGain * d.deliveryGain;
        EXPECT_NEAR(product, d.overallGain, 1e-9 * d.overallGain) << d.id;
    }
    const auto& base = c.value().designs[0];
    EXPECT_EQ(base.overallGain, 1.0);
    EXPECT_EQ(base.attribution, "the baseline");
    // The quarter-wave channel gains by collection (it matches the aperture) and by coupling (no viscous neck); the same
    // cantilever and load: conversion and delivery do not change by 10 %, and they are not named.
    const auto& quarter = c.value().designs[1];
    EXPECT_GT(quarter.overallGain, 5.0);
    EXPECT_NE(quarter.attribution.find("collection"), std::string::npos);
    EXPECT_EQ(quarter.attribution.find("delivery"), std::string::npos);
    EXPECT_LT(std::abs(quarter.deliveryGain - 1.0), 0.1);
    // The bare face loses by collection: without a resonant collector its aperture absorbs a few per mille of the available power.
    const auto& face = c.value().designs[2];
    EXPECT_LT(face.overallGain, 0.2);
    EXPECT_LT(face.collectionGain, 0.2);
}
