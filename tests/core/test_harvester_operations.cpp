// The energy harvester's operations by name (Prompt 33 stage 6, REQ-CHAT-20261128-119; RES-REH-034): every operation of
// the catalog runs on REH-1, names the device's revision and the fidelity of what computed it, and changes nothing.

#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterOperations.h"
#include "project/Project.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

TEST(HarvesterOperations, EveryOperationOfTheCatalogRunsAndNamesItsRevision)
{
    auto project = Project::createNew("harvester");
    HarvesterWorkspace w;
    ASSERT_TRUE(w.put(HarvesterDevice::reference()).ok());
    storeHarvesterWorkspace(*project, w);
    const json before = project->extensions;
    const json catalog = harvesterCatalog();
    json bareFace = json::object();
    bareFace["id"] = "F";
    bareFace["stages"] = json::object();
    bareFace["stages"]["collection"] = json::object({{"kind", "baffle"}});
    ASSERT_TRUE(catalog.contains("operations"));
    const std::map<std::string, json> options = {
        {"harmonic", {{"frequencyHz", 212.0}}},
        {"transient", {{"duration", 0.05}, {"samples", 200}, {"series", false}}},
        {"frequency-response", {{"startHz", 180.0}, {"endHz", 260.0}, {"points", 41}}},
        {"load-sweep", {{"frequencyHz", 212.0}, {"resistances", {1e4, 3e4, 1e5}}}},
        {"band", {{"startHz", 180.0}, {"endHz", 260.0}, {"pressureRms", 2.0}, {"points", 41}}},
        {"ledger", {{"frequencyHz", 212.0}}},
        {"diagnostics", {{"frequencyHz", 212.0}}},
        {"compare", {{"startHz", 150.0}, {"endHz", 300.0}, {"points", 61}, {"designs", json::array({bareFace})}}},
        {"array", {{"rows", 1}, {"columns", 2}, {"spacing", 0.1}, {"frequencyHz", 212.0}}},
        {"scene", {{"startHz", 180.0}, {"endHz", 260.0}, {"points", 41}, {"gridSamples", 11}, {"style", "cinematic"}}},
        {"state", {{"frequencyHz", 212.0}, {"phaseDeg", 30.0}}},
        {"reference-study", {{"points", 21}, {"optimizationEvaluations", 8}, {"robustSamples", 4}, {"optimizationPoints", 21}}},
    };
    for (const json& op : catalog["operations"]) {
        const std::string id = op["id"];
        json request = options.count(id) ? options.at(id) : json::object();
        request["operation"] = id;
        request["device"] = "reh-1";
        auto r = evaluateHarvester(request, project.get());
        ASSERT_TRUE(r.ok()) << id << ": " << r.message();
        EXPECT_EQ(r.value()["operation"], id);
        EXPECT_EQ(r.value()["device"], "reh-1");
        EXPECT_EQ(r.value()["revision"], "1");
        EXPECT_TRUE(r.value().contains("definition")) << id;
        EXPECT_TRUE(r.value().contains("result")) << id;
        // The simulation configuration that made it: the request's settings.
        ASSERT_TRUE(r.value().contains("configuration")) << id;
        for (const auto& [key, value] : request.items()) {
            if (key != "operation" && key != "device") {
                EXPECT_EQ(r.value()["configuration"][key], value) << id << " " << key;
            }
        }
    }
    // The scene names each dataset's encoding in the requested style; the state is at the requested phase.
    auto scene = evaluateHarvester({{"operation", "scene"}, {"device", "reh-1"}, {"points", 41}, {"gridSamples", 11}, {"style", "material-science"}}, project.get());
    ASSERT_TRUE(scene.ok()) << scene.message();
    EXPECT_EQ(scene.value()["result"]["style"]["id"], "material-science");
    EXPECT_EQ(scene.value()["result"]["encodings"].size(), scene.value()["result"]["items"].size());
    EXPECT_FALSE(evaluateHarvester({{"operation", "scene"}, {"device", "reh-1"}, {"style", "psychedelic"}}, project.get()).ok());
    auto state = evaluateHarvester({{"operation", "state"}, {"device", "reh-1"}, {"phaseDeg", 90.0}}, project.get());
    ASSERT_TRUE(state.ok()) << state.message();
    EXPECT_NEAR(state.value()["result"]["phase"].get<double>(), 3.14159265358979 / 2.0, 1e-12);
    EXPECT_EQ(catalog["presentationStyles"].size(), 4u);
    EXPECT_EQ(project->extensions, before);  // read-only
    // Changes and stage replacements apply to a copy; an inline device needs no project.
    auto changed = evaluateHarvester({{"operation", "describe"}, {"device", "reh-1"}, {"changes", {{"collector.helmholtz.neckRadius", 5e-3}}}}, project.get());
    ASSERT_TRUE(changed.ok()) << changed.message();
    EXPECT_EQ(changed.value()["definition"]["collector"]["helmholtz"]["neckRadius"], 5e-3);
    auto inlined = evaluateHarvester({{"operation", "natural-frequencies"}, {"inline", HarvesterDevice::reference().toJson()}}, nullptr);
    ASSERT_TRUE(inlined.ok()) << inlined.message();
    EXPECT_FALSE(evaluateHarvester({{"operation", "describe"}, {"device", "missing"}}, project.get()).ok());
    EXPECT_FALSE(evaluateHarvester({{"operation", "levitate"}, {"device", "reh-1"}}, project.get()).ok());
    EXPECT_FALSE(evaluateHarvester({{"operation", "describe"}, {"device", "reh-1"}, {"stages", {{"antenna", json::object()}}}}, project.get()).ok());
}
