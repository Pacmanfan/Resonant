// Inverse design of physical computation (Prompt 37, REQ-CHAT-20261128-167, RES-PHC-064..068): the
// optimization framework searches a device's physical variables - material states on its capacitor
// bank, resonator geometry, couplings and boundary springs built or left out, the channels in use -
// for the configuration that performs an operation, and never an output. Every optimum is checked
// against its independent closed form: the shunt capacitance that puts the strips' resonator's peak
// on the filter's centre, the neck length of a Helmholtz resonator, the one topology whose peak is
// the centre, the energy levels of a Pareto front, the worst-case stiffness under a mass tolerance;
// every figure of a candidate against its definition; and a promoted design is a configuration of
// the device whose stiffness comes from its material state.
#include "acoustics/Medium.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingInverseDesign.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/FpcmMechanisms.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"
#include "optimization/Problem.h"
#include "optimization/Robust.h"
#include "project/Project.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using namespace programmable_computing_test;
using nlohmann::json;
namespace opt = resonant::optimization;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kCell = 0.01 * 0.5e-3 / 0.015;  // w t / L of one strip of the fixture's region (m)

// The shunted strips' constants (the fixture's PZT-5A cells, 15 mm x 10 mm x 0.5 mm).
struct Strips {
    double Y = 0.0, k2 = 0.0, CT = 0.0, rho = 0.0;
};
Strips strips(const fpcm::Workspace& w)
{
    auto k = fpcmPiezoConstants(*w.material("pzt-shunted"));
    EXPECT_TRUE(k) << k.message();
    auto b = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value());
    EXPECT_TRUE(b);
    return {k.value().youngsModulus, k.value().k31Squared, k.value().eps33T * 0.015 * 0.01 / 0.5e-3, b.value().density};
}
// Y_eff of a cell closed by a capacitance C (C = 0: open).
double modulus(const Strips& s, double C) { return s.Y / (1.0 - s.k2 * s.CT / (s.CT + C)); }
// The capacitance that gives a cell the modulus Y.
double capacitanceFor(const Strips& s, double Y) { return s.CT * (s.k2 / (1.0 - s.Y / Y) - 1.0); }
// The peak of a displacement response 1 / (k - m w^2 + j c w), and the stiffness that puts it at f.
double peakHz(double k, double m, double c) { return std::sqrt(k / m - c * c / (2.0 * m * m)) / (2.0 * kPi); }
double stiffnessFor(double f, double m, double c) { return m * std::pow(2.0 * kPi * f, 2) + c * c / (2.0 * m); }

