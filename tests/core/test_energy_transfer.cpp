// Coupled nonlinear resonators (REQ-CHAT-20261128-125, RES-ADS-010, RES-ADS-011): energy
// exchange against the linear beat and coupled-mode theory, the uncoupled limit, the
// self-trapping threshold of two coupled Duffing oscillators, amplitude-dependent coupling,
// conservation and dissipation, linearized modes and their splitting, and the study kind.
#include "coupling/AdaptiveStudies.h"
#include "oscillators/EnergyTransfer.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::oscillators;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

// Two unit masses on springs k1, k2 joined by kc, each with a cubic stiffness beta.
NonlinearNetwork pair(double k1, double k2, double kc, double beta, double damping = 0.0)
{
    NonlinearNetwork net;
    net.linear.names = {"a", "b"};
    net.linear.masses = {1.0, 1.0};
    net.linear.springs = {{"ka", 0, -1, k1}, {"kb", 1, -1, k2}};
    if (kc > 0.0)
        net.linear.springs.push_back({"kc", 0, 1, kc});
    if (damping > 0.0)
        net.linear.dampers = {{"viscous", 0, -1, damping}, {"viscous", 1, -1, damping}};
    if (beta != 0.0)
        net.elements = {{"polynomial-stiffness", "cubic a", 0, -1, {{"cubic", beta}}}, {"polynomial-stiffness", "cubic b", 1, -1, {{"cubic", beta}}}};
    return net;
}

EnergyTransfer released(const NonlinearNetwork& net, double amplitude, double duration, NonlinearRecord* record = nullptr)
{
    NonlinearOptions o;
    o.duration = duration;
    o.x0 = {amplitude, 0.0};
    o.samples = 4000;
    auto run = integrate(net, o);
    EXPECT_TRUE(run) << run.message();
    auto t = energyTransfer(run.value(), 0, 1);
    EXPECT_TRUE(t) << t.message();
    if (record)
        *record = run.value();
    return t.value();
}

}  // namespace

TEST(EnergyTransfer, IdenticalLinearResonatorsExchangeEverythingInHalfABeat)
{
    const double kc = 0.02;
    const NonlinearNetwork net = pair(1.0, 1.0, kc, 0.0);
    // Modes: in phase at 1 rad/s, out of phase at sqrt(1 + 2 kc). Beat period 2 pi / (wa - ws).
    const double beat = 2 * kPi / (std::sqrt(1.0 + 2 * kc) - 1.0);
    NonlinearRecord r;
    const EnergyTransfer t = released(net, 0.3, 3.2 * beat, &r);
    EXPECT_GT(t.maximumTransferFraction, 0.97);       // the coupling holds the small remainder
    EXPECT_FALSE(t.localized);
    EXPECT_NEAR(t.transferTime / (0.5 * beat), 1.0, 0.02);
    EXPECT_LT(t.remainingFraction, 0.02);
    EXPECT_NEAR(t.exchangePeriod / beat, 1.0, 0.01);
    EXPECT_LT(t.maximumCouplingFraction, 2.5 * kc);    // of the order of kc / k
    EXPECT_LT(r.residual, 1e-6);                       // nothing supplied, nothing dissipated (five hundred periods at 200 steps each)
    // The linear network's own analysis (RES-RSN-005) says the same.
    auto linear = energyExchange(net.linear, 0, 1, 3.2 * beat);
    ASSERT_TRUE(linear) << linear.message();
    EXPECT_NEAR(t.maximumTransferFraction, linear.value().maximumTransferFraction, 5e-3);
    EXPECT_NEAR(t.exchangePeriod / linear.value().beatPeriod, 1.0, 0.01);
    // Every energy is counted once: resonators + coupling = kinetic + potential.
    for (size_t i = 0; i < r.time.size(); i += 500)
        EXPECT_NEAR(r.energy[0][i] + r.energy[1][i] + r.couplingEnergy[i], r.kinetic[i] + r.potential[i], 1e-12);
}

