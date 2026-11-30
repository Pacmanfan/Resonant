// Information encoding, decoding and the readout chain (REQ-CHAT-20261128-144, RES-PHC-007..012,
// ADR-000259): round trips of every encoding, decoded uncertainties against seeded noise, symbol
// error rates against the noncoherent orthogonal M-ary formula, refusals with their reasons, and
// the sensor chain (noise, quantization, clipping, bandwidth, jitter, phase reference, latency,
// calibration, channel mismatch, cross-channel ratios).
#include "computing/ComputingDesign.h"
#include "computing/Encoding.h"
#include "computing/Readout.h"
#include "dsp/SpectralEstimation.h"
#include "optimization/Random.h"

#include <gtest/gtest.h>

#include <cmath>
#include <complex>
#include <numbers>

using namespace resonant;
using namespace resonant::computing;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kFs = 8000.0;

// The catalog's example design with the encodings, representations and declared supports these
// tests use. The mechanical pair's two force inputs carry the encodings (the physics between
// input and output is not part of these tests: they read the encoded waveforms themselves).
json designJson()
{
    json j = exampleDesignJson();
    json& dev = j["devices"][0];
    dev["encodings"].push_back({{"kind", "time"}, {"channels", {"in1"}}, {"limits", {{"lowFrequency", 1.0}, {"highFrequency", 1000.0}}}});
    dev["encodings"].push_back({{"kind", "spatial"}, {"channels", {"in1", "in2"}}});
    dev["encodings"].push_back({{"kind", "multichannel"}, {"channels", {"in1", "in2"}}});
    json& reps = j["task"]["representations"];
    reps.push_back({{"id", "u"}, {"kind", "real-scalar"}, {"minimum", 0.0}, {"maximum", 2.0}, {"resolution", 0.01}});
    reps.push_back({{"id", "sym"}, {"kind", "symbols"}, {"length", 8}, {"alphabet", 4}});
    reps.push_back({{"id", "where"}, {"kind", "symbols"}, {"length", 1}, {"alphabet", 2}});
    reps.push_back({{"id", "ab"}, {"kind", "real-vector"}, {"length", 2}, {"minimum", -1.0}, {"maximum", 1.0}});
    json& enc = j["encodings"];
    enc.push_back({{"id", "amp-u"}, {"kind", "amplitude"}, {"representation", "u"}, {"device", "mech-pair"}, {"channels", {"in2"}},
                   {"parameters", {{"referenceAmplitude", 4.0}, {"carrierFrequency", 125.0}}}});
    enc.push_back({{"id", "ph-b"}, {"kind", "phase"}, {"representation", "b"}, {"device", "mech-pair"}, {"channels", {"in2"}},
                   {"parameters", {{"carrierFrequency", 100.0}, {"referencePhase", 0.3}, {"phaseRange", kPi}, {"amplitude", 2.0}}}});
    enc.push_back({{"id", "fsk"}, {"kind", "frequency"}, {"representation", "sym"}, {"device", "mech-pair"}, {"channels", {"in1"}},
                   {"parameters", {{"frequencies", {100.0, 140.0, 180.0, 220.0}}, {"toneDuration", 0.05}, {"amplitude", 1.0}}}});
    enc.push_back({{"id", "ppm"}, {"kind", "time"}, {"representation", "sym"}, {"device", "mech-pair"}, {"channels", {"in1"}},
                   {"parameters", {{"slotDuration", 0.025}, {"pulseDuration", 0.02}, {"carrierFrequency", 500.0}, {"amplitude", 1.0}}}});
    enc.push_back({{"id", "place"}, {"kind", "spatial"}, {"representation", "where"}, {"device", "mech-pair"}, {"channels", {"in1", "in2"}},
                   {"parameters", {{"carrierFrequency", 100.0}, {"amplitude", 1.0}}}});
    enc.push_back({{"id", "vec"}, {"kind", "multichannel"}, {"representation", "ab"}, {"device", "mech-pair"}, {"channels", {"in1", "in2"}},
                   {"parameters", {{"components", {{"in1", "amp-ab"}, {"in2", "ph-b"}}}}}});
    return j;
}

