// Distributed physical systems, stage 3 (RES-DPS-014..020, REQ-CHAT-20261128-175): local sensing and
// estimation, messages and wave-mediated channels, clocks and synchronization, the four coordination
// architectures as execution models, and their stability. The expectations are closed forms computed
// here (the monopole field, noncoherent FSK detection, the phase a clock offset makes, the coherence of
// a conjugated array, the roots of the correction loop, consensus eigenvalues) or statistics of the
// stated noise.
#include "coupling/DistributedCoordination.h"
#include "coupling/DistributedMessaging.h"
#include "coupling/DistributedNetwork.h"
#include "coupling/DistributedSensing.h"
#include "distributed/DistributedSystem.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string_view>

using namespace resonant;
using namespace resonant::distributed;
using namespace resonant::coupling;

namespace {

constexpr double kPi = 3.14159265358979323846;
const Complex J(0.0, 1.0);
constexpr double kRho = 1.204, kC = 343.0;

Quantity q(double value, std::string unit) { return Quantity{value, std::move(unit)}; }

SensorCharacteristics quietMic(double noise = 1e-4, double rate = 48000.0)
{
    SensorCharacteristics c;
    c.sampleRateHz = rate;
    c.noiseRms = noise;
    return c;
}

PolicyDeclaration policy(const std::string& law, const std::string& kind, double rate, std::vector<MessageKind> sends = {})
{
    PolicyDeclaration p;
    p.id = law;
    p.kind = kind;
    p.controlLaw = law;
    p.updateRateHz = rate;
    p.sends = std::move(sends);
    p.failureBehaviour = "holds its last command";
    p.status = "implemented";
    return p;
}

// A node with an acoustic aperture (sensor and actuator there) and a message port.
Node node(const std::string& id, Vec3 x, double maximum, std::optional<SensorCharacteristics> mic = quietMic())
{
    Node n;
    n.identity.id = id;
    n.position = x;
    n.fidelity = Fidelity::Analytical;
    n.interfaces = {{"mouth", "aperture", Domain::Acoustic, "aperture", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt},
                    {"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    if (maximum > 0.0)
        n.control.actuators = {{"driver", "volume-velocity", "m^3/s", "mouth", std::nullopt, maximum, false, 0.0}};
    if (mic)
        n.control.sensors = {{"mic", "pressure", "Pa", "mouth", "", mic}};
    return n;
}

Node controller(const std::string& id, Vec3 x)
{
    Node n;
    n.identity.id = id;
    n.position = x;
    n.kind = NodeKind::SignalProcessor;
    n.interfaces = {{"radio", "port", Domain::Information, "port", {0, 0, 0}, {0, 0, 1}, std::nullopt, std::nullopt}};
    return n;
}

PhysicalCoupling air(const std::string& a, const std::string& b)
{
    PhysicalCoupling c;
    c.identity.id = a + "-" + b;
    c.mechanism = Mechanism::AcousticPropagation;
    c.from = {a, "mouth"};
    c.to = {b, "mouth"};
    c.model = "acoustic.freefield.point";
    return c;
}

InformationChannel radio(const std::string& from, std::vector<std::string> to, std::vector<MessageKind> carries, double latency = 2e-3)
{
    InformationChannel c;
    c.identity.id = "radio-" + from;
    c.from = from;
    c.to = std::move(to);
    c.carries = std::move(carries);
    c.latency = q(latency, "s");
    c.bandwidth = q(250e3, "Hz");
    c.energyPerBit = q(50e-9, "J");
    return c;
}

const std::vector<MessageKind> kAll{MessageKind::Measurement, MessageKind::StateEstimate, MessageKind::Synchronization,
                                    MessageKind::ObjectiveUpdate, MessageKind::ControlProposal, MessageKind::ConfigurationUpdate,
                                    MessageKind::HealthStatus, MessageKind::FaultNotification, MessageKind::Acknowledgment};

// Four emitters on a line, a target 2 m away, a controller; every node can message every other.
System focusing(const std::string& architecture, const std::string& emitterLaw, const std::string& emitterKind)
{
    System s;
    s.identity.id = "focus-" + architecture;
    s.name = s.identity.id;
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    Node target = node("T", {0.1, 2.0, 0.0}, 1e-3);
    target.control.policy = policy("pilot", "fixed-rule", 50.0, {MessageKind::Measurement});
    s.nodes = {target};
    const double xs[4] = {-0.6, -0.15, 0.3, 0.7};
    for (int i = 0; i < 4; ++i) {
        Node e = node("E" + std::to_string(i + 1), {xs[i], 0.0, 0.05 * i}, 2e-3);
        if (!emitterLaw.empty())
            e.control.policy = policy(emitterLaw, emitterKind, 20.0, {MessageKind::HealthStatus});
        s.nodes.push_back(e);
    }
    s.nodes.push_back(controller("C", {0.0, -1.0, 0.0}));
    std::vector<std::string> acoustic{"T", "E1", "E2", "E3", "E4"};
    for (size_t i = 0; i < acoustic.size(); ++i)
        for (size_t j = i + 1; j < acoustic.size(); ++j)
            s.couplings.push_back(air(acoustic[i], acoustic[j]));
    for (const auto& n : s.nodes) {
        std::vector<std::string> others;
        for (const auto& m : s.nodes)
            if (m.identity.id != n.identity.id)
                others.push_back(m.identity.id);
        s.channels.push_back(radio(n.identity.id, others, kAll));
    }
    Coordination c;
    c.architecture = architecture;
    c.central = "C";
    c.target = "T";
    if (architecture == "hierarchical")
        c.groups = {{"E1", "E2"}, {"E3", "E4"}};
    s.coordination = c;
    return s;
}

Complex green(double f, double r) { return J * 2.0 * kPi * f * kRho * std::exp(-J * 2.0 * kPi * f / kC * r) / (4.0 * kPi * r); }

bool contains(const std::vector<std::string>& lines, std::string_view part)
{
    return std::any_of(lines.begin(), lines.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; });
}

long flow(const CoordinationRecord& r, const std::string& key)
{
    const auto it = r.messageFlow.find(key);
    return it == r.messageFlow.end() ? 0 : it->second;
}

}  // namespace

TEST(DistributedControl, ASensorMeasuresThroughItsClockAndItsCharacteristics)
{
    const double f = 1000.0, dt = 0.01;
    SensorDeclaration d{"mic", "pressure", "Pa", "mouth", "", std::nullopt};
    // An ideal instrument reads the phasor against its clock: P e^{-j w delta}.
    auto ideal = PhasorSensor::create(d, dt, 1);
    ASSERT_TRUE(ideal.ok()) << ideal.message();
    const Complex P(0.3, -0.2);
    const double delta = 37e-6;
    auto r = ideal.value().sample(0.0, P, delta, f, dt);
    ASSERT_TRUE(r && r->valid);
    EXPECT_LT(std::abs(r->value - P * std::exp(-J * 2.0 * kPi * f * delta)), 1e-12);
    EXPECT_NEAR(timingPhaseError(f, delta), 2.0 * kPi * f * delta, 1e-15);
    // Bias, drift, latency, saturation, a dropout and a stuck failure.
    SensorCharacteristics c;
    c.bias = 0.01;
    c.driftPerSecond = 0.02;
    c.latency = 0.025;
    c.rangeMin = -0.25;
    c.rangeMax = 0.25;
    c.dropouts = {{0.1, 0.12}};
    c.failsAt = 0.3;
    c.failureMode = "stuck";
    d.characteristics = c;
    auto s = PhasorSensor::create(d, dt, 2);
    ASSERT_TRUE(s.ok()) << s.message();
    std::optional<PhasorReading> before;
    for (int k = 0; k <= 40; ++k) {
        const double t = k * dt;
        auto x = s.value().sample(t, Complex(0.1, 0.2), 0.0, f, dt);
        ASSERT_TRUE(x.has_value());
        EXPECT_NEAR(x->availableAt - x->sampledAt, 0.025, 1e-12);
        if (t >= 0.1 - 1e-9 && t < 0.12 - 1e-9) {
            EXPECT_FALSE(x->valid) << t;
        } else if (t < 0.3 - 1e-9) {
            ASSERT_TRUE(x->valid) << t;
            EXPECT_NEAR(x->value.real(), 0.1 + 0.01 + 0.02 * t, 1e-12) << t;
            EXPECT_NEAR(x->value.imag(), std::min(0.25, 0.2 + 0.01 + 0.02 * t), 1e-12) << t;  // saturates
            EXPECT_EQ(x->clipped, 0.2 + 0.01 + 0.02 * t > 0.25);
            before = x;
        } else {
            ASSERT_TRUE(x->valid);
            EXPECT_TRUE(x->stuck);
            EXPECT_EQ(x->value, before->value);
        }
    }
    // A dead sensor gives nothing after its failure.
    c.failureMode = "dead";
    d.characteristics = c;
    auto dead = PhasorSensor::create(d, dt, 3);
    ASSERT_TRUE(dead.ok());
    auto late = dead.value().sample(0.35, Complex(0.1, 0.0), 0.0, f, dt);
    ASSERT_TRUE(late.has_value());
    EXPECT_FALSE(late->valid);
}

TEST(DistributedControl, TheLocalEstimateIsNotTheMeasurementAndItsErrorIsMeasured)
{
    // A constant phasor read with white noise: the filter's error falls well below the noise, and its
    // normalized innovation squared averages its two degrees of freedom when the stated noise is the true one.
    SensorDeclaration d{"mic", "pressure", "Pa", "mouth", "", quietMic(0.02, 0.0)};
    auto s = PhasorSensor::create(d, 0.01, 11);
    ASSERT_TRUE(s.ok());
    const double sigma = s.value().standardUncertainty();
    EXPECT_NEAR(sigma, 0.02, 1e-15);
    auto e = PhasorEstimator::create(sigma * sigma, 0.0, Complex(0.0), 1.0);
    ASSERT_TRUE(e.ok()) << e.message();
    const Complex truth(0.4, -0.1);
    double nis = 0.0, measurementError = 0.0;
    int n = 0;
    for (int k = 0; k < 400; ++k) {
        auto r = s.value().sample(k * 0.01, truth, 0.0, 500.0, 0.01);
        ASSERT_TRUE(r && r->valid);
        ASSERT_TRUE(e.value().update(r->value).ok());
        measurementError += std::norm(r->value - truth);
        if (k >= 10) {
            nis += e.value().innovationNorm();
            ++n;
        }
    }
    EXPECT_NEAR(std::sqrt(measurementError / 400.0), sigma * std::sqrt(2.0), 0.15 * sigma);
    EXPECT_LT(std::abs(e.value().estimate() - truth), 0.25 * sigma);
    EXPECT_NEAR(nis / n, 2.0, 0.35);
    EXPECT_NEAR(e.value().variance(), sigma * sigma / 400.0, 0.2 * sigma * sigma / 400.0);
}

TEST(DistributedControl, MessagesFollowTheProtocolOnADigitalChannel)
{
    System s = focusing("centralized", "", "");
    s.channels[0].lossProbability = 0.3;  // T's radio
    MessagingOptions o;
    o.seed = 5;
    o.maximumAge = 0.004;
    auto created = MessageNetwork::create(s, o);
    ASSERT_TRUE(created.ok()) << created.message();
    MessageNetwork& net = created.value();
    // Latency: the stated latency plus the message's bits over the bandwidth.
    EXPECT_NEAR(net.latencyOf("radio-T", 64), 2e-3 + 64.0 / 250e3, 1e-15);
    // Loss: about the stated fraction of many messages.
    for (int k = 0; k < 2000; ++k) {
        Message m;
        m.kind = MessageKind::Measurement;
        m.from = "T";
        m.to = "C";
        m.channel = "radio-T";
        m.stamp = k * 1e-3;
        ASSERT_TRUE(net.send(m, k * 1e-3));
    }
    auto received = net.receive("C", 10.0, 10.0);
    const auto& st = net.statistics().at("radio-T");
    EXPECT_EQ(st.sent, 2000);
    EXPECT_EQ(st.lost + st.delivered, 2000 - st.expired);
    EXPECT_NEAR(static_cast<double>(st.lost) / 2000.0, 0.3, 0.035);
    EXPECT_NEAR(st.energy, 2000 * 64 * 50e-9, 1e-12);
    // Sequence numbers count per sender; a channel that does not join the nodes or carry the kind refuses.
    ASSERT_FALSE(received.empty());
    EXPECT_GT(received.back().message.sequence, received.front().message.sequence);
    Message wrong;
    wrong.kind = MessageKind::Measurement;
    wrong.from = "E1";
    wrong.to = "C";
    wrong.channel = "radio-T";
    EXPECT_FALSE(net.send(wrong, 0.0));
    // Expiry by the receiver's clock, and stale flags.
    auto fresh = MessageNetwork::create(s, o);
    ASSERT_TRUE(fresh.ok());
    Message m;
    m.kind = MessageKind::Measurement;
    m.from = "E1";
    m.to = "C";
    m.channel = "radio-E1";
    m.stamp = 0.0;
    m.expiresAfter = 0.01;
    ASSERT_TRUE(fresh.value().send(m, 0.0));
    EXPECT_TRUE(fresh.value().receive("C", 1.0, 1.0).empty());  // C's clock says 1 s: expired
    EXPECT_EQ(fresh.value().statistics().at("radio-E1").expired, 1);
    m.expiresAfter = 0.0;
    ASSERT_TRUE(fresh.value().send(m, 0.0));
    auto late = fresh.value().receive("C", 1.0, 0.0021 + 0.003);
    ASSERT_EQ(late.size(), 1u);
    EXPECT_TRUE(late[0].stale);
}

TEST(DistributedControl, AReliableMessageIsRepeatedAndTheDuplicateDropped)
{
    // C -> E1 reliable; E1's acknowledgment channel loses everything, so C repeats and E1 sees duplicates.
    System s = focusing("centralized", "", "");
    for (auto& ch : s.channels)
        if (ch.from == "E1")
            ch.lossProbability = 1.0;
    MessagingOptions o;
    o.attempts = 3;
    auto created = MessageNetwork::create(s, o);
    ASSERT_TRUE(created.ok());
    MessageNetwork& net = created.value();
    Message m;
    m.kind = MessageKind::ConfigurationUpdate;
    m.from = "C";
    m.to = "E1";
    m.channel = "radio-C";
    m.reliable = true;
    m.topic = "phase";
    m.payload = {1.0};
    ASSERT_TRUE(net.send(m, 0.0));
    int delivered = 0;
    for (int k = 1; k <= 100; ++k) {
        const double t = k * 1e-3;
        net.retransmit(t);
        delivered += static_cast<int>(net.receive("E1", t, t).size());
    }
    EXPECT_EQ(delivered, 1);
    EXPECT_EQ(net.statistics().at("radio-C").retransmissions, 2);
    EXPECT_EQ(net.statistics().at("radio-C").duplicates, 2);
}

TEST(DistributedControl, AWaveMediatedChannelDetectsWithTheErrorRateOfItsPhysics)
{
    // E1 signals to E2 through the air by binary FSK; the received amplitude is the monopole field of the
    // signalling flow, and the error probability is noncoherent BFSK, P_s = exp(-Es / 2 N0) / 2.
    const double f = 2000.0, Q = 2e-5, sigma = 0.02, fs = 48000.0, rate = 500.0;
    System s;
    s.identity.id = "wave";
    s.environment.properties = {{"density", q(kRho, "kg/m^3")}, {"sound-speed", q(kC, "m/s")}};
    Node a = node("E1", {0, 0, 0}, 1e-3, std::nullopt);
    Node b = node("E2", {3.0, 0, 0}, 0.0, quietMic(sigma, fs));
    s.nodes = {a, b};
    s.couplings = {air("E1", "E2")};
    InformationChannel ch;
    ch.identity.id = "song";
    ch.from = "E1";
    ch.to = {"E2"};
    ch.carries = {MessageKind::Measurement};
    ch.transport = Transport::Acoustic;
    ch.couplings = {"E1-E2"};
    ch.signalling = WaveSignalling{f, rate, 2, Q};
    s.channels = {ch};
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    MessagingOptions o;
    o.seed = 9;
    auto created = MessageNetwork::create(s, o);
    ASSERT_TRUE(created.ok()) << created.message();
    MessageNetwork& net = created.value();
    const double A = std::abs(green(f, 3.0) * Q);
    const double esN0 = A * A / rate * fs / (4.0 * sigma * sigma);
    const auto& st = net.statistics().at("song");
    EXPECT_NEAR(st.esOverN0.at("E2"), esN0, 1e-9 * esN0);
    const double ps = 0.5 * std::exp(-esN0 / 2.0);
    EXPECT_NEAR(st.messageErrorProbability.at("E2"), 1.0 - std::pow(1.0 - ps, 64), 1e-12);
    // The power its actuator injects while it signals: rho c k^2 Q^2 / 8 pi (E2 is rigid: no scattering).
    const double k = 2 * kPi * f / kC;
    EXPECT_NEAR(st.transmitPower, kRho * kC * k * k * Q * Q / (8 * kPi), 1e-12 * st.transmitPower);
    // Many messages arrive with the predicted probability, after the travel time and their symbols.
    const double expectedSuccess = std::pow(1.0 - ps, 64);
    int arrived = 0;
    double latency = 0.0;
    for (int i = 0; i < 1000; ++i) {
        Message m;
        m.kind = MessageKind::Measurement;
        m.from = "E1";
        m.to = "E2";
        m.channel = "song";
        m.bits = 64;
        ASSERT_TRUE(net.send(m, i * 1.0));
        auto got = net.receive("E2", i * 1.0 + 0.5, i * 1.0 + 0.5);
        arrived += static_cast<int>(got.size());
        if (!got.empty())
            latency = got[0].arrivedAt - i * 1.0;
    }
    const double sd = std::sqrt(1000 * expectedSuccess * (1 - expectedSuccess));
    EXPECT_NEAR(arrived, 1000 * expectedSuccess, 4 * sd + 1);
    EXPECT_NEAR(latency, 3.0 / kC + 64 / rate, 1e-12);
    EXPECT_NEAR(net.statistics().at("song").energy, 1000 * st.transmitPower * 64 / rate, 1e-9 * net.statistics().at("song").energy);
    // A digital channel cannot claim to be a wave.
    s.channels[0].transport = Transport::Digital;
    EXPECT_FALSE(s.validate().ok());
}

TEST(DistributedControl, PhaseConjugationFocusesWithoutMessagesAndLosesWhatTheClocksPredict)
{
    System s = focusing("decentralized", "phase-conjugation", "state-dependent");
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 1.0;
    o.pilotPeriod = 0.5;
    o.idealClocks = true;
    auto ideal = runCoordination(s, o);
    ASSERT_TRUE(ideal.ok()) << ideal.message();
    EXPECT_GT(ideal.value().finalEfficiency, 0.995);
    EXPECT_EQ(flow(ideal.value(), "C -> E1: configuration-update"), 0);  // no central command
    EXPECT_TRUE(contains(ideal.value().decisions, "from the pilot"));
    // With clock offsets every emitter's phase is off by twice its offset: the closed-form coherence.
    const double offsets[4] = {0.0, 60e-6, -45e-6, 110e-6};
    for (int i = 0; i < 4; ++i)
        s.nodes[static_cast<size_t>(i + 1)].control.clock.offset = offsets[i];
    s.nodes[0].control.clock.offset = 25e-6;  // the target's own offset is common to all: it does not matter
    o.idealClocks = false;
    auto skewed = runCoordination(s, o);
    ASSERT_TRUE(skewed.ok()) << skewed.message();
    auto network = solveNetwork(s, 1000.0, {});
    ASSERT_TRUE(network.ok());
    std::vector<double> weights, offs;
    for (int i = 0; i < 4; ++i) {
        const std::string input = "E" + std::to_string(i + 1) + "/driver";
        for (size_t k = 0; k < network.value().inputs.size(); ++k)
            if (network.value().inputs[k].id == input)
                weights.push_back(2e-3 * std::abs(network.value().H(0, static_cast<int>(k))));
        offs.push_back(offsets[i]);
    }
    const double coherence = conjugationCoherence(weights, offs, 1000.0);
    EXPECT_LT(coherence, 0.9);
    EXPECT_NEAR(skewed.value().finalEfficiency, coherence, 0.01);
    EXPECT_NEAR(expectedConjugationCoherence(1000.0, 50e-6), std::exp(-std::pow(4 * kPi * 1000 * 50e-6, 2)), 1e-15);
    // True, measured and estimated values are kept apart, and the estimation error is measured.
    EXPECT_GT(skewed.value().measurementError, 0.0);
    EXPECT_GT(skewed.value().estimationError, 0.0);
    EXPECT_TRUE(contains(skewed.value().assumptions, "own clock"));
}

TEST(DistributedControl, CentralPhaseSteppingMeasuresThroughTheOffsetsThatDefeatTheOpenLoopModel)
{
    const double offsets[4] = {0.0, 90e-6, -70e-6, 150e-6};
    const auto withOffsets = [&](System s) {
        for (int i = 0; i < 4; ++i)
            s.nodes[static_cast<size_t>(i + 1)].control.clock.offset = offsets[i];
        return s;
    };
    System stepping = withOffsets(focusing("centralized", "hold", "fixed-rule"));
    stepping.nodes.back().control.policy = policy("phase-stepping", "cooperative-rule", 20.0);
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 16.0;
    o.passes = 2;
    for (int i = 1; i <= 4; ++i)
        o.initialCommands["E" + std::to_string(i) + "/driver"] = Complex(2e-3, 0.0);
    auto run = runCoordination(stepping, o);
    ASSERT_TRUE(run.ok()) << run.message();
    EXPECT_GT(run.value().finalEfficiency, 0.97);
    // Its information came through messages: the target's measurements to C, C's commands to the emitters.
    EXPECT_GT(flow(run.value(), "T -> C: measurement"), 10);
    EXPECT_GE(flow(run.value(), "C -> E3: configuration-update"), 8);
    EXPECT_TRUE(contains(run.value().decisions, "phase stepping"));
    EXPECT_GT(run.value().communicationEnergy, 0.0);
    // The open-loop model sets -arg(H) against each node's clock: it misses by one offset per node.
    System model = withOffsets(focusing("centralized", "hold", "fixed-rule"));
    model.nodes.back().control.policy = policy("model-phase", "model-predictive", 20.0);
    o.duration = 1.0;
    auto open = runCoordination(model, o);
    ASSERT_TRUE(open.ok()) << open.message();
    auto network = solveNetwork(model, 1000.0, {});
    ASSERT_TRUE(network.ok());
    Complex sum = 0.0;
    double total = 0.0;
    for (int i = 0; i < 4; ++i) {
        const double wgt = 2e-3 * std::abs(network.value().H(0, i + 1));
        sum += wgt * std::exp(J * 2.0 * kPi * 1000.0 * offsets[i]);
        total += wgt;
    }
    EXPECT_NEAR(open.value().finalEfficiency, std::norm(sum) / (total * total), 1e-3);
    // Without the target's reports the central controller cannot step, and says so.
    System deaf = withOffsets(focusing("centralized", "hold", "fixed-rule"));
    deaf.nodes.back().control.policy = policy("phase-stepping", "cooperative-rule", 20.0);
    deaf.channels.erase(deaf.channels.begin());  // T's radio
    o.duration = 2.0;
    auto blind = runCoordination(deaf, o);
    ASSERT_TRUE(blind.ok()) << blind.message();
    EXPECT_TRUE(contains(blind.value().warnings, "no channel brings it the target's measurements"));
}

TEST(DistributedControl, HierarchicalGroupsStepUnderTheirSupervisor)
{
    System s = focusing("hierarchical", "hold", "fixed-rule");
    s.nodes[1].control.policy = policy("phase-stepping", "cooperative-rule", 20.0);  // E1 leads E1, E2
    s.nodes[3].control.policy = policy("phase-stepping", "cooperative-rule", 20.0);  // E3 leads E3, E4
    s.nodes.back().control.policy = policy("phase-stepping", "cooperative-rule", 20.0);  // C supervises
    s.nodes[2].control.clock.offset = 80e-6;
    s.nodes[4].control.clock.offset = -60e-6;
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 20.0;
    for (int i = 1; i <= 4; ++i)
        o.initialCommands["E" + std::to_string(i) + "/driver"] = Complex(2e-3, 0.0);
    auto run = runCoordination(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& r = run.value();
    EXPECT_GT(r.finalEfficiency, 0.97);
    EXPECT_GE(flow(r, "C -> E1: objective-update"), 1);  // the turn
    EXPECT_GE(flow(r, "E1 -> C: health-status"), 1);     // done
    EXPECT_GE(flow(r, "E1 -> E2: configuration-update"), 4);
    EXPECT_GE(flow(r, "C -> E3: configuration-update"), 4);  // the group's common phase
    EXPECT_EQ(flow(r, "C -> E2: configuration-update"), 0);  // never past the regional controller
    EXPECT_TRUE(contains(r.decisions, "gives E3 its turn"));
}

TEST(DistributedControl, TheHybridSupervisorOrdersAPilotWhenTheEnvironmentChanges)
{
    // At 1 s the target moves; the conjugated phases no longer focus on it. Alone the nodes wait for the
    // next scheduled pilot (at 4 s); the supervisor sees the target's reports fall and orders one at once.
    const auto build = [](const std::string& architecture) {
        System s = focusing(architecture, "phase-conjugation", "state-dependent");
        if (architecture == "hybrid")
            s.nodes.back().control.policy = policy("supervise", "cooperative-rule", 20.0);
        return s;
    };
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 6.0;
    o.pilotPeriod = 4.0;
    o.degradation = 0.7;
    o.moves = {{1.0, "T", Vec3(0.6, 1.7, 0.1)}};
    auto alone = runCoordination(build("decentralized"), o);
    auto supervised = runCoordination(build("hybrid"), o);
    ASSERT_TRUE(alone.ok()) << alone.message();
    ASSERT_TRUE(supervised.ok()) << supervised.message();
    EXPECT_TRUE(contains(supervised.value().decisions, "orders a pilot"));
    EXPECT_TRUE(contains(alone.value().decisions, "moved"));
    EXPECT_GT(supervised.value().meanEfficiency, alone.value().meanEfficiency + 0.1);
    EXPECT_GE(flow(supervised.value(), "C -> T: objective-update"), 1);
    // Between 1.5 s and 4 s the supervised network is focused again; the other is not.
    const auto efficiencyAt = [](const CoordinationRecord& r, double t) {
        const size_t i = static_cast<size_t>(std::lround(t / r.epoch));
        return std::pow(r.targetTrue[i] / r.optimum[i], 2);
    };
    EXPECT_GT(efficiencyAt(supervised.value(), 2.0), 0.95);
    EXPECT_LT(efficiencyAt(alone.value(), 2.0), 0.8);
}

TEST(DistributedControl, SynchronizationConvergesWhereTheLoopAnalysisSaysItDoes)
{
    // The closed forms of the correction loop z^{d+1} - z^d + g.
    EXPECT_TRUE(delayedCorrectionStability(1.0, 0).stable);
    EXPECT_TRUE(delayedCorrectionStability(1.9, 0).stable);
    EXPECT_FALSE(delayedCorrectionStability(2.1, 0).stable);
    EXPECT_TRUE(delayedCorrectionStability(0.9, 1).stable);
    EXPECT_FALSE(delayedCorrectionStability(1.1, 1).stable);
    EXPECT_NEAR(delayedCorrectionStability(0.5, 0).spectralRadius, 0.5, 1e-12);
    // Reference synchronization in a run: gain 1 removes the offsets (to the jitter); gain 2.5 diverges.
    System s = focusing("decentralized", "hold", "fixed-rule");
    const double offsets[6] = {30e-6, -200e-6, 150e-6, 80e-6, -40e-6, 0.0};
    for (size_t i = 0; i < s.nodes.size(); ++i) {
        s.nodes[i].control.clock.offset = offsets[i];
        s.nodes[i].control.clock.jitterRms = 1e-6;
    }
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 1.0;
    o.synchronization = "reference";
    o.referenceClock = "C";
    o.synchronizationPeriod = 0.1;
    o.synchronizationGain = 1.0;
    auto good = runCoordination(s, o);
    ASSERT_TRUE(good.ok()) << good.message();
    for (const auto& n : good.value().nodes)
        EXPECT_LT(std::abs(n.clockOffset.back()), 6e-6) << n.node;
    o.synchronizationGain = 2.5;
    auto bad = runCoordination(s, o);
    ASSERT_TRUE(bad.ok());
    EXPECT_GT(std::abs(bad.value().nodes[1].clockOffset.back()), 1e-3);
    // Consensus over the radio graph (complete, six nodes: lambda_max = 6): stable below eps = 1/3.
    std::vector<std::string> order;
    const Eigen::MatrixXd L = informationLaplacian(s, MessageKind::Synchronization, &order);
    EXPECT_EQ(order.size(), 6u);
    EXPECT_TRUE(consensusStability(L, 0.3).stable);
    EXPECT_FALSE(consensusStability(L, 0.35).stable);
    o.synchronization = "consensus";
    o.consensusStep = 0.1;
    auto agree = runCoordination(s, o);
    ASSERT_TRUE(agree.ok()) << agree.message();
    double mean0 = 0.0, spreadEnd = 0.0, meanEnd = 0.0;
    for (size_t i = 0; i < 6; ++i) {
        mean0 += offsets[i] / 6.0;
        meanEnd += agree.value().nodes[i].clockOffset.back() / 6.0;
    }
    for (size_t i = 0; i < 6; ++i)
        spreadEnd = std::max(spreadEnd, std::abs(agree.value().nodes[i].clockOffset.back() - meanEnd));
    EXPECT_LT(spreadEnd, 5e-6);                     // they agree
    EXPECT_NEAR(meanEnd, mean0, 5e-6);              // on the mean (the agreement mode is neutral)
    o.consensusStep = 0.4;
    auto apart = runCoordination(s, o);
    ASSERT_TRUE(apart.ok());
    double spreadApart = 0.0;
    for (size_t i = 0; i < 6; ++i)
        spreadApart = std::max(spreadApart, std::abs(apart.value().nodes[i].clockOffset.back()));
    EXPECT_GT(spreadApart, 1e-3);
    // Local stability of an iteration at its fixed point, and only local.
    const auto map = [](const Eigen::VectorXd& x) {
        Eigen::VectorXd y(2);
        y << 0.5 * x(0) + 0.1 * x(1) * x(1), 0.2 * x(1);
        return y;
    };
    auto local = iterationStability(map, Eigen::VectorXd::Zero(2));
    EXPECT_TRUE(local.stable);
    EXPECT_NEAR(local.spectralRadius, 0.5, 1e-6);
    EXPECT_NE(local.scope.find("no global statement"), std::string::npos);
}

TEST(DistributedControl, PoliciesDeclareTheirExecutableLawsAndALearnedOneHasNone)
{
    System s = focusing("centralized", "phase-conjugation", "state-dependent");
    ASSERT_TRUE(s.validate().ok()) << s.validate().message();
    const auto refused = [&](auto change) {
        System t = s;
        change(t);
        return !t.validate().ok();
    };
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].control.policy->controlLaw = "magic"; }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].control.policy->kind = "cooperative-rule"; }));  // the law is state-dependent
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].control.policy->kind = "learned"; }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].control.policy->updateRateHz = 0.0; }));
    EXPECT_TRUE(refused([](System& t) { t.coordination->central = "nobody"; }));
    EXPECT_TRUE(refused([](System& t) { t.coordination->architecture = "anarchic"; }));
    EXPECT_TRUE(refused([](System& t) {
        t.coordination->architecture = "hierarchical";
        t.coordination->groups.clear();
    }));
    EXPECT_TRUE(refused([](System& t) { t.nodes[1].control.sensors[0].characteristics->failureMode = "melted"; }));
    // A declared policy without a law is kept, and the run says it was not executed.
    System declared = s;
    declared.nodes[1].control.policy->controlLaw.clear();
    declared.nodes[1].control.policy->kind = "learned";
    ASSERT_TRUE(declared.validate().ok()) << declared.validate().message();
    CoordinationOptions o;
    o.frequencyHz = 1000.0;
    o.epoch = 0.05;
    o.duration = 0.2;
    auto run = runCoordination(declared, o);
    ASSERT_TRUE(run.ok()) << run.message();
    EXPECT_TRUE(contains(run.value().notExecuted, "E1"));
    // Everything round-trips.
    auto again = System::fromJson(s.toJson());
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().toJson(), s.toJson());
    // The laws' catalogue states what each needs.
    for (const auto& law : coordinationLaws()) {
        EXPECT_FALSE(law.description.empty()) << law.id;
        EXPECT_FALSE(law.measurements.empty()) << law.id;
    }
}
