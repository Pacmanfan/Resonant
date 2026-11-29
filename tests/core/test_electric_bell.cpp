// The Electric Bell (Prompt 30; REQ-CHAT-20261128-057..059; RES-BELL-001..008, ADR-000242): the
// system's definition, its validation, the reference configuration, its parameters, and the
// acoustic stage (the source's field on the face).

#include "acoustics/Medium.h"
#include "coupling/CouplingModels.h"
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

// --- the acoustic stage (REQ-CHAT-20261128-058, RES-BELL-004..006) --------------------

// The reference: 1 Pa at 1 m, half a metre away: 2 Pa at the face (97 dB), 4 Pa blocked by the
// baffle, on the displaced area 3/8 b L.
TEST(ElectricBell, TheReferenceSourceLoadsTheFaceAsCalculatedByHand)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto a = bellAcousticLoad(s);
    ASSERT_TRUE(a.ok()) << a.message();
    const auto& r = a.value();
    EXPECT_EQ(r.frequency, s.source.frequency);
    // The middle of the face is 0.5 m below the source: P = A / r.
    EXPECT_NEAR(std::abs(r.load.centrePressure), 2.0, 1e-12);
    EXPECT_NEAR(std::abs(r.load.blockedPressure), 4.0, 1e-12);
    EXPECT_NEAR(r.soundPressureLevel, 20 * std::log10(2.0 / std::sqrt(2.0) / 20e-6), 1e-9);  // 97.0 dB
    const double area = 0.375 * 0.03 * 0.01;
    EXPECT_NEAR(r.load.shapeArea, area, 1e-15);
    // Over 3 cm at half a metre the field is uniform to a part in a thousand; the integrated force
    // and the uniform-pressure force agree to that, and both are reported.
    EXPECT_LT(r.load.nonUniformity, 0.02);
    EXPECT_NEAR(std::abs(r.load.generalizedForce), 4.0 * area, 2e-3 * 4.0 * area);
    EXPECT_NEAR(std::abs(r.load.uniformGeneralizedForce), 4.0 * area, 1e-12);
    // The intensity |P|^2 / (2 rho c), and the source's power 2 pi A^2 / (rho c).
    EXPECT_NEAR(r.impedance, 1.204 * 343.2, 1e-9);
    EXPECT_NEAR(r.load.incidentIntensity, 4.0 / (2 * r.impedance), 1e-3 * r.load.incidentIntensity);
    EXPECT_NEAR(r.sourcePower, 2 * kPi / r.impedance, 1e-12);
    // The face is short against the wavelength: a simple source, rho c k^2 S^2 / (2 pi).
    ASSERT_TRUE(r.radiationKnown);
    const double k = 2 * kPi * s.source.frequency / 343.2;
    EXPECT_NEAR(r.radiation.resistance, r.impedance * k * k * area * area / (2 * kPi), 1e-18);
    EXPECT_LT(r.linearity, 1e-4);
    EXPECT_TRUE(r.warnings.empty());
    const json j = r.toJson();
    EXPECT_EQ(j["prescribedSource"], true);
    EXPECT_EQ(j["generalizedForce"]["unit"], "N");
    EXPECT_EQ(j["soundPressureLevel"]["reference"], "20 uPa rms");
}