PhysicalComputingDesign design(const json& j = designJson())
{
    auto d = designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    auto issues = validateDesign(d.value());
    for (const auto& i : issues)
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

InformationEncoding encodingOf(const PhysicalComputingDesign& d, const std::string& id)
{
    for (const auto& e : d.encodings)
        if (e.id == id)
            return e;
    throw std::runtime_error("no encoding " + id);
}

// Adds seeded white noise of rms sigma to every channel.
SampledSignals noisy(SampledSignals s, double sigma, std::uint64_t seed)
{
    optimization::Random r(seed);
    for (auto& c : s.channels)
        for (double& v : c.samples)
            v += sigma * r.normal();
    return s;
}

double meanOf(const std::vector<double>& v)
{
    double s = 0.0;
    for (double x : v)
        s += x;
    return s / static_cast<double>(v.size());
}
double deviationOf(const std::vector<double>& v)
{
    const double m = meanOf(v);
    double s = 0.0;
    for (double x : v)
        s += (x - m) * (x - m);
    return std::sqrt(s / static_cast<double>(v.size() - 1));
}

}  // namespace

TEST(ComputingEncoding, AmplitudeEncodingRoundTripsSignedAndUnsignedValues)
{
    const auto d = design();
    for (double v : {-0.73, -0.01, 0.0, 0.42, 1.0}) {
        auto e = encode(d, encodingOf(d, "amp-ab"), {v}, {kFs, 0.32});
        ASSERT_TRUE(e) << e.message();
        EXPECT_TRUE(e.value().steady);
        EXPECT_DOUBLE_EQ(e.value().harmonic.frequencyHz, 100.0);
        EXPECT_NEAR(std::abs(e.value().harmonic.channels[0].amplitude), std::abs(v), 1e-12);  // reference amplitude 1 N, full scale 1
        auto r = decode(d, encodingOf(d, "amp-ab"), e.value().waveforms, {});
        ASSERT_TRUE(r) << r.message();
        EXPECT_NEAR(r.value().values[0], v, 1e-9) << v;
    }
    // Unsigned: [0, 2] onto [0, 4 N].
    auto e = encode(d, encodingOf(d, "amp-u"), {1.5}, {kFs, 0.0});
    ASSERT_TRUE(e) << e.message();
    EXPECT_NEAR(std::abs(e.value().harmonic.channels[0].amplitude), 3.0, 1e-12);
    EXPECT_EQ(e.value().waveforms.channels[0].unit, "N");
    auto r = decode(d, encodingOf(d, "amp-u"), e.value().waveforms, {});
    ASSERT_TRUE(r);
    EXPECT_NEAR(r.value().values[0], 1.5, 1e-9);
}

TEST(ComputingEncoding, TheDecodedUncertaintyIsTheDeviationSeededNoiseGives)
{
    const auto d = design();
    const auto& enc = encodingOf(d, "amp-ab");
    auto e = encode(d, enc, {0.6}, {kFs, 0.16});
    ASSERT_TRUE(e);
    const double sigma = 0.3;  // N per sample
    DecodeOptions o;
    o.noiseRms = sigma;
    std::vector<double> values, predicted;
    for (int k = 0; k < 400; ++k) {
        auto r = decode(d, enc, noisy(e.value().waveforms, sigma, 100 + static_cast<std::uint64_t>(k)), o);
        ASSERT_TRUE(r);
        values.push_back(r.value().values[0]);
        predicted.push_back(r.value().standardUncertainty[0]);
    }
    // sqrt(2 / N) sigma for the amplitude of a rectangular-window tone estimate over N samples.
    const double expected = std::sqrt(2.0 / (0.16 * kFs)) * sigma;
    EXPECT_NEAR(predicted[0], expected, 1e-12);
    EXPECT_NEAR(deviationOf(values) / expected, 1.0, 0.15);
    EXPECT_NEAR(meanOf(values), 0.6, 4.0 * expected / std::sqrt(400.0));
}

