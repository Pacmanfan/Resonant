// Distributed physical systems in the Experimental Laboratory (Prompt 38 stage 7, REQ-CHAT-20261128-179,
// RES-DPS-038, -039): a synthetic measurement campaign of CAN-1 (labelled synthetic: no node was built)
// associated with its nodes, aligned from a shared acoustic event without merging the records, compared
// with the coupled and the isolated network models, its channels judged against their models, the
// validation report, and a node's parameter calibrated into a new revision of the system and validated
// on another run. The expectations are the campaign's stated truth.
#include "LaboratoryFixture.h"

#include "coupling/DistributedLaboratory.h"
#include "coupling/LaboratoryModels.h"
#include "distributed/DistributedSystem.h"

#include <cmath>

using namespace laboratory_test;
using namespace resonant::coupling;

namespace {

const json kOffsets{{"T", 0.0}, {"Q", -60e-6}, {"N1", 120e-6}, {"N2", -80e-6}, {"N3", 40e-6}, {"N4", 200e-6}};
const json kDrive{{"N1/driver", 2e-3}, {"N2/driver", 2e-3}, {"N3/driver", 2e-3}, {"N4/driver", 2e-3}};

json campaign(const Project& p, const json& more = json::object())
{
    json spec{{"truth", {{"offsets", kOffsets}}}, {"drive", kDrive}, {"frequencyHz", 1000.0}, {"noise", 0.002}, {"eventSource", {0.1, 2.0, 0.0}},
              {"seed", 3}, {"messages", 300}};
    for (const auto& [k, v] : more.items())
        spec[k] = v;
    auto r = distributedLaboratory({{"analysis", "synthetic"}, {"system", "can-1"}, {"spec", spec}}, &p);
    EXPECT_TRUE(r.ok()) << r.message();
    return r.ok() ? r.value() : json::object();
}

}  // namespace

