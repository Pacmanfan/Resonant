// Programmable structures through the application services (REQ-CHAT-20261128-140, RES-PGM-038..040):
// the catalog, the example project's structure, evaluations that change nothing, state changes and
// edits that go through the core's checks as undoable steps, transitions performed only when
// feasible, the scene's datasets and the permissions.
#include "coupling/ProgrammableVisualization.h"
#include "programmable/Serialization.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace resonant;
using namespace resonant::services;
using nlohmann::json;

namespace {

std::unique_ptr<Project> routerExample()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "programmable" / "waveguide-router.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

struct RouterFixture {
    OwnedProjectHost host;
    Session session{host};
    Services& s = session.services();
    RouterFixture() : host(routerExample(), 2) { host.setSession(&session); }
    CallContext local() const { return CallContext{}; }
    CallContext reader()
    {
        auto opened = session.openSession("reader", Interface::Grpc, static_cast<std::uint32_t>(Permission::Read), kDefaultRemotePermissions);
        CallContext c;
        c.sessionId = opened.value().id;
        c.source = Interface::Grpc;
        return c;
    }
    programmable::Structure router()
    {
        auto all = programmable::structuresOf(session.project());
        EXPECT_TRUE(all.ok() && !all.value().empty());
        return all.value().front();
    }
    json ports() const
    {
        return json::array({{{"id", "source"}, {"channel", "inlet"}, {"end", 0}, {"kind", "source"}, {"amplitude", 1.0}},
                            {{"id", "through"}, {"channel", "through-4"}, {"end", 1}, {"kind", "anechoic"}},
                            {{"id", "side"}, {"channel", "side-b"}, {"end", 1}, {"kind", "anechoic"}}});
    }
};

}  // namespace

TEST(ProgrammableServices, TheCatalogTheStructuresAndEvaluationsThatChangeNothing)
{
    RouterFixture f;
    auto catalog = f.s.programmable.catalog(f.local());
    ASSERT_TRUE(catalog);
    EXPECT_NE(catalog.value()["evaluations"].dump().find("waveCompare"), std::string::npos);
    auto structures = f.s.programmable.structures(f.local());
    ASSERT_TRUE(structures);
    ASSERT_EQ(structures.value()["structures"].size(), 1u);
    EXPECT_EQ(structures.value()["structures"][0]["id"], "router");
    const json before = serializeProject(f.session.project());
    auto check = f.s.programmable.evaluate(f.local(), {{"operation", "check"}, {"structure", "router"}, {"configuration", "redirect"}});
    ASSERT_TRUE(check) << check.error().message;
    EXPECT_TRUE(check.value()["result"]["valid"].get<bool>());
    auto compare = f.s.programmable.evaluate(f.local(), {{"operation", "compare"}, {"structure", "router"}, {"a", "direct"}, {"b", "redirect"}});
    ASSERT_TRUE(compare) << compare.error().message;
    EXPECT_NE(compare.value()["result"].dump().find("through-gate/openArea"), std::string::npos);
    auto waves = f.s.programmable.evaluate(f.local(), {{"operation", "waveCompare"},
                                                       {"structure", "router"},
                                                       {"configurations", {"direct", "redirect"}},
                                                       {"ports", f.ports()},
                                                       {"frequencies", {500.0, 600.0, 700.0}},
                                                       {"band", {500.0, 700.0}}});
    ASSERT_TRUE(waves) << waves.error().message;
    EXPECT_EQ(waves.value()["result"]["configurations"][1]["dominantPort"], "side");
    auto suggested = f.s.programmable.evaluate(f.local(), {{"operation", "ports"}, {"structure", "router"}});
    ASSERT_TRUE(suggested);
    EXPECT_EQ(suggested.value()["result"]["ports"].size(), 3u);  // the inlet's free end and the two exits
    EXPECT_EQ(serializeProject(f.session.project()), before);  // evaluations are read-only
    EXPECT_FALSE(f.s.programmable.evaluate(f.local(), {{"operation", "levitate"}, {"structure", "router"}}));
}