TEST(ComputingEncoding, PhaseEncodingRoundTripsThroughADelayAndAReferenceOffset)
{
    const auto d = design();
    const auto& enc = encodingOf(d, "ph-b");
    for (double v : {-0.9, 0.0, 0.5, 0.95}) {
        auto e = encode(d, enc, {v}, {kFs, 0.32});
        ASSERT_TRUE(e) << e.message();
        // phi0 + (v - min) / (max - min) * pi
        EXPECT_NEAR(std::arg(e.value().harmonic.channels[0].amplitude), std::remainder(0.3 + (v + 1.0) / 2.0 * kPi, 2.0 * kPi), 1e-12);
        // Delayed by 1.25 ms (ten samples): the decoder told the delay recovers the value.
        SampledSignals delayed = e.value().waveforms;
        auto& x = delayed.channels[0].samples;
        x.insert(x.begin(), 10, 0.0);
        DecodeOptions o;
        o.delay = 10.0 / kFs;
        auto r = decode(d, enc, delayed, o);
        ASSERT_TRUE(r) << r.message();
        EXPECT_NEAR(r.value().values[0], v, 1e-9) << v;
        // Not told, it reads the delay as a phase: 2 pi f d = 0.785 rad, 0.5 of the value scale.
        if (v == 0.0) {
            auto wrong = decode(d, enc, delayed, {});
            ASSERT_TRUE(wrong);
            EXPECT_NEAR(wrong.value().values[0] - v, -2.0 * kPi * 100.0 * o.delay / kPi * 2.0, 1e-2);
        }
    }
    // A record whose clock is offset by psi reads psi more; the decoder told the offset takes it out.
    auto e = encode(d, enc, {0.2}, {kFs, 0.32});
    ASSERT_TRUE(e);
    SampledSignals shifted = e.value().waveforms;
    const double psi = 0.4;
    for (size_t n = 0; n < shifted.channels[0].samples.size(); ++n)
        shifted.channels[0].samples[n] = std::abs(e.value().harmonic.channels[0].amplitude) *
                                         std::cos(2.0 * kPi * 100.0 * static_cast<double>(n) / kFs + std::arg(e.value().harmonic.channels[0].amplitude) + psi);
    DecodeOptions o;
    o.referencePhase = psi;
    o.phaseUncertainty = 0.01;
    auto r = decode(d, enc, shifted, o);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r.value().values[0], 0.2, 1e-9);
    EXPECT_NEAR(r.value().standardUncertainty[0], 0.01 / kPi * 2.0, 1e-12);  // the phase uncertainty on the value scale
}

TEST(ComputingEncoding, FrequencySymbolsRoundTripAndTheErrorRateFollowsTheNoncoherentFormula)
{
    const auto d = design();
    const auto& enc = encodingOf(d, "fsk");
    const std::vector<double> symbols = {0, 3, 1, 2, 2, 0, 3, 1};
    auto e = encode(d, enc, symbols, {kFs, 0.0});
    ASSERT_TRUE(e) << e.message();
    EXPECT_TRUE(e.value().notes.empty());  // every tone holds whole periods: orthogonal
    EXPECT_NEAR(e.value().symbolDuration, 0.05, 1e-12);
    auto r = decode(d, enc, e.value().waveforms, {});
    ASSERT_TRUE(r);
    EXPECT_EQ(r.value().values, symbols);
    for (double m : r.value().margins)
        EXPECT_GT(m, 0.999);
    // Es/N0 = A^2 N / (4 sigma^2) = 6 over 400 samples per tone.
    const double sigma = std::sqrt(400.0 / 24.0);
    const double pe = noncoherentOrthogonalErrorProbability(4, 6.0);
    EXPECT_NEAR(pe, 1.5 * std::exp(-3.0) - std::exp(-4.0) + 0.25 * std::exp(-4.5), 1e-15);
    DecodeOptions o;
    o.noiseRms = sigma;
    int errors = 0, total = 0;
    optimization::Random pick(5);
    for (int block = 0; block < 250; ++block) {
        std::vector<double> s;
        for (int k = 0; k < 8; ++k)
            s.push_back(pick.below(4));
        auto eb = encode(d, enc, s, {kFs, 0.0});
        ASSERT_TRUE(eb);
        auto rb = decode(d, enc, noisy(eb.value().waveforms, sigma, 1000 + static_cast<std::uint64_t>(block)), o);
        ASSERT_TRUE(rb);
        EXPECT_NEAR(rb.value().errorProbability[0], pe, 1e-12);
        for (int k = 0; k < 8; ++k, ++total)
            errors += rb.value().values[static_cast<size_t>(k)] != s[static_cast<size_t>(k)];
    }
    const double expected = pe * total, spread = std::sqrt(total * pe * (1.0 - pe));
    EXPECT_NEAR(errors, expected, 4.0 * spread) << errors << " errors in " << total << " symbols";
}

