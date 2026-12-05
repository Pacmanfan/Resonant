// The Physical Computing Studio's core (REQ-CHAT-20261128-170, RES-PHC-072..077): its modules A..K
// over one design; programmed designs run through the project's field-programmable materials; the
// Studio's request kinds (program, transfer, encode, material-encoding, reference, decode) against
// the functions they call; design edits that chain revisions; a network and a configuration
// imported; a laboratory study planned; a result exported with its provenance; the same through the
// service.
#include "ProgrammableComputingFixture.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingMaterialState.h"
#include "coupling/ComputingProgrammable.h"
#include "coupling/ComputingRequests.h"
#include "coupling/ComputingStudio.h"
#include "coupling/ComputingViews.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"
#include "services/Session.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <numbers>
#include <set>

using namespace resonant;
using namespace resonant::coupling;
using namespace programmable_computing_test;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

computing::PhysicalComputingDesign read(const json& j)
{
    auto d = computing::designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    for (const auto& i : computing::validateDesign(d.value()))
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

const AdaptiveView* viewOf(const std::vector<AdaptiveView>& views, const std::string& id)
{
    for (const auto& v : views)
        if (v.id == id)
            return &v;
    return nullptr;
}

json rapnJson()
{
    auto loaded = loadProjectFile(fs::path(RESONANT_SOURCE_DIR) / "examples/computing/rapn-1.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return loaded.value().project->extensions.at("physical-computing")["designs"].at(0);
}

}  // namespace

TEST(ComputingStudio, TheModulesAreViewsOfOneDesignAndCoverItsSectionsAndKinds)
{
    const auto& modules = computingStudioModules();
    ASSERT_EQ(modules.size(), 11u);
    std::string letters;
    std::set<std::string> sections, kinds;
    const json catalog = computingRequestCatalog();
    std::set<std::string> known;
    for (const json& k : catalog["requests"])
        known.insert(k["kind"].get<std::string>());
    for (const auto& m : modules) {
        letters += m.letter;
        for (const auto& s : m.sections) {
            EXPECT_NE(std::find(computingDesignSections().begin(), computingDesignSections().end(), s), computingDesignSections().end()) << m.id << " " << s;
            sections.insert(s);
        }
        for (const auto& k : m.requests) {
            EXPECT_TRUE(known.count(k)) << m.id << " runs an unknown kind " << k;
            kinds.insert(k);
        }
    }
    EXPECT_EQ(letters, "ABCDEFGHIJK");
    // Every section of a design is edited by a module, and every request kind is offered by one.
    for (const auto& s : computingDesignSections())
        EXPECT_TRUE(sections.count(s)) << s;
    for (const auto& k : known)
        EXPECT_TRUE(kinds.count(k)) << k;
    // A module's table and its part of the design come from the design; another module's section is refused.
    const json example = computing::exampleDesignJson();
    const json task = computingModuleTable(example, "task");
    bool select = false;
    for (const json& row : task["rows"])
        select = select || (row[0] == "operation" && row[1] == "select" && row[2] == "frequency-selective-filter");
    EXPECT_TRUE(select) << task.dump();
    const json part = computingModuleSections(example, "encoding");
    EXPECT_EQ(part["encodings"], example["encodings"]);
    EXPECT_EQ(part.size(), 2u);
    json changed = part;
    changed["encodings"][0]["parameters"]["carrierFrequency"] = 110.0;
    auto merged = withComputingModuleSections(example, "encoding", changed);
    ASSERT_TRUE(merged) << merged.message();
    EXPECT_EQ(merged.value()["encodings"][0]["parameters"]["carrierFrequency"], 110.0);
    EXPECT_EQ(merged.value()["task"], example["task"]);
    EXPECT_FALSE(withComputingModuleSections(example, "encoding", json{{"devices", json::array()}}));
}

TEST(ComputingStudio, AProgrammedDesignRunsThroughItsMaterialsAndIsRefusedWithoutThem)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(programmableDesign(w));
    // The material programming of each configuration, stage by stage: what programConfiguration computes.
    for (const char* id : {"prog-open", "prog-short"}) {
        auto r = runComputingRequest(d, {{"kind", "program"}, {"configuration", id}}, nullptr, &w);
        ASSERT_TRUE(r) << r.message();
        const json& p = r.value()["result"];
        auto direct = programConfiguration(d, w, id);
        ASSERT_TRUE(direct);
        ASSERT_EQ(p["elements"].size(), 1u);
        EXPECT_DOUBLE_EQ(p["elements"][0]["value"][0].get<double>(), direct.value().elements[0].value.real());
        EXPECT_EQ(p["elements"][0]["chain"].size(), 2u);  // the strips' two cells
        EXPECT_EQ(p["configurationKey"], direct.value().configurationKey);
        EXPECT_EQ(p["record"]["computation"], "reduced-order");
        // A passive shunt applies no field: said, not drawn.
        ASSERT_EQ(p["electricalControl"].size(), 1u);
        EXPECT_NE(p["electricalControl"][0]["field"].get<std::string>().find("none applied"), std::string::npos);
        const auto views = computingViews(p);
        ASSERT_NE(viewOf(views, "material-state"), nullptr);
        ASSERT_NE(viewOf(views, "constitutive"), nullptr);
        const AdaptiveView* constitutive = viewOf(views, "constitutive");
        EXPECT_DOUBLE_EQ(constitutive->curves[0].y[0], 1e-9 * p["elements"][0]["chain"][0]["strip"]["modulus"][0].get<double>());
        const json pipeline = computingPipeline(p, views);
        std::vector<std::string> stages;
        for (const json& s : pipeline)
            stages.push_back(s["stage"]);
        EXPECT_NE(std::find(stages.begin(), stages.end(), "material"), stages.end());
        EXPECT_NE(std::find(stages.begin(), stages.end(), "constitutive"), stages.end());
    }
    // The shorted strips are softer: Y^E against Y^E / (1 - k31^2).
    auto open = runComputingRequest(d, {{"kind", "program"}, {"configuration", "prog-open"}}, nullptr, &w);
    auto shorted = runComputingRequest(d, {{"kind", "program"}, {"configuration", "prog-short"}}, nullptr, &w);
    EXPECT_GT(open.value()["result"]["elements"][0]["value"][0].get<double>(), shorted.value()["result"]["elements"][0]["value"][0].get<double>());
    // H(omega; q, c) as a request is programmedTransfer's, configuration by configuration.
    const std::vector<double> f = {50.0, 100.0, 150.0, 200.0, 300.0};
    for (const char* id : {"prog-open", "prog-short"}) {
        auto t = runComputingRequest(d, {{"kind", "transfer"}, {"configuration", id}, {"input", "f1"}, {"output", "x2"}, {"frequencies", f}}, nullptr, &w);
        ASSERT_TRUE(t) << t.message();
        auto direct = programmedTransfer(d, w, id, "f1", "x2", f);
        ASSERT_TRUE(direct) << direct.message();
        const json& tr = t.value()["result"];
        EXPECT_EQ(tr["configurationKey"], direct.value().configurationKey);
        for (size_t k = 0; k < f.size(); ++k) {
            EXPECT_DOUBLE_EQ(tr["real"][k].get<double>(), direct.value().values[k].real());
            EXPECT_DOUBLE_EQ(tr["imaginary"][k].get<double>(), direct.value().values[k].imag());
        }
        const auto views = computingViews(tr);
        ASSERT_NE(viewOf(views, "transfer"), nullptr);
        EXPECT_NE(viewOf(views, "material-state"), nullptr);
    }
    // A comparison and a topology run on the network the materials resolve, with their material states.
    auto cmp = runComputingRequest(d, {{"kind", "topology"}, {"configuration", "prog-short"}}, nullptr, &w);
    ASSERT_TRUE(cmp) << cmp.message();
    ASSERT_TRUE(cmp.value()["result"]["materialStates"].contains("prog-short"));
    EXPECT_EQ(cmp.value()["result"]["materialStates"]["prog-short"]["elements"][0]["id"], "k12-strips");
    // Without the materials nothing programmed is computed, and nothing is substituted.
    for (const json& q : {json{{"kind", "program"}, {"configuration", "prog-open"}},
                          json{{"kind", "transfer"}, {"configuration", "prog-open"}, {"frequencies", f}},
                          json{{"kind", "topology"}, {"configuration", "prog-open"}}}) {
        auto refused = runComputingRequest(d, q);
        ASSERT_FALSE(refused) << q.dump();
        EXPECT_NE(refused.message().find("materials"), std::string::npos) << refused.message();
    }
    // A device without programmable elements is programmed by nothing: it says so.
    auto fixed = runComputingRequest(d, {{"kind", "program"}, {"configuration", "coupled"}}, nullptr, &w);
    ASSERT_TRUE(fixed) << fixed.message();
    EXPECT_TRUE(fixed.value()["result"].contains("fixed"));
}