json filterOperation(const std::string& id, double centre, double bandwidth, double tolerance = 0.05)
{
    return {{"id", id},
            {"kind", "frequency-selective-filter"},
            {"inputs", {"x"}},
            {"outputs", {"y"}},
            {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", centre}, {"bandwidth", bandwidth}}},
            {"precision", {{"metric", "relative-rms"}, {"tolerance", tolerance}}},
            {"references", {"analytical"}}};
}

// The fixture's tunable resonator (one mass on the two shunted strips, a capacitor bank of 0 to 50 nF in
// 0.1 nF steps), a band-pass at `centre` and a displacement sensor with 1 nm of noise and a 16-bit quantizer over 0.1 mm.
computing::PhysicalComputingDesign tunable(const fpcm::Workspace& w, double centre)
{
    json d = tunableDesign(w);
    d["task"]["operations"].push_back(filterOperation("tune", centre, kTunableDamping / (2.0 * kPi * kTunableMass)));
    d["readouts"].push_back({{"id", "tunable-readout"},
                             {"device", "tunable"},
                             {"sensors", {{{"id", "sx"}, {"channel", "x"}, {"kind", "linear"},
                                           {"parameters", {{"noiseRms", 1e-9}, {"bits", 16}, {"range", 1e-4}}}}}},
                             {"sampling", {{"rate", 8000.0}, {"duration", 0.5}}},
                             {"decoding", "amplitude"}});
    auto read = computing::designFromJson(d);
    EXPECT_TRUE(read) << read.message();
    for (const auto& i : computing::validateDesign(read.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return read.take();
}

json tunableConfig()
{
    return {{"configuration", "t-open"}, {"operation", "tune"}};
}

std::shared_ptr<const opt::DesignEvaluator> bound(const computing::PhysicalComputingDesign& d, const fpcm::Workspace& w, const json& config)
{
    auto ev = bindInverseDesign(d, w, config);
    EXPECT_TRUE(ev) << ev.message();
    return ev ? ev.take() : nullptr;
}

opt::OptimizationProblem problemOf(const std::shared_ptr<const opt::DesignEvaluator>& ev, const json& config, std::vector<opt::DesignVariable> variables)
{
    opt::OptimizationProblem p;
    p.id = "inverse";
    p.name = "inverse design";
    p.adapterId = kInverseDesignAdapterId;
    p.adapterConfig = config;
    p.modelId = ev->capabilities().models.front().id;
    p.space.variables = std::move(variables);
    return p;
}

opt::DesignVariable offered(const std::shared_ptr<const opt::DesignEvaluator>& ev, const std::string& binding, const std::string& id)
{
    const opt::DesignVariable* v = ev->capabilities().variable(binding);
    EXPECT_NE(v, nullptr) << binding;
    opt::DesignVariable copy = v ? *v : opt::DesignVariable{};
    copy.id = id;
    copy.binding = binding;
    return copy;
}

opt::Objective centred(double scale = 1.0)
{
    opt::Objective o;
    o.id = "centre";
    o.quantity = "filter.centerErrorHz";
    o.sense = opt::Sense::Target;
    o.target = 0.0;
    o.scale = scale;
    return o;
}

const opt::Candidate& bestOf(const opt::RunRecord& r)
{
    if (!r.best) {
        ADD_FAILURE() << "no feasible candidate; the first: " << (r.candidates.empty() ? std::string("none") : r.candidates.front().evaluation.message);
        static const opt::Candidate none;
        return none;
    }
    return r.candidates.at(*r.best);
}

}  // namespace

TEST(ComputingInverseDesign, OnlyPhysicalVariablesAreOfferedAndTheOperationMustBeRealizableFirst)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = tunable(w, 1050.0);
    auto ev = bound(d, w, tunableConfig());
    ASSERT_TRUE(ev);
    const opt::Capabilities& caps = ev->capabilities();
    // The material state of every cell, on the declared bank; the resonator's mass and damping; the strips' axis.
    for (const char* b : {"cell/r-strips/0/shunt", "cell/r-strips/1/shunt", "cell/r-strips/0/capacitance", "cell/r-strips/1/capacitance",
                          "node/r/mass", "node/r/damping", "element/r-strips/axis"})
        EXPECT_NE(caps.variable(b), nullptr) << b;
    const opt::DesignVariable* bank = caps.variable("cell/r-strips/0/capacitance");
    EXPECT_EQ(bank->lower, 0.0);
    EXPECT_EQ(bank->upper, 5e-8);
    EXPECT_EQ(bank->step, 1e-10);
    // No voltage: no implemented mechanism programs a network element by a voltage.
    for (const auto& v : caps.variables)
        EXPECT_EQ(v.binding.find("voltage"), std::string::npos) << v.binding;
    // The programmed stiffness is computed from the material state: never offered, never set.
    EXPECT_EQ(caps.variable("node/r/stiffness"), nullptr);
    // Every binding is a physical variable: a cell's state, an orientation, a node's or a
    // coupling's parameter, a coupling built or not, a channel used.
    for (const auto& v : caps.variables)
        EXPECT_TRUE(v.binding.starts_with("cell/") || v.binding.starts_with("element/") || v.binding.starts_with("node/") ||
                    v.binding.starts_with("coupling/") || v.binding.starts_with("io/"))
            << v.binding;
    auto problem = problemOf(ev, tunableConfig(), {offered(ev, "cell/r-strips/0/capacitance", "C")});
    problem.objectives = {centred()};
    EXPECT_TRUE(problem.validateAgainst(caps));
    opt::DesignVariable assigned;
    assigned.id = "k";
    assigned.binding = "node/r/stiffness";
    assigned.lower = 1e7;
    assigned.upper = 1e8;
    assigned.initial = 4e7;
    problem.space.variables.push_back(assigned);
    EXPECT_FALSE(problem.validateAgainst(caps));
    const opt::Evaluation direct = ev->evaluate({{"node/r/stiffness", 4e7}}, "mechanical.lumped-network");
    EXPECT_EQ(direct.status, opt::Evaluation::Status::InvalidDesign);
    // An output, a transfer function or a weight is never something to assign.
    json told = tunableConfig();
    told["transfer"] = {{"x", 1.0}};
    EXPECT_FALSE(bindInverseDesign(d, w, told));
    // The operation's feasibility comes first: two inputs on a device with one input channel are refused.
    json two = tunableConfig();
    two["operation"] = "combine";
    auto refused = bindInverseDesign(d, w, two);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("cannot realize"), std::string::npos) << refused.message();
    // A resistive shunt has no network for an operation: it is not offered.
    json resistive = tunableConfig();
    resistive["shunts"] = {"open", "resistance"};
    EXPECT_FALSE(bindInverseDesign(d, w, resistive));
    // The material's validated range is a constraint of every problem.
    ASSERT_FALSE(caps.requiredConstraints.empty());
    EXPECT_EQ(caps.requiredConstraints.front().constraint.quantity, "material.outsideValidated");
}