TEST(ComputingEncoding, PulsePositionsRoundTripThroughADelayAndTheErrorRateFollowsTheFormula)
{
    const auto d = design();
    const auto& enc = encodingOf(d, "ppm");
    const std::vector<double> symbols = {2, 0, 3, 1, 1, 0, 2, 3};
    auto e = encode(d, enc, symbols, {kFs, 0.0});
    ASSERT_TRUE(e) << e.message();
    EXPECT_NEAR(e.value().symbolDuration, 4 * 0.025, 1e-12);
    SampledSignals delayed = e.value().waveforms;
    delayed.channels[0].samples.insert(delayed.channels[0].samples.begin(), 24, 0.0);
    DecodeOptions o;
    o.delay = 24.0 / kFs;
    auto r = decode(d, enc, delayed, o);
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().values, symbols);
    // Noise at Es/N0 = 5: the pulse energy sum (A w cos)^2 over 2 sigma^2.
    double energy = 0.0;
    const size_t np = 160;
    for (size_t i = 0; i < np; ++i) {
        const double w = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / (np - 1));
        energy += std::pow(w * std::cos(2.0 * kPi * 500.0 * static_cast<double>(i) / kFs), 2);
    }
    const double sigma = std::sqrt(energy / (2.0 * 5.0));
    const double pe = noncoherentOrthogonalErrorProbability(4, 5.0);
    o.noiseRms = sigma;
    int errors = 0, total = 0;
    optimization::Random pick(9);
    for (int block = 0; block < 250; ++block) {
        std::vector<double> s;
        for (int k = 0; k < 8; ++k)
            s.push_back(pick.below(4));
        auto eb = encode(d, enc, s, {kFs, 0.0});
        ASSERT_TRUE(eb);
        SampledSignals x = eb.value().waveforms;
        x.channels[0].samples.insert(x.channels[0].samples.begin(), 24, 0.0);
        auto rb = decode(d, enc, noisy(x, sigma, 5000 + static_cast<std::uint64_t>(block)), o);
        ASSERT_TRUE(rb);
        EXPECT_NEAR(rb.value().errorProbability[0], pe, 1e-9);
        for (int k = 0; k < 8; ++k, ++total)
            errors += rb.value().values[static_cast<size_t>(k)] != s[static_cast<size_t>(k)];
    }
    const double expected = pe * total, spread = std::sqrt(total * pe * (1.0 - pe));
    EXPECT_NEAR(errors, expected, 4.0 * spread) << errors << " errors in " << total << " symbols";
}

TEST(ComputingEncoding, SpatialAndMultichannelEncodingsCarryAChannelAndAVector)
{
    const auto d = design();
    for (double where : {0.0, 1.0}) {
        auto e = encode(d, encodingOf(d, "place"), {where}, {kFs, 0.0});
        ASSERT_TRUE(e) << e.message();
        auto r = decode(d, encodingOf(d, "place"), e.value().waveforms, {});
        ASSERT_TRUE(r);
        EXPECT_EQ(r.value().values[0], where);
    }
    auto e = encode(d, encodingOf(d, "vec"), {0.4, -0.6}, {kFs, 0.32});
    ASSERT_TRUE(e) << e.message();
    // Component 0 by amplitude on in1 (100 Hz), component 1 by phase on in2 (100 Hz).
    EXPECT_NEAR(std::abs(e.value().harmonic.channels[0].amplitude), 0.4, 1e-12);
    EXPECT_NEAR(std::abs(e.value().harmonic.channels[1].amplitude), 2.0, 1e-12);
    auto r = decode(d, encodingOf(d, "vec"), e.value().waveforms, {});
    ASSERT_TRUE(r) << r.message();
    EXPECT_NEAR(r.value().values[0], 0.4, 1e-9);
    EXPECT_NEAR(r.value().values[1], -0.6, 1e-9);
}