TEST(EnergyTransfer, DetuningAndVanishingCouplingLimitTheTransfer)
{
    // Coupled-mode theory: maximum transfer 4 kappa^2 / (4 kappa^2 + (w1 - w2)^2), an approximation.
    const double kc = 0.02;
    double previous = 1.0;
    for (double k2 : {1.0, 1.02, 1.05, 1.1}) {
        const EnergyTransfer t = released(pair(1.0, k2, kc, 0.0), 0.3, 1500.0);
        const CoupledModeEstimate cmt = coupledModeEstimate(1.0, 1.0 + kc, 1.0, k2 + kc, kc);
        EXPECT_NEAR(t.maximumTransferFraction, cmt.maximumTransferFraction, 0.04) << k2;
        EXPECT_LE(t.maximumTransferFraction, previous + 1e-9) << k2;  // more detuning, less transfer
        previous = t.maximumTransferFraction;
    }
    EXPECT_LT(previous, 0.2);
    // The uncoupled limit: with the coupling going to zero nothing arrives.
    EXPECT_LT(released(pair(1.0, 1.1, 1e-7, 0.0), 0.3, 1500.0).maximumTransferFraction, 1e-9);
    // Without any connection the two are independent systems, and are told apart.
    const NonlinearNetwork apart = pair(1.0, 1.0, 0.0, 0.0);
    EXPECT_FALSE(connected(apart, 0, 1));
    EXPECT_TRUE(connected(pair(1.0, 1.0, kc, 0.0), 0, 1));
    EXPECT_TRUE(connected(apart, 1, 1));
    EXPECT_FALSE(connected(apart, 0, 5));
    // A chain a - b - c connects its ends through the middle; a nonlinear element connects as well.
    NonlinearNetwork chain;
    chain.linear.names = {"a", "b", "c"};
    chain.linear.masses = {1.0, 1.0, 1.0};
    chain.linear.springs = {{"ab", 0, 1, 1.0}};
    EXPECT_FALSE(connected(chain, 0, 2));
    chain.elements = {{"polynomial-stiffness", "bc", 1, 2, {{"cubic", 5.0}}}};
    EXPECT_TRUE(connected(chain, 0, 2));
}

TEST(EnergyTransfer, CoupledDuffingOscillatorsSelfTrapAboveTheDimerThreshold)
{
    // x_j'' + x_j + beta x_j^3 + kc (x_j - x_k) = 0. With x_j = Re(a_j e^{i w t}) and slowly
    // varying a_j (weak coupling, weak nonlinearity):
    //     i a_j' = (kc / 2w) a_k - (3 beta / 8w) |a_j|^2 a_j
    // the discrete self-trapping dimer i c_j' = V c_k - chi |c_j|^2 c_j, whose energy,
    // started on one site, moves completely to the other for chi < 4 V and stays localized
    // for chi > 4 V (Kenkre and Campbell, 1986). Here chi = 3 beta A^2 / 8w and V = kc / 2w:
    // the threshold amplitude is A_c^2 = 16 kc / (3 beta).
    const double kc = 0.02, beta = 0.1;
    const double critical = std::sqrt(16.0 * kc / (3.0 * beta));
    const NonlinearNetwork net = pair(1.0, 1.0, kc, beta);
    const double beat = 2 * kPi / (std::sqrt(1.0 + 2 * kc) - 1.0);
    NonlinearRecord record;
    const EnergyTransfer below = released(net, 0.6 * critical, 6 * beat, &record);
    EXPECT_GT(below.maximumTransferFraction, 0.95);
    EXPECT_FALSE(below.localized);
    EXPECT_LT(record.residual, 1e-6);
    EXPECT_LT(record.elementResidual, 1e-6);
    const EnergyTransfer near = released(net, 0.93 * critical, 6 * beat);
    EXPECT_GT(near.maximumTransferFraction, 0.9);
    EXPECT_GT(near.transferTime, 1.25 * below.transferTime);  // the exchange slows towards the threshold
    const EnergyTransfer above = released(net, 1.1 * critical, 6 * beat);
    EXPECT_TRUE(above.localized);
    EXPECT_LT(above.maximumTransferFraction, 0.35);
    const EnergyTransfer far = released(net, 1.5 * critical, 6 * beat);
    EXPECT_LT(far.maximumTransferFraction, 0.1);  // the amplitude detunes the excited resonator from its partner
    // The same resonators without the cubic terms exchange everything at any amplitude.
    EXPECT_GT(released(pair(1.0, 1.0, kc, 0.0), 1.5 * critical, 6 * beat).maximumTransferFraction, 0.97);
}

