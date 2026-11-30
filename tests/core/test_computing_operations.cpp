// Linear physical processing (REQ-CHAT-20261128-145, RES-PHC-013..020): the backends on the
// existing solvers against closed forms and against each other, and the operations end to end
// against their digital references.
#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "computing/References.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingOperations.h"
#include "manipulators/Helmholtz.h"

#include <Eigen/Eigenvalues>

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::computing;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

// A task with the operations these tests run; the devices are added per test.
json task()
{
    return {{"id", "ops"},
            {"representations",
             {{{"id", "a"}, {"kind", "real-scalar"}, {"minimum", -1.0}, {"maximum", 1.0}},
              {{"id", "b"}, {"kind", "real-scalar"}, {"minimum", -1.0}, {"maximum", 1.0}},
              {{"id", "x"}, {"kind", "signal"}, {"length", 1}},
              {{"id", "y"}, {"kind", "signal"}, {"length", 1}},
              {{"id", "y2"}, {"kind", "signal"}, {"length", 1}},
              {{"id", "y3"}, {"kind", "signal"}, {"length", 1}},
              {{"id", "s"}, {"kind", "real-scalar"}}}},
            {"operations",
             {{{"id", "sum"}, {"kind", "weighted-combination"}, {"inputs", {"a", "b"}}, {"outputs", {"s"}}, {"parameters", {{"weights", {1.0, 1.0}}}}},
              {{"id", "interfere"}, {"kind", "interference-combination"}, {"inputs", {"a", "b"}}, {"outputs", {"s"}}, {"parameters", {{"frequency", 1000.0}}}},
              {{"id", "cancel"}, {"kind", "cancellation"}, {"inputs", {"a", "b"}}, {"outputs", {"s"}}, {"parameters", {{"frequency", 1000.0}}}},
              {{"id", "bp"}, {"kind", "frequency-selective-filter"}, {"inputs", {"x"}}, {"outputs", {"y"}},
               {"parameters", {{"filterType", "band-pass"}, {"centerFrequency", 100.0}, {"bandwidth", 2.0}}}},
              {{"id", "bands"}, {"kind", "band-separation"}, {"inputs", {"x"}}, {"outputs", {"y", "y2", "y3"}},
               {"parameters", {{"bandCenters", {80.0, 120.0, 170.0}}, {"bandwidth", 4.0}}}},
              {{"id", "matrix"}, {"kind", "linear-transform"}, {"inputs", {"x"}}, {"outputs", {"y"}}, {"parameters", {{"frequencies", {90.0, 110.0}}}}},
              {{"id", "late"}, {"kind", "delay"}, {"inputs", {"x"}}, {"outputs", {"y"}}, {"parameters", {{"delay", 0.0}}}},
              {{"id", "turn"}, {"kind", "phase-shift"}, {"inputs", {"x"}}, {"outputs", {"y"}}, {"parameters", {{"frequency", 110.0}, {"phase", 0.0}}}},
              {{"id", "conv"}, {"kind", "convolution"}, {"inputs", {"x"}}, {"outputs", {"y"}}},
              {{"id", "corr"}, {"kind", "correlation"}, {"inputs", {"x", "x"}}, {"outputs", {"y"}}, {"parameters", {{"maximumLag", 0.01}}}},
              {{"id", "feat"}, {"kind", "feature-extraction"}, {"inputs", {"x"}}, {"outputs", {"y"}}},
              {{"id", "switch"}, {"kind", "threshold"}, {"inputs", {"x"}}, {"outputs", {"y"}}}}}};
}

// Vectors, not braced json: a braced single json element would be copied, not listed.
json design(const std::vector<json>& devices, const std::vector<json>& configurations, const json& encodings = json::array())
{
    return {{"format", kDesignFormat}, {"version", 1}, {"id", "ops-design"}, {"task", task()}, {"devices", json(devices)},
            {"configurations", json(configurations)}, {"encodings", encodings}};
}