TEST(ComputingEncoding, InvalidEncodingsAreRefusedWithTheReason)
{
    auto refused = [](const json& j, const std::string& id, const std::vector<double>& values, double fs, const std::string& fragment) {
        auto dd = designFromJson(j);
        ASSERT_TRUE(dd) << dd.message();
        const PhysicalComputingDesign& d = dd.value();
        auto e = encode(d, encodingOf(d, id), values, {fs, 0.0});
        ASSERT_FALSE(e) << id << " should be refused (" << fragment << ")";
        EXPECT_NE(e.message().find(fragment), std::string::npos) << e.message();
    };
    const json base = designJson();
    refused(base, "amp-ab", {1.2}, kFs, "above the representation's maximum");
    refused(base, "fsk", {0, 1, 4, 0, 0, 0, 0, 0}, kFs, "a symbol is an integer index below the alphabet size 4");
    refused(base, "amp-ab", {0.1}, 150.0, "does not resolve the carrier");
    json j = base;
    j["encodings"][0]["parameters"]["signed"] = false;  // amp-ab on [-1, 1] unsigned
    refused(j, "amp-ab", {0.1}, kFs, "a negative value needs signed amplitude encoding");
    j = base;
    j["encodings"][0]["parameters"]["dynamicRange"] = 30.0;  // resolution 0.01 of full scale needs 40 dB
    refused(j, "amp-ab", {0.1}, kFs, "below the floor");
    j = base;
    j["encodings"][2]["parameters"]["phaseRange"] = 2.0 * kPi;
    refused(j, "ph-b", {0.1}, kFs, "not below 2 pi");
    j = base;
    j["encodings"][3]["parameters"]["frequencies"] = {100.0, 110.0, 180.0, 220.0};
    refused(j, "fsk", {0, 1, 2, 3, 0, 1, 2, 3}, kFs, "cannot be told apart in 0.05 s");
    j = base;
    j["encodings"][3]["parameters"]["frequencies"] = {100.0, 140.0, 180.0, 1500.0};
    refused(j, "fsk", {0, 1, 2, 3, 0, 1, 2, 3}, kFs, "above the band the device declares");
    j = base;
    j["encodings"][3]["parameters"]["frequencies"] = {100.0, 140.0, 180.0};
    refused(j, "fsk", {0, 1, 2, 0, 0, 1, 2, 0}, kFs, "one frequency per symbol");
    j = base;
    j["encodings"][4]["parameters"]["pulseDuration"] = 0.03;
    refused(j, "ppm", {0, 1, 2, 3, 0, 1, 2, 3}, kFs, "does not fit its slot");
    j = base;
    j["encodings"][4]["parameters"]["carrierFrequency"] = 40.0;
    j["encodings"][4]["parameters"]["pulseDuration"] = 0.02;
    refused(j, "ppm", {0, 1, 2, 3, 0, 1, 2, 3}, kFs, "less than one period");
    j = base;
    j["encodings"][4]["parameters"]["carrierFrequency"] = 950.0;
    refused(j, "ppm", {0, 1, 2, 3, 0, 1, 2, 3}, kFs, "upper edge of the pulse's band");
    // An encoding the device does not declare on the channel is refused by the design itself.
    j = base;
    j["encodings"][3]["channels"] = {"in2"};
    refused(j, "fsk", {0, 1, 2, 3, 0, 1, 2, 3}, kFs, "does not declare frequency encoding");
}