TEST(EnergyTransfer, ACubicCouplingTransfersMoreAtLargerAmplitude)
{
    // Two identical resonators joined only by a cubic spring: the coupling force grows with
    // the cube of the relative displacement, so the exchange depends on the amplitude.
    NonlinearNetwork net = pair(1.0, 1.0, 0.0, 0.0);
    net.elements = {{"polynomial-stiffness", "cubic coupling", 0, 1, {{"cubic", 0.05}}}};
    ASSERT_TRUE(connected(net, 0, 1));
    const double duration = 400.0;
    const double small = released(net, 0.2, duration).maximumTransferFraction;
    NonlinearRecord r;
    const EnergyTransfer large = released(net, 1.5, duration, &r);
    EXPECT_LT(small, 0.15);
    EXPECT_GT(large.maximumTransferFraction, 0.9);
    EXPECT_GT(large.maximumTransferFraction, 5.0 * small);
    // The coupling's energy is the element's, counted once.
    for (size_t i = 0; i < r.time.size(); i += 400)
        EXPECT_NEAR(r.couplingEnergy[i], r.elements[0].stored[i], 1e-12);
    EXPECT_LT(r.elementResidual, 1e-6);
}

TEST(EnergyTransfer, DrivenAndDampedTheLedgerAccountsForTheExternalWork)
{
    NonlinearNetwork net = pair(1.0, 1.0, 0.05, 0.3, 0.01);
    NonlinearOptions o;
    o.duration = 600.0;
    o.samples = 3000;
    o.force = [](double t) { return std::vector<double>{0.02 * std::cos(1.03 * t), 0.0}; };
    auto run = integrate(net, o);
    ASSERT_TRUE(run) << run.message();
    const NonlinearRecord& r = run.value();
    EXPECT_LT(r.residual, 1e-6);
    EXPECT_NEAR(r.supplied.back(), r.kinetic.back() + r.potential.back() + r.dissipated.back(), 1e-6 * r.supplied.back());
    EXPECT_GT(r.dissipated.back(), 0.5 * r.supplied.back());  // near the steady state most of the work is dissipated
    auto t = energyTransfer(r, 0, 1);
    ASSERT_TRUE(t) << t.message();
    EXPECT_GT(t.value().maximumTransferFraction, 0.01);  // the undriven resonator is excited through the coupling
    EXPECT_NEAR(t.value().initialEnergy, *std::max_element(r.supplied.begin(), r.supplied.end()), 1e-12);  // from rest: the reference is the work supplied
    EXPECT_FALSE(energyTransfer(r, 0, 0));
    EXPECT_FALSE(energyTransfer(r, 0, 7));
}

TEST(EnergyTransfer, LinearizedModesSplitAsTheClosedFormSays)
{
    // Two pendulums joined by a torsional spring kappa: in phase sqrt(g / L), out of phase
    // sqrt(g / L + 2 kappa / (m L^2)).
    const double m = 0.4, L = 0.5, g = 9.80665, kappa = 0.03;
    NonlinearNetwork net;
    net.coordinateUnit = "rad";
    net.forceUnit = "N m";
    net.linear.names = {"left", "right"};
    net.linear.masses = {m * L * L, m * L * L};
    net.linear.springs = {{"coupling", 0, 1, kappa}};
    net.elements = {{"pendulum", "gravity left", 0, -1, {{"mass", m}, {"length", L}}}, {"pendulum", "gravity right", 1, -1, {{"mass", m}, {"length", L}}}};
    auto linear = linearized(net);
    ASSERT_TRUE(linear) << linear.message();
    auto modes = naturalModes(linear.value());
    ASSERT_TRUE(modes) << modes.message();
    ASSERT_EQ(modes.value().size(), 2u);
    EXPECT_NEAR(modes.value()[0].frequencyHz, std::sqrt(g / L) / (2 * kPi), 1e-9);
    EXPECT_NEAR(modes.value()[1].frequencyHz, std::sqrt(g / L + 2 * kappa / (m * L * L)) / (2 * kPi), 1e-9);
    EXPECT_EQ(modes.value()[0].symmetry, "symmetric");
    EXPECT_EQ(modes.value()[1].symmetry, "antisymmetric");
    // About the inverted position gravity destabilizes: the tangent stiffness is negative.
    auto inverted = linearized(net, {kPi, kPi});
    ASSERT_TRUE(inverted);
    EXPECT_NEAR(inverted.value().stiffnessMatrix(0, 0), -m * g * L + kappa, 1e-9);
    // A cubic element adds nothing at rest and 3 k3 x^2 about a displacement; a regularized
    // friction element adds its small-velocity damping under its own name.
    NonlinearNetwork duffing = duffingNetwork({1.0, 0.0, 2.0, 5.0});
    duffing.elements.push_back({"coulomb-friction", "slider", 0, -1, {{"force", 0.2}, {"referenceVelocity", 0.01}}});
    EXPECT_NEAR(linearized(duffing).value().stiffnessMatrix(0, 0), 2.0, 1e-12);
    EXPECT_NEAR(linearized(duffing, {0.5}).value().stiffnessMatrix(0, 0), 2.0 + 3 * 5.0 * 0.25, 1e-12);
    EXPECT_NEAR(linearized(duffing).value().dampingByMechanism.at("slider")(0, 0), 0.2 / 0.01, 1e-6);
    EXPECT_FALSE(linearized(duffing, {1.0, 2.0}));
}