PhysicalComputingDesign read(const json& j)
{
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

// One mass-spring resonator, force in, velocity and displacement out: m 0.1 kg, f0 = 100 Hz, c such that the bandwidth is 2 Hz.
json singleResonator()
{
    const double m = 0.1, k = m * std::pow(2.0 * kPi * 100.0, 2), c = 2.0 * kPi * 2.0 * m;
    return {{"id", "one"},
            {"backend", "mechanical.lumped-network"},
            {"network",
             {{"nodes", {{{"id", "r"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", m}, {"stiffness", k}, {"damping", c}}}}}},
              {"inputs", {{{"id", "f"}, {"node", "r"}, {"quantity", "force"}}}},
              {"outputs", {{{"id", "v"}, {"node", "r"}, {"quantity", "velocity"}}, {{"id", "x"}, {"node", "r"}, {"quantity", "displacement"}}}}}},
            {"encodings", {{{"kind", "amplitude"}, {"channels", {"f"}}}}}};
}

// A base mass driven by a force, three resonators on it (80, 120, 170 Hz): a resonator array.
json resonatorArray()
{
    json nodes = {{{"id", "base"}, {"kind", "mass"}, {"parameters", {{"mass", 1.0}}}}};
    json couplings = {{{"id", "ground"}, {"kind", "spring"}, {"from", "base"}, {"parameters", {{"stiffness", 1.0e3}}}},
                      {{"id", "mount"}, {"kind", "damper"}, {"from", "base"}, {"parameters", {{"damping", 12.6}}}}};
    json outputs = json::array();
    const double f[3] = {80.0, 120.0, 170.0};
    for (int i = 0; i < 3; ++i) {
        const double m = 0.01, k = m * std::pow(2.0 * kPi * f[i], 2);
        const std::string id = "r" + std::to_string(i + 1);
        nodes.push_back({{"id", id}, {"kind", "mass"}, {"parameters", {{"mass", m}}}});
        couplings.push_back({{"id", "k" + std::to_string(i + 1)}, {"kind", "spring"}, {"from", "base"}, {"to", id}, {"parameters", {{"stiffness", k}}}});
        couplings.push_back({{"id", "c" + std::to_string(i + 1)}, {"kind", "damper"}, {"from", "base"}, {"to", id},
                             {"parameters", {{"damping", 2.0 * 0.01 * 2.0 * kPi * f[i] * 0.01}}}});
        outputs.push_back({{"id", "x" + std::to_string(i + 1)}, {"node", id}, {"quantity", "displacement"}});
    }
    return {{"id", "array"},
            {"backend", "mechanical.lumped-network"},
            {"network", {{"nodes", nodes}, {"couplings", couplings}, {"inputs", {{{"id", "drive"}, {"node", "base"}, {"quantity", "force"}}}}, {"outputs", outputs}}}};
}

// Two coupled resonators (the catalog example's pair) with a coupling that can be switched off.
json coupledPair()
{
    return {{"id", "pair"},
            {"backend", "mechanical.lumped-network"},
            {"network",
             {{"nodes",
               {{{"id", "r1"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", 0.1}, {"stiffness", 39478.4}, {"damping", 0.5}}}},
                {{"id", "r2"}, {"kind", "mass-resonator"}, {"parameters", {{"mass", 0.1}, {"stiffness", 56848.9}, {"damping", 0.5}}}}}},
              {"couplings", {{{"id", "k12"}, {"kind", "spring"}, {"from", "r1"}, {"to", "r2"}, {"parameters", {{"stiffness", 2000.0}}}},
                             {{"id", "label"}, {"kind", "abstract"}, {"from", "r1"}, {"to", "r2"}}}},
              {"inputs", {{{"id", "in1"}, {"node", "r1"}, {"quantity", "force"}}}},
              {"outputs", {{{"id", "out1"}, {"node", "r1"}, {"quantity", "displacement"}}, {{"id", "out2"}, {"node", "r2"}, {"quantity", "displacement"}}}}}}};
}

// Two point sources 0.6 m apart in air and field points: on the bisector, and where the paths
// differ by half a wavelength at 1 kHz.
json sources(const std::string& backend)
{
    const double c = 343.2, lambda = c / 1000.0;
    // A point at (x, y): distances to (-0.3, 0) and (0.3, 0); pick x with r1 - r2 = lambda / 2 at y = 1.
    double x = 0.0;
    for (int it = 0; it < 60; ++it) {
        const double r1 = std::hypot(x + 0.3, 1.0), r2 = std::hypot(x - 0.3, 1.0);
        x += (lambda / 2.0 - (r1 - r2)) / ((x + 0.3) / r1 - (x - 0.3) / r2);
    }
    return {{"id", "field"},
            {"backend", backend},
            {"network",
             {{"nodes",
               {{{"id", "s1"}, {"kind", "source-point"}, {"parameters", {{"position", {-0.3, 0.0, 0.0}}}}},
                {{"id", "s2"}, {"kind", "source-point"}, {"parameters", {{"position", {0.3, 0.0, 0.0}}}}},
                {{"id", "mid"}, {"kind", "field-point"}, {"parameters", {{"position", {0.0, 1.0, 0.0}}}}},
                {{"id", "null"}, {"kind", "field-point"}, {"parameters", {{"position", {x, 1.0, 0.0}}}}}}},
              {"couplings",
               {{{"id", "p1m"}, {"kind", "acoustic-path"}, {"from", "s1"}, {"to", "mid"}}, {{"id", "p2m"}, {"kind", "acoustic-path"}, {"from", "s2"}, {"to", "mid"}},
                {{"id", "p1n"}, {"kind", "acoustic-path"}, {"from", "s1"}, {"to", "null"}}, {{"id", "p2n"}, {"kind", "acoustic-path"}, {"from", "s2"}, {"to", "null"}}}},
              {"inputs", {{{"id", "q1"}, {"node", "s1"}, {"quantity", "volume-velocity"}}, {{"id", "q2"}, {"node", "s2"}, {"quantity", "volume-velocity"}}}},
              {"outputs", {{{"id", "pm"}, {"node", "mid"}, {"quantity", "pressure"}}, {{"id", "pn"}, {"node", "null"}, {"quantity", "pressure"}}}}}},
            {"encodings", {{{"kind", "amplitude"}, {"channels", {"q1", "q2"}}}}}};
}

json fieldEncodings()
{
    // 1 cm^3/s full scale on each source, signed, 1 kHz carrier.
    return {{{"id", "ea"}, {"kind", "amplitude"}, {"representation", "a"}, {"device", "field"}, {"channels", {"q1"}},
             {"parameters", {{"referenceAmplitude", 1e-6}, {"signed", true}, {"carrierFrequency", 1000.0}}}},
            {{"id", "eb"}, {"kind", "amplitude"}, {"representation", "b"}, {"device", "field"}, {"channels", {"q2"}},
             {"parameters", {{"referenceAmplitude", 1e-6}, {"signed", true}, {"carrierFrequency", 1000.0}}}}};
}

json run(const PhysicalComputingDesign& d, OperationRequest q)
{
    auto r = runComputingOperation(d, q);
    EXPECT_TRUE(r) << r.message();
    return r ? r.take() : json::object();
}

}  // namespace

TEST(ComputingBackends, TheMechanicalModelIsTheNetworkOfItsNodesCouplingsAndConfiguration)
{
    const auto d = read(design({coupledPair()},
                               {{{"id", "on"}, {"device", "pair"}},
                                {{"id", "off"}, {"device", "pair"}, {"disabledCouplings", {"k12"}}},
                                {{"id", "stiff"}, {"device", "pair"}, {"couplingParameters", {{"k12", {{"stiffness", {{"value", 4.0}, {"unit", "kN/m"}}}}}}}}}));
    auto on = buildComputingModel(d, "on");
    ASSERT_TRUE(on) << on.message();
    EXPECT_EQ(on.value().network.size(), 2);
    EXPECT_NEAR(on.value().network.K()(0, 1), -2000.0, 1e-9);  // the abstract edge built nothing
    EXPECT_EQ(on.value().record.computation, ComputationClass::ReducedOrder);
    EXPECT_FALSE(on.value().record.omittedEffects.empty());
    auto off = buildComputingModel(d, "off");
    auto stiff = buildComputingModel(d, "stiff");
    ASSERT_TRUE(off && stiff);
    EXPECT_EQ(off.value().network.K()(0, 1), 0.0);
    EXPECT_NEAR(stiff.value().network.K()(0, 1), -4000.0, 1e-9);
    EXPECT_NE(on.value().configurationKey, stiff.value().configurationKey);
    // The modes of the coupled pair split; without the coupling they are each resonator's own.
    auto modesOff = computingModes(off.value());
    ASSERT_TRUE(modesOff);
    EXPECT_NEAR(modesOff.value()[0].undampedHz, std::sqrt(39478.4 / 0.1) / (2.0 * kPi), 1e-6);
    EXPECT_FALSE(buildComputingModel(d, "missing"));
}

TEST(ComputingBackends, AHelmholtzNetworkReproducesTheSingleAndCoupledResonatorModels)
{
    const json h1 = {{"cavityRadius", 0.03}, {"cavityLength", 0.06}, {"neckRadius", 0.008}, {"neckLength", 0.02}, {"flanged", true}};
    json h2 = {{"cavityRadius", 0.025}, {"cavityLength", 0.05}, {"neckRadius", 0.006}, {"neckLength", 0.015}, {"opening", "closed"}};
    json single = {{"id", "helm"},
                   {"backend", "acoustic.helmholtz-network"},
                   {"network",
                    {{"nodes", {{{"id", "h1"}, {"kind", "helmholtz-resonator"}, {"parameters", h1}}}},
                     {"inputs", {{{"id", "mouth"}, {"node", "h1"}, {"quantity", "pressure"}}}},
                     {"outputs", {{{"id", "p1"}, {"node", "h1"}, {"quantity", "pressure"}}}}}}};
    json pair = single;
    pair["id"] = "helm2";
    pair["network"]["nodes"].push_back({{"id", "h2"}, {"kind", "helmholtz-resonator"}, {"parameters", h2}});
    pair["network"]["couplings"] = {{{"id", "n12"}, {"kind", "acoustic-neck"}, {"from", "h1"}, {"to", "h2"}, {"parameters", {{"radius", 0.005}, {"length", 0.03}}}}};
    pair["network"]["outputs"].push_back({{"id", "p2"}, {"node", "h2"}, {"quantity", "pressure"}});
    const auto d = read(design({single, pair}, {{{"id", "one"}, {"device", "helm"}}, {{"id", "two"}, {"device", "helm2"}}}));
    // One resonator: the network's resonance is analyzeHelmholtz's.
    manipulators::HelmholtzSpec s1;
    s1.cavityRadius = 0.03;
    s1.cavityLength = 0.06;
    s1.neckRadius = 0.008;
    s1.neckLength = 0.02;
    s1.density = acoustics::Medium().density;
    s1.soundSpeed = acoustics::Medium().soundSpeed;
    auto ref = manipulators::analyzeHelmholtz(s1);
    ASSERT_TRUE(ref);
    auto one = buildComputingModel(d, "one");
    ASSERT_TRUE(one) << one.message();
    auto modes = computingModes(one.value());
    ASSERT_TRUE(modes);
    EXPECT_NEAR(modes.value()[0].undampedHz / ref.value().frequencyHz, 1.0, 1e-12);
    EXPECT_NEAR(modes.value()[0].quality / ref.value().quality, 1.0, 1e-6);  // resistances frozen at the resonance
    // The cavity pressure per driving pressure at the resonance: Q-fold, as the lumped closed form (blocked pressure).
    auto t = computingTransfer(one.value(), {ref.value().frequencyHz});
    ASSERT_TRUE(t);
    const double w0 = 2.0 * kPi * ref.value().frequencyHz;
    const double gain = 1.0 / (w0 * ref.value().compliance * (ref.value().radiationResistance + ref.value().viscousResistance));
    EXPECT_NEAR(std::abs(t.value().H[0](0, 0)) / gain, 1.0, 1e-9);
    // Two resonators: the network's modes are coupledHelmholtz's.
    manipulators::HelmholtzSpec s2 = s1;
    s2.cavityRadius = 0.025;
    s2.cavityLength = 0.05;
    s2.neckRadius = 0.006;
    s2.neckLength = 0.015;
    auto coupled = manipulators::coupledHelmholtz(s1, s2, 0.005, 0.03);
    ASSERT_TRUE(coupled);
    auto two = buildComputingModel(d, "two");
    ASSERT_TRUE(two) << two.message();
    // The undamped modes (generalized eigenvalues of K and M) are coupledHelmholtz's to rounding; its
    // damping is evaluated at another frequency, so the damped eigenvalues differ slightly.
    auto undamped = [](const oscillators::Network& n) {
        Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> es(n.K(), n.M());
        std::vector<double> f;
        for (long i = 0; i < es.eigenvalues().size(); ++i)
            f.push_back(std::sqrt(es.eigenvalues()(i)) / (2.0 * kPi));
        return f;
    };
    const auto expected = undamped(coupled.value()), got0 = undamped(two.value().network);
    ASSERT_EQ(got0.size(), 2u);
    for (size_t k = 0; k < 2; ++k)
        EXPECT_NEAR(got0[k] / expected[k], 1.0, 1e-12) << k;
    auto got = computingModes(two.value());
    ASSERT_TRUE(got);
    ASSERT_EQ(got.value().size(), 2u);
    // The power balance with the frequency-dependent resistances, and the stated validity.
    auto h = computingHarmonic(two.value(), {got.value()[1].frequencyHz, {{"mouth", {2.0, 0.0}}}});
    ASSERT_TRUE(h) << h.message();
    EXPECT_LT(h.value().balanceResidual, 1e-10);
    EXPECT_GT(h.value().dissipated.at("radiation"), 0.0);
    EXPECT_GT(h.value().dissipated.at("viscous"), 0.0);
    EXPECT_FALSE(two.value().record.omittedEffects.empty());
}

TEST(ComputingBackends, TheFullWaveFieldAgreesWithTheFreeFieldSuperposition)
{
    const auto d = read(design({sources("acoustic.free-field")}, {{{"id", "both"}, {"device", "field"}}}, fieldEncodings()));
    auto ff = buildComputingModel(d, "both");
    ModelOptions o;
    o.backend = "acoustic.fdtd";
    o.fdtdCellSize = 0.02;  // 17 cells per wavelength at 1 kHz; the sources and the bisector point fall on cell centres
    auto fd = buildComputingModel(d, "both", o);
    ASSERT_TRUE(ff && fd) << (ff ? fd.message() : ff.message());
    EXPECT_EQ(ff.value().record.computation, ComputationClass::ReducedOrder);
    EXPECT_EQ(fd.value().record.computation, ComputationClass::Simulated);
    const HarmonicSet in{1000.0, {{"q1", {1e-6, 0.0}}, {"q2", {1e-6, 0.0}}}};
    auto a = computingHarmonic(ff.value(), in);
    auto b = computingHarmonic(fd.value(), in);
    ASSERT_TRUE(a && b) << (a ? b.message() : a.message());
    // The closed form: p = j w rho Q e^{-jkr} / (4 pi r), summed.
    const double rho = acoustics::Medium().density, c = acoustics::Medium().soundSpeed, w = 2.0 * kPi * 1000.0, k = w / c;
    auto monopole = [&](double r) { return std::complex<double>(0.0, w * rho * 1e-6) * std::polar(1.0, -k * r) / (4.0 * kPi * r); };
    const std::complex<double> mid = 2.0 * monopole(std::hypot(0.3, 1.0));
    EXPECT_NEAR(std::abs(a.value().outputs[0] - mid), 0.0, 1e-9 * std::abs(mid));
    // The FDTD on its own grid: magnitude within 5 %, phase within 0.1 rad at the bisector.
    EXPECT_NEAR(std::abs(b.value().outputs[0]) / std::abs(a.value().outputs[0]), 1.0, 0.05);
    EXPECT_NEAR(std::remainder(std::arg(b.value().outputs[0] / a.value().outputs[0]), 2.0 * kPi), 0.0, 0.1);
    // At the half-wavelength point the two paths subtract: the free field is the closed form there,
    // and the full-wave field (its point moved to the nearest cell centre) is as small.
    const double x = d.devices[0].network.nodes[3].parameters["position"][0].get<double>();
    const std::complex<double> null = monopole(std::hypot(x + 0.3, 1.0)) + monopole(std::hypot(x - 0.3, 1.0));
    EXPECT_NEAR(std::abs(a.value().outputs[1] - null), 0.0, 1e-9 * std::abs(mid));
    EXPECT_LT(std::abs(a.value().outputs[1]) / std::abs(a.value().outputs[0]), 0.1);
    EXPECT_LT(std::abs(b.value().outputs[1]) / std::abs(b.value().outputs[0]), 0.15);
}

TEST(ComputingOperations, ASingleResonatorIsTheSecondOrderBandPassItsReferenceDescribes)
{
    const auto d = read(design({singleResonator()}, {{{"id", "c"}, {"device", "one"}}}));
    OperationRequest q;
    q.operation = "bp";
    q.configuration = "c";
    q.outputChannel = "v";
    q.sensitivity = true;
    for (int i = 0; i <= 10000; ++i)
        q.frequenciesHz.push_back(90.0 + 0.002 * i);
    const json r = run(d, q);
    // Mobility v / F = j w / (k - m w^2 + j w c): exactly the band-pass j f B / (f0^2 - f^2 + j f B), B = c / (2 pi m) = 2 Hz.
    EXPECT_NEAR(r["physical"]["outputs"][0]["peakHz"].get<double>(), 100.0, 1e-3);
    EXPECT_NEAR(r["physical"]["outputs"][0]["bandwidthHz"].get<double>(), 2.0, 1e-3);
    EXPECT_NEAR(r["physical"]["outputs"][0]["peakGain"].get<double>(), 1.0 / (2.0 * kPi * 2.0 * 0.1), 1e-6);  // 1 / c
    EXPECT_LT(r["comparison"]["magnitude"]["relativeRms"].get<double>(), 1e-6);
    EXPECT_NEAR(r["comparison"]["stopBand"]["doubleCenterDb"].get<double>(), r["comparison"]["stopBand"]["referenceDoubleCenterDb"].get<double>(), 1e-9);
    // The time response (Runge-Kutta) reads the tones the phasor solution predicts.
    EXPECT_LT(r["signalTest"]["transientAgainstHarmonic"].get<double>(), 2e-3);
    EXPECT_LT(r["signalTest"]["energy"]["ledgerResidual"].get<double>(), 1e-6);
    // f0 = sqrt(k/m) / 2 pi: the centre's normalized sensitivities are +1/2 to the stiffness and -1/2 to the mass.
    for (const auto& s : r["sensitivity"]["parameters"]) {
        const std::string p = s["parameter"];
        if (p == "node:r.stiffness") {
            EXPECT_NEAR(s["normalized"].get<double>(), 0.5, 0.01);
        }
        if (p == "node:r.mass") {
            EXPECT_NEAR(s["normalized"].get<double>(), -0.5, 0.01);
        }
    }
    EXPECT_EQ(r["physical"]["record"]["computation"], "reduced-order");
    EXPECT_EQ(r["reference"]["record"]["computation"], "digital");
}

TEST(ComputingOperations, ChangingTheConfigurationChangesTheOperation)
{
    const auto d = read(design({coupledPair()}, {{{"id", "on"}, {"device", "pair"}}, {{"id", "off"}, {"device", "pair"}, {"disabledCouplings", {"k12"}}}}));
    OperationRequest q;
    q.operation = "feat";
    q.configuration = "on";
    const json on = run(d, q);
    q.configuration = "off";
    const json off = run(d, q);
    // Coupled, the drive on r1 shows both modes at r1; uncoupled, only r1's own resonance (100 Hz).
    EXPECT_EQ(on["physical"]["outputs"][0]["peaks"].size(), 2u);
    EXPECT_EQ(off["physical"]["outputs"][0]["peaks"].size(), 1u);
    EXPECT_NEAR(off["physical"]["outputs"][0]["peaks"][0]["frequencyHz"].get<double>(), 100.0, 0.2);
    EXPECT_LT(on["comparison"]["peakAgainstEigenvalue"].get<double>(), 5e-3);
    // The features keep their transfer samples and the energy fractions add up.
    EXPECT_EQ(on["physical"]["outputs"][0]["transfer"].size(), 2001u);
    double total = 0.0;
    for (const auto& b : on["physical"]["outputs"][0]["energyDistribution"])
        total += b["fraction"].get<double>();
    EXPECT_NEAR(total, 1.0, 1e-9);
    EXPECT_EQ(on["modes"].size(), 2u);
    EXPECT_FALSE(on["physical"]["relations"].empty());
    EXPECT_NE(on["configuration"]["key"], off["configuration"]["key"]);
}

TEST(ComputingOperations, AResonatorArraySeparatesBands)
{
    const auto d = read(design({resonatorArray()}, {{{"id", "c"}, {"device", "array"}}}));
    OperationRequest q;
    q.operation = "bands";
    q.configuration = "c";
    const json r = run(d, q);
    const json& m = r["separation"]["matrix"];
    ASSERT_EQ(m.size(), 3u);
    for (size_t i = 0; i < 3; ++i)
        EXPECT_DOUBLE_EQ(m[i][i].get<double>(), 1.0) << "output " << i << " responds most in its own band";
    EXPECT_LT(r["separation"]["crosstalkDb"].get<double>(), -10.0);
    EXPECT_LT(r["signalTest"]["transientAgainstHarmonic"].get<double>(), 5e-3);
}

TEST(ComputingOperations, InterferenceCombinesTheInputsWithTheWeightsTheGeometryRealizes)
{
    const auto d = read(design({sources("acoustic.free-field")}, {{{"id", "mid"}, {"device", "field"}, {"activeOutputs", {"pm"}}},
                                                                 {{"id", "null"}, {"device", "field"}, {"activeOutputs", {"pn"}}}},
                               fieldEncodings()));
    OperationRequest q;
    q.operation = "interfere";
    q.configuration = "mid";
    q.inputs = {{"a", {0.4}}, {"b", {0.7}}};
    const json r = run(d, q);
    // On the bisector both paths are equal: the realized weights are 1 and 1, and the output decodes to a + b.
    EXPECT_NEAR(r["weights"][1]["realized"]["magnitude"].get<double>(), 1.0, 1e-12);
    EXPECT_NEAR(r["physical"]["decoded"]["re"].get<double>(), 1.1, 1e-12);
    EXPECT_LT(r["comparison"]["relativeError"].get<double>(), 1e-12);
    // The intensity is that of the combined field: (0.4 + 0.7)^2 against 0.4^2 + 0.7^2 of the parts.
    const double combined = r["intensity"]["combinedFieldSquared"], parts = r["intensity"]["sumOfPartsSquared"];
    EXPECT_NEAR(combined / parts, 1.21 / 0.65, 1e-9);
    EXPECT_LT(r["intensity"]["linearity"].get<double>(), 1e-12);
    EXPECT_GT(r["energy"]["suppliedPower"].get<double>(), 0.0);
    // Where the paths differ by half a wavelength, the same inputs subtract: the configuration realizes another weight.
    q.configuration = "null";
    q.operation = "cancel";
    q.inputs = {{"a", {0.5}}, {"b", {0.5}}};
    const json c = run(d, q);
    // The requested weight -1 is realized as H2 / H1 = -r1 / r2: the right phase, the amplitude the
    // two path lengths give, so the suppression is |1 - r1 / r2| and no deeper.
    const double x = d.devices[0].network.nodes[3].parameters["position"][0].get<double>();
    const double r1 = std::hypot(x + 0.3, 1.0), r2 = std::hypot(x - 0.3, 1.0);
    EXPECT_NEAR(std::abs(c["weights"][1]["realized"]["phase"].get<double>()), kPi, 1e-9);
    EXPECT_NEAR(c["weights"][1]["realized"]["magnitude"].get<double>(), r1 / r2, 1e-9);
    EXPECT_NEAR(c["suppressionDb"].get<double>(), 20.0 * std::log10(std::abs(1.0 - r1 / r2)), 1e-9);
    EXPECT_LT(c["suppressionDb"].get<double>(), -10.0);
}

TEST(ComputingOperations, ANetworkConvolvesItsInputWithItsOwnImpulseResponse)
{
    const auto d = read(design({coupledPair()}, {{{"id", "on"}, {"device", "pair"}}}));
    OperationRequest q;
    q.operation = "conv";
    q.configuration = "on";
    q.sampleRateHz = 4000.0;
    const json r = run(d, q);
    EXPECT_LT(r["comparison"]["relativeRms"].get<double>(), 0.02);
    EXPECT_GT(r["comparison"]["correlation"].get<double>(), 0.999);
    EXPECT_EQ(r["reference"]["record"]["computation"], "digital");
    EXPECT_FALSE(r["validity"].empty());
}

TEST(ComputingOperations, TheRealizedMatrixIsKeptApartFromTheNumericOne)
{
    const auto d = read(design({coupledPair()}, {{{"id", "on"}, {"device", "pair"}}}));
    OperationRequest q;
    q.operation = "matrix";
    q.configuration = "on";
    const json r = run(d, q);
    EXPECT_EQ(r["physical"]["realizedMatrices"].size(), 2u);
    EXPECT_LT(r["comparison"]["relativeRms"].get<double>(), 1e-12);  // the same linear model: consistency, not independence
    EXPECT_EQ(r["reference"]["record"]["computation"], "digital");
    EXPECT_NE(r["reference"]["note"].get<std::string>().find("numerically applied"), std::string::npos);
}

TEST(ComputingOperations, DelayPhaseAndCorrelationAreReadFromTheRealizedResponse)
{
    const auto d = read(design({sources("acoustic.free-field"), singleResonator(), coupledPair()},
                               {{{"id", "mid"}, {"device", "field"}, {"activeInputs", {"q1"}}, {"activeOutputs", {"pm"}}},
                                {{"id", "one"}, {"device", "one"}},
                                {{"id", "pair"}, {"device", "pair"}}},
                               fieldEncodings()));
    OperationRequest q;
    q.operation = "late";
    q.configuration = "mid";
    q.frequenciesHz = {1000.0};
    const json delay = run(d, q);
    EXPECT_NEAR(delay["physical"]["groupDelay"].get<double>(), std::hypot(0.3, 1.0) / acoustics::Medium().soundSpeed, 1e-6);
    q.operation = "turn";
    q.configuration = "one";
    q.outputChannel = "x";
    const json phase = run(d, q);
    const double m = 0.1, k = m * std::pow(2.0 * kPi * 100.0, 2), c = 2.0 * kPi * 2.0 * m, w = 2.0 * kPi * 110.0;
    EXPECT_NEAR(phase["physical"]["phase"].get<double>(), std::arg(1.0 / std::complex<double>(k - m * w * w, w * c)), 1e-12);
    q.operation = "corr";
    q.configuration = "pair";
    q.outputChannel.clear();
    const json corr = run(d, q);
    EXPECT_EQ(corr["hybrid"]["record"]["computation"], "hybrid");
    EXPECT_NE(corr["note"].get<std::string>().find("no physical correlator"), std::string::npos);
}

TEST(ComputingOperations, WhatABackendDoesNotExecuteIsRefusedNotSubstituted)
{
    const auto d = read(design({coupledPair(), sources("acoustic.free-field")}, {{{"id", "on"}, {"device", "pair"}}, {{"id", "f"}, {"device", "field"}}}, fieldEncodings()));
    OperationRequest q;
    q.operation = "switch";  // threshold: a nonlinear operation
    q.configuration = "on";
    auto r = runComputingOperation(d, q);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("nothing is substituted"), std::string::npos);
    q.operation = "bp";
    q.configuration = "f";
    EXPECT_FALSE(runComputingOperation(d, q));
    // The catalog says the same: every implemented operation of a backend is one it executes.
    for (const auto& b : kinds(CatalogSection::Backend)) {
        if (b.status != "implemented")
            continue;
        const auto& executed = executedOperations(b.id);
        for (const auto& op : b.extra.value("operations", json::array()))
            EXPECT_NE(std::find(executed.begin(), executed.end(), op.get<std::string>()), executed.end()) << b.id << " lists " << op;
    }
}