// --- the readout chain ----------------------------------------------------------------------------

namespace {

// A readout of the mechanical pair's two displacement outputs with the given sensor parameters.
json withReadout(json j, const json& s1, const json& s2, const json& sampling, const std::string& calibration = "")
{
    j["readouts"] = {{{"id", "chain"},
                      {"device", "mech-pair"},
                      {"sensors", {{{"id", "s1"}, {"channel", "out1"}, {"kind", "linear"}, {"parameters", s1}},
                                   {{"id", "s2"}, {"channel", "out2"}, {"kind", "linear"}, {"parameters", s2}}}},
                      {"sampling", sampling},
                      {"decoding", "amplitude"},
                      {"calibration", calibration}}};
    j["calibrations"] = json::array();
    return j;
}

// Physical displacement signals A_i cos(2 pi f t + phi_i) on out1 and out2.
SampledSignals tones(double f, double a1, double a2, double phi2 = 0.0, double duration = 0.32, double fs = kFs)
{
    SampledSignals s;
    s.sampleRateHz = fs;
    for (int c = 0; c < 2; ++c) {
        ChannelSignal ch{c == 0 ? "out1" : "out2", "displacement", "m", {}};
        const double a = c == 0 ? a1 : a2, phi = c == 0 ? 0.0 : phi2;
        for (size_t n = 0; n < static_cast<size_t>(std::llround(duration * fs)); ++n)
            ch.samples.push_back(a * std::cos(2.0 * kPi * f * static_cast<double>(n) / fs + phi));
        s.channels.push_back(ch);
    }
    return s;
}

}  // namespace

TEST(ComputingReadout, TheChainAppliesNoiseQuantizationClippingAndLatency)
{
    const json j = withReadout(designJson(), {{"bits", 8}, {"range", 1e-3}, {"latency", 0.002}},
                               {{"noiseRms", 2e-6}, {"range", 5e-4}}, {{"rate", kFs}, {"duration", 0.32}});
    const auto d = design(j);
    const SampledSignals truth = tones(100.0, 6e-4, 8e-4);
    auto m = measure(d, d.readouts[0], truth, DataLabel::Simulated, 3);
    ASSERT_TRUE(m) << m.message();
    const SensorRecord& s1 = m.value().sensors[0];
    const SensorRecord& s2 = m.value().sensors[1];
    // Quantized to 2 mm / 256 steps; the latency is recorded; nothing clipped within its range.
    const double lsb = 2e-3 / 256.0;
    EXPECT_NEAR(s1.quantizationStep, lsb, 1e-18);
    for (double v : s1.values)
        EXPECT_NEAR(std::remainder(v, lsb), 0.0, 1e-15);
    EXPECT_EQ(s1.clipped, 0u);
    EXPECT_DOUBLE_EQ(s1.latency, 0.002);
    // The second sensor's range is below the signal's 0.8 mm peak: the readings beyond it are clipped and counted.
    EXPECT_GT(s2.clipped, 0u);
    EXPECT_FALSE(m.value().notes.empty());
    for (double v : s2.values)
        EXPECT_LE(std::abs(v), 5e-4 + 1e-12);
    // The rms difference from the physical signal is the stated noise (sensor 2 where not clipped).
    double sum = 0.0;
    size_t count = 0;
    for (size_t n = 0; n < s2.values.size(); ++n)
        if (std::abs(truth.channels[1].samples[n]) < 4.5e-4) {
            sum += std::pow(s2.values[n] - truth.channels[1].samples[n], 2);
            ++count;
        }
    EXPECT_NEAR(std::sqrt(sum / count) / 2e-6, 1.0, 0.1);
    // The measurement is labelled and is not the physical state; a model of a sensor does not make measured data.
    EXPECT_EQ(m.value().label, DataLabel::Simulated);
    EXPECT_FALSE(measure(d, d.readouts[0], truth, DataLabel::ImportedExperimental, 3));
    // The same seed gives the same record.
    auto again = measure(d, d.readouts[0], truth, DataLabel::Simulated, 3);
    ASSERT_TRUE(again);
    EXPECT_EQ(again.value().sensors[1].values, s2.values);
}

