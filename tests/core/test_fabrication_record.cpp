// Tests for the fabrication record and the stability after the field is removed (REQ-CHAT-20261130-016,
// Prompt 40 stage 6; RES-VMF-043, RES-VMF-045, RES-VMF-046; docs/physics/FABRICATION_RECORD.md).

#include "coupling/AcousticAssembly.h"
#include "coupling/FabricationRecord.h"
#include "coupling/FieldRemoval.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>

using namespace resonant;
using namespace resonant::coupling;

namespace {

// One bead carried by the levitator to its target, held, and released at once (the assembly test of stage 5).
AssemblySettings oneBead()
{
    AssemblySettings s;
    s.setup = airLevitatorSetup();
    s.particle = expandedPolystyreneBead(0.5e-3);
    s.material = expandedPolystyreneContact();
    s.fluid = airCarrier();
    s.target = objectTarget("one", {Vec3(-0.001, 0.0, 0.001)}, 0.5e-3);
    s.initialPositions = {Vec3(0.002, 0.001, -0.001)};
    s.reconfigured.reset();
    s.rampDownTime = 0.0;
    s.offTime = 0.03;
    s.framesPerSecond = 2000;
    return s;
}

std::vector<DynamicParticle> square(const SmallParticle& p, const ContactMaterial& m, double side, double z)
{
    std::vector<DynamicParticle> out;
    for (const Vec3& x : {Vec3(0, 0, z), Vec3(side, 0, z), Vec3(side, side, z), Vec3(0, side, z)})
        out.push_back(DynamicParticle{p, m, x, Vec3::Zero()});
    return out;
}

}  // namespace

TEST(FabricationRecord, AnAssemblyIsRecordedInTheFourPartsAndReadsBack)
{
    auto run = runAssembly(oneBead());
    ASSERT_TRUE(run) << run.message();
    const AssemblyRun& a = run.value();
    const FabricationRecord record = fabricationRecord(a);
    ASSERT_TRUE(record.validate()) << record.validate().message();
    // Feedstock: the particle and the carrier with the coupling properties of the acoustic field, each with its origin.
    EXPECT_EQ(record.feedstock.count, 1);
    for (const char* key : {"radius", "density", "compressibility", "f1", "f2", "carrier density", "carrier sound speed", "carrier viscosity"}) {
        const RecordValue* v = record.feedstock.value(key);
        ASSERT_NE(v, nullptr) << key;
        EXPECT_EQ(v->origin, EvidenceOrigin::Stated) << key;
        EXPECT_FALSE(v->source.empty()) << key;
    }
    const ContrastFactors cf = contrastFactors(a.settings.particle, a.settings.fluid);
    EXPECT_DOUBLE_EQ(record.feedstock.value("f1")->value, cf.f1);
    EXPECT_DOUBLE_EQ(record.feedstock.value("f2")->value, cf.f2);
    // Field program: the steps with their operations, models and energy, which add up to the control energy.
    std::vector<std::string> ops;
    for (const FieldProgramStep& step : record.program.steps) {
        ops.push_back(step.operation);
        EXPECT_FALSE(step.model.empty()) << step.name;
        EXPECT_FALSE(step.validity.empty()) << step.name;
    }
    const std::vector<std::string> expected = {"O2 positioning and spatial organization", "O1 transport",
                                               "O2 positioning and spatial organization", "field removal"};
    EXPECT_EQ(ops, expected);
    EXPECT_NEAR(record.program.energy(), a.metrics.controlEnergy, 1e-12 * a.metrics.controlEnergy);
    EXPECT_EQ(record.program.adapter, "coupling::runAssembly");
    // Consolidation: none modelled. Final structure: temporary, its stability the run's.
    EXPECT_EQ(record.consolidation.mechanism, "none modelled");
    EXPECT_EQ(record.structure.label, "temporary arrangement held by the field");
    EXPECT_EQ(record.structure.stability.time, a.metrics.stabilityTime);
    EXPECT_EQ(record.structure.stability.label, "temporary (held by the field)");
    EXPECT_EQ(record.structure.origin, EvidenceOrigin::Simulated);
    EXPECT_FALSE(record.structure.packingFraction.has_value());
    EXPECT_LT((record.structure.geometry[0] - a.settings.target.positions[0]).norm(), a.settings.target.tolerance);
    std::printf("record: %zu steps, energy %.4e J (control energy %.4e J); %s; stability: %s\n", record.program.steps.size(),
                record.program.energy(), a.metrics.controlEnergy, record.consolidation.statement.c_str(),
                record.structure.stability.statement.c_str());
    // Written and read back unchanged.
    auto back = FabricationRecord::fromJson(record.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), record.toJson());
    // The process state in materialstate: the arrangement reversible, nothing to commit.
    const materialstate::StateRecord state = processStateRecord(record);
    EXPECT_EQ(state.kind, "process");
    EXPECT_EQ(state.settings["variables"][0]["class"], "reversible");
    EXPECT_TRUE(state.committable.empty());
    auto stateBack = materialstate::StateRecord::fromJson(state.toJson());
    ASSERT_TRUE(stateBack) << stateBack.message();
    EXPECT_EQ(stateBack.value().toJson(), state.toJson());
}