TEST(ComputingStudio, EncodingsReferencesAndDecodingAreLabelledForWhatTheyAre)
{
    const auto d = read(computing::exampleDesignJson());
    // An amplitude encoding of 0.5 on a 100 Hz carrier: a steady wave of amplitude 0.5 (referenceAmplitude 1).
    auto e = runComputingRequest(d, {{"kind", "encode"}, {"encoding", "amp-ab"}, {"values", {0.5}}, {"sampleRate", 8000.0}});
    ASSERT_TRUE(e) << e.message();
    const json& enc = e.value()["result"];
    EXPECT_EQ(enc["label"], "synthetic");
    ASSERT_TRUE(enc["steady"].get<bool>());
    EXPECT_NEAR(enc["harmonic"]["channels"][0]["amplitude"]["magnitude"].get<double>(), 0.5, 1e-12);
    double peak = 0.0;
    for (const json& s : enc["waveforms"]["channels"][0]["samples"])
        peak = std::max(peak, std::abs(s.get<double>()));
    EXPECT_NEAR(peak, 0.5, 1e-9);
    EXPECT_NE(viewOf(computingViews(enc), "waveforms"), nullptr);
    // An excitation's signals.
    auto x = runComputingRequest(d, {{"kind", "encode"}, {"excitation", "drive"}, {"sampleRate", 8000.0}, {"duration", 0.05}});
    ASSERT_TRUE(x) << x.message();
    EXPECT_EQ(x.value()["result"]["waveforms"]["channels"].size(), 2u);
    // Decoding the encoded waveform gives the value back; the samples' label is carried, and must be stated.
    json measured = {{"sampleRate", 8000.0}, {"channels", {{"in1", enc["waveforms"]["channels"][0]["samples"]}}}};
    auto dec = runComputingRequest(d, {{"kind", "decode"}, {"encoding", "amp-ab"}, {"measured", measured}, {"label", "synthetic"}});
    ASSERT_TRUE(dec) << dec.message();
    EXPECT_NEAR(dec.value()["result"]["values"][0].get<double>(), 0.5, 1e-6);
    EXPECT_EQ(dec.value()["result"]["label"], "synthetic");
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "decode"}, {"encoding", "amp-ab"}, {"measured", measured}}));
    // The filter's digital reference is the second-order band-pass of its own centre and bandwidth: 1 at the centre.
    auto ref = runComputingRequest(d, {{"kind", "reference"}, {"operation", "select"}, {"frequencies", {50.0, 95.0, 100.0, 105.0, 200.0}}});
    ASSERT_TRUE(ref) << ref.message();
    const json& rr = ref.value()["result"];
    EXPECT_EQ(rr["record"]["computation"], "digital");
    EXPECT_EQ(rr["record"]["label"], "reference");
    const json& s = rr["reference"]["bands"][0]["transfer"];
    EXPECT_NEAR(std::hypot(s[2][1].get<double>(), s[2][2].get<double>()), 1.0, 1e-12);
    // At the -3 dB edges f0 -+ B/2 (approximately, for B << f0) |H| = 1 / sqrt(2): (f0^2 - f^2) = f B there.
    const double f = 95.0, b = 10.0, f0 = 100.0;
    EXPECT_NEAR(std::hypot(s[1][1].get<double>(), s[1][2].get<double>()), f * b / std::hypot(f0 * f0 - f * f, f * b), 1e-12);
    // The combination's reference: sum w_i v_i with the operation's weights (1, -1).
    auto comb = runComputingRequest(d, {{"kind", "reference"}, {"operation", "combine"}, {"inputs", {{"a", {0.7}}, {"b", {0.2}}}}});
    ASSERT_TRUE(comb) << comb.message();
    EXPECT_NEAR(comb.value()["result"]["reference"]["value"]["re"].get<double>(), 0.5, 1e-15);
    EXPECT_NE(viewOf(computingViews(rr), "reference"), nullptr);
}

