// The Electric Bell (Prompt 30; REQ-CHAT-20261128-057, RES-BELL-001..003, ADR-000242): the
// system's definition, its validation, the reference configuration and its parameters.

#include "coupling/ElectricBell.h"
#include "mechanics/Laminate.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <set>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

}  // namespace

TEST(ElectricBell, TheReferenceSystemIsValidAndSurvivesItsJsonForm)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    // The nine parts the request lists: source, propagation region, resonator, mounting,
    // transducer, electrodes, connection, load, optional storage.
    const json j = s.toJson();
    for (const char* key : {"source", "medium", "resonator", "transducers", "connection", "circuit"})
        EXPECT_TRUE(j.contains(key)) << key;
    EXPECT_TRUE(j["resonator"].contains("mounting"));
    EXPECT_TRUE(j["transducers"][0].contains("electrodeStart"));
    EXPECT_TRUE(j["circuit"].contains("storageCapacitance"));
    EXPECT_EQ(j["source"]["prescribed"], true);
    auto back = ElectricBellSystem::fromJson(j);
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value().toJson(), j);
    // Text and back: every number survives.
    auto reparsed = ElectricBellSystem::fromJson(json::parse(j.dump()));
    ASSERT_TRUE(reparsed.ok());
    EXPECT_EQ(reparsed.value().toJson(), j);
}

// The reference frequencies against the Euler-Bernoulli closed form, computed here from the
// layers: the transformed section's EI about its neutral axis and
// f_1 = (1.875104)^2 / (2 pi L^2) sqrt(EI / m').
TEST(ElectricBell, TheReferenceResonatorMatchesTheBeamClosedForm)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto d = describeBell(s);
    ASSERT_TRUE(d.ok()) << d.message();
    const auto& L = s.resonator.layers;
    const double b = s.resonator.width, len = s.resonator.length;
    double ea = 0.0, eaz = 0.0, z = 0.0, mPerLength = 0.0;
    for (const auto& l : L) {
        ea += l.youngsModulus * l.thickness;
        eaz += l.youngsModulus * l.thickness * (z + l.thickness / 2);
        mPerLength += l.density * l.thickness * b;
        z += l.thickness;
    }
    const double zn = eaz / ea;
    double ei = 0.0;
    z = 0.0;
    for (const auto& l : L) {
        const double c = z + l.thickness / 2 - zn;
        ei += l.youngsModulus * b * (std::pow(l.thickness, 3) / 12 + l.thickness * c * c);
        z += l.thickness;
    }
    const double f1 = 1.875104 * 1.875104 / (2 * kPi * len * len) * std::sqrt(ei / mPerLength);
    EXPECT_NEAR(d.value().model.eulerBernoulliHz, f1, 1e-4 * f1);
    // The single-mode Rayleigh estimate lies above the exact value, by less than 2 %.
    EXPECT_GT(d.value().model.shortCircuitHz, f1);
    EXPECT_LT(d.value().model.shortCircuitHz, 1.02 * f1);
    // Open circuit stiffens: f_oc = f_sc sqrt(1 + k^2).
    EXPECT_NEAR(d.value().model.openCircuitHz, d.value().model.shortCircuitHz * std::sqrt(1 + d.value().model.couplingSquared), 1e-9 * f1);
    EXPECT_GT(d.value().model.couplingSquared, 0.0);
    // The mass and the areas from the dimensions.
    EXPECT_NEAR(d.value().mass, mPerLength * len, 1e-12);
    EXPECT_NEAR(d.value().faceArea, b * len, 1e-15);
    EXPECT_NEAR(d.value().electrodeArea, b * len, 1e-15);
    // The reference drive sits at the short-circuit resonance and the load is matched (two figures).
    EXPECT_NEAR(s.source.frequency, d.value().model.shortCircuitHz, 0.5);
    EXPECT_NEAR(s.circuit.resistance, d.value().matchedResistance, 0.05 * d.value().matchedResistance);
    EXPECT_NEAR(d.value().matchedResistance, 1 / (2 * kPi * d.value().model.shortCircuitHz * d.value().model.capacitance), 1e-6);
    // The acoustic geometry: half a metre, a face much shorter than the wavelength.
    EXPECT_NEAR(d.value().distance, 0.5, 1e-12);
    EXPECT_NEAR(d.value().wavelength, s.medium.soundSpeed / s.source.frequency, 1e-12);
    EXPECT_LT(d.value().compactness, 1.0);
    EXPECT_EQ(d.value().blockedPressureFactor, 2.0);
    // The label: reduced-order, and it says what it does not solve.
    EXPECT_EQ(d.value().fidelity, BellFidelity::ReducedOrder);
    EXPECT_NE(std::string(fidelityStatement(d.value().fidelity)).find("no field is solved in space"), std::string::npos);
    EXPECT_FALSE(d.value().outsideBoundary.empty());
    EXPECT_EQ(d.value().toJson()["resonator"]["shortCircuitFrequency"]["unit"], "Hz");
}