TEST(FabricationRecord, NoConsolidationMechanismWithoutItsModel)
{
    auto none = consolidationFor("none");
    ASSERT_TRUE(none) << none.message();
    EXPECT_EQ(none.value().mechanism, "none modelled");
    for (const std::string& m : researchOnlyConsolidations()) {
        auto c = consolidationFor(m);
        EXPECT_FALSE(c) << m;
        EXPECT_NE(c.message().find("research-only"), std::string::npos) << c.message();
    }
    EXPECT_FALSE(consolidationFor("acoustic fusion"));
    // A record that claims what has no model is refused, written or read.
    auto run = runAssembly(oneBead());
    ASSERT_TRUE(run) << run.message();
    const FabricationRecord good = fabricationRecord(run.value());
    const auto refused = [&](auto change, const char* what) {
        FabricationRecord r = good;
        change(r);
        EXPECT_FALSE(r.validate()) << what;
        EXPECT_FALSE(FabricationRecord::fromJson(r.toJson())) << what;
        std::printf("%s: %s\n", what, r.validate().message().c_str());
    };
    refused([](FabricationRecord& r) { r.consolidation.mechanism = "sintering"; }, "a sintered record");
    refused([](FabricationRecord& r) { r.structure.label = "permanent lattice"; }, "a permanent label");
    refused([](FabricationRecord& r) { r.structure.label = "consolidated cube"; }, "a consolidated label");
    refused([](FabricationRecord& r) { r.structure.label = "arrangement"; }, "a temporary arrangement not labelled so");
    refused([](FabricationRecord& r) { r.program.steps.back().operation = "O9 polymerization and crosslinking"; }, "a curing step");
    refused([](FabricationRecord& r) { r.program.steps.back().operation = "levitation"; }, "an operation outside the frame");
    refused([](FabricationRecord& r) { r.program.steps.front().model.clear(); }, "a step without its model");
    nlohmann::json j = good.toJson();
    j["feedstock"]["particle"][0]["origin"] = "assumed";
    EXPECT_FALSE(FabricationRecord::fromJson(j));
    j = good.toJson();
    j["version"] = 2;
    EXPECT_FALSE(FabricationRecord::fromJson(j));
}

TEST(FieldRemoval, AnArrangementInAirFallsAsTheOneDimensionalFallAndKeepsItsShape)
{
    // Four expanded polystyrene beads at the corners of a 4 mm square, at rest when the field goes: they fall
    // together, so the arrangement leaves its place while its shape stays.
    RemovalDecaySettings s;
    s.particles = square(expandedPolystyreneBead(0.5e-3), expandedPolystyreneContact(), 4e-3, 0.0);
    s.tolerance = 0.5e-3;
    s.fluid = airCarrier();
    s.frames = 801;
    auto decay = fieldRemovalDecay(s);
    ASSERT_TRUE(decay) << decay.message();
    const RemovalDecay& d = decay.value();
    // The reference, independently: m_eff dv/dt = W - 6 pi mu a (1 + 0.15 Re^0.687) v from rest, over the tolerance.
    const SmallParticle p = expandedPolystyreneBead(0.5e-3);
    const CarrierFluid air = airCarrier();
    const double mf = air.medium.density * p.volume(), meff = p.mass() + 0.5 * mf, W = (p.mass() - mf) * 9.81;
    double z = 0.0, v = 0.0, t = 0.0;
    const double h = 1e-7;
    while (z < s.tolerance) {
        const auto acc = [&](double u) {
            const double re = 2.0 * air.medium.density * u * p.radius / air.dynamicViscosity;
            return (W - 6.0 * M_PI * air.dynamicViscosity * p.radius * (1.0 + 0.15 * std::pow(re, 0.687)) * u) / meff;
        };
        const double k1 = acc(v), k2 = acc(v + 0.5 * h * k1), k3 = acc(v + 0.5 * h * k2), k4 = acc(v + h * k3);
        z += h * (v + h / 6 * (k1 + k2 + k3));
        v += h / 6 * (k1 + 2 * k2 + 2 * k3 + k4);
        t += h;
    }
    const double frame = d.computedTime / (s.frames - 1);
    std::printf("air: %s; leaves after %.4f ms (frames every %.4f ms), the library's reference %.4f ms, the test's %.4f ms; shape "
                "deviation %.2e mm; terminal %.4f m/s against Stokes %.4f m/s; regime %s\n",
                d.mode.c_str(), d.time * 1e3, frame * 1e3, d.referenceTime * 1e3, t * 1e3, d.shapeDeviation * 1e3, d.terminalSpeed,
                d.settlingSpeed, d.regime.c_str());
    EXPECT_EQ(d.mode, "a fall in air");
    EXPECT_EQ(d.regime, "inertial");
    EXPECT_EQ(d.label, "temporary (held by the field)");
    EXPECT_NEAR(d.referenceTime, t, 1e-6);
    EXPECT_NEAR(d.time, t, frame + 1e-9);
    for (double ti : d.particleTimes)
        EXPECT_NEAR(ti, d.time, 1e-12);  // identical beads leave together
    EXPECT_LT(d.shapeDeviation, 1e-9);   // and keep their shape
    EXPECT_LT(d.terminalSpeed, d.settlingSpeed);  // the finite-Reynolds drag is larger than Stokes's
}