TEST(ComputingStudio, AMaterialStateEncodingRoundTripRunsAsARequest)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(tunableDesign(w));
    const std::vector<double> values = {0.0, 0.5, 1.0};
    auto r = runComputingRequest(d, {{"kind", "material-encoding"}, {"encoding", "r-tuning"}, {"values", values}, {"samples", 100}}, nullptr, &w);
    ASSERT_TRUE(r) << r.message();
    MaterialRoundTripOptions o;
    o.samples = 100;
    auto direct = materialStateRoundTrip(d, w, "r-tuning", values, o);
    ASSERT_TRUE(direct) << direct.message();
    EXPECT_EQ(r.value()["result"]["maximumError"], direct.value()["maximumError"]);
    EXPECT_EQ(r.value()["result"]["resolution"], direct.value()["resolution"]);
    const auto views = computingViews(r.value()["result"]);
    ASSERT_NE(viewOf(views, "round-trip"), nullptr);
    EXPECT_EQ(viewOf(views, "round-trip")->curves[1].y.size(), values.size());
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "material-encoding"}, {"encoding", "r-tuning"}, {"values", values}}));  // no materials
    // An encoding of a material state makes no waveform.
    EXPECT_FALSE(runComputingRequest(d, {{"kind", "encode"}, {"encoding", "r-tuning"}, {"values", {0.5}}}, nullptr, &w));
}