TEST(ProgrammableServices, StateChangesAndEditsGoThroughTheCoresChecksAsUndoableSteps)
{
    RouterFixture f;
    ASSERT_TRUE(f.s.programmable.configure(f.local(), {{"structure", "router"}, {"operation", "restore"}, {"id", "redirect"}}));
    EXPECT_EQ(f.router().currentConfiguration, "redirect");
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(f.router().currentConfiguration, "direct");
    // An impossible state is refused through the API as in the workspace: a gate beyond its travel.
    json beyond = programmable::toJson(f.router().current);
    beyond["joints"]["through-gate-slide"] = 0.08;
    const json before = serializeProject(f.session.project());
    EXPECT_FALSE(f.s.programmable.configure(f.local(), {{"structure", "router"}, {"operation", "setState"}, {"state", beyond}}));
    EXPECT_EQ(serializeProject(f.session.project()), before);
    // An edit with a unit that does not parse is refused; a valid one is one step.
    json bad{{"id", "plate"}, {"kind", "rigid-body"}, {"parameters", {{"thickness", {{"value", 0.002}, {"unit", "inches please"}}}}}};
    EXPECT_FALSE(f.s.programmable.edit(f.local(), {{"structure", "router"}, {"operation", "addComponent"}, {"item", bad}}));
    json sensor{{"id", "probe"}, {"quantity", "pressure"}, {"target", "through-4"}, {"unit", "Pa"}, {"noise", 0.01}};
    ASSERT_TRUE(f.s.programmable.edit(f.local(), {{"structure", "router"}, {"operation", "addSensor"}, {"item", sensor}}));
    EXPECT_EQ(f.router().sensors.size(), 1u);
    // A reader cannot change anything.
    EXPECT_FALSE(f.s.programmable.configure(f.reader(), {{"structure", "router"}, {"operation", "restore"}, {"id", "attenuate"}}));
}

TEST(ProgrammableServices, ATransitionMovesTheStructureOnlyWhenItIsFeasible)
{
    RouterFixture f;
    auto moved = f.s.programmable.transition(f.local(), {{"structure", "router"}, {"from", "direct"}, {"to", "redirect"}});
    ASSERT_TRUE(moved) << moved.error().message;
    EXPECT_TRUE(moved.value()["transition"]["feasible"].get<bool>());
    EXPECT_EQ(f.router().currentConfiguration, "redirect");
    EXPECT_EQ(f.router().transitions.back().fidelity, programmable::TransitionFidelity::Dynamic);
    // From a state the structure is not in, the transition is refused.
    EXPECT_FALSE(f.s.programmable.transition(f.local(), {{"structure", "router"}, {"from", "direct"}, {"to", "attenuate"}}));
    EXPECT_FALSE(f.s.programmable.transition(f.local(), {{"structure", "router"}, {"from", "redirect"}, {"to", "nowhere"}}));
    // A drive too weak for its gate: the same transition is infeasible and says why.
    json weak = programmable::toJson(f.router());
    for (json& m : weak["mechanisms"])
        if (m["id"] == "through-drive")
            m["parameters"]["maxForce"] = 1e-4;
    auto t = f.s.programmable.evaluate(f.local(), {{"operation", "transition"}, {"inline", weak}, {"from", "redirect"}, {"to", "direct"}});
    ASSERT_TRUE(t) << t.error().message;
    EXPECT_FALSE(t.value()["result"]["feasible"].get<bool>());
    EXPECT_NE(t.value()["result"]["reasons"].dump().find("through-drive"), std::string::npos);
}

TEST(ProgrammableServices, TheSceneShowsTheComputedConfigurationsTransitionAndFields)
{
    RouterFixture f;
    auto scene = f.s.programmable.evaluate(f.local(), {{"operation", "scene"},
                                                       {"structure", "router"},
                                                       {"configurations", {"direct", "redirect"}},
                                                       {"transition", {"direct", "redirect"}},
                                                       {"ports", f.ports()},
                                                       {"frequencyHz", 600.0}});
    ASSERT_TRUE(scene) << scene.error().message;
    std::set<std::string> domains;
    for (const json& i : scene.value()["result"]["items"])
        domains.insert(i["domain"].get<std::string>());
    for (const char* d : {"geometry", "connectivity", "wave", "transition", "actuation", "energy"})
        EXPECT_TRUE(domains.count(d)) << d;
    // The motion dataset follows the simulated transition: its last frame moves the through gate's plate
    // by its full travel (0.04 m) and every frame is a computed one.
    const programmable::Structure router = f.router();
    auto plan = programmable::planTransition(router, "direct", "redirect");
    ASSERT_TRUE(plan);
    auto t = coupling::simulateTransition(router, plan.value());
    ASSERT_TRUE(t);
    auto motion = coupling::transitionMotion(router, t.value());
    ASSERT_TRUE(motion) << motion.message();
    EXPECT_GT(motion.value().frameCount(), 2u);
    EXPECT_EQ(motion.value().metadata.provenance, visualization::Provenance::Computed);
    double largest = 0.0;
    const std::size_t last = motion.value().frameCount() - 1;
    for (std::size_t p = 0; p < motion.value().tupleCount(); ++p)
        largest = std::max(largest, std::abs(motion.value().vector(last, p).norm()));
    EXPECT_NEAR(largest, 0.04, 1e-6);
    // Showing a state in the scene is one undoable step that adds the components' objects.
    const std::size_t objects = f.session.project().scene.objectCount();
    ASSERT_TRUE(f.s.programmable.configure(f.local(), {{"structure", "router"}, {"operation", "showInScene"}, {"configuration", "redirect"}}));
    EXPECT_EQ(f.session.project().scene.objectCount(), objects);  // the example's objects are updated, not duplicated
    ASSERT_TRUE(f.s.project.undo(f.local()));
}
