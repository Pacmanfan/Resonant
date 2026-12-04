// The numerical integrity of physical computation (Prompt 37 section 21, REQ-CHAT-20261128-168,
// RES-PHC-069, RES-PHC-071): every check states what it computed, its limit and its status; the time
// integration converges at the fourth order and agrees with the phasor solution; a grid too coarse for
// a resonance, a lumped acoustic model beyond its size, an FDTD grid with too few cells and an unstable
// coupling are reported as failed; checks that do not apply say why; a programmed configuration is
// resolved through its materials and its quasi-static strips are checked against their resonance; the
// record's claims (computed, not measured; linear; omitted effects) are stated with one fidelity label.
#include "ProgrammableComputingFixture.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingIntegrity.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::computing;
using namespace resonant::coupling;
using namespace programmable_computing_test;
using nlohmann::json;

namespace {

PhysicalComputingDesign example(const json& j = exampleDesignJson())
{
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

const json& checkOf(const json& r, const std::string& id)
{
    for (const auto& c : r["checks"])
        if (c["id"] == id)
            return c;
    static const json none;
    ADD_FAILURE() << "no check " << id;
    return none;
}

const json& claimOf(const json& r, const std::string& id)
{
    for (const auto& c : r["claims"])
        if (c["id"] == id)
            return c;
    static const json none;
    ADD_FAILURE() << "no claim " << id;
    return none;
}

}  // namespace

TEST(ComputingIntegrity, ALumpedNetworkConvergesConservesItsEnergyAndAgreesWithItsPhasor)
{
    const auto d = example();
    IntegrityOptions o;
    o.frequencyHz = 110.0;
    for (double f = 50.0; f <= 200.0; f += 0.25)
        o.frequenciesHz.push_back(f);
    auto r = checkNumericalIntegrity(d, "coupled", o);
    ASSERT_TRUE(r) << r.message();
    const json& j = r.value();
    ASSERT_EQ(j["checks"].size(), integrityCheckIds().size());
    for (size_t i = 0; i < integrityCheckIds().size(); ++i)
        EXPECT_EQ(j["checks"][i]["id"], integrityCheckIds()[i]);
    // Fourth-order Runge-Kutta at 1/200 of the shortest period: the step halved changes the amplitude by
    // less than a millionth, and the steady tone is the phasor of the same network.
    EXPECT_EQ(checkOf(j, "solver-convergence")["status"], "verified") << checkOf(j, "solver-convergence").dump();
    EXPECT_LT(checkOf(j, "solver-convergence")["value"].get<double>(), 1e-6);
    EXPECT_EQ(checkOf(j, "phase-accuracy")["status"], "verified") << checkOf(j, "phase-accuracy").dump();
    EXPECT_EQ(checkOf(j, "time-step-stability")["status"], "verified");
    EXPECT_NEAR(checkOf(j, "time-step-stability")["value"].get<double>(), 2.0 * std::numbers::pi / 200.0 / 2.785, 0.01);
    EXPECT_EQ(checkOf(j, "energy-conservation")["status"], "verified") << checkOf(j, "energy-conservation").dump();
    EXPECT_EQ(checkOf(j, "coupling-stability")["status"], "verified");
    // The settling of the slowest mode: decay c / 2m = 2.5 per second for both resonators (c = 0.5, m = 0.1).
    EXPECT_EQ(checkOf(j, "transient-settling")["status"], "verified");
    EXPECT_NEAR(checkOf(j, "transient-settling")["value"].get<double>(), std::log(1e6) / 2.5, 0.05);
    // 0.25 Hz steps against a half-power bandwidth decay / pi = 0.8 Hz: 3.2 points per bandwidth.
    EXPECT_EQ(checkOf(j, "frequency-resolution")["status"], "verified");
    EXPECT_NEAR(checkOf(j, "frequency-resolution")["value"].get<double>(), 2.5 / std::numbers::pi / 0.25, 0.05);
    // The readout samples at 8 kHz: far above the modes.
    EXPECT_EQ(checkOf(j, "sampling-aliasing")["status"], "verified");
    // What does not apply says so: no boundary, no mesh, no dispersion, no material state.
    for (const char* id : {"boundary-condition", "mesh-discretization", "numerical-dispersion", "material-state-validity"})
        EXPECT_EQ(checkOf(j, id)["status"], "not-applicable") << id;
    // The claims and the one label.
    EXPECT_EQ(claimOf(j, "computed-not-measured")["status"], "verified");
    EXPECT_EQ(claimOf(j, "omitted-effects-disclosed")["status"], "verified");
    EXPECT_EQ(claimOf(j, "record-valid")["status"], "verified");
    EXPECT_EQ(j["fidelity"], fidelityLabel(computationRecordFromJson(j["record"]).value()));
    EXPECT_NE(j["fidelity"].get<std::string>().find("reduced-order"), std::string::npos);
}

TEST(ComputingIntegrity, WhatTheModelCannotResolveIsReportedAsFailed)
{
    // A grid of 5 Hz steps cannot resolve 0.8 Hz wide resonances.
    const auto d = example();
    IntegrityOptions coarse;
    coarse.frequencyHz = 110.0;
    for (double f = 50.0; f <= 200.0; f += 5.0)
        coarse.frequenciesHz.push_back(f);
    auto r = checkNumericalIntegrity(d, "coupled", coarse);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(checkOf(r.value(), "frequency-resolution")["status"], "failed");
    // A sample rate below twice the modes aliases.
    IntegrityOptions slow;
    slow.frequencyHz = 110.0;
    slow.sampleRateHz = 150.0;
    r = checkNumericalIntegrity(d, "coupled", slow);
    ASSERT_TRUE(r);
    EXPECT_EQ(checkOf(r.value(), "sampling-aliasing")["status"], "failed");
    // A negative coupling stiffness (no stable rest position) is refused before any model exists.
    json j = exampleDesignJson();
    j["configurations"].push_back({{"id", "unstable"}, {"device", "mech-pair"}, {"couplingParameters", {{"k12", {{"stiffness", -1.0e5}}}}}});
    EXPECT_FALSE(designFromJson(j) && checkNumericalIntegrity(designFromJson(j).value(), "unstable", slow));
    // An undamped network never settles: no steady tone, and it says why.
    j = exampleDesignJson();
    j["configurations"].push_back({{"id", "lossless"}, {"device", "mech-pair"}, {"nodeParameters", {{"r1", {{"damping", 0.0}}}, {"r2", {{"damping", 0.0}}}}}});
    auto lossless = checkNumericalIntegrity(example(j), "lossless", slow);
    ASSERT_TRUE(lossless) << lossless.message();
    EXPECT_EQ(checkOf(lossless.value(), "transient-settling")["status"], "failed");
    EXPECT_NE(checkOf(lossless.value(), "phase-accuracy")["statement"].get<std::string>().find("never settles"), std::string::npos);
}

TEST(ComputingIntegrity, TheLumpedAcousticNetworkIsCheckedAgainstItsSize)
{
    const auto d = example();
    IntegrityOptions o;
    o.frequencyHz = 200.0;
    auto r = checkNumericalIntegrity(d, "acoustic", o);
    ASSERT_TRUE(r) << r.message();
    const json& b = checkOf(r.value(), "boundary-condition");
    EXPECT_EQ(b["status"], "verified") << b.dump();
    EXPECT_LT(b["value"].get<double>(), 0.5);
    // At 5 kHz the necks and cavities are no longer small against the wavelength.
    o.frequencyHz = 5000.0;
    r = checkNumericalIntegrity(d, "acoustic", o);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(checkOf(r.value(), "boundary-condition")["status"], "failed");
}

TEST(ComputingIntegrity, TheFreeFieldStatesItsAssumptionAndTheFdtdGridIsCheckedForResolutionAndDispersion)
{
    json j = exampleDesignJson();
    j["devices"].push_back(
        {{"id", "field"},
         {"backend", "acoustic.free-field"},
         {"network",
          {{"nodes", json::array({{{"id", "s1"}, {"kind", "source-point"}, {"parameters", {{"position", {-0.3, 0.0, 0.0}}}}},
                                  {{"id", "mid"}, {"kind", "field-point"}, {"parameters", {{"position", {0.0, 1.0, 0.0}}}}}})},
           {"couplings", json::array({{{"id", "p1"}, {"kind", "acoustic-path"}, {"from", "s1"}, {"to", "mid"}}})},
           {"inputs", json::array({{{"id", "q1"}, {"node", "s1"}, {"quantity", "volume-velocity"}}})},
           {"outputs", json::array({{{"id", "pm"}, {"node", "mid"}, {"quantity", "pressure"}}})}}},
         {"encodings", json::array({{{"kind", "amplitude"}, {"channels", {"q1"}}}})}});
    j["configurations"].push_back({{"id", "field-c"}, {"device", "field"}});
    const auto d = example(j);
    IntegrityOptions o;
    o.frequencyHz = 1000.0;
    auto r = checkNumericalIntegrity(d, "field-c", o);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(checkOf(r.value(), "boundary-condition")["status"], "assumed");
    for (const char* id : {"solver-convergence", "mesh-discretization", "numerical-dispersion", "coupling-stability", "transient-settling", "energy-conservation"})
        EXPECT_EQ(checkOf(r.value(), id)["status"], "not-applicable") << id;
    // The same device on the FDTD grid: 14 cells per wavelength keep the Yee scheme's axial phase error
    // below 1 % (about (k dx)^2 (1 - S^2) / 24); 6 cells do not.
    o.model.backend = "acoustic.fdtd";
    o.model.fdtdPointsPerWavelength = 14.0;
    r = checkNumericalIntegrity(d, "field-c", o);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(checkOf(r.value(), "mesh-discretization")["status"], "verified");
    EXPECT_EQ(checkOf(r.value(), "numerical-dispersion")["status"], "verified") << checkOf(r.value(), "numerical-dispersion").dump();
    const double kdx = 2.0 * std::numbers::pi / 14.0, s2 = 0.95 * 0.95 / 3.0;
    EXPECT_NEAR(checkOf(r.value(), "numerical-dispersion")["value"].get<double>(), kdx * kdx * (1.0 - s2) / 24.0, 1e-3);
    o.model.fdtdPointsPerWavelength = 6.0;
    r = checkNumericalIntegrity(d, "field-c", o);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(checkOf(r.value(), "mesh-discretization")["status"], "failed");
    EXPECT_EQ(checkOf(r.value(), "numerical-dispersion")["status"], "failed");
}

TEST(ComputingIntegrity, AProgrammedConfigurationIsResolvedThroughItsMaterials)
{
    const fpcm::Workspace w = programmableMaterials();
    auto d = designFromJson(programmableDesign(w));
    ASSERT_TRUE(d) << d.message();
    // Without its materials a programmed configuration has no network.
    EXPECT_FALSE(checkNumericalIntegrity(d.value(), "prog-open"));
    IntegrityOptions o;
    auto r = checkNumericalIntegrity(d.value(), "prog-short", o, &w);
    ASSERT_TRUE(r) << r.message();
    const json& m = checkOf(r.value(), "material-state-validity");
    EXPECT_EQ(m["status"], "verified") << m.dump();
    EXPECT_LT(m["value"].get<double>(), 1.0 / 3.0);
    EXPECT_EQ(r.value()["materialState"]["configuration"], "prog-short");
    EXPECT_EQ(claimOf(r.value(), "realizable-material-configuration")["status"], "verified");
    // The fixture's resonators have no damper of their own: the programmed pair never settles, and it is said.
    EXPECT_EQ(checkOf(r.value(), "transient-settling")["status"], "failed");
    EXPECT_EQ(checkOf(r.value(), "solver-convergence")["status"], "not-evaluated");
}