TEST(ComputingStudio, EditsChainRevisionsAndAreValidatedBeforeTheyAreKept)
{
    const json example = computing::exampleDesignJson();
    const auto before = read(example);
    // A configuration changed: its revision and the design's are chained to the previous keys.
    json cfg = {{"id", "detuned"}, {"device", "mech-pair"}, {"nodeParameters", {{"r2", {{"stiffness", {{"value", 47.0}, {"unit", "kN/m"}}}}}}}};
    auto e = editComputingDesign(example, {{"op", "set"}, {"section", "configurations"}, {"item", cfg}}, nullptr);
    ASSERT_TRUE(e) << e.message();
    const auto after = read(e.value()["design"]);
    EXPECT_EQ(after.configuration("detuned")->identity.revision, before.configuration("detuned")->identity.revision + 1);
    EXPECT_EQ(after.configuration("detuned")->identity.parentKey, computing::contentKey(*before.configuration("detuned")));
    EXPECT_EQ(after.configuration("coupled")->identity, before.configuration("coupled")->identity);  // untouched
    EXPECT_EQ(after.identity.revision, before.identity.revision + 1);
    EXPECT_EQ(after.identity.parentKey, computing::contentKey(before));
    EXPECT_EQ(e.value()["designKey"], computing::contentKey(after));
    // Setting the same content changes no revision.
    auto same = editComputingDesign(e.value()["design"], {{"op", "set"}, {"section", "configurations"}, {"item", cfg}}, nullptr);
    ASSERT_TRUE(same) << same.message();
    EXPECT_TRUE(same.value()["revisions"].empty()) << same.value()["revisions"].dump();
    // A new operation of the task, then removed; an unknown id, an unknown section and an invalid result are refused.
    json op = example["task"]["operations"][0];
    op["id"] = "select-2";
    auto added = editComputingDesign(example, {{"op", "set"}, {"section", "operations"}, {"item", op}}, nullptr);
    ASSERT_TRUE(added) << added.message();
    EXPECT_EQ(added.value()["design"]["task"]["operations"].size(), example["task"]["operations"].size() + 1);
    EXPECT_TRUE(editComputingDesign(added.value()["design"], {{"op", "remove"}, {"section", "operations"}, {"id", "select-2"}}, nullptr));
    EXPECT_FALSE(editComputingDesign(example, {{"op", "remove"}, {"section", "operations"}, {"id", "nothing"}}, nullptr));
    EXPECT_FALSE(editComputingDesign(example, {{"op", "set"}, {"section", "wiring"}, {"item", {{"id", "x"}}}}, nullptr));
    json orphan = cfg;
    orphan["device"] = "no-such-device";
    EXPECT_FALSE(editComputingDesign(example, {{"op", "set"}, {"section", "configurations"}, {"item", orphan}}, nullptr));
    // A material state set at the material's current revision; refused without the materials.
    const fpcm::Workspace w = programmableMaterials();
    const json programmed = programmableDesign(w);
    const json setting = {{"region", "strips"}, {"shunt", {{"kind", "capacitance"}, {"capacitance", 5e-9}}}};
    EXPECT_FALSE(editComputingDesign(programmed, {{"op", "material-state"}, {"configuration", "prog-open"}, {"setting", setting}}, nullptr));
    auto ms = editComputingDesign(programmed, {{"op", "material-state"}, {"configuration", "prog-open"}, {"setting", setting}}, &w);
    ASSERT_TRUE(ms) << ms.message();
    const auto prog = read(ms.value()["design"]);
    const auto& states = prog.configuration("prog-open")->materialStates;
    ASSERT_EQ(states.size(), 1u);
    ASSERT_TRUE(states[0].shunt.has_value());
    EXPECT_EQ(states[0].shunt->kind, "capacitance");
    EXPECT_EQ(states[0].materialRevision, revisionOf(w, "pzt-shunted"));
    EXPECT_EQ(prog.configuration("prog-open")->identity.revision, 2);
    // A capacitance shunt between open and short gives a stiffness between theirs.
    auto k = [&](const computing::PhysicalComputingDesign& x, const char* id) { return programConfiguration(x, w, id).value().elements[0].value.real(); };
    const auto base = read(programmed);
    EXPECT_LT(k(prog, "prog-open"), k(base, "prog-open"));
    EXPECT_GT(k(prog, "prog-open"), k(base, "prog-short"));
}

