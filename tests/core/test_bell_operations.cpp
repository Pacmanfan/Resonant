// The Electric Bell's operations by name (Prompt 30, Part X; REQ-CHAT-20261128-069, RES-BELL-031):
// what the service, the panel and the demonstrations call.

#include "coupling/ElectricBellOperations.h"
#include "coupling/ElectricBellResponse.h"
#include "coupling/ElectricBellWorkspace.h"
#include "project/Project.h"
#include "HandBellFixture.h"

#include <gtest/gtest.h>

#include <set>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

using hand_bell_test::coarseBellJson;

namespace {

std::unique_ptr<Project> bellProject()
{
    auto project = Project::createNew("bell");
    BellWorkspace w;
    EXPECT_TRUE(w.put(ElectricBellSystem::reference()).ok());
    storeBellWorkspace(*project, w);
    return project;
}

json run(const Project& p, json request)
{
    if (!request.contains("system") && !request.contains("inline"))
        request["system"] = "electric-bell-reference";
    auto r = evaluateBell(request, &p);
    EXPECT_TRUE(r.ok()) << request.value("operation", std::string()) << ": " << r.message();
    return r.ok() ? r.value() : json::object();
}

}  // namespace

TEST(ElectricBellOperations, TheCatalogListsEveryOperationAndEveryListedOperationRuns)
{
    const json catalog = bellCatalog();
    std::set<std::string> operations;
    for (const auto& o : catalog["operations"])
        operations.insert(o["id"].get<std::string>());
    EXPECT_EQ(operations.size(), catalog["operations"].size());
    EXPECT_GE(catalog["parameters"].size(), 25u);
    EXPECT_EQ(catalog["materials"].size(), 3u);
    EXPECT_EQ(catalog["circuits"].size(), 6u);
    // The label that claims everything is listed as not available.
    bool full = false;
    for (const auto& f : catalog["fidelities"])
        if (f["id"] == "fully coupled spatial multiphysics") {
            full = true;
            EXPECT_EQ(f["available"], false);
        }
    EXPECT_TRUE(full);
    auto p = bellProject();
    const std::map<std::string, json> options = {
        {"transient", {{"duration", 0.05}, {"stepsPerPeriod", 60}, {"samples", 100}}},
        {"frequency-response", {{"points", 21}}},
        {"resonance-exploration", {{"points", 11}}},
        {"sweep", {{"parameter", "circuit.resistance"}, {"values", {1e4, 4e4, 1e5}}}},
        {"validate", {{"transients", false}}},
        {"spatial", {{"elementsAlong", 8}, {"elementsAcross", 1}, {"elementsThrough", 1}}},
        {"spatial-modes", {{"count", 1}, {"elementsAlong", 8}, {"elementsAcross", 1}, {"elementsThrough", 1}}},
        {"pressure-field", {{"points", 11}}},
        {"compare", {{"otherChanges", {{"circuit.resistance", 18e3}}}}},
        // The struck hand bell, light: a coarse mesh (the shipped one is converged and much slower,
        // REQ-CHAT-20261130-020), a few modes, one partial on a coarse grid.
        {"hand-bell", {{"modes", 8}, {"bell", coarseBellJson()}}},
        {"hand-bell-strike", {{"modes", 8}, {"bell", coarseBellJson()}}},
        {"hand-bell-ring", {{"partials", 1}, {"duration", 0.1}, {"cellSize", 0.01}, {"resolutionCheck", 0.0}, {"minimumFrequency", 500.0}, {"height", 0.2}, {"offset", 0.15}, {"samples", 200},
                            {"bell", coarseBellJson()}}},
    };
    for (const auto& id : operations) {
        json request = {{"operation", id}};
        if (options.count(id))
            request.update(options.at(id));
        const json result = run(*p, request);
        ASSERT_TRUE(result.contains("result")) << id;
        EXPECT_EQ(result["operation"], id);
        EXPECT_EQ(result["system"], "electric-bell-reference");
        EXPECT_TRUE(result.contains("definition")) << id;
    }
}