TEST(ComputingReadout, ABandLimitedSensorReadsTheFirstOrderResponseAndACalibrationTakesItOut)
{
    const double f = 100.0, fc = 150.0;
    json j = withReadout(designJson(), {{"bandwidth", fc}}, {{"bandwidth", fc}, {"sensitivity", 0.8}}, {{"rate", kFs}, {"duration", 0.32}});
    const auto d = design(j);
    const SampledSignals truth = tones(f, 1e-4, 1e-4, 0.0, 0.32);
    auto raw = measure(d, d.readouts[0], truth, DataLabel::Synthetic, 1);
    ASSERT_TRUE(raw) << raw.message();
    // The discrete first-order filter y[k] = a y[k-1] + (1 - a) x[k] at e^{j w / fs}, past its start-up.
    const double a = std::exp(-2.0 * kPi * fc / kFs);
    const std::complex<double> h = (1.0 - a) / (1.0 - a * std::polar(1.0, -2.0 * kPi * f / kFs));
    const std::complex<double> continuous = 1.0 / std::complex<double>(1.0, f / fc);
    EXPECT_NEAR(std::abs(h / continuous), 1.0, 0.01);  // the discretization is the continuous response to 1 %
    auto cross = crossChannel(raw.value(), "s1", "s2", f, 0.04);
    ASSERT_TRUE(cross);
    EXPECT_NEAR(cross.value().magnitude, 0.8, 1e-9);  // the sensitivity mismatch, before calibration
    // Calibrate against the known signal (past the filter's settling) and measure again.
    SampledSignals known = truth;
    auto profile = calibrateReadout(d, d.readouts[0], known, raw.value(), f, "cal-band", 0.04);
    ASSERT_TRUE(profile) << profile.message();
    const json& c1 = profile.value().channels["s1"];
    EXPECT_NEAR(c1["gain"].get<double>(), std::abs(h), 2e-3);  // the start-up transient is in the record
    EXPECT_NEAR(c1["phase"].get<double>(), std::arg(h), 2e-3);
    EXPECT_NEAR(profile.value().channels["s2"]["gain"].get<double>(), 0.8 * std::abs(h), 2e-3);
    EXPECT_EQ(profile.value().label, "synthetic");
    j["calibrations"] = {{{"id", "cal-band"}, {"readout", "chain"}, {"label", "synthetic"}, {"channels", profile.value().channels}}};
    j["readouts"][0]["calibration"] = "cal-band";
    const auto calibrated = design(j);
    auto m = measure(calibrated, calibrated.readouts[0], truth, DataLabel::Synthetic, 1);
    ASSERT_TRUE(m);
    auto after = crossChannel(m.value(), "s1", "s2", f, 0.04);
    ASSERT_TRUE(after);
    EXPECT_NEAR(after.value().magnitude, 1.0, 2e-3);
    EXPECT_NEAR(after.value().phase, 0.0, 2e-3);
    // Decoding the calibrated readings recovers the physical amplitude (as an amplitude encoding of 0.1 mm full scale would).
    const std::complex<double> read = dsp::toneAmplitude(std::vector<double>(m.value().sensors[0].values.begin() + 320, m.value().sensors[0].values.end()),
                                                         kFs, f, dsp::WindowKind::Rectangular);
    EXPECT_NEAR(std::abs(read) / 1e-4, 1.0, 2e-3);
}