TEST(ComputingStudio, ANetworkAndAConfigurationAreImportedWithWhatBelongsToThem)
{
    const json example = computing::exampleDesignJson(), rapn = rapnJson();
    auto designs = computingDesignsIn(rapn);
    ASSERT_TRUE(designs);
    EXPECT_EQ(designs.value().size(), 1u);
    auto imported = importComputingNetwork(example, rapn);
    ASSERT_TRUE(imported) << imported.message();
    const auto d = read(imported.value()["design"]);
    ASSERT_NE(d.device("rapn"), nullptr);
    for (const char* c : {"A", "B", "C"})
        EXPECT_NE(d.configuration(c), nullptr) << c;
    EXPECT_EQ(d.task.operations.size(), read(example).task.operations.size());  // the task is the design's own
    // The same network again clashes.
    auto again = importComputingNetwork(imported.value()["design"], rapn);
    ASSERT_FALSE(again);
    EXPECT_NE(again.message().find("already has"), std::string::npos);
    EXPECT_FALSE(importComputingNetwork(example, rapn, {"no-such-device"}));
    EXPECT_FALSE(computingDesignsIn(json{{"format", "something-else"}}));
}

TEST(ComputingStudio, AnExperimentIsPlannedForAConfigurationAndAResultIsExportedWithItsProvenance)
{
    const auto rapn = read(rapnJson());
    auto plan = computingExperimentStudy(rapn, {{"designId", "rapn-1"}, {"configuration", "A"}, {"excitation", "identification"}, {"readout", "mics"},
                                                {"input", "m1"}, {"output", "p2"}});
    ASSERT_TRUE(plan) << plan.message();
    const json& st = plan.value()["study"];
    EXPECT_EQ(st["models"][0]["kind"], "physical-computing-design");
    EXPECT_EQ(st["models"][0]["id"], "rapn-1");
    EXPECT_EQ(st["domain"], "acoustic");
    EXPECT_EQ(st["conditions"]["configuration"], "A");
    EXPECT_EQ(st["conditions"]["configurationKey"], computing::configurationKey(computing::normalizeDesign(rapn).value(), *rapn.configuration("A")));
    EXPECT_EQ(st["conditions"]["output"], "p2");
    EXPECT_FALSE(plan.value()["programmed"].get<bool>());
    std::set<std::string> steps;
    for (const json& s : plan.value()["plan"])
        steps.insert(s["step"]);
    for (const char* s : {"network-identification", "excitation", "sensors", "acquisition", "transfer-function-estimation", "input-output-comparison",
                          "repeatability", "uncertainty", "model-calibration", "independent-validation"})
        EXPECT_TRUE(steps.count(s)) << s;
    // An output no sensor reads and an unknown field are refused.
    EXPECT_FALSE(computingExperimentStudy(rapn, {{"configuration", "A"}, {"excitation", "identification"}, {"readout", "mics"}, {"output", "m1"}}));
    EXPECT_FALSE(computingExperimentStudy(rapn, {{"configuration", "A"}, {"excitation", "identification"}, {"readout", "mics"}, {"hardware", true}}));
    // A result exported: JSON with its provenance (the solver of each record), CSV with its curves.
    const auto d = read(computing::exampleDesignJson());
    auto run = runComputingRequest(d, {{"kind", "operation"}, {"operation", "select"}, {"configuration", "coupled"}, {"output", "out1"}});
    ASSERT_TRUE(run) << run.message();
    auto exported = exportComputingResult(run.value(), "json", &d);
    ASSERT_TRUE(exported) << exported.message();
    const json doc = json::parse(exported.value());
    EXPECT_EQ(doc["format"], "resonant.physical-computing-export");
    EXPECT_EQ(doc["result"], run.value());
    EXPECT_EQ(doc["provenance"]["designKey"], computing::contentKey(d));
    EXPECT_FALSE(doc["provenance"]["records"].empty());
    EXPECT_EQ(doc["provenance"]["configurations"]["coupled"]["key"], computing::configurationKey(d, *d.configuration("coupled")));
    EXPECT_EQ(doc["provenance"]["calibrationProfiles"][0]["id"], "cal-1");
    auto csv = exportComputingResult(run.value(), "csv", &d);
    ASSERT_TRUE(csv) << csv.message();
    EXPECT_NE(csv.value().find("view,curve,x,y,x_unit,y_unit"), std::string::npos);
    EXPECT_NE(csv.value().find("\"transfer\""), std::string::npos);
    EXPECT_FALSE(exportComputingResult(run.value(), "xlsx", &d));
    EXPECT_FALSE(exportComputingResult(json{{"format", "other"}}, "json", &d));
}