TEST(ElectricBell, TheSourceModelMediumAndMountingChangeTheLoadAsTheyShould)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    const double base = std::abs(bellAcousticLoad(ref).value().load.generalizedForce);
    // A plane wave of the same amplitude at the face (2 Pa) loads it the same, to the monopole's curvature.
    ElectricBellSystem wave = ref;
    wave.source.model = "plane-wave";
    wave.source.amplitude = 2.0;
    wave.source.direction = Vec3(0, 0, -1);
    auto w = bellAcousticLoad(wave);
    ASSERT_TRUE(w.ok()) << w.message();
    EXPECT_NEAR(std::abs(w.value().load.generalizedForce), base, 2e-3 * base);
    EXPECT_EQ(w.value().sourcePower, 0.0);  // a plane wave has no finite power
    // A dipole pointing at the face: on its axis the far-field term A / r and a near-field term 1 / (k r) larger.
    ElectricBellSystem dipole = ref;
    dipole.source.model = "dipole";
    dipole.source.direction = Vec3(0, 0, -1);
    auto d = bellAcousticLoad(dipole);
    ASSERT_TRUE(d.ok());
    const double kr = 2 * kPi * ref.source.frequency / 343.2 * 0.5;
    EXPECT_NEAR(std::abs(d.value().load.centrePressure), 2.0 * std::sqrt(1 + 1 / (kr * kr)), 1e-9);
    EXPECT_NEAR(d.value().sourcePower, bellAcousticLoad(ref).value().sourcePower / 3, 1e-15);
    // A dipole whose axis lies along the baffle has the face in its silent plane.
    dipole.source.direction = Vec3(0, 1, 0);
    EXPECT_LT(std::abs(bellAcousticLoad(dipole).value().load.generalizedForce), 1e-3 * base);
    // Over a housing: half the blocked pressure.
    ElectricBellSystem housing = ref;
    housing.resonator.mounting = "housing";
    EXPECT_NEAR(std::abs(bellAcousticLoad(housing).value().load.generalizedForce), 0.5 * base, 1e-15);
    // In water the same pressure amplitude carries far less intensity (rho c is 3600 times larger).
    ElectricBellSystem water = ref;
    water.medium = BellMedium::water20C();
    auto wet = bellAcousticLoad(water);
    ASSERT_TRUE(wet.ok());
    EXPECT_NEAR(wet.value().impedance, 998.0 * 1482.0, 1e-6);
    EXPECT_NEAR(wet.value().load.incidentIntensity / bellAcousticLoad(ref).value().load.incidentIntensity, 1.204 * 343.2 / (998.0 * 1482.0), 1e-3);
    EXPECT_NEAR(std::abs(wet.value().load.centrePressure), 2.0, 1e-12);
    // Attenuation: e^{-alpha r} over the half metre.
    ElectricBellSystem lossy = ref;
    lossy.medium.attenuation = 0.5;
    EXPECT_NEAR(std::abs(bellAcousticLoad(lossy).value().load.centrePressure), 2.0 * std::exp(-0.25), 1e-12);
    // The medium of the acoustic module converts with a stated ambient pressure.
    const BellMedium warm = BellMedium::fromAcoustic(acoustics::airAtTemperature(313.15), 90000.0);
    EXPECT_NEAR(warm.soundSpeed, std::sqrt(1.4 * 287.05 * 313.15), 1e-6);
    EXPECT_EQ(warm.ambientPressure, 90000.0);
    EXPECT_TRUE(warm.validate().ok());
    // A very loud source: the linear model is still evaluated, and says that it is doubtful.
    ElectricBellSystem loud = ref;
    loud.source.amplitude = 2000.0;
    auto l = bellAcousticLoad(loud);
    ASSERT_TRUE(l.ok());
    ASSERT_FALSE(l.value().warnings.empty());
    EXPECT_NE(l.value().warnings[0].find("linear acoustics"), std::string::npos);
    // At 20 kHz the face is long against the wavelength: the force is still integrated, the
    // radiation resistance is not known, and the pressure is far from uniform.
    auto high = bellAcousticLoad(ref, 20000.0);
    ASSERT_TRUE(high.ok());
    EXPECT_FALSE(high.value().radiationKnown);
    EXPECT_FALSE(high.value().warnings.empty());
    // The pieces handed to the acoustic and coupling modules.
    EXPECT_EQ(bellExcitation(dipole).model, acoustics::Excitation::Model::Dipole);
    EXPECT_EQ(bellFace(housing).mounting, "housing");
    EXPECT_EQ(bellMedium(water).density, 998.0);
    EXPECT_NEAR(bellStaticShape(1.0), 1.0, 1e-15);
}

// The coupling is no longer planned: the catalog lists it as implemented outside the engine,
// with its reference tests, and the engine still refuses a system that asks it to run it.
TEST(ElectricBell, ThePressureLoadCouplingIsInTheCatalogAsImplementedOutsideTheEngine)
{
    bool found = false;
    for (const auto& m : couplingModels())
        if (m.id == "acoustic.pressure-to-structure") {
            found = true;
            EXPECT_EQ(m.status, "external");
            EXPECT_NE(m.validation.find("AcousticLoading"), std::string::npos);
            EXPECT_NE(m.limitations.find("added mass"), std::string::npos);
        }
    EXPECT_TRUE(found);
}

// --- the resonator's modes (REQ-CHAT-20261128-059, RES-BELL-007, -008) ----------------------