TEST(ElectricBell, TheFidelityLabelsAreDistinctAndOnlyTheLastClaimsEverything)
{
    std::set<std::string> labels;
    for (auto f : {BellFidelity::ReducedOrder, BellFidelity::Modal, BellFidelity::SpatiallyResolved, BellFidelity::FullyCoupledSpatial}) {
        labels.insert(std::string(toString(f)));
        EXPECT_FALSE(fidelityStatement(f).empty());
    }
    EXPECT_EQ(labels.size(), 4u);
    // The three lower labels each state what is not solved.
    for (auto f : {BellFidelity::ReducedOrder, BellFidelity::Modal, BellFidelity::SpatiallyResolved})
        EXPECT_NE(std::string(fidelityStatement(f)).find("no"), std::string::npos) << toString(f);
    EXPECT_NE(std::string(fidelityStatement(BellFidelity::ReducedOrder)).find("no field"), std::string::npos);
}

TEST(ElectricBell, ParametersAreReadAndChangedByPath)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const auto params = bellParameters(s);
    std::set<std::string> groups, paths;
    for (const auto& p : params) {
        groups.insert(p.group);
        EXPECT_TRUE(paths.insert(p.path).second) << p.path;
        auto v = bellParameter(s, p.path);
        ASSERT_TRUE(v.ok()) << p.path;
        EXPECT_EQ(v.value(), p.value);
    }
    EXPECT_EQ(groups, (std::set<std::string>{"acoustic", "mechanical", "piezoelectric", "electrical"}));
    for (const char* needed : {"source.frequency", "source.amplitude", "source.position.2", "medium.density", "medium.soundSpeed", "resonator.length",
                               "resonator.layers.0.thickness", "resonator.layers.1.youngsModulus", "resonator.dampingRatio", "transducers.0.d31",
                               "transducers.0.electrodeEnd", "transducers.0.poling", "circuit.resistance", "circuit.capacitance",
                               "circuit.storageCapacitance"})
        EXPECT_TRUE(paths.count(needed)) << needed;

    // A longer beam rings lower, as L^-2; the original is untouched.
    auto longer = withBellParameter(s, "resonator.length", 0.060);
    ASSERT_TRUE(longer.ok()) << longer.message();
    EXPECT_EQ(s.resonator.length, 0.030);
    // (the source stays where it was: half a metre away is still farther than the beam is long)
    const double f0 = describeBell(s).value().model.shortCircuitHz, f1 = describeBell(longer.value()).value().model.shortCircuitHz;
    EXPECT_NEAR(f1 / f0, 0.25, 1e-9);
    // A thicker substrate stiffens it.
    auto thicker = withBellParameter(s, "resonator.layers.0.thickness", 0.4e-3);
    ASSERT_TRUE(thicker.ok());
    EXPECT_GT(describeBell(thicker.value()).value().model.shortCircuitHz, f0);
    // Half the electrode: half the area, and a different coupling.
    auto half = withBellParameter(s, "transducers.0.electrodeEnd", 0.5);
    ASSERT_TRUE(half.ok());
    EXPECT_NEAR(describeBell(half.value()).value().electrodeArea, 0.5 * describeBell(s).value().electrodeArea, 1e-15);
    EXPECT_NEAR(describeBell(half.value()).value().model.capacitance, 0.5 * describeBell(s).value().model.capacitance, 1e-18);
    // Reversed poling reverses the coupling's sign.
    auto reversed = withBellParameter(s, "transducers.0.poling", -1);
    ASSERT_TRUE(reversed.ok()) << reversed.message();
    EXPECT_NEAR(describeBell(reversed.value()).value().model.theta, -describeBell(s).value().model.theta, 1e-15);
    // Another fluid: the wavelength follows.
    auto helium = withBellParameter(s, "medium.soundSpeed", 1007.0);
    ASSERT_TRUE(helium.ok());
    EXPECT_NEAR(describeBell(helium.value()).value().wavelength, 1007.0 / s.source.frequency, 1e-12);

    // Refused: unknown paths, values below their bounds, and changes that leave an invalid system.
    EXPECT_FALSE(withBellParameter(s, "resonator.colour", 1.0).ok());
    EXPECT_FALSE(withBellParameter(s, "resonator.layers.7.thickness", 1e-3).ok());
    EXPECT_FALSE(withBellParameter(s, "resonator.length", 0.0).ok());
    EXPECT_FALSE(withBellParameter(s, "medium.density", -1.0).ok());
    EXPECT_FALSE(withBellParameter(s, "transducers.0.poling", 0.0).ok());
    EXPECT_FALSE(withBellParameter(s, "transducers.0.electrodeEnd", 1.5).ok());
    EXPECT_FALSE(withBellParameter(s, "source.frequency", std::nan("")).ok());
    EXPECT_FALSE(withBellParameter(s, "source.position.2", -0.5).ok());  // behind the shielded face
    EXPECT_FALSE(bellParameter(s, "id").ok());
}