TEST(EnergyTransfer, TheCoupledResonatorStudyReportsEnergiesTransferAndModes)
{
    const double kc = 0.02;
    const double beat = 2 * kPi / (std::sqrt(1.0 + 2 * kc) - 1.0);
    json study = {{"kind", "coupled-resonators"},
                  {"model",
                   {{"type", "network"},
                    {"coordinates", {{{"name", "a"}, {"mass", 1.0}}, {{"name", "b"}, {"mass", 1.0}}}},
                    {"springs", {{{"name", "ka"}, {"from", "a"}, {"stiffness", 1.0}}, {{"name", "kb"}, {"from", "b"}, {"stiffness", 1.0}},
                                 {{"name", "kc"}, {"from", "a"}, {"to", "b"}, {"stiffness", kc}}}},
                    {"elements", {{{"kind", "polynomial-stiffness"}, {"name", "cubic a"}, {"from", "a"}, {"parameters", {{"cubic", 0.1}}}},
                                  {{"kind", "polynomial-stiffness"}, {"name", "cubic b"}, {"from", "b"}, {"parameters", {{"cubic", 0.1}}}}}}}},
                  {"initial", {{"displacement", {0.5, 0.0}}}},
                  {"duration", 3 * beat},
                  {"samples", 2000}};
    auto run = coupling::runAdaptiveStudy(study);
    ASSERT_TRUE(run) << run.message();
    const json& r = run.value();
    EXPECT_EQ(r.at("transfer").at("from"), "a");
    EXPECT_EQ(r.at("transfer").at("to"), "b");
    EXPECT_GT(r.at("transfer").at("maximumTransferFraction").get<double>(), 0.95);
    EXPECT_FALSE(r.at("transfer").at("localized").get<bool>());
    EXPECT_EQ(r.at("series").at("resonatorEnergy").at("a").size(), 2001u);
    EXPECT_EQ(r.at("series").at("couplingEnergy").size(), 2001u);
    EXPECT_LT(r.at("metrics").at("energyResidual").get<double>(), 1e-6);
    ASSERT_EQ(r.at("modes").at("list").size(), 2u);
    EXPECT_EQ(r.at("modes").at("list")[0].at("symmetry"), "symmetric");
    EXPECT_NEAR(r.at("metrics").at("splittingHz").get<double>(), 1.0 / beat, 1e-9);
    // A larger release localizes the energy: the same study, another amplitude.
    study["initial"]["displacement"] = {1.4, 0.0};
    auto trapped = coupling::runAdaptiveStudy(study);
    ASSERT_TRUE(trapped);
    EXPECT_TRUE(trapped.value().at("transfer").at("localized").get<bool>());
    // Independent resonators are not accepted as a coupled system.
    json apart = study;
    apart["model"]["springs"].erase(2);
    const Status refused = coupling::validateAdaptiveStudy(apart);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("independent systems"), std::string::npos);
    json one = study;
    one["model"] = {{"type", "duffing"}};
    one.erase("initial");
    EXPECT_NE(coupling::validateAdaptiveStudy(one).message().find("at least two"), std::string::npos);
    json same = study;
    same["to"] = "a";
    EXPECT_FALSE(coupling::validateAdaptiveStudy(same));
}