TEST(ElectricBell, TheResonatorsModesFollowFromTheDefinition)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    const BellDescription d = describeBell(ref).value();
    auto modal = bellModalModel(ref, 3);
    ASSERT_TRUE(modal.ok()) << modal.message();
    // The first mode is the exact beam frequency; the lumped estimate is 1.5 % above it.
    EXPECT_NEAR(modal.value().shortCircuitHz[0], d.model.eulerBernoulliHz, 1e-6 * d.model.eulerBernoulliHz);
    EXPECT_NEAR(d.model.shortCircuitHz / modal.value().shortCircuitHz[0], 1.0147, 5e-4);
    EXPECT_NEAR(modal.value().shortCircuitHz[1] / modal.value().shortCircuitHz[0], 6.2669, 1e-3);
    EXPECT_EQ(modal.value().capacitance, d.model.capacitance);
    // The mounting's compliance: a soft support lowers the modes; the definition carries it by path.
    auto soft = withBellParameter(ref, "resonator.rootStiffness", 2.0);  // N m/rad, about 4 EI / L here
    ASSERT_TRUE(soft.ok()) << soft.message();
    auto softModal = bellModalModel(soft.value(), 3);
    ASSERT_TRUE(softModal.ok());
    EXPECT_LT(softModal.value().shortCircuitHz[0], 0.9 * modal.value().shortCircuitHz[0]);
    EXPECT_GT(softModal.value().shortCircuitHz[0], 0.5 * modal.value().shortCircuitHz[0]);
    // A very stiff support approaches the clamp.
    auto stiff = bellModalModel(withBellParameter(ref, "resonator.rootStiffness", 1e6).value(), 1);
    ASSERT_TRUE(stiff.ok());
    EXPECT_NEAR(stiff.value().shortCircuitHz[0], modal.value().shortCircuitHz[0], 1e-4 * modal.value().shortCircuitHz[0]);
    // The lumped description says that it ignores the compliance.
    const BellDescription softDescription = describeBell(soft.value()).value();
    EXPECT_EQ(softDescription.model.shortCircuitHz, d.model.shortCircuitHz);
    bool said = false;
    for (const auto& a : softDescription.assumptions)
        said = said || a.find("rigidly clamped root") != std::string::npos;
    EXPECT_TRUE(said);
    EXPECT_FALSE(withBellParameter(ref, "resonator.rootStiffness", -1.0).ok());
    // A tip mass lowers the first mode; the JSON form keeps the support.
    auto tipped = bellModalModel(withBellParameter(ref, "resonator.tipMass", 1e-3).value(), 1);
    ASSERT_TRUE(tipped.ok());
    EXPECT_LT(tipped.value().shortCircuitHz[0], 0.7 * modal.value().shortCircuitHz[0]);
    EXPECT_EQ(ElectricBellSystem::fromJson(soft.value().toJson()).value().resonator.rootStiffness, 2.0);
}

// --- the load circuit (REQ-CHAT-20261128-061, RES-BELL-010) -----------------------------------

// The circuit of the definition is the conversion module's load, kind by kind; for the reference
// the transducer's short-circuit current I = j omega theta x into the matched resistor gives the
// voltage I R / (1 + j): the circuit alone, before any coupled solution.
TEST(ElectricBell, TheDefinitionsCircuitIsTheLoadNetwork)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    for (const char* kind : {"open", "short", "resistive", "capacitive", "resistive-capacitive", "rectifier-storage"}) {
        s.circuit.kind = kind;
        s.circuit.capacitance = 10e-9;
        s.circuit.storageCapacitance = 1e-6;
        s.circuit.diodeDrop = 0.3;
        const conversion::LoadCircuit c = bellCircuit(s);
        EXPECT_EQ(std::string(conversion::toString(c.kind)), kind);
        EXPECT_TRUE(c.validate().ok()) << kind;
        EXPECT_EQ(c.resistance, s.circuit.resistance);
        EXPECT_EQ(c.linear(), std::string(kind) != "rectifier-storage");
    }
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    const BellDescription d = describeBell(ref).value();
    const double w = 2 * kPi * ref.source.frequency;
    const std::complex<double> current(0.0, w * d.model.theta * 1e-6);  // 1 um of tip deflection
    const std::complex<double> voltage = conversion::loadVoltage(bellCircuit(ref), w, d.model.capacitance, current);
    const std::complex<double> expected = current / (std::complex<double>(0.0, w * d.model.capacitance) + 1.0 / ref.circuit.resistance);
    EXPECT_NEAR(std::abs(voltage - expected), 0.0, 1e-12 * std::abs(expected));
    // The reference's load is matched: omega R C is one to two figures, so |V| is the open-circuit voltage over sqrt 2.
    const double open = std::abs(conversion::loadVoltage(conversion::LoadCircuit{conversion::LoadCircuit::Kind::Open}, w, d.model.capacitance, current));
    EXPECT_NEAR(std::abs(voltage) / open, 1 / std::sqrt(2.0), 0.02);
}
