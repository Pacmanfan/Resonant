// Physical computing experiments in the laboratory (REQ-CHAT-20261128-151, RES-PHC-043..047):
// the excitations against their formulas; RAPN-1 "measured" by a synthetic acquisition (no
// hardware), its transfer estimated, compared, calibrated on one run and validated on another,
// with the source files kept, the datasets unchanged and every result labelled. A programmed network
// (REQ-CHAT-20261128-172): its material's modulus estimated through its material state, the calibration
// applied as new revisions beside the originals, validated on held-out data.
#include "LaboratoryFixture.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingExperiment.h"
#include "coupling/ComputingProgrammable.h"
#include "dsp/Spectrum.h"
#include "project/Project.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>

using namespace laboratory_test;

namespace {

computing::PhysicalComputingDesign rapn()
{
    auto loaded = loadProjectFile(fs::path(RESONANT_SOURCE_DIR) / "examples/computing/rapn-1.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    auto d = computing::designFromJson(loaded.value().project->extensions.at("physical-computing")["designs"].at(0));
    EXPECT_TRUE(d) << d.message();
    return d.take();
}

const json* step(const json& workflow, const std::string& id)
{
    for (const json& s : workflow["steps"])
        if (s["step"] == id)
            return &s;
    return nullptr;
}

}  // namespace

TEST(ComputingExperiment, ExcitationsAreTheirFormulas)
{
    auto d = rapn();
    const auto q = [](double v, const char* unit) { return json{{"value", v}, {"unit", unit}}; };
    d.excitations.push_back({"tone", "Tone", "harmonic", "rapn", {"m1"}, {{"frequency", q(200.0, "Hz")}, {"amplitudes", {0.5}}, {"phases", {0.3}}}, ""});
    d.excitations.push_back({"tones", "Tones", "multitone", "rapn", {"m1"}, {{"frequencies", {{"value", {200.0, 300.0}}, {"unit", "Hz"}}}, {"amplitudes", {0.2}}}, ""});
    d.excitations.push_back({"chirp", "Chirp", "sweep", "rapn", {"m1"},
                             {{"startFrequency", q(100.0, "Hz")}, {"stopFrequency", q(500.0, "Hz")}, {"duration", q(0.1, "s")}, {"amplitude", q(0.4, "Pa")}}, ""});
    d.excitations.push_back({"burst", "Burst", "pulse", "rapn", {"m1"}, {{"carrierFrequency", q(200.0, "Hz")}, {"duration", q(0.01, "s")}}, ""});
    ASSERT_TRUE(computing::validateDesign(d).empty());
    const double fs = 16000.0;
    auto tone = coupling::excitationSignals(d, "tone", fs, 0.05);
    ASSERT_TRUE(tone) << tone.message();
    ASSERT_EQ(tone.value().channels.size(), 1u);
    EXPECT_EQ(tone.value().channels[0].unit, "Pa");
    for (size_t i = 0; i < tone.value().channels[0].samples.size(); i += 37)
        EXPECT_NEAR(tone.value().channels[0].samples[i], 0.5 * std::cos(2.0 * std::numbers::pi * 200.0 * static_cast<double>(i) / fs + 0.3), 1e-12);
    // Each tone of the multitone reads its amplitude over whole periods of both (0.1 s).
    auto tones = coupling::excitationSignals(d, "tones", fs, 0.1);
    ASSERT_TRUE(tones);
    for (double f : {200.0, 300.0}) {
        std::complex<double> a = 0.0;
        const auto& x = tones.value().channels[0].samples;
        for (size_t i = 0; i < x.size(); ++i)
            a += x[i] * std::polar(1.0, -2.0 * std::numbers::pi * f * static_cast<double>(i) / fs);
        EXPECT_NEAR(2.0 * std::abs(a) / static_cast<double>(x.size()), 0.2, 1e-9) << f;
    }
    // The sweep crosses zero twice per cycle of its phase: 2 (f0 T + (f1 - f0) T / 2) = 60 times, then rests.
    auto chirp = coupling::excitationSignals(d, "chirp", fs, 0.15);
    ASSERT_TRUE(chirp);
    const auto& c = chirp.value().channels[0].samples;
    int crossings = 0;
    for (size_t i = 1; i < 1600; ++i)
        crossings += (c[i - 1] < 0.0) != (c[i] < 0.0);
    EXPECT_NEAR(crossings, 60, 1);
    for (size_t i = 1700; i < c.size(); ++i)
        ASSERT_EQ(c[i], 0.0);
    // The noise: its rms, and nothing outside its band (a power-of-two record: no truncation).
    auto noise = coupling::excitationSignals(d, "identification", fs, 16384.0 / fs);
    ASSERT_TRUE(noise) << noise.message();
    const auto& n = noise.value().channels[0].samples;
    ASSERT_EQ(n.size(), 16384u);
    double s = 0.0;
    for (double v : n)
        s += v * v;
    EXPECT_NEAR(std::sqrt(s / n.size()), 1.0, 1e-12);
    std::vector<std::complex<double>> spec(n.begin(), n.end());
    dsp::fft(spec);
    double inside = 0.0, outside = 0.0;
    for (size_t k = 1; k < spec.size() / 2; ++k) {
        const double f = static_cast<double>(k) * fs / spec.size();
        (f >= 100.0 && f <= 1000.0 ? inside : outside) += std::norm(spec[k]);
    }
    EXPECT_LT(outside, 1e-20 * inside);
    EXPECT_EQ(coupling::excitationSignals(d, "identification", fs, 16384.0 / fs).value().channels[0].samples, n);  // seeded
    // A pulse carries information: the encodings make it.
    EXPECT_FALSE(coupling::excitationSignals(d, "burst", fs, 0.05));
}

TEST(ComputingExperiment, ANetworkIsMeasuredCalibratedAndValidatedInTheLaboratory)
{
    Fixture f("rapn-1.resonant", "computing");
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), {{"id", "st-rapn"},
                                                     {"name", "RAPN-1 neck and cavity identification"},
                                                     {"objective", "identify neck 1-2 and cavity 2 of RAPN-1 from its transfer to cavity 2"},
                                                     {"domain", "acoustic"},
                                                     {"models", {{{"kind", "physical-computing-design"}, {"id", "rapn-1"}, {"label", "RAPN-1"}}}},
                                                     {"conditions", {{"configuration", "A"}}}}));
    // Two synthetic runs of a "built" network whose neck 1-2 is 3 mm longer and cavity 2 2 mm longer
    // than designed: different sensor noise, one for calibration and one held out.
    const json truth = {{"n12.length", 0.033}, {"h2.cavityLength", 0.052}};
    std::vector<json> imports;
    for (int run : {1, 2}) {
        auto a = f.s.computing.acquire(f.local(), {{"designId", "rapn-1"}, {"configuration", "A"}, {"excitation", "identification"}, {"duration", 4.096},
                                                   {"truth", truth}, {"seed", 10 + run},
                                                   {"fileName", "rapn-run" + std::to_string(run) + ".csv"}, {"study", "st-rapn"},
                                                   {"role", run == 1 ? "calibration" : "validation"}});
        ASSERT_TRUE(a) << a.error().message;
        EXPECT_EQ(a.value().result["acquisition"]["label"], "synthetic");
        EXPECT_EQ(a.value().result["acquisition"]["method"], "periodic");
        EXPECT_LT(a.value().result["acquisition"]["balance"]["powerBalanceResidual"].get<double>(), 1e-9);
        imports.push_back(a.value().result["import"]);
        EXPECT_TRUE(imports.back()["accepted"].get<bool>()) << imports.back().dump().substr(0, 800);
    }
    // The source files are kept with their checksum; the raw datasets are synthetic.
    const std::string drive1 = Fixture::datasetOf(imports[0], "m1"), mic1 = Fixture::datasetOf(imports[0], "mic2");
    const std::string drive2 = Fixture::datasetOf(imports[1], "m1"), mic2 = Fixture::datasetOf(imports[1], "mic2");
    auto raw = f.s.laboratory.dataset(f.local(), mic1, 100000);
    ASSERT_TRUE(raw) << raw.error().message;
    // The transfer from mouth 1 to cavity 2 of each run (H1 with its coherence); a reference of
    // another run is refused (not recorded together).
    const json welch = {{"segmentLength", 16384}, {"overlap", 0.5}, {"window", "hann"}};  // 1 Hz lines: five within the narrowest resonance
    auto tfOf = [&](const std::string& response, const std::string& reference) {
        json p = welch;
        p["reference"] = reference;
        return f.s.laboratory.process(f.local(), response, {{"operation", "transfer-function"}, {"parameters", p}});
    };
    auto tf1 = tfOf(mic1, drive1), tf2 = tfOf(mic2, drive2);
    ASSERT_TRUE(tf1) << tf1.error().message;
    ASSERT_TRUE(tf2) << tf2.error().message;
    auto crossed = tfOf(mic1, drive2);
    ASSERT_FALSE(crossed);
    EXPECT_NE(crossed.error().message.find("different runs"), std::string::npos) << crossed.error().message;
    // The band the identification noise covered (100 Hz to 1 kHz), with a margin: outside it the
    // reference carries no power and the estimate is meaningless.
    auto band = [&](const std::string& tf) {
        auto r = f.s.laboratory.process(f.local(), tf, {{"operation", "frequency-range"}, {"parameters", {{"lowHz", 120.0}, {"highHz", 950.0}}}});
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        return r ? r.value().result["id"].get<std::string>() : std::string();
    };
    const std::string h1 = band(tf1.value().result["id"]), h2 = band(tf2.value().result["id"]);
    // The nominal design against the measured transfer.
    const json model = {{"design", "rapn-1"}, {"configuration", "A"}, {"input", "m1"}, {"output", "p2"}};
    auto nominal = f.s.laboratory.compare(f.local(), {{"id", "cmp-nominal"}, {"study", "st-rapn"}, {"kind", "response"}, {"measured", h1},
                                                      {"predicted", {{"model", "computing.network-transfer"}, {"configuration", model}}}});
    ASSERT_TRUE(nominal) << nominal.error().message;
    // Calibration on run 1 recovers the built dimensions.
    const json cal = f.calibrate({{"id", "cal-rapn"}, {"study", "st-rapn"}, {"model", "computing.network-transfer"}, {"configuration", model},
                                  {"parameters", {{{"id", "n12.length"}}, {{"id", "h2.cavityLength"}}}}, {"datasets", {h1}}, {"observable", "real-imag"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 1500);
    for (const auto& [id, value] : truth.items()) {
        const json* p = parameter(cal, id);
        ASSERT_NE(p, nullptr) << id;
        EXPECT_NEAR((*p)["estimate"].get<double>(), value.get<double>(), 0.01 * value.get<double>()) << id << " " << p->dump();
    }
    // Validation on the run calibration used is refused; on the held-out run it is made.
    auto same = f.s.laboratory.validate(f.local(), "cal-rapn", {h1}, "val-same");
    ASSERT_FALSE(same);
    EXPECT_NE(same.error().message.find("not independent"), std::string::npos);
    auto val = f.s.laboratory.validate(f.local(), "cal-rapn", {h2}, "val-rapn");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_LT(val.value().result["validationPerformance"][0]["calibratedRms"].get<double>(),
              val.value().result["validationPerformance"][0]["originalRms"].get<double>())
        << val.value().result.dump().substr(0, 1500);
    // Nothing changed the measured data or the design.
    auto after = f.s.laboratory.dataset(f.local(), mic1, 100000);
    ASSERT_TRUE(after);
    EXPECT_EQ(after.value(), raw.value());
    auto stored = computing::designFromJson(f.s.computing.designs(f.local()).value()[0]);
    ASSERT_TRUE(stored);
    EXPECT_EQ(computing::contentKey(stored.value()), computing::contentKey(rapn()));
    // The workflow: every step and its labels.
    auto w = f.s.laboratory.computingExperiment(f.local(), "st-rapn");
    ASSERT_TRUE(w) << w.error().message;
    const json& wf = w.value();
    for (const char* id : {"network-identification", "excitation", "sensors", "acquisition", "transfer-function-estimation", "input-output-comparison",
                           "repeatability", "uncertainty", "model-calibration", "independent-validation"}) {
        const json* s = step(wf, id);
        ASSERT_NE(s, nullptr) << id;
        EXPECT_EQ((*s)["status"], "done") << id << " " << s->dump().substr(0, 600);
    }
    EXPECT_EQ((*step(wf, "calibration"))["status"], "not done");  // RAPN-1 has no sensor calibration profile
    for (const json& a : (*step(wf, "acquisition"))["records"]) {
        EXPECT_EQ(a["label"], "synthetic");
        EXPECT_TRUE(a["source"]["preserved"].get<bool>());
    }
    const json& net = (*step(wf, "network-identification"))["records"][0];
    EXPECT_FALSE(net["stale"].get<bool>());
    ASSERT_EQ(net["modelModes"].size(), 4u);
    ASSERT_FALSE(net["identified"].empty());
    for (const json& tf : net["identified"]) {
        ASSERT_FALSE(tf.contains("reason")) << tf.dump();
        int matched = 0;
        for (const json& r : tf["resonances"])
            if (r.contains("model") && std::abs(r["model"]["relativeDifference"].get<double>()) < 0.05)
                ++matched;
        EXPECT_GE(matched, 3) << tf.dump().substr(0, 1200);  // the built network's resonances near the design's modes
        EXPECT_GE(tf["band"][0].get<double>(), 90.0);
        EXPECT_LE(tf["band"][1].get<double>(), 1010.0);
    }
    for (const json& p : (*step(wf, "model-calibration"))["records"][0]["parameters"])
        EXPECT_EQ(p["identifiability"], "identified") << p.dump();
    const json& rep = (*step(wf, "repeatability"))["records"][0];
    EXPECT_LT(rep["relativeRmsDifference"].get<double>(), 0.05) << rep.dump();
    const json& v = (*step(wf, "independent-validation"))["records"][0];
    EXPECT_TRUE(v["independent"].get<bool>());
    EXPECT_EQ((*step(wf, "model-calibration"))["records"][0]["label"], "calibrated-model");
    EXPECT_EQ(v["label"], v["status"].get<std::string>().rfind("validated", 0) == 0 ? "independently-validated" : "calibrated-model");
    EXPECT_EQ(wf["labelMeanings"].size(), 6u);
    if (std::getenv("DBG")) {
        std::cout << "params " << cal["result"]["parameters"].dump() << "\n" << cal["status"] << "\n";
        std::cout << val.value().result.dump().substr(0, 1500) << "\n";
        std::cout << nominal.value().result["verdict"] << "\n";
        for (const json& st : wf["steps"]) std::cout << st["step"] << " " << st["status"] << " " << st["records"].dump().substr(0, 400) << "\n";
    }
}

TEST(ComputingExperiment, ASyntheticAcquisitionSaysWhatMadeIt)
{
    const auto d = rapn();
    coupling::AcquisitionSpec a;
    a.configuration = "A";
    a.excitation = "identification";
    a.duration = 0.512;  // 8192 samples at the readout's 16 kHz
    a.truth = {{"n12.length", 0.033}};
    a.seed = 3;
    auto periodic = coupling::syntheticAcquisition(d, a);
    ASSERT_TRUE(periodic) << periodic.message();
    const std::string& csv = periodic.value().csv;
    EXPECT_EQ(csv.rfind("# provenance: synthetic\n", 0), 0u);
    EXPECT_NE(csv.find("not a physical measurement"), std::string::npos);
    EXPECT_NE(csv.find("n12.length = 0.033"), std::string::npos);
    EXPECT_NE(csv.find("time [s], m1 [Pa], mic1 [Pa], mic2 [Pa], mic3 [Pa]"), std::string::npos);
    EXPECT_EQ(periodic.value().measurement.label, computing::DataLabel::Synthetic);
    ASSERT_EQ(periodic.value().drive.channels[0].samples.size(), 8192u);
    // The drive column is the excitation as applied.
    EXPECT_EQ(periodic.value().drive.channels[0].samples, coupling::excitationSignals(d, "identification", 16000.0, 0.512).value().channels[0].samples);
    // The same acquisition integrated in time from rest: its own energy ledger closes.
    a.method = "transient";
    a.settle = 0.2;
    auto transient = coupling::syntheticAcquisition(d, a);
    ASSERT_TRUE(transient) << transient.message();
    EXPECT_LT(transient.value().record["balance"]["energyResidual"].get<double>(), 1e-6);
    EXPECT_NE(transient.value().csv.find("0.2 s driven before the record"), std::string::npos);
    // Refused: a periodic record that is not a power of two long, a parameter the network does not have.
    a.method = "periodic";
    a.duration = 0.5;
    auto odd = coupling::syntheticAcquisition(d, a);
    ASSERT_FALSE(odd);
    EXPECT_NE(odd.message().find("0.512 s is"), std::string::npos) << odd.message();
    a.duration = 0.512;
    a.truth = {{"n12.colour", 1.0}};
    EXPECT_FALSE(coupling::syntheticAcquisition(d, a));
    a.truth = {{"n99.length", 1.0}};
    EXPECT_FALSE(coupling::syntheticAcquisition(d, a));
}

TEST(ComputingExperiment, TheLaboratoryModelIsTheBackendsTransfer)
{
    const auto d = rapn();
    Project project;
    project.extensions["physical-computing"] = {{"designs", {computing::toJson(d)}}};
    const json cfg = {{"design", "rapn-1"}, {"configuration", "A"}, {"input", "m1"}, {"output", "p2"}};
    // The parameters: every numeric parameter of the configuration's nodes and active couplings.
    auto params = coupling::laboratoryModelParameters("computing.network-transfer", cfg, project);
    ASSERT_TRUE(params) << params.message();
    std::map<std::string, coupling::LabModelParameter> byId;
    for (const auto& p : params.value())
        byId[p.id] = p;
    ASSERT_TRUE(byId.count("n12.length"));
    EXPECT_DOUBLE_EQ(byId["n12.length"].value, 0.03);
    EXPECT_EQ(byId["n12.length"].unit, "m");
    EXPECT_TRUE(byId.count("h2.cavityLength"));
    EXPECT_FALSE(byId.count("h1.flanged"));  // not a number
    json b = cfg;
    b["configuration"] = "B";
    const auto inB = coupling::laboratoryModelParameters("computing.network-transfer", b, project);  // named: a member of a temporary would dangle
    ASSERT_TRUE(inB);
    for (const auto& p : inB.value())
        EXPECT_NE(p.id.rfind("n13.", 0), 0u) << p.id;  // the plugged neck is not part of configuration B
    json c = cfg;
    c["configuration"] = "C";
    const auto inC = coupling::laboratoryModelParameters("computing.network-transfer", c, project);
    ASSERT_TRUE(inC);
    for (const auto& p : inC.value()) {
        if (p.id == "n12.length") {
            EXPECT_DOUBLE_EQ(p.value, 0.045);  // the configuration's value
        }
    }
    // The prediction is the backend's transfer, with and without a parameter changed.
    const std::vector<double> f = {150.0, 201.8, 258.5, 400.0, 700.0};
    const std::vector<std::map<std::string, double>> cases = {{}, {{"n12.length", 0.036}}};
    for (const auto& p : cases) {
        auto pred = coupling::predictLaboratoryModel("computing.network-transfer", cfg, p, f, project, nullptr);
        ASSERT_TRUE(pred) << pred.message();
        EXPECT_TRUE(pred.value().complex);
        EXPECT_EQ(pred.value().quantity.describe(), "pressure per pressure [Pa/Pa]");
        auto changed = coupling::withParameters(d, "A", p);
        ASSERT_TRUE(changed);
        auto m = coupling::buildComputingModel(changed.value(), "A");
        ASSERT_TRUE(m);
        auto t = coupling::computingTransfer(m.value(), f);
        ASSERT_TRUE(t);
        const long o = std::find(m.value().outputs.begin(), m.value().outputs.end(), "p2") - m.value().outputs.begin();
        const long i = std::find(m.value().inputs.begin(), m.value().inputs.end(), "m1") - m.value().inputs.begin();
        for (size_t k = 0; k < f.size(); ++k)
            EXPECT_EQ(pred.value().values[k], t.value().H[k](o, i)) << f[k];
    }
    EXPECT_NE(coupling::predictLaboratoryModel("computing.network-transfer", cfg, {{"n12.length", 0.036}}, f, project, nullptr).value().values[1],
              coupling::predictLaboratoryModel("computing.network-transfer", cfg, {}, f, project, nullptr).value().values[1]);
    // Refused: an unknown design, channel or parameter.
    json bad = cfg;
    bad["design"] = "rapn-2";
    EXPECT_FALSE(coupling::predictLaboratoryModel("computing.network-transfer", bad, {}, f, project, nullptr));
    bad = cfg;
    bad["output"] = "p9";
    EXPECT_FALSE(coupling::predictLaboratoryModel("computing.network-transfer", bad, {}, f, project, nullptr));
    EXPECT_FALSE(coupling::predictLaboratoryModel("computing.network-transfer", cfg, {{"n12.width", 1.0}}, f, project, nullptr));
    // A study links the design at its revision; a changed design is seen.
    laboratory::ModelLink link;
    link.kind = "physical-computing-design";
    link.id = "rapn-1";
    const std::string before = coupling::currentRevision(project, link);
    EXPECT_EQ(before, laboratory::fingerprint(project.extensions["physical-computing"]["designs"][0]));
    project.extensions["physical-computing"]["designs"][0]["name"] = "RAPN-1, revised";
    EXPECT_NE(coupling::currentRevision(project, link), before);
}

TEST(ComputingExperiment, AProgrammedNetworkIsCalibratedIntoNewRevisionsAndValidatedOnHeldOutData)
{
    // examples/computing/programmable-resonator.resonant: one mass on two shunted piezoelectric strips, in
    // configuration t-c1 (a 4 nF shunt); the "built" device's layer is 8 % softer than the material says.
    Fixture f("programmable-resonator.resonant", "computing");
    auto materialsBefore = fpcm::workspaceOf(f.session.project());
    ASSERT_TRUE(materialsBefore) << materialsBefore.message();
    const std::string revisionBefore = materialsBefore.value().material("pzt-shunted")->revision();
    const json storedBefore = f.s.computing.designs(f.local()).value()[0];
    const json model = {{"design", "programmable-resonator"}, {"configuration", "t-c1"}, {"input", "f"}, {"output", "x"}};
    // The laboratory's parameters: the material's, never the stiffness the material state determines.
    auto params = f.s.laboratory.modelParameters(f.local(), coupling::kComputingLabModel, model);
    ASSERT_TRUE(params) << params.error().message;
    double Y = 0.0;
    bool stiffness = false;
    for (const json& p : params.value()) {
        if (p["id"] == "material:pzt-shunted.youngsModulus")
            Y = p["value"].get<double>();
        stiffness = stiffness || p["id"] == "r.stiffness";
    }
    ASSERT_GT(Y, 0.0) << params.value().dump().substr(0, 800);
    EXPECT_FALSE(stiffness);
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), {{"id", "st-tuned"},
                                                     {"name", "Tuned resonator identification"},
                                                     {"objective", "identify the shunted layer's modulus from the transfer of configuration t-c1"},
                                                     {"domain", "mechanical"},
                                                     {"models", {{{"kind", "physical-computing-design"}, {"id", "programmable-resonator"}}}},
                                                     {"conditions", {{"configuration", "t-c1"}}}}));
    const json truth = {{"material:pzt-shunted.youngsModulus", 0.92 * Y}};
    std::vector<json> imports;
    for (int run : {1, 2}) {
        auto a = f.s.computing.acquire(f.local(), {{"designId", "programmable-resonator"}, {"configuration", "t-c1"}, {"excitation", "tune-noise"},
                                                   {"readout", "tune-sensor"}, {"truth", truth}, {"seed", 20 + run},
                                                   {"fileName", "tuned-run" + std::to_string(run) + ".csv"}, {"study", "st-tuned"},
                                                   {"role", run == 1 ? "calibration" : "validation"}});
        ASSERT_TRUE(a) << a.error().message;
        EXPECT_EQ(a.value().result["acquisition"]["label"], "synthetic");
        EXPECT_TRUE(a.value().result["acquisition"]["materials"]["programmed"].get<bool>());
        imports.push_back(a.value().result["import"]);
    }
    const std::string drive1 = Fixture::datasetOf(imports[0], "f"), x1 = Fixture::datasetOf(imports[0], "xs");
    const std::string drive2 = Fixture::datasetOf(imports[1], "f"), x2 = Fixture::datasetOf(imports[1], "xs");
    auto raw = f.s.laboratory.dataset(f.local(), x1, 100000);
    ASSERT_TRUE(raw) << raw.error().message;
    const json welch = {{"segmentLength", 8192}, {"overlap", 0.5}, {"window", "hann"}};  // 1 Hz lines
    auto tfOf = [&](const std::string& response, const std::string& reference) {
        json p = welch;
        p["reference"] = reference;
        return f.s.laboratory.process(f.local(), response, {{"operation", "transfer-function"}, {"parameters", p}});
    };
    auto tf1 = tfOf(x1, drive1), tf2 = tfOf(x2, drive2);
    ASSERT_TRUE(tf1) << tf1.error().message;
    ASSERT_TRUE(tf2) << tf2.error().message;
    auto band = [&](const std::string& tf) {
        auto r = f.s.laboratory.process(f.local(), tf, {{"operation", "frequency-range"}, {"parameters", {{"lowHz", 500.0}, {"highHz", 1800.0}}}});
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        return r ? r.value().result["id"].get<std::string>() : std::string();
    };
    const std::string h1 = band(tf1.value().result["id"]), h2 = band(tf2.value().result["id"]);
    // Calibration on run 1 recovers the built modulus.
    const json cal = f.calibrate({{"id", "cal-tuned"}, {"study", "st-tuned"}, {"model", coupling::kComputingLabModel}, {"configuration", model},
                                  {"parameters", {{{"id", "material:pzt-shunted.youngsModulus"}}}}, {"datasets", {h1}}, {"observable", "real-imag"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 1500);
    const json* p = parameter(cal, "material:pzt-shunted.youngsModulus");
    ASSERT_NE(p, nullptr);
    EXPECT_NEAR((*p)["estimate"].get<double>(), 0.92 * Y, 0.01 * 0.92 * Y) << p->dump();
    // Validation on the data the calibration consumed is refused; on the held-out run it is made.
    EXPECT_FALSE(f.s.laboratory.validate(f.local(), "cal-tuned", {h1}, "val-same"));
    auto val = f.s.laboratory.validate(f.local(), "cal-tuned", {h2}, "val-tuned");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_LT(val.value().result["validationPerformance"][0]["calibratedRms"].get<double>(),
              val.value().result["validationPerformance"][0]["originalRms"].get<double>());
    // Applied, the calibration makes new revisions beside the originals: a calibrated copy of the
    // material, a region and a device made of it, and a configuration of that device.
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-tuned", json::object());
    ASSERT_TRUE(applied) << applied.error().message;
    const json& a = applied.value().result;
    ASSERT_EQ(a["kind"], "physical-computing-revision") << applied.value().result.dump().substr(0, 800);
    const std::string copy = a["materialCopies"]["pzt-shunted"]["id"], cfg = a["configuration"];
    auto materialsAfter = fpcm::workspaceOf(f.session.project());
    ASSERT_TRUE(materialsAfter);
    EXPECT_EQ(materialsAfter.value().material("pzt-shunted")->revision(), revisionBefore);  // the original material is unchanged
    const fpcm::FieldResponsiveMaterial* calibrated = materialsAfter.value().material(copy);
    ASSERT_NE(calibrated, nullptr);
    EXPECT_EQ(calibrated->parameters.at("youngsModulus").provenance, "fitted");
    auto designAfter = computing::designFromJson(f.s.computing.designs(f.local()).value()[0]);
    ASSERT_TRUE(designAfter) << designAfter.message();
    // The original configuration is as it was; the design is a new revision of the stored one.
    auto before = computing::designFromJson(storedBefore);
    ASSERT_TRUE(before);
    EXPECT_EQ(computing::contentKey(*designAfter.value().configuration("t-c1")), computing::contentKey(*before.value().configuration("t-c1")));
    EXPECT_EQ(designAfter.value().identity.revision, before.value().identity.revision + 1);
    EXPECT_EQ(designAfter.value().identity.parentKey, computing::contentKey(before.value()));
    // The calibrated configuration's stiffness is the built device's: its modulus is the truth's to 1 %.
    auto k = coupling::programConfiguration(designAfter.value(), materialsAfter.value(), cfg);
    ASSERT_TRUE(k) << k.message();
    auto kNominal = coupling::programConfiguration(before.value(), materialsBefore.value(), "t-c1");
    ASSERT_TRUE(kNominal);
    // k scales with Y_eff = Y^E / (1 - k31^2 ...), and k31^2 = d31^2 Y^E / eps33^T changes with Y^E too:
    // compare against the stiffness computed directly with the true modulus.
    fpcm::Workspace builtMaterials = materialsBefore.value();
    for (auto& m : builtMaterials.materials)
        if (m.id == "pzt-shunted")
            m.parameters["youngsModulus"] = {0.92 * Y, "Pa", "assumed", "the built device of this test", std::nullopt, {}};
    auto kBuilt = coupling::programConfiguration(before.value(), builtMaterials, "t-c1");
    ASSERT_TRUE(kBuilt) << kBuilt.message();
    EXPECT_NEAR(k.value().elements[0].value.real(), kBuilt.value().elements[0].value.real(), 0.01 * kBuilt.value().elements[0].value.real());
    EXPECT_LT(k.value().elements[0].value.real(), kNominal.value().elements[0].value.real());
    // Nothing changed the measured data.
    auto after = f.s.laboratory.dataset(f.local(), x1, 100000);
    ASSERT_TRUE(after);
    EXPECT_EQ(after.value(), raw.value());
    // The workflow: the network identified against the modes of the network the material state programs; every label.
    auto w = f.s.laboratory.computingExperiment(f.local(), "st-tuned");
    ASSERT_TRUE(w) << w.error().message;
    const json* net = step(w.value(), "network-identification");
    ASSERT_NE(net, nullptr);
    EXPECT_EQ((*net)["status"], "done") << net->dump().substr(0, 800);
    EXPECT_FALSE((*net)["records"][0]["materialState"].is_null());
    for (const char* id : {"acquisition", "transfer-function-estimation", "model-calibration", "independent-validation"})
        EXPECT_EQ((*step(w.value(), id))["status"], "done") << id;
}