TEST(ComputingStudio, TheProgrammableExampleRunsFromItsFileWithItsMaterials)
{
    // examples/computing/programmable-resonator.resonant: its materials and its design as written, with no stale reference.
    auto loaded = loadProjectFile(fs::path(RESONANT_SOURCE_DIR) / "examples/computing/programmable-resonator.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    auto w = fpcm::workspaceOf(*loaded.value().project);
    ASSERT_TRUE(w) << w.message();
    ASSERT_TRUE(w.value().validate());
    const auto d = read(loaded.value().project->extensions.at("physical-computing")["designs"].at(0));
    const auto report = computing::checkMaterialReferences(d, w.value());
    EXPECT_TRUE(report.ok());
    EXPECT_TRUE(report.stale.empty());
    // The tuned filter on the open shunt: centred on the strips' open-circuit resonance sqrt(k / m) / 2 pi.
    auto pc = programConfiguration(d, w.value(), "t-open");
    ASSERT_TRUE(pc) << pc.message();
    const double f0 = std::sqrt(pc.value().elements[0].value.real() / kTunableMass) / (2.0 * std::numbers::pi);
    auto run = runComputingRequest(d, {{"kind", "operation"}, {"operation", "tuned-filter"}, {"configuration", "t-open"}, {"output", "x"}}, nullptr, &w.value());
    ASSERT_TRUE(run) << run.message();
    const json& out = run.value()["result"]["physical"]["outputs"][0];
    EXPECT_NEAR(out["peakHz"].get<double>(), f0, 0.01 * f0) << out.dump().substr(0, 400);
    // The short-circuited shunt resonates lower: Y^E against Y^E / (1 - k31^2).
    auto shorted = runComputingRequest(d, {{"kind", "operation"}, {"operation", "tuned-filter"}, {"configuration", "t-short"}, {"output", "x"}}, nullptr, &w.value());
    ASSERT_TRUE(shorted) << shorted.message();
    EXPECT_LT(shorted.value()["result"]["physical"]["outputs"][0]["peakHz"].get<double>(), 0.97 * f0);
}

TEST(ComputingStudio, TheMaterialStateOfAPistonsSuspensionChoosesTheBandTwoCavitiesSelect)
{
    // examples/computing/programmable-cavities.resonant (Demo T, REQ-CHAT-20261128-172): the piston's suspension is two shunted strips.
    auto loaded = loadProjectFile(fs::path(RESONANT_SOURCE_DIR) / "examples/computing/programmable-cavities.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    auto w = fpcm::workspaceOf(*loaded.value().project);
    ASSERT_TRUE(w) << w.message();
    const auto d = read(loaded.value().project->extensions.at("physical-computing")["designs"].at(0));
    const auto report = computing::checkMaterialReferences(d, w.value());
    EXPECT_TRUE(report.ok());
    EXPECT_TRUE(report.stale.empty());
    // The suspension's stiffness from each state: open > mixed > short, and the mixed one their mean (two equal strips in parallel).
    std::map<std::string, double> k;
    for (const char* c : {"open", "mixed", "short"}) {
        auto pc = programConfiguration(d, w.value(), c);
        ASSERT_TRUE(pc) << pc.message();
        k[c] = pc.value().elements[0].value.real();
        EXPECT_GT(pc.value().elements[0].longitudinalResonanceHz, 100.0 * 300.0);  // the quasi-static strips hold far above the band
    }
    EXPECT_GT(k["open"], k["mixed"]);
    EXPECT_GT(k["mixed"], k["short"]);
    EXPECT_NEAR(k["mixed"], 0.5 * (k["open"] + k["short"]), 1e-9 * k["mixed"]);
    // The filter: the open state realizes the requested band, the short state another one, lower.
    const auto normalized = computing::normalizeDesign(d);
    ASSERT_TRUE(normalized) << normalized.message();
    const json& parameters = normalized.value().task.operations.front().parameters;
    const double centre = parameters["centerFrequency"]["value"].get<double>(), bandwidth = parameters["bandwidth"]["value"].get<double>();
    std::map<std::string, json> run;
    for (const char* c : {"open", "short"}) {
        auto r = runComputingRequest(d, {{"kind", "operation"}, {"operation", "select"}, {"configuration", c}, {"output", "pB"}}, nullptr, &w.value());
        ASSERT_TRUE(r) << r.message();
        run[c] = r.value()["result"];
    }
    const double open = run["open"]["physical"]["outputs"][0]["peakHz"].get<double>(), shorted = run["short"]["physical"]["outputs"][0]["peakHz"].get<double>();
    EXPECT_NEAR(open, centre, 0.005 * centre);
    EXPECT_LT(shorted, open - 5.0 * bandwidth);
    // The filter's signal test: the centre tone passes, the octave tones are rejected, in time as in the reference.
    const json& tones = run["open"]["signalTest"]["outputs"][0]["tones"];
    ASSERT_EQ(tones.size(), 3u);
    auto amp = [](const json& z) { return std::hypot(z["re"].get<double>(), z["im"].get<double>()); };
    EXPECT_GT(amp(tones[1]["measured"]), 10.0 * amp(tones[0]["measured"]));
    EXPECT_GT(amp(tones[1]["measured"]), 10.0 * amp(tones[2]["measured"]));
    // Compared on the operation: only the open state realizes the requested band-pass within its tolerance.
    auto cmp = runComputingRequest(d, {{"kind", "compare"}, {"operation", "select"}, {"configurations", {"open", "mixed", "short"}}, {"output", "pB"}}, nullptr,
                                   &w.value());
    ASSERT_TRUE(cmp) << cmp.message();
    const json& rows = cmp.value()["result"]["configurations"];
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_TRUE(rows[0]["realizes"].get<bool>()) << rows[0].dump().substr(0, 400);
    EXPECT_FALSE(rows[1]["realizes"].get<bool>());
    EXPECT_FALSE(rows[2]["realizes"].get<bool>());
    const auto compared = computingViews(cmp.value()["result"]);
    ASSERT_NE(viewOf(compared, "configurations"), nullptr);
    EXPECT_EQ(viewOf(compared, "configurations")->curves[0].y.size(), 3u);
    EXPECT_NE(viewOf(compared, "precision"), nullptr);
    const auto views = computingViews(run["open"]);
    EXPECT_NE(viewOf(views, "tones"), nullptr);
    EXPECT_NE(viewOf(views, "error"), nullptr);
    EXPECT_NE(viewOf(views, "material-state"), nullptr);
}

TEST(PhysicalComputingService, TheStudiosEditsExperimentsAndProgrammedRequestsGoThroughTheService)
{
    // A project with the field-programmable materials and the programmable design kept in it.
    auto project = Project::createNew("studio");
    const fpcm::Workspace w = programmableMaterials();
    fpcm::storeWorkspace(*project, w);
    services::OwnedProjectHost host(std::move(project));
    services::Session session(host);
    auto& svc = session.services().computing;
    const services::CallContext c;
    json design = programmableDesign(w);
    design["id"] = "programmable";
    ASSERT_TRUE(svc.setDesign(c, design));
    // A programmed request runs with the project's materials (the service passes them).
    auto run = svc.run(c, {{"kind", "program"}, {"designId", "programmable"}, {"configuration", "prog-short"}});
    ASSERT_TRUE(run) << run.error().message;
    EXPECT_EQ(run.value()["result"]["elements"][0]["id"], "k12-strips");
    auto t = svc.run(c, {{"kind", "transfer"}, {"designId", "programmable"}, {"configuration", "prog-short"}, {"frequencies", {100.0, 200.0}}});
    ASSERT_TRUE(t) << t.error().message;
    // An edit is one undoable step with its revisions; an invalid edit keeps nothing.
    auto e = svc.edit(c, "programmable", {{"op", "material-state"}, {"configuration", "prog-short"},
                                          {"setting", {{"region", "strips"}, {"shunt", {{"kind", "capacitance"}, {"capacitance", 2e-9}}}}}});
    ASSERT_TRUE(e) << e.error().message;
    EXPECT_FALSE(e.value().result["revisions"].empty());
    const json kept = svc.designs(c).value()[0];
    EXPECT_EQ(kept["configurations"].back()["materialStates"][0]["shunt"]["kind"], "capacitance");
    EXPECT_FALSE(svc.edit(c, "programmable", {{"op", "set"}, {"section", "configurations"}, {"item", {{"id", "x"}, {"device", "none"}}}}));
    EXPECT_FALSE(svc.edit(c, "no-such-design", {{"op", "remove"}, {"section", "encodings"}, {"id", "amp-ab"}}));
    EXPECT_EQ(svc.designs(c).value()[0], kept);
    // An exported result of the service carries the design's provenance.
    auto exported = svc.exportResult(c, {{"result", run.value()}, {"format", "json"}, {"designId", "programmable"}});
    ASSERT_TRUE(exported) << exported.error().message;
    // The stored design changed after the run: its key no longer matches, so no design is attached.
    EXPECT_FALSE(json::parse(exported.value())["provenance"].contains("design"));
    auto fresh = svc.run(c, {{"kind", "program"}, {"designId", "programmable"}, {"configuration", "prog-short"}});
    ASSERT_TRUE(fresh) << fresh.error().message;
    auto exported2 = svc.exportResult(c, {{"result", fresh.value()}, {"format", "json"}, {"designId", "programmable"}});
    ASSERT_TRUE(exported2) << exported2.error().message;
    const json prov = json::parse(exported2.value())["provenance"];
    EXPECT_EQ(prov["materialRevisions"]["strips"], revisionOf(w, "pzt-shunted"));
    // A laboratory study planned for the example's mechanical device, linking the stored design.
    ASSERT_TRUE(svc.setDesign(c, computing::exampleDesignJson()));
    auto planned = svc.createExperiment(c, {{"designId", "example-two-resonator-filter"}, {"configuration", "coupled"}, {"excitation", "drive"},
                                            {"readout", "displacements"}, {"input", "in1"}, {"output", "out1"}});
    ASSERT_TRUE(planned) << planned.error().message;
    auto studies = session.services().laboratory.studies(c);
    ASSERT_TRUE(studies);
    bool linked = false;
    for (const json& s : studies.value())
        for (const json& m : s.value("models", json::array()))
            linked = linked || (m["kind"] == "physical-computing-design" && m["id"] == "example-two-resonator-filter" && !m.value("revision", std::string()).empty());
    EXPECT_TRUE(linked) << studies.value().dump().substr(0, 1500);
    EXPECT_FALSE(svc.createExperiment(c, {{"configuration", "coupled"}}));  // an inline design is not linked
}