TEST(ComputingInverseDesign, TheShuntCapacitanceFoundCentresTheFilterAsTheStripsClosedFormSays)
{
    const fpcm::Workspace w = programmableMaterials();
    const double target = 1050.0;
    const auto d = tunable(w, target);
    auto ev = bound(d, w, tunableConfig());
    ASSERT_TRUE(ev);
    // One capacitance for both cells: the second follows the first (a derived variable).
    opt::DesignVariable C = offered(ev, "cell/r-strips/0/capacitance", "C");
    C.initial = 1e-8;
    auto problem = problemOf(ev, tunableConfig(), {C});
    problem.space.derived.push_back({"C1", "cell 1 capacitance", "cell/r-strips/1/capacitance", "F", "C"});
    problem.objectives = {centred()};
    problem.algorithm.algorithm = "differential-evolution";  // the bank is stepped: a global method for discrete values
    problem.algorithm.maxEvaluations = 160;
    problem.algorithm.seed = 5;
    problem.algorithm.parallel = 1;
    ASSERT_TRUE(problem.validateAgainst(ev->capabilities()));
    auto run = opt::runOptimization(problem, ev);
    ASSERT_TRUE(run) << run.message();
    const opt::Candidate& best = bestOf(run.value());
    // Independently: the stiffness whose displacement peak is the centre, k = m w^2 + c^2 / 2m, carried by
    // the two strips, k = 2 Y_eff w t / L, and Y_eff = Y^E / (1 - k31^2 C^T / (C^T + C)) inverted for C.
    const Strips s = strips(w);
    const double k = stiffnessFor(target, kTunableMass, kTunableDamping);
    const double exact = capacitanceFor(s, k / (2.0 * kCell));
    ASSERT_GT(exact, 0.0);
    ASSERT_LT(exact, 5e-8);
    EXPECT_NEAR(best.point.values.at("C"), exact, 1.0e-10) << "the bank's step is 0.1 nF";
    EXPECT_LT(std::abs(best.evaluation.quantities.at("filter.centerErrorHz")), 0.5);
    // The reported centre is the closed form's for the capacitance found.
    const double found = best.point.values.at("C");
    EXPECT_NEAR(best.evaluation.quantities.at("filter.centerErrorHz") + target, peakHz(2.0 * modulus(s, found) * kCell, kTunableMass, kTunableDamping),
                1e-6 * target);
    // The open base is further from the centre and less accurate against the band-pass reference.
    const opt::Evaluation open = ev->evaluate({}, "mechanical.lumped-network");
    ASSERT_TRUE(open.ok()) << open.message;
    EXPECT_NEAR(open.quantities.at("filter.centerErrorHz") + target, peakHz(2.0 * modulus(s, 0.0) * kCell, kTunableMass, kTunableDamping), 1e-6 * target);
    EXPECT_LT(best.evaluation.quantities.at("accuracy.error"), open.quantities.at("accuracy.error"));
}

TEST(ComputingInverseDesign, TheNeckLengthFoundTunesTheHelmholtzResonatorAsItsClosedFormSays)
{
    const double target = 300.0, a = 0.008, R = 0.03, Lc = 0.06;
    json j = computing::exampleDesignJson();
    j["devices"].push_back({{"id", "helm"},
                            {"backend", "acoustic.helmholtz-network"},
                            {"network",
                             {{"nodes",
                               {{{"id", "h"},
                                 {"kind", "helmholtz-resonator"},
                                 {"parameters",
                                  {{"cavityRadius", R}, {"cavityLength", Lc}, {"neckRadius", a}, {"neckLength", 0.02}, {"flanged", true}, {"opening", "outside"}}}}}},
                              {"inputs", {{{"id", "mouth"}, {"node", "h"}, {"quantity", "pressure"}}}},
                              {"outputs", {{{"id", "p"}, {"node", "h"}, {"quantity", "pressure"}}}}}},
                            {"encodings", {{{"kind", "amplitude"}, {"channels", {"mouth"}}}}}});
    j["configurations"].push_back({{"id", "h-base"}, {"device", "helm"}});
    j["task"]["operations"].push_back(filterOperation("tune-h", target, 10.0));
    auto d = computing::designFromJson(j);
    ASSERT_TRUE(d) << d.message();
    const json config = {{"configuration", "h-base"}, {"operation", "tune-h"}};
    auto ev = bound(d.value(), fpcm::Workspace{}, config);
    ASSERT_TRUE(ev);
    EXPECT_NE(ev->capabilities().variable("node/h/flanged"), nullptr);
    EXPECT_NE(ev->capabilities().variable("node/h/cavityLength"), nullptr);
    auto problem = problemOf(ev, config, {offered(ev, "node/h/neckLength", "L")});
    problem.objectives = {centred()};
    problem.algorithm.algorithm = "nelder-mead";
    problem.algorithm.maxEvaluations = 60;
    problem.algorithm.parallel = 1;
    auto run = opt::runOptimization(problem, ev);
    ASSERT_TRUE(run) << run.message();
    const opt::Candidate& best = bestOf(run.value());
    // Independently: f = (c / 2 pi) sqrt(S / (V L_eff)), with the flanged outer end correction 8a / 3 pi and
    // the inner one 8a / 3 pi (1 - 1.25 a / R): L = c^2 S / (w^2 V) - the corrections.
    const double c = acoustics::Medium{}.soundSpeed, S = kPi * a * a, V = kPi * R * R * Lc;
    const double corrections = 8.0 * a / (3.0 * kPi) * (2.0 - 1.25 * a / R);
    const double exact = c * c * S / (std::pow(2.0 * kPi * target, 2) * V) - corrections;
    EXPECT_NEAR(best.point.values.at("L"), exact, 5e-3 * exact) << "the resistances move the peak by a fraction of a per mille";
    EXPECT_LT(std::abs(best.evaluation.quantities.at("filter.centerErrorHz")), 0.05);
    EXPECT_NEAR(best.evaluation.quantities.at("size.volume"), V, 1e-12);
    // A neck wider than its cavity is not a resonator the backend can build: an invalid design.
    EXPECT_EQ(ev->evaluate({{"node/h/neckRadius", 0.04}}, "acoustic.helmholtz-network").status, opt::Evaluation::Status::InvalidDesign);
}