TEST(DistributedLaboratory, NodeClocksAreAlignedFromASharedEventAndTheRecordsStaySeparate)
{
    auto loaded = loadProjectFile(std::string(RESONANT_SOURCE_DIR) + "/examples/distributed/can-1.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    const Project& p = *loaded.value().project;
    const json c = campaign(p);
    EXPECT_EQ(c["label"], "synthetic");
    ASSERT_EQ(c["records"].size(), 6u);
    // Every record names a node, interface and sensor of the system; a record of an unknown node is not associated.
    auto assoc = distributedLaboratory({{"analysis", "associate"}, {"system", "can-1"}, {"records", c["records"]}}, &p);
    ASSERT_TRUE(assoc.ok()) << assoc.message();
    EXPECT_TRUE(assoc.value()["allAssociated"].get<bool>());
    json stray = c["records"][0];
    stray["node"] = "Z";
    auto bad = distributedLaboratory({{"analysis", "associate"}, {"system", "can-1"}, {"records", json::array({stray})}}, &p);
    ASSERT_TRUE(bad.ok());
    EXPECT_FALSE(bad.value()["allAssociated"].get<bool>());
    // Each node's offset from the shared event, against the reference clock (T's): the campaign's truth.
    auto al = distributedLaboratory({{"analysis", "align"}, {"system", "can-1"}, {"records", c["records"]}, {"reference", "T"},
                                     {"eventSource", {0.1, 2.0, 0.0}}, {"positionUncertainty", 0.001}},
                                    &p);
    ASSERT_TRUE(al.ok()) << al.message();
    ASSERT_EQ(al.value()["offsets"].size(), 6u);
    for (const auto& o : al.value()["offsets"]) {
        const double truth = kOffsets.at(o["node"].get<std::string>()).get<double>() - kOffsets.at("T").get<double>();
        EXPECT_NEAR(o["offset"].get<double>(), truth, 3.0 * o["uncertainty"].get<double>()) << o.dump();
        EXPECT_GT(o["uncertainty"].get<double>(), 0.0);
    }
    EXPECT_FALSE(al.value()["method"].get<std::string>().empty());
    // The records are not merged: each keeps its node and its own clock.
    EXPECT_EQ(c["records"][2]["node"], "N1");
    EXPECT_DOUBLE_EQ(c["records"][2]["time"][0].get<double>(), 0.0);
    // The node states against the coupled model: consistent once aligned, far off with the clocks as recorded.
    json req{{"analysis", "nodes"}, {"system", "can-1"}, {"frequencyHz", 1000.0}, {"drive", kDrive}, {"phasors", c["phasors"]}};
    auto raw = distributedLaboratory(req, &p);
    req["alignment"] = al.value();
    auto aligned = distributedLaboratory(req, &p);
    ASSERT_TRUE(raw.ok() && aligned.ok()) << raw.message() << aligned.message();
    EXPECT_LT(aligned.value()["rmsNormalizedErrorCoupled"].get<double>(), 2.0) << aligned.value().dump().substr(0, 600);
    EXPECT_GT(raw.value()["rmsNormalizedErrorCoupled"].get<double>(), 10.0);
    // The isolated nodes (the direct paths alone) do not explain what the coupled model does.
    EXPECT_GT(aligned.value()["rmsNormalizedErrorIsolated"].get<double>(), aligned.value()["rmsNormalizedErrorCoupled"].get<double>());
}

TEST(DistributedLaboratory, ChannelsFieldPointsAndTheValidationReport)
{
    auto loaded = loadProjectFile(std::string(RESONANT_SOURCE_DIR) + "/examples/distributed/can-1.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    Project& p = *loaded.value().project;
    const json c = campaign(p);
    auto al = distributedLaboratory({{"analysis", "align"}, {"system", "can-1"}, {"records", c["records"]}, {"reference", "T"}, {"eventSource", {0.1, 2.0, 0.0}}}, &p);
    ASSERT_TRUE(al.ok());
    // The message log against the channels' models, the senders' and receivers' offsets removed.
    auto ch = distributedLaboratory({{"analysis", "channels"}, {"system", "can-1"}, {"messages", c["messages"]}, {"alignment", al.value()}}, &p);
    ASSERT_TRUE(ch.ok()) << ch.message();
    for (const auto& r : ch.value()["channels"]) {
        EXPECT_TRUE(r["latencyConsistent"].get<bool>()) << r.dump();
        EXPECT_TRUE(r["lossConsistent"].get<bool>()) << r.dump();
    }
    // Without the offsets the latencies are biased by them: some channel is no longer consistent.
    auto biased = distributedLaboratory({{"analysis", "channels"}, {"system", "can-1"}, {"messages", c["messages"]}}, &p);
    ASSERT_TRUE(biased.ok());
    bool any = false;
    for (const auto& r : biased.value()["channels"])
        any = any || !r["latencyConsistent"].get<bool>();
    EXPECT_TRUE(any);
    // Field points against the network's field (magnitudes).
    json points = json::array();
    auto field = distributedLaboratory({{"analysis", "field"}, {"system", "can-1"}, {"frequencyHz", 1000.0}, {"drive", kDrive},
                                        {"points", json::array({{{"output", "p1"}, {"position", {0.1, 1.9, 0.0}}, {"value", {0.0, 0.0}}, {"uncertainty", 0.01}}})}},
                                       &p);
    ASSERT_TRUE(field.ok()) << field.message();
    EXPECT_EQ(field.value()["points"].size(), 1u);
    // The report: four sections, the synthetic data said to verify the method only.
    json nodes = distributedLaboratory({{"analysis", "nodes"}, {"system", "can-1"}, {"frequencyHz", 1000.0}, {"drive", kDrive}, {"phasors", c["phasors"]},
                                        {"alignment", al.value()}},
                                       &p)
                     .value();
    auto report = distributedLaboratory({{"analysis", "report"}, {"system", "can-1"},
                                         {"analyses", {{"nodes", nodes}, {"channels", ch.value()},
                                                       {"cooperative", {{"measured", 2.6}, {"predicted", 2.61}, {"uncertainty", 0.05}, {"label", "synthetic"}}}}}},
                                        &p);
    ASSERT_TRUE(report.ok()) << report.message();
    std::set<std::string> sections;
    for (const auto& sct : report.value()["sections"])
        sections.insert(sct["section"].get<std::string>());
    for (const char* name : {"node behaviour", "physical coupling", "communication", "cooperative performance"})
        EXPECT_TRUE(sections.count(name)) << name;
    EXPECT_NE(report.value()["statement"].get<std::string>().find("not experimental validation"), std::string::npos);
    EXPECT_FALSE(distributedLaboratory({{"analysis", "guess"}, {"system", "can-1"}}, &p).ok());
}

TEST(DistributedLaboratory, ANodeParameterIsCalibratedIntoANewSystemRevisionAndValidated)
{
    Fixture f("can-1.resonant", "distributed");
    const auto before = distributed::workspaceOf(f.session.project()).value().system("can-1")->toJson();
    // The laboratory's parameters of the node transfer: the ports' and the medium's.
    const json model{{"system", "can-1"}, {"input", "N2/driver"}, {"output", "T/mic"}};
    auto params = f.s.laboratory.modelParameters(f.local(), kDistributedLabModel, model);
    ASSERT_TRUE(params) << params.error().message;
    bool mass = false, position = false;
    for (const json& x : params.value()) {
        mass = mass || x["id"] == "N2.membrane.mass";
        position = position || x["id"] == "N2.position.x";
    }
    EXPECT_TRUE(mass && position);
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), {{"id", "st-n2"},
                                                     {"name", "Node N2's position"},
                                                     {"objective", "find where node N2 stands from its transfer to the target"},
                                                     {"domain", "acoustic"},
                                                     {"models", {{{"kind", "distributed-system"}, {"id", "can-1"}}}}}));
    // Two synthetic runs of a node that stands 2 cm further along x than the system says.
    std::vector<double> freqs;
    for (double fr = 800.0; fr <= 1200.0; fr += 10.0)
        freqs.push_back(fr);
    std::vector<std::string> ids;
    for (int run : {1, 2}) {
        const json c = campaign(f.session.project(), {{"truth", {{"offsets", kOffsets}, {"parameters", {{"N2.position.x", -0.23}}}}},
                                                      {"seed", 10 + run},
                                                      {"noise", 2.0},
                                                      {"transfers", json::array({{{"input", "N2/driver"}, {"output", "T/mic"}, {"frequencies", freqs},
                                                                                  {"fileName", "n2-run" + std::to_string(run) + ".csv"}}})}});
        ASSERT_EQ(c["files"].size(), 1u);
        auto imported = f.s.laboratory.importDataset(f.local(), {{"content", c["files"][0]["content"]}, {"fileName", c["files"][0]["fileName"]},
                                                                 {"provenance", "synthetic"}, {"study", "st-n2"}, {"role", run == 1 ? "calibration" : "validation"}});
        ASSERT_TRUE(imported) << imported.error().message;
        ids.push_back(Fixture::datasetOf(imported.value().result));
    }
    const json cal = f.calibrate({{"id", "cal-n2"}, {"study", "st-n2"}, {"model", kDistributedLabModel}, {"configuration", model},
                                  {"parameters", {{{"id", "N2.position.x"}}}}, {"datasets", {ids[0]}}, {"observable", "real-imag"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 1200);
    EXPECT_NEAR((*parameter(cal, "N2.position.x"))["estimate"].get<double>(), -0.23, 0.002);
    EXPECT_FALSE(f.s.laboratory.validate(f.local(), "cal-n2", {ids[0]}, "val-same"));
    auto val = f.s.laboratory.validate(f.local(), "cal-n2", {ids[1]}, "val-n2");
    ASSERT_TRUE(val) << val.error().message;
    // Applied: a new revision of the system beside the original, which is unchanged.
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-n2", json::object());
    ASSERT_TRUE(applied) << applied.error().message;
    ASSERT_EQ(applied.value().result["kind"], "distributed-system-revision") << applied.value().result.dump();
    auto ws = distributed::workspaceOf(f.session.project());
    ASSERT_TRUE(ws);
    EXPECT_EQ(ws.value().system("can-1")->toJson(), before);
    const distributed::System* revised = ws.value().system(applied.value().result["system"].get<std::string>());
    ASSERT_NE(revised, nullptr);
    EXPECT_EQ(revised->identity.revision, 2);
    EXPECT_EQ(revised->identity.parentKey, "can-1");
    EXPECT_NEAR(revised->node("N2")->position.x(), -0.23, 0.002);
}