TEST(ElectricBell, WhatTheModelsCannotRepresentIsRefused)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    auto refused = [&](auto change, const char* word) {
        ElectricBellSystem s = ref;
        change(s);
        const Status v = s.validate();
        EXPECT_FALSE(v.ok()) << word;
        EXPECT_NE(v.message().find(word), std::string::npos) << v.message();
        // The JSON form refuses the same system.
        EXPECT_FALSE(ElectricBellSystem::fromJson(s.toJson()).ok()) << word;
    };
    refused([](auto& s) { s.source.model = "quadrupole"; }, "monopole, dipole or plane-wave");
    refused([](auto& s) { s.source.waveform = "noise"; }, "harmonic, tone-burst or sweep");
    refused([](auto& s) { s.source.frequency = 0.0; }, "positive frequency");
    refused([](auto& s) { s.source.duration = 0.1; }, "steady");
    refused([](auto& s) { s.source.waveform = "tone-burst"; }, "duration");
    refused([](auto& s) { s.source.waveform = "sweep"; s.source.duration = 1.0; }, "end frequency");
    refused([](auto& s) { s.source.position = Vec3(0.015, 0, 0.01); }, "closer");
    refused([](auto& s) { s.source.position = Vec3(0.015, 0, -0.5); }, "in front");
    refused([](auto& s) { s.source.model = "plane-wave"; s.source.direction = Vec3(0, 0, 1); }, "towards");
    refused([](auto& s) { s.medium.soundSpeed = 0.0; }, "speed of sound");
    refused([](auto& s) { s.medium.ambientPressure = 0.0; }, "ambient pressure");
    refused([](auto& s) { s.resonator.kind = "bell-shell"; }, "cantilever");
    refused([](auto& s) { s.resonator.mounting = "free"; }, "no net");
    refused([](auto& s) { s.resonator.layers[0].poissonRatio = 0.5; }, "Poisson");
    refused([](auto& s) { s.resonator.layers[0].thickness = 5e-3; }, "thicker");
    refused([](auto& s) { s.resonator.normal = Vec3(1, 0, 1); }, "perpendicular");
    refused([](auto& s) { s.transducers.clear(); }, "no piezoelectric transducer");
    refused([](auto& s) { s.transducers[0].layer = 5; }, "does not have");
    refused([](auto& s) { s.transducers[0].d31 = 0.0; }, "d31");
    refused([](auto& s) { s.connection = "series"; }, "single");
    refused([](auto& s) { s.circuit.kind = "inductive"; }, "open, short");
    refused([](auto& s) { s.circuit.resistance = 0.0; }, "positive resistance");
    refused([](auto& s) { s.circuit.kind = "resistive-capacitive"; }, "positive capacitance");
    refused([](auto& s) { s.circuit.kind = "rectifier-storage"; }, "storage capacitance");

    // A source whose dynamics would be modelled is not available, and says so.
    json j = ref.toJson();
    j["source"]["prescribed"] = false;
    auto modelled = ElectricBellSystem::fromJson(j);
    ASSERT_FALSE(modelled.ok());
    EXPECT_NE(modelled.message().find("prescribed"), std::string::npos);
    // Malformed input is an error, never a default.
    j = ref.toJson();
    j["source"]["position"] = json::array({1.0, 2.0});
    EXPECT_FALSE(ElectricBellSystem::fromJson(j).ok());
    j = ref.toJson();
    j["resonator"]["length"] = "long";
    EXPECT_FALSE(ElectricBellSystem::fromJson(j).ok());
    EXPECT_FALSE(ElectricBellSystem::fromJson(json::array()).ok());
    j = ref.toJson();
    j["format"] = "resonant.project";
    EXPECT_FALSE(ElectricBellSystem::fromJson(j).ok());

    // The other circuits and sources the definition admits.
    for (const char* kind : {"open", "short", "capacitive", "resistive-capacitive", "rectifier-storage"}) {
        ElectricBellSystem s = ref;
        s.circuit.kind = kind;
        s.circuit.capacitance = 10e-9;
        s.circuit.storageCapacitance = 1e-6;
        s.circuit.diodeDrop = 0.3;
        EXPECT_TRUE(s.validate().ok()) << kind << ": " << s.validate().message();
    }
    ElectricBellSystem burst = ref;
    burst.source.waveform = "tone-burst";
    burst.source.duration = 0.05;
    EXPECT_TRUE(burst.validate().ok());
    ElectricBellSystem sweep = ref;
    sweep.source.waveform = "sweep";
    sweep.source.duration = 2.0;
    sweep.source.endFrequency = 2 * sweep.source.frequency;
    EXPECT_TRUE(sweep.validate().ok());
    ElectricBellSystem wave = ref;
    wave.source.model = "plane-wave";
    EXPECT_TRUE(wave.validate().ok()) << wave.validate().message();
    EXPECT_EQ(describeBell(wave).value().distance, 0.0);
    ElectricBellSystem housing = ref;
    housing.resonator.mounting = "housing";
    EXPECT_EQ(describeBell(housing).value().blockedPressureFactor, 1.0);
}