TEST(ComputingInverseDesign, TheTopologyBoundaryAndChannelsChosenAreTheOnlyOnesWhosePeakIsTheCentre)
{
    // Two resonators a and b, a spring g from a to the ground and a spring ab between them; the centre is
    // the peak of a alone with g attached. Every other combination is off by Hertz, or has no path.
    const double m = 1.0, c = 20.0, ka = 3.0e5, kb = 9.0e5, kg = 1.0e5, kab = 2.0e5;
    const double target = peakHz(ka + kg, m, c);
    json j = computing::exampleDesignJson();
    j["devices"].push_back(
        {{"id", "selector"},
         {"backend", "mechanical.lumped-network"},
         {"network",
          {{"nodes",
            {{{"id", "a"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", ka}, {"damping", c}}}},
             {{"id", "b"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", kb}, {"damping", c}}}}}},
           {"couplings", {{{"id", "g"}, {"kind", "spring"}, {"from", "a"}, {"to", ""}, {"parameters", {{"stiffness", kg}}}},
                          {{"id", "ab"}, {"kind", "spring"}, {"from", "a"}, {"to", "b"}, {"parameters", {{"stiffness", kab}}}}}},
           {"inputs", {{{"id", "fa"}, {"node", "a"}, {"quantity", "force"}}, {{"id", "fb"}, {"node", "b"}, {"quantity", "force"}}}},
           {"outputs", {{{"id", "xa"}, {"node", "a"}, {"quantity", "displacement"}}, {{"id", "xb"}, {"node", "b"}, {"quantity", "displacement"}}}}}},
         {"encodings", {{{"kind", "amplitude"}, {"channels", {"fa", "fb"}}}}}});
    j["configurations"].push_back({{"id", "all"}, {"device", "selector"}});
    j["task"]["operations"].push_back(filterOperation("pick", target, c / (2.0 * kPi * m)));
    auto d = computing::designFromJson(j);
    ASSERT_TRUE(d) << d.message();
    const json config = {{"configuration", "all"}, {"operation", "pick"}};
    auto ev = bound(d.value(), fpcm::Workspace{}, config);
    ASSERT_TRUE(ev);
    EXPECT_EQ(ev->capabilities().variable("coupling/g/active")->group, "boundary conditions");
    EXPECT_EQ(ev->capabilities().variable("coupling/ab/active")->group, "topology");
    auto problem = problemOf(ev, config,
                             {offered(ev, "io/input", "in"), offered(ev, "io/output", "out"), offered(ev, "coupling/g/active", "g"),
                              offered(ev, "coupling/ab/active", "ab")});
    problem.objectives = {centred()};
    problem.algorithm.algorithm = "sweep";
    problem.algorithm.pointsPerVariable = 2;
    problem.algorithm.maxEvaluations = 16;
    problem.algorithm.parallel = 1;
    auto run = opt::runOptimization(problem, ev);
    ASSERT_TRUE(run) << run.message();
    ASSERT_EQ(run.value().candidates.size(), 16u);
    const opt::Candidate& best = bestOf(run.value());
    EXPECT_EQ(best.point.values.at("in"), 0.0);   // fa
    EXPECT_EQ(best.point.values.at("out"), 0.0);  // xa
    EXPECT_EQ(best.point.values.at("g"), 1.0);    // the boundary spring attached
    EXPECT_EQ(best.point.values.at("ab"), 0.0);   // the coupling left out
    EXPECT_LT(std::abs(best.evaluation.quantities.at("filter.centerErrorHz")), 1e-4);
    EXPECT_EQ(best.evaluation.quantities.at("manufacturing.components"), 3.0);  // two resonators and g
    EXPECT_EQ(best.evaluation.quantities.at("readout.channels"), 1.0);
    // Without the coupling there is no path from a to b: such a candidate is not a design, never scored.
    int noPath = 0;
    for (const auto& cand : run.value().candidates)
        if (cand.point.values.at("ab") == 0.0 && cand.point.values.at("in") != cand.point.values.at("out")) {
            EXPECT_EQ(cand.evaluation.status, opt::Evaluation::Status::InvalidDesign) << cand.evaluation.message;
            ++noPath;
        }
    EXPECT_EQ(noPath, 4);
    // Every other evaluated combination is at least a Hertz away (their peaks are the network's other modes).
    for (const auto& cand : run.value().candidates) {
        if (cand.evaluated() && &cand != &best) {
            EXPECT_GT(std::abs(cand.evaluation.quantities.at("filter.centerErrorHz")), 1.0);
        }
    }
}

TEST(ComputingInverseDesign, TheFiguresOfACandidateFollowTheirDefinitions)
{
    const fpcm::Workspace w = programmableMaterials();
    const double target = 1050.0, C = 3.5e-9, amplitude = 10.0, switchEnergy = 1e-6;
    const auto d = tunable(w, target);
    json config = tunableConfig();
    config["sensitivity"] = true;
    config["repeatability"] = {{"relative", 0.01}, {"source", "a stated 1 % setting repeatability of the capacitor bank (illustrative)"}};
    config["switchEnergy"] = {{"value", switchEnergy}, {"source", "a stated relay energy (illustrative)"}};
    config["inputAmplitude"] = amplitude;
    auto ev = bound(d, w, config);
    ASSERT_TRUE(ev);
    const std::map<std::string, double, std::less<>> point = {{"cell/r-strips/0/capacitance", C}, {"cell/r-strips/1/capacitance", C}};
    const opt::Evaluation e = ev->evaluate(point, "mechanical.lumped-network");
    ASSERT_TRUE(e.ok()) << e.message;
    const auto& q = e.quantities;
    const Strips s = strips(w);
    const double m = kTunableMass, c = kTunableDamping, k = 2.0 * modulus(s, C) * kCell;
    // The filter's centre and the gain at the operating frequency: 1 / |k - m w^2 + j c w|.
    EXPECT_NEAR(q.at("filter.centerErrorHz"), peakHz(k, m, c) - target, 1e-6 * target);
    const double wt = 2.0 * kPi * target;
    const double gain = 1.0 / std::abs(std::complex<double>(k - m * wt * wt, c * wt));
    EXPECT_NEAR(q.at("response.gain"), gain, 1e-9 * gain);
    // The half-power band of the displacement: D(x) = m^2 x^2 - (2km - c^2) x + k^2 (x = w^2) at twice its minimum.
    const double b = 2.0 * k * m - c * c, Dmin = k * k - b * b / (4.0 * m * m);
    const double disc = std::sqrt(b * b - 4.0 * m * m * (k * k - 2.0 * Dmin));
    const double band = (std::sqrt((b + disc) / (2.0 * m * m)) - std::sqrt((b - disc) / (2.0 * m * m))) / (2.0 * kPi);
    EXPECT_NEAR(q.at("bandwidth.hz"), band, 1e-6 * band);
    EXPECT_NEAR(band, c / (2.0 * kPi * m), 0.01 * band);
    // The SNR through the sensor: white noise and the quantizer's step 2 range / 2^bits in quadrature.
    const double sigma = std::sqrt(1e-18 + std::pow(2.0 * 1e-4 / 65536.0, 2) / 12.0);
    EXPECT_NEAR(q.at("snr.db"), 20.0 * std::log10(amplitude * gain / std::sqrt(2.0) / sigma), 1e-9);
    // The size: the mass and the two strips' (rho L w t each).
    EXPECT_NEAR(q.at("size.mass"), m + 2.0 * s.rho * 0.015 * 0.01 * 0.5e-3, 1e-12);
    // The control energy: the stated energy of the two cells switched from open (the shunts are passive).
    EXPECT_NEAR(q.at("control.energy"), 2.0 * switchEnergy, 1e-18);
    EXPECT_EQ(q.at("control.switchedCells"), 2.0);
    // The switching time: the shunts switch at once, then the mode decays, ln(1 / tol) 2m / c to the
    // operation's tolerance (0.05).
    EXPECT_NEAR(q.at("switching.time"), std::log(1.0 / 0.05) * 2.0 * m / c, 1e-9);
    // Robustness: the largest normalized sensitivity of the peak to +1 % of the mass, stiffness or damping.
    const double f0 = peakHz(k, m, c);
    const double sk = (peakHz(1.01 * k, m, c) - f0) / f0 / 0.01, sm = (peakHz(k, 1.01 * m, c) - f0) / f0 / 0.01,
                 sc = (peakHz(k, m, 1.01 * c) - f0) / f0 / 0.01;
    EXPECT_NEAR(q.at("robustness.sensitivity"), std::max({std::abs(sk), std::abs(sm), std::abs(sc)}), 1e-5);
    // Repeatability: each cell's capacitance 1 % off on its own.
    const double one = (peakHz((modulus(s, 1.01 * C) + modulus(s, C)) * kCell, m, c) - f0) / f0;
    EXPECT_NEAR(q.at("repeatability.spread"), std::sqrt(2.0) * std::abs(one), 1e-4 * std::abs(one));
    // The counts: one resonator, two connected cells with one part value; one channel read.
    EXPECT_EQ(q.at("manufacturing.components"), 1.0);
    EXPECT_EQ(q.at("manufacturing.connectedCells"), 2.0);
    EXPECT_EQ(q.at("manufacturing.distinctParts"), 1.0);
    EXPECT_EQ(q.at("manufacturing.complexity"), 4.0);
    EXPECT_EQ(q.at("readout.channels"), 1.0);
    EXPECT_EQ(q.at("material.outsideValidated"), 0.0);
    // The candidate is the base configuration with the cells' states: the stiffness is the material's.
    ASSERT_TRUE(e.details.contains("programmed"));
    EXPECT_NEAR(e.details["programmed"]["elements"][0]["value"][0].get<double>(), k, 1e-9 * k);
    // A capacitance the shunt cannot have (negative: an active circuit) is not a design.
    auto negative = point;
    negative["cell/r-strips/0/capacitance"] = -1e-9;
    EXPECT_EQ(ev->evaluate(negative, "mechanical.lumped-network").status, opt::Evaluation::Status::InvalidDesign);
}

TEST(ComputingInverseDesign, AccuracyAgainstControlEnergyIsAParetoFrontOfTheStatesTheCellsCanTake)
{
    const fpcm::Workspace w = programmableMaterials();
    const double target = 1035.0, switchEnergy = 1e-6;
    const auto d = tunable(w, target);
    json config = tunableConfig();
    config["shunts"] = {"open", "capacitance"};
    config["switchEnergy"] = {{"value", switchEnergy}, {"source", "a stated relay energy (illustrative)"}};
    auto ev = bound(d, w, config);
    ASSERT_TRUE(ev);
    opt::DesignVariable C = offered(ev, "cell/r-strips/0/capacitance", "C");
    auto problem = problemOf(ev, config, {offered(ev, "cell/r-strips/0/shunt", "s0"), offered(ev, "cell/r-strips/1/shunt", "s1"), C});
    problem.space.derived.push_back({"C1", "cell 1 capacitance", "cell/r-strips/1/capacitance", "F", "C"});
    opt::Objective energy;
    energy.id = "energy";
    energy.quantity = "control.energy";
    energy.sense = opt::Sense::Minimize;
    energy.scale = switchEnergy;
    problem.objectives = {centred(), energy};
    problem.algorithm.algorithm = "nsga2";
    problem.algorithm.populationSize = 24;
    problem.algorithm.maxEvaluations = 480;
    problem.algorithm.seed = 3;
    problem.algorithm.parallel = 1;
    auto run = opt::runOptimization(problem, ev);
    ASSERT_TRUE(run) << run.message();
    ASSERT_FALSE(run.value().pareto.empty()) << run.value().candidates.front().evaluation.message << " / feasible: "
                                              << std::count_if(run.value().candidates.begin(), run.value().candidates.end(), [](const auto& x) { return x.feasible; });
    // Independently, per number of switched cells: none - the open strips' peak; one - at best the other
    // cell at the bank's largest capacitance, still above the centre; two - the centre is reached.
    const Strips s = strips(w);
    const double m = kTunableMass, c = kTunableDamping;
    const double none = std::abs(peakHz(2.0 * modulus(s, 0.0) * kCell, m, c) - target);
    const double one = std::abs(peakHz((modulus(s, 0.0) + modulus(s, 5e-8)) * kCell, m, c) - target);
    ASSERT_GT(none, one);
    ASSERT_GT(one, 5.0);
    std::map<int, double> bestAt;  // switched cells -> smallest centre error on the front
    for (size_t i : run.value().pareto) {
        const opt::Candidate& cand = run.value().candidates[i];
        const int switched = static_cast<int>(std::lround(cand.evaluation.quantities.at("control.switchedCells")));
        EXPECT_NEAR(cand.evaluation.quantities.at("control.energy"), switched * switchEnergy, 1e-15);
        // Each point's centre is the closed form's for its cells' states.
        const double c0 = cand.point.values.at("s0") == 1.0 ? cand.point.values.at("C") : 0.0;
        const double c1 = cand.point.values.at("s1") == 1.0 ? cand.point.values.at("C") : 0.0;
        const double err = std::abs(peakHz((modulus(s, c0) + modulus(s, c1)) * kCell, m, c) - target);
        EXPECT_NEAR(std::abs(cand.evaluation.quantities.at("filter.centerErrorHz")), err, 1e-6 * target);
        bestAt[switched] = bestAt.contains(switched) ? std::min(bestAt[switched], err) : err;
    }
    ASSERT_EQ(bestAt.size(), 3u) << "the front has the three energy levels";
    EXPECT_NEAR(bestAt[0], none, 1e-6 * target);
    EXPECT_GE(bestAt[1], one - 1e-6 * target);
    EXPECT_LT(bestAt[1], one + 0.5);
    EXPECT_LT(bestAt[2], 0.5);
}

TEST(ComputingInverseDesign, TheWorstCaseDesignUnderAMassToleranceIsTheClosedFormsAndNotTheNominalOne)
{
    const double m = 1.0, c = 20.0, target = 300.0;
    json j = computing::exampleDesignJson();
    j["devices"].push_back({{"id", "res"},
                            {"backend", "mechanical.lumped-network"},
                            {"network",
                             {{"nodes", {{{"id", "r"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", 4.0e6}, {"damping", c}}}}}},
                              {"inputs", {{{"id", "f"}, {"node", "r"}, {"quantity", "force"}}}},
                              {"outputs", {{{"id", "x"}, {"node", "r"}, {"quantity", "displacement"}}}}}},
                            {"encodings", {{{"kind", "amplitude"}, {"channels", {"f"}}}}}});
    j["configurations"].push_back({{"id", "res-base"}, {"device", "res"}});
    j["task"]["operations"].push_back(filterOperation("tune-r", target, c / (2.0 * kPi * m)));
    auto d = computing::designFromJson(j);
    ASSERT_TRUE(d) << d.message();
    const json config = {{"configuration", "res-base"}, {"operation", "tune-r"}, {"bounds", {{"node/r/stiffness", {2.0e6, 6.0e6}}}}};
    auto ev = bound(d.value(), fpcm::Workspace{}, config);
    ASSERT_TRUE(ev);
    auto problem = problemOf(ev, config, {offered(ev, "node/r/stiffness", "k")});
    problem.objectives = {centred()};
    problem.algorithm.algorithm = "nelder-mead";
    problem.algorithm.maxEvaluations = 50;
    problem.algorithm.tolerance = 1e-10;
    problem.algorithm.parallel = 1;
    problem.robust.enabled = true;
    problem.robust.parameters = {{"node/r/mass", "mass", opt::Distribution::Uniform, 0.2, true, 3.0, "a stated +-20 % mass tolerance (illustrative)"}};
    problem.robust.samples = 8;
    problem.robust.measure = opt::RobustMeasure::WorstCase;
    // The masses the engine samples (common to every design).
    opt::EvaluationService service(problem, ev, opt::ServiceOptions{});
    double lightest = m, heaviest = m;
    for (const auto& sample : service.robustSamples()) {
        lightest = std::min(lightest, m * (1.0 + sample.at("node/r/mass")));
        heaviest = std::max(heaviest, m * (1.0 + sample.at("node/r/mass")));
    }
    // Independently: the worst case of |f(k, m_s) - f_t| is at the lightest or the heaviest sample, and is
    // least when the two are equal: f(k, m_min) - f_t = f_t - f(k, m_max), solved by bisection.
    double lo = 2.0e6, hi = 6.0e6;
    for (int i = 0; i < 200; ++i) {
        const double k = 0.5 * (lo + hi);
        ((peakHz(k, lightest, c) - target) - (target - peakHz(k, heaviest, c)) > 0.0 ? hi : lo) = k;
    }
    const double worstCase = 0.5 * (lo + hi), nominal = stiffnessFor(target, m, c);
    ASSERT_GT(std::abs(worstCase - nominal) / nominal, 5e-3) << "the tolerance moves the optimum";
    auto run = opt::runOptimization(problem, ev);
    ASSERT_TRUE(run) << run.message();
    const opt::Candidate& best = bestOf(run.value());
    EXPECT_NEAR(best.point.values.at("k"), worstCase, 2e-4 * worstCase);
    // Robustness testing: the nominal optimum is worse in the worst case, the robust one worse nominally.
    opt::DesignPoint nominalPoint;
    nominalPoint.values["k"] = nominal;
    auto atNominal = opt::assessRobustness(problem, ev, nominalPoint);
    auto atRobust = opt::assessRobustness(problem, ev, best.point);
    ASSERT_TRUE(atNominal) << atNominal.message();
    ASSERT_TRUE(atRobust) << atRobust.message();
    EXPECT_LT(atRobust.value().robust.scores[0], atNominal.value().robust.scores[0]);
    EXPECT_LT(atNominal.value().nominal.scores[0], atRobust.value().nominal.scores[0]);
}

TEST(ComputingInverseDesign, APromotedDesignIsAConfigurationOfTheDeviceWhoseStiffnessComesFromItsMaterialState)
{
    const fpcm::Workspace w = programmableMaterials();
    const double target = 1050.0;
    const auto d = tunable(w, target);
    auto project = Project::createNew("inverse design");
    fpcm::storeWorkspace(*project, w);
    project->extensions["physical-computing"] = {{"format", "resonant.physical-computing-workspace"}, {"version", 1}, {"designs", json::array({computing::toJson(d)})}};
    // Through the registry, bound to the project.
    ASSERT_TRUE(opt::AdapterRegistry::instance().knows(kInverseDesignAdapterId));
    json config = tunableConfig();
    config["design"] = d.identity.id;
    config["result"] = "t-designed";
    auto ev = opt::AdapterRegistry::instance().bind(kInverseDesignAdapterId, opt::designSnapshot(*project), config);
    ASSERT_TRUE(ev) << ev.message();
    const Strips s = strips(w);
    const double C = std::round(capacitanceFor(s, stiffnessFor(target, kTunableMass, kTunableDamping) / (2.0 * kCell)) / 1e-10) * 1e-10;
    const std::map<std::string, double, std::less<>> point = {{"cell/r-strips/0/capacitance", C}, {"cell/r-strips/1/capacitance", C}};
    ASSERT_TRUE(ev.value()->apply(point, *project));
    auto stored = computing::designFromJson(project->extensions["physical-computing"]["designs"][0]);
    ASSERT_TRUE(stored) << stored.message();
    const computing::Configuration* designed = stored.value().configuration("t-designed");
    ASSERT_NE(designed, nullptr);
    EXPECT_EQ(designed->provenance.origin, "derived");
    ASSERT_EQ(designed->provenance.derivedFrom.size(), 1u);
    EXPECT_EQ(designed->provenance.derivedFrom[0], computing::configurationKey(computing::normalizeDesign(d).value(), *d.configuration("t-open")));
    // No programmed parameter is written: the stiffness is the material state's, computed stage by stage.
    EXPECT_FALSE(designed->nodeParameters.contains("r") && designed->nodeParameters["r"].contains("stiffness"));
    EXPECT_TRUE(computing::checkMaterialReferences(stored.value(), w).ok());
    auto programmed = programConfiguration(stored.value(), w, "t-designed");
    ASSERT_TRUE(programmed) << programmed.message();
    EXPECT_NEAR(programmed.value().elements.at(0).value.real(), 2.0 * modulus(s, C) * kCell, 1e-9 * modulus(s, C));
    // Promoting again revises the same configuration.
    std::map<std::string, double, std::less<>> again = point;
    again["cell/r-strips/1/capacitance"] = C + 1e-10;
    ASSERT_TRUE(ev.value()->apply(again, *project));
    auto revised = computing::designFromJson(project->extensions["physical-computing"]["designs"][0]);
    ASSERT_TRUE(revised);
    EXPECT_EQ(revised.value().configuration("t-designed")->identity.revision, 2);
    // The Optimization Studio's template starts a problem on the project's programmable device.
    const opt::ProblemTemplate* t = opt::AdapterRegistry::instance().findTemplate("computing.inverse-design.material-state");
    ASSERT_NE(t, nullptr);
    auto created = t->create(*project);
    ASSERT_TRUE(created) << created.message();
    auto problem = opt::problemFromJson(created.value());
    ASSERT_TRUE(problem) << problem.message();
    auto templ = opt::AdapterRegistry::instance().bind(kInverseDesignAdapterId, opt::designSnapshot(*project), problem.value().adapterConfig);
    ASSERT_TRUE(templ) << templ.message();
    EXPECT_TRUE(problem.value().validateAgainst(templ.value()->capabilities()));
    EXPECT_FALSE(problem.value().space.variables.empty());
}