TEST(ElectricBellOperations, ResultsAreThoseOfTheModelsWithTheirFidelityLabels)
{
    auto p = bellProject();
    const auto direct = solveBellHarmonic(ElectricBellSystem::reference()).value();
    const json harmonic = run(*p, {{"operation", "harmonic"}});
    EXPECT_EQ(harmonic["fidelity"], "reduced-order");
    EXPECT_EQ(harmonic["result"]["powers"]["load"]["value"].get<double>(), direct.loadPower);
    EXPECT_EQ(harmonic["result"]["verified"], true);
    EXPECT_EQ(harmonic["result"]["diagnostics"]["withinTolerance"], true);
    const json modal = run(*p, {{"operation", "harmonic"}, {"fidelity", "modal"}, {"modes", 2}});
    EXPECT_EQ(modal["fidelity"], "modal");
    EXPECT_EQ(modal["result"]["modes"], 2);
    const json spatial = run(*p, {{"operation", "spatial"}, {"elementsAlong", 8}, {"elementsAcross", 1}, {"elementsThrough", 1}});
    EXPECT_EQ(spatial["fidelity"], "spatially resolved");
    // Changes by path are applied to a copy: the project's system stays what it was.
    const json changed = run(*p, {{"operation", "harmonic"}, {"changes", {{"circuit.resistance", 18e3}, {"circuit.kind", "resistive"}, {"material", "PZT-5H"}}}});
    EXPECT_EQ(changed["definition"]["circuit"]["resistance"], 18e3);
    EXPECT_EQ(changed["definition"]["transducers"][0]["material"], "PZT-5H");
    EXPECT_NE(changed["result"]["powers"]["load"]["value"].get<double>(), direct.loadPower);
    EXPECT_EQ(bellWorkspaceOf(*p).value().find("electric-bell-reference")->circuit.resistance, ElectricBellSystem::reference().circuit.resistance);
    // The ledger, steady and in time; the comparison of two designs.
    const json ledger = run(*p, {{"operation", "ledger"}});
    EXPECT_EQ(ledger["result"]["ledger"]["sourceKind"], "conversion.electric-bell");
    const json history = run(*p, {{"operation", "ledger"}, {"analysis", "transient"}, {"duration", 0.05}, {"stepsPerPeriod", 60}, {"samples", 50}});
    EXPECT_FALSE(history["result"]["ledger"]["times"].empty());
    const json compared = run(*p, {{"operation", "compare"}, {"otherChanges", {{"circuit.resistance", 18e3}}}});
    ASSERT_EQ(compared["result"]["parameters"].size(), 1u);
    EXPECT_EQ(compared["result"]["parameters"][0]["name"], "circuit.resistance");
    // An inline system needs no project.
    auto standalone = evaluateBell({{"operation", "metrics"}, {"inline", ElectricBellSystem::reference().toJson()}, {"retune", true}}, nullptr);
    ASSERT_TRUE(standalone.ok()) << standalone.message();
    EXPECT_GT(standalone.value()["result"]["frequency"]["value"].get<double>(), 224.0);
}

TEST(ElectricBellOperations, WhatCannotBeEvaluatedIsRefusedWithTheReason)
{
    auto p = bellProject();
    auto refused = [&](json request, const char* word) {
        if (!request.contains("system") && !request.contains("inline"))
            request["system"] = "electric-bell-reference";
        auto r = evaluateBell(request, p.get());
        ASSERT_FALSE(r.ok()) << request.dump();
        EXPECT_NE(r.message().find(word), std::string::npos) << r.message();
    };
    refused({{"operation", "levitate"}}, "not an electric-bell operation");
    refused({{"operation", "harmonic"}, {"system", "no-such-bell"}}, "no electric-bell system");
    refused({{"operation", "harmonic"}, {"fidelity", "fully coupled spatial multiphysics"}}, "reduced-order or modal");
    refused({{"operation", "harmonic"}, {"changes", {{"resonator.length", -1.0}}}}, "positive length");
    refused({{"operation", "harmonic"}, {"changes", {{"resonator.colour", 3.0}}}}, "not a parameter");
    refused({{"operation", "harmonic"}, {"changes", {{"circuit.kind", 3}}}}, "needs a name");
    refused({{"operation", "harmonic"}, {"changes", {{"material", "unobtainium"}}}}, "tabulated");
    refused({{"operation", "harmonic"}, {"changes", {{"circuit.kind", "rectifier-storage"}, {"circuit.storageCapacitance", 1e-6}}}}, "transient");
    refused({{"operation", "transient"}}, "duration");
    refused({{"operation", "sweep"}, {"parameter", "resonator.colour"}, {"values", {1.0}}}, "not a parameter");
    refused({{"operation", "compare"}}, "another design");
    refused({{"operation", "harmonic"}, {"frequencyHz", "high"}}, "wrong type");
    EXPECT_FALSE(evaluateBell({{"operation", "harmonic"}}, p.get()).ok());      // no system named
    EXPECT_FALSE(evaluateBell({{"operation", "harmonic"}, {"system", "electric-bell-reference"}}, nullptr).ok());  // an id without a project
    EXPECT_FALSE(evaluateBell(json::array(), p.get()).ok());
}
