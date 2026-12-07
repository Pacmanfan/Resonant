// The optical engine through its service (REQ-CHAT-20261206-006, RES-COPT-031): the catalog and the eight
// Sculpting Light configurations, kept scenes and their edits (undoable), every operation through the one
// funnel - now and as a job with progress and cancellation - the results the session keeps, and export.
#include "coupling/OpticsOperations.h"
#include "project/Project.h"
#include "services/Services.h"
#include "services/Session.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <thread>

using namespace resonant;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {

const std::vector<std::string> kExamples{"a-refractive-typography", "b-grayscale-caustics", "c-reflective-caustics",
                                         "d-angular-multiplexing",  "e-chromatic-caustics", "f-focal-patterns",
                                         "g-volumetric-caustics",   "h-beam-shaping"};

// Waits for a job to end; its view.
services::JobView waitFor(services::Session& session, const services::CallContext& c, const std::string& id, int seconds = 300)
{
    services::JobView v;
    for (int i = 0; i < seconds * 50; ++i) {
        auto info = session.services().jobs.get(c, id);
        if (info) {
            v = info.value();
            if ((v.state == "completed" && !v.resultIds.empty()) || v.state == "failed" || v.state == "cancelled")
                return v;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return v;
}

fs::path scratch(const std::string& name)
{
    const fs::path p = fs::temp_directory_path() / ("resonant-optics-service-" + name);
    fs::remove_all(p);
    return p;
}

}  // namespace

TEST(OpticsOperations, TheCatalogListsTheEightConfigurations)
{
    ASSERT_FALSE(coupling::opticsExamplesDirectory().empty()) << "examples/optics is found from the test's folder";
    const json c = coupling::opticsCatalog(nullptr);
    std::set<std::string> ids;
    for (const json& e : c["examples"])
        ids.insert(e["id"].get<std::string>());
    for (const std::string& id : kExamples)
        EXPECT_TRUE(ids.count(id)) << id;
    std::set<std::string> ops;
    for (const json& o : c["operations"])
        ops.insert(o["id"].get<std::string>());
    EXPECT_EQ(ops, (std::set<std::string>{"validate", "forward", "design", "analysis", "sensitivity", "compare"}));
    EXPECT_EQ(c["fidelities"].size(), 3u);
    EXPECT_EQ(c["sensitivityParameters"].size(), 8u);
    EXPECT_GE(c["materials"].size(), 10u);
    EXPECT_EQ(c["documents"].size(), 5u);
}

TEST(OpticsOperations, EveryConfigurationIsAValidDocumentOfItsKind)
{
    const std::map<std::string, std::string> kinds{
        {"a-refractive-typography", "caustic-design"}, {"b-grayscale-caustics", "caustic-design"},
        {"c-reflective-caustics", "caustic-design"},   {"d-angular-multiplexing", "multi-condition-design"},
        {"e-chromatic-caustics", "chromatic-study"},   {"f-focal-patterns", "caustic-design"},
        {"g-volumetric-caustics", "spatial-design"},   {"h-beam-shaping", "caustic-design"}};
    for (const auto& [id, kind] : kinds) {
        auto r = coupling::runOptics({{"operation", "validate"}, {"example", id}}, {});
        ASSERT_TRUE(r) << id << ": " << r.message();
        EXPECT_TRUE(r.value().document.value("valid", false)) << id << ": " << r.value().document.value("error", std::string());
        EXPECT_EQ(r.value().document["kind"], kind) << id;
    }
    // A request names exactly one document, and nothing that is not an optics document.
    EXPECT_FALSE(coupling::runOptics({{"operation", "validate"}}, {}));
    EXPECT_FALSE(coupling::runOptics({{"operation", "validate"}, {"example", "h-beam-shaping"}, {"file", "x.json"}}, {}));
    EXPECT_FALSE(coupling::runOptics({{"operation", "validate"}, {"example", "../secrets"}}, {}));
    EXPECT_FALSE(coupling::runOptics({{"operation", "validate"}, {"document", {{"format", "resonant.project"}}}}, {}));
    EXPECT_FALSE(coupling::runOptics({{"operation", "design"}, {"example", "h-beam-shaping"}, {"fidelity", "ultra"}}, {}));
    EXPECT_FALSE(coupling::runOptics({{"operation", "spin"}, {"example", "h-beam-shaping"}}, {}));
}

TEST(OpticsOperations, EveryConfigurationIsDesignedThroughTheFunnel)
{
    // The eight configurations at preview fidelity, each by the operation every client uses. What each
    // design achieves is verified by its own phase's tests; here: each runs, returns its report, its
    // maps and its geometry, and closes its energy ledger.
    for (const std::string& id : kExamples) {
        auto r = coupling::runOptics({{"operation", "design"}, {"example", id}, {"fidelity", "preview"}}, {});
        ASSERT_TRUE(r) << id << ": " << r.message();
        const json& d = r.value().document;
        EXPECT_EQ(d["format"], "resonant.optics-result") << id;
        EXPECT_TRUE(d["report"].is_object() && !d["report"].empty()) << id;
        ASSERT_TRUE(d.contains("geometry")) << id;
        const json& g = d["geometry"];
        EXPECT_EQ(g["heights"].size(), std::size_t(g["nx"].get<int>() * g["ny"].get<int>())) << id;
        if (id != "g-volumetric-caustics" && id != "d-angular-multiplexing")
            EXPECT_TRUE(d.contains("scene")) << id;
        for (const json& m : d["maps"])
            EXPECT_EQ(m["values"].size(), std::size_t(m["nx"].get<int>() * m["ny"].get<int>())) << id << " " << m["id"];
        ASSERT_TRUE(r.value().objects) << id;
    }
}

TEST(OpticsService, ScenesAreKeptEditedAndUndone)
{
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    ASSERT_TRUE(svc.setScene(c, "beam", {{"example", "h-beam-shaping"}, {"selected", "uniform-disc"}}));
    auto list = svc.scenes(c);
    ASSERT_TRUE(list);
    ASSERT_EQ(list.value()["scenes"].size(), 1u);
    EXPECT_EQ(list.value()["scenes"][0]["kind"], "caustic-design");
    auto kept = svc.scene(c, "beam");
    ASSERT_TRUE(kept);
    EXPECT_EQ(kept.value()["document"]["selected"], "uniform-disc");
    EXPECT_FALSE(kept.value()["baseDirectory"].get<std::string>().empty());

    // One member at a time: the source, the settings; a broken one is refused and changes nothing.
    json source = kept.value()["document"]["source"];
    source["power"] = 2.0;
    ASSERT_TRUE(svc.setScenePart(c, "beam", "source", source));
    ASSERT_TRUE(svc.setScenePart(c, "beam", "settings", {{"fidelity", "preview"}}));
    EXPECT_FALSE(svc.setScenePart(c, "beam", "source", {{"kind", "nonsense"}}));
    EXPECT_FALSE(svc.setScenePart(c, "beam", "format", "resonant.project"));
    EXPECT_FALSE(svc.setScene(c, "broken", {{"document", {{"format", "resonant.caustic-design"}}}}));
    EXPECT_EQ(svc.scene(c, "beam").value()["document"]["source"]["power"], 2.0);

    // A kept scene is run by name.
    auto r = svc.evaluate(c, {{"operation", "validate"}, {"scene", "beam"}});
    ASSERT_TRUE(r) << r.error().message;
    EXPECT_TRUE(r.value()["valid"].get<bool>());

    // Undo the settings and the source; delete; undo the delete.
    ASSERT_TRUE(session.services().project.undo(c));
    ASSERT_TRUE(session.services().project.undo(c));
    EXPECT_EQ(svc.scene(c, "beam").value()["document"]["source"].value("power", 1.0), 1.0);
    ASSERT_TRUE(svc.deleteScene(c, "beam"));
    EXPECT_FALSE(svc.scene(c, "beam"));
    EXPECT_FALSE(svc.deleteScene(c, "beam"));
    ASSERT_TRUE(session.services().project.undo(c));
    EXPECT_TRUE(svc.scene(c, "beam"));
}

TEST(OpticsService, AForwardSimulationReturnsItsMapsAndLedger)
{
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    auto r = svc.evaluate(c, {{"operation", "forward"}, {"example", "h-beam-shaping"}, {"fidelity", "preview"}, {"rays", 20000},
                              {"include", {"maps"}}});
    ASSERT_TRUE(r) << r.error().message;
    const json& d = r.value();
    ASSERT_FALSE(d["resultId"].get<std::string>().empty());
    ASSERT_EQ(d["maps"].size(), 1u);
    double total = 0;
    for (const json& v : d["maps"][0]["values"])
        total += v.get<double>();
    const json& ledger = d["report"]["ledger"];
    EXPECT_NEAR(total, d["maps"][0]["total"].get<double>(), 1e-9);
    EXPECT_GT(total, 0.5) << "most of the 1 W laser reaches the work plane through the flat plate";
    EXPECT_TRUE(ledger.is_object());
    // Without "include" the values stay with the session: the summary is small.
    auto summary = svc.result(c, d["resultId"], json::array());
    ASSERT_TRUE(summary);
    EXPECT_FALSE(summary.value()["maps"][0].contains("values"));
    EXPECT_TRUE(summary.value()["kept"].get<bool>());
}

TEST(OpticsService, ADesignJobIsAnalysedSweptComparedAndExported)
{
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    auto job = svc.start(c, {{"operation", "design"}, {"example", "h-beam-shaping"}, {"fidelity", "preview"}});
    ASSERT_TRUE(job) << job.error().message;
    const services::JobView v = waitFor(session, c, job.value().id);
    ASSERT_EQ(v.state, "completed") << (v.error ? v.error->message : std::string());
    EXPECT_DOUBLE_EQ(v.progress, 1.0);
    const std::string design = v.resultIds.front();

    auto full = svc.result(c, design, json::array({"all"}));
    ASSERT_TRUE(full);
    const json& d = full.value();
    EXPECT_GT(d["analysis"]["beam"]["uniformity"].get<double>(), d["analysis"]["before"]["uniformity"].get<double>());
    EXPECT_GT(d["geometry"]["sag"].get<double>(), 0.0);
    EXPECT_EQ(d["scene"]["format"], "resonant.optical-scene");

    // The designed scene traces like any scene: its own forward simulation.
    auto forward = svc.evaluate(c, {{"operation", "forward"}, {"document", d["scene"]}});
    ASSERT_TRUE(forward) << forward.error().message;

    // Analysis with other options, a sensitivity sweep and a comparison, all of the kept result.
    auto a = svc.evaluate(c, {{"operation", "analysis"}, {"result", design}, {"inset", 2}});
    ASSERT_TRUE(a) << a.error().message;
    EXPECT_EQ(a.value()["analysis"]["beam"]["inset"], 2);
    auto s = svc.evaluate(c, {{"operation", "sensitivity"}, {"result", design}, {"parameter", "relief"}, {"values", {0.0, 1.0}},
                              {"sweepRays", 20000}});
    ASSERT_TRUE(s) << s.error().message;
    const json& points = s.value()["sensitivity"]["points"];
    ASSERT_EQ(points.size(), 2u);
    EXPECT_LT(points[0]["beam"]["uniformity"].get<double>(), points[1]["beam"]["uniformity"].get<double>())
        << "the relief at full height shapes the beam; none leaves it Gaussian";
    auto cmp = svc.evaluate(c, {{"operation", "compare"}, {"results", {design, forward.value()["resultId"]}}, {"map", "final"}});
    EXPECT_FALSE(cmp) << "a forward result has no map called final";
    cmp = svc.evaluate(c, {{"operation", "compare"}, {"results", {design, design}}, {"target", design}});
    ASSERT_TRUE(cmp) << cmp.error().message;
    EXPECT_EQ(cmp.value()["comparison"]["results"].size(), 2u);

    // Export: the document, the maps and heights, the element as a solid, the engine's own outputs.
    const fs::path folder = scratch("export");
    auto e = svc.exportResult(c, design, folder.string(), {});
    ASSERT_TRUE(e) << e.error().message;
    std::set<std::string> files;
    for (const json& f : e.value()["files"])
        files.insert(f.get<std::string>());
    for (const char* f : {"result.json", "map-final.csv", "map-target.csv", "geometry-heights.csv", "element.stl", "element.obj", "report.json"})
        EXPECT_TRUE(files.count(f)) << f;
    EXPECT_GT(fs::file_size(folder / "element.stl"), 84u + 50u * 1000u);
    EXPECT_FALSE(svc.exportResult(c, "no-such-result", folder.string(), {}));
    EXPECT_FALSE(svc.exportResult(c, design, folder.string(), {"docx"}));
    fs::remove_all(folder);
}

TEST(OpticsService, AJobIsCancelledAndPermissionsAreChecked)
{
    services::OwnedProjectHost host(Project::createNew("optics"));
    services::Session session(host);
    auto& svc = session.services().optics;
    const services::CallContext c;
    auto job = svc.start(c, {{"operation", "design"}, {"example", "b-grayscale-caustics"}, {"fidelity", "high"}});
    ASSERT_TRUE(job) << job.error().message;
    ASSERT_TRUE(session.services().jobs.cancel(c, job.value().id));
    const services::JobView v = waitFor(session, c, job.value().id, 120);
    EXPECT_EQ(v.state, "cancelled");
    EXPECT_TRUE(v.resultIds.empty());
    EXPECT_FALSE(svc.start(c, {{"operation", "validate"}, {"example", "h-beam-shaping"}})) << "validate does not run as a job";

    // A caller allowed to read reads, and nothing more: no change, no job, no file read or written.
    services::CallContext reader;
    reader.permissions = static_cast<std::uint32_t>(services::Permission::Read);
    EXPECT_TRUE(svc.catalog(reader));
    EXPECT_TRUE(svc.evaluate(reader, {{"operation", "validate"}, {"example", "h-beam-shaping"}}));
    EXPECT_FALSE(svc.setScene(reader, "beam", {{"example", "h-beam-shaping"}}));
    EXPECT_FALSE(svc.start(reader, {{"operation", "forward"}, {"example", "h-beam-shaping"}}));
    EXPECT_FALSE(svc.evaluate(reader, {{"operation", "validate"}, {"file", "examples/optics/h-beam-shaping.json"}}));
    auto r = svc.evaluate(c, {{"operation", "forward"}, {"example", "h-beam-shaping"}, {"fidelity", "preview"}, {"rays", 5000}});
    ASSERT_TRUE(r) << r.error().message;
    EXPECT_FALSE(svc.exportResult(reader, r.value()["resultId"], scratch("reader").string(), {}));
}