TEST(FieldRemoval, AnArrangementInWaterSedimentsAtItsSettlingSpeed)
{
    // Polystyrene spheres of 50 um radius in water (the frame's VME-1 feedstock): overdamped, they sediment at
    // the speed at which the drag balances the buoyant weight - Stokes's, corrected for Re ~ 0.03.
    const SmallParticle p = polystyreneParticle(50e-6);
    const CarrierFluid water = waterCarrier();
    RemovalDecaySettings s;
    s.particles = square(p, polystyreneContact(), 0.5e-3, 0.0);
    s.tolerance = 10e-6;
    s.fluid = water;
    auto decay = fieldRemovalDecay(s);
    ASSERT_TRUE(decay) << decay.message();
    const RemovalDecay& d = decay.value();
    const double stokes = 2.0 * (p.density - water.medium.density) * 9.81 * p.radius * p.radius / (9.0 * water.dynamicViscosity);
    const double re = 2.0 * water.medium.density * d.terminalSpeed * p.radius / water.dynamicViscosity;
    const double frame = d.computedTime / (s.frames - 1);
    std::printf("water: %s; Stokes %.4e m/s, terminal %.4e m/s (Re %.4f); leaves after %.3f ms (frames every %.3f ms), tolerance over the "
                "terminal speed %.3f ms; regime %s; %s\n",
                d.mode.c_str(), stokes, d.terminalSpeed, re, d.time * 1e3, frame * 1e3, s.tolerance / d.terminalSpeed * 1e3, d.regime.c_str(),
                d.statement.c_str());
    EXPECT_EQ(d.mode, "sedimentation in a liquid");
    EXPECT_EQ(d.regime, "overdamped");
    EXPECT_NEAR(d.settlingSpeed, stokes, 1e-12 * stokes);
    EXPECT_NEAR(d.terminalSpeed * (1.0 + 0.15 * std::pow(re, 0.687)), stokes, 1e-9 * stokes);
    EXPECT_NEAR(d.referenceTime, s.tolerance / d.terminalSpeed, 1e-9);
    EXPECT_NEAR(d.time, s.tolerance / d.terminalSpeed, frame + 1e-9);
    EXPECT_LT(d.shapeDeviation, 1e-9);
    EXPECT_EQ(d.label, "temporary (held by the field)");
    // With inertia the reference lags the overdamped one by about the response time (m + m_a) / (6 pi mu a).
    const double tau = (p.mass() + 0.5 * water.medium.density * p.volume()) / (6.0 * M_PI * water.dynamicViscosity * p.radius);
    const double inertial = oneDimensionalFallTime(p, water, 9.81, s.tolerance, 0.0, true);
    std::printf("water: with inertia %.4f ms, lag %.4f ms against the response time %.4f ms\n", inertial * 1e3,
                (inertial - s.tolerance / d.terminalSpeed) * 1e3, tau * 1e3);
    EXPECT_NEAR(inertial - s.tolerance / d.terminalSpeed, tau, 0.05 * tau);
}

TEST(FieldRemoval, OnAFloorTheArrangementStaysButIsNotBonded)
{
    // The same four beads resting on an acrylic floor: they stay for the computed time - and are still separate
    // particles, not a structure.
    RemovalDecaySettings s;
    const SmallParticle p = expandedPolystyreneBead(0.5e-3);
    s.particles = square(p, expandedPolystyreneContact(), 4e-3, p.radius);
    s.walls = {ContactWall{RigidPlane{"floor", Vec3::Zero(), Vec3::UnitZ()}, acrylicWall()}};
    s.tolerance = 0.5e-3;
    s.duration = 0.02;
    s.frames = 201;
    auto decay = fieldRemovalDecay(s);
    ASSERT_TRUE(decay) << decay.message();
    const RemovalDecay& d = decay.value();
    std::printf("floor: %s\n", d.statement.c_str());
    EXPECT_LT(d.time, 0.0);
    for (double ti : d.particleTimes)
        EXPECT_LT(ti, 0.0);
    EXPECT_EQ(d.label, "stable for the computed time after the field is off (not bonded: no consolidation is modelled)");
    EXPECT_NE(d.statement.find("not bonded"), std::string::npos);
    // Refusals.
    RemovalDecaySettings bad = s;
    bad.tolerance = 0.0;
    EXPECT_FALSE(fieldRemovalDecay(bad));
    bad = s;
    bad.targets = {Vec3::Zero()};
    EXPECT_FALSE(fieldRemovalDecay(bad));
    bad = s;
    bad.particles.clear();
    EXPECT_FALSE(fieldRemovalDecay(bad));
}