TEST(ComputingReadout, TimingJitterAndThePhaseReferenceAddThePhaseNoiseTheyState)
{
    const double f = 100.0;
    const json j = withReadout(designJson(), {{"phaseUncertainty", 0.02}}, {{"timingUncertainty", 2e-5}},
                               {{"rate", kFs}, {"duration", 0.32}, {"referenceFrequency", f}});
    const auto d = design(j);
    const SampledSignals truth = tones(f, 1e-4, 1e-4);
    std::vector<double> phase1, phase2;
    for (int k = 0; k < 300; ++k) {
        auto m = measure(d, d.readouts[0], truth, DataLabel::Synthetic, 50 + static_cast<std::uint64_t>(k));
        ASSERT_TRUE(m);
        phase1.push_back(std::arg(dsp::toneAmplitude(m.value().sensors[0].values, kFs, f, dsp::WindowKind::Rectangular)));
        phase2.push_back(std::arg(dsp::toneAmplitude(m.value().sensors[1].values, kFs, f, dsp::WindowKind::Rectangular)));
        EXPECT_NEAR(m.value().sensors[0].phaseUncertainty, 0.02, 1e-15);
    }
    // A clock offset of the record: the phase varies from record to record by the stated 0.02 rad.
    EXPECT_NEAR(deviationOf(phase1) / 0.02, 1.0, 0.15);
    // Jitter per reading: the error -A w delta_k sin(theta_k) projects onto the phase as
    // (w / N) sum delta_k (1 - cos 2 theta_k), a variance of 1.5 w^2 sigma_t^2 / N.
    const double expected = 2.0 * kPi * f * 2e-5 * std::sqrt(1.5 / (0.32 * kFs));
    EXPECT_NEAR(deviationOf(phase2) / expected, 1.0, 0.15);
    // The decoder states the same: a phase encoding read through the jittered sensor.
    DecodeOptions jittered;
    jittered.timingJitter = 2e-5;
    const auto dp = design();
    auto e = encode(dp, encodingOf(dp, "ph-b"), {0.0}, {kFs, 0.32});
    ASSERT_TRUE(e);
    auto r = decode(dp, encodingOf(dp, "ph-b"), e.value().waveforms, jittered);
    ASSERT_TRUE(r);
    EXPECT_NEAR(r.value().standardUncertainty[0], 2.0 * kPi * 100.0 * 2e-5 * std::sqrt(1.5 / (0.32 * kFs)) / kPi * 2.0, 1e-9);
    // A phase uncertainty without its reference frequency is refused.
    const json k = withReadout(designJson(), {{"phaseUncertainty", 0.02}}, json::object(), {{"rate", kFs}, {"duration", 0.32}});
    const auto dk = design(k);
    auto refused = measure(dk, dk.readouts[0], truth, DataLabel::Synthetic, 1);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("referenceFrequency"), std::string::npos);
}

TEST(ComputingReadout, AnEncodedValueIsRecoveredThroughSensorsWithItsUncertainty)
{
    // The encoded waveform handed to the sensors as if it were the output signal: a stand-in for
    // the network (whose physics comes with the backends), so that what is read is what was encoded.
    json j = withReadout(designJson(), {{"noiseRms", 0.05}}, {{"noiseRms", 0.05}}, {{"rate", kFs}, {"duration", 0.32}});
    const auto d = design(j);
    const auto& enc = encodingOf(d, "amp-ab");
    auto e = encode(d, enc, {-0.35}, {kFs, 0.32});
    ASSERT_TRUE(e);
    SampledSignals physical = e.value().waveforms;
    physical.channels[0].channel = "out1";  // the encoded waveform stands for the measured quantity
    physical.channels.push_back({"out2", "displacement", "m", physical.channels[0].samples});
    std::vector<double> values;
    double predicted = 0.0;
    for (int k = 0; k < 300; ++k) {
        auto m = measure(d, d.readouts[0], physical, DataLabel::Synthetic, 900 + static_cast<std::uint64_t>(k));
        ASSERT_TRUE(m);
        DecodeOptions o = m.value().decodeOptions({"s1"});
        auto r = decode(d, enc, m.value().signals(), o);
        ASSERT_TRUE(r) << r.message();
        values.push_back(r.value().values[0]);
        predicted = r.value().standardUncertainty[0];
    }
    EXPECT_NEAR(predicted, std::sqrt(2.0 / (0.32 * kFs)) * 0.05, 1e-12);
    EXPECT_NEAR(deviationOf(values) / predicted, 1.0, 0.15);
    EXPECT_NEAR(meanOf(values), -0.35, 4.0 * predicted / std::sqrt(300.0));
}
