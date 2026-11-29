// The Electric Bell's service (Prompt 30, Part X; REQ-CHAT-20261128-069; RES-BELL-031): the catalog,
// the systems of the example project, evaluations that change nothing, a system stored and
// deleted as undoable changes, a revision kept once, and the permissions.
#include "coupling/ElectricBellWorkspace.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"
#include "services/Services.h"

#include <gtest/gtest.h>

#include <filesystem>

using namespace resonant;
using namespace resonant::services;
using nlohmann::json;

namespace {

std::unique_ptr<Project> bellExample()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "conversion" / "electric-bell.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

struct BellFixture {
    OwnedProjectHost host;
    Session session{host};
    Services& s = session.services();
    BellFixture() : host(bellExample(), 2) { host.setSession(&session); }
    CallContext local() const { return CallContext{}; }
    CallContext reader()
    {
        auto opened = session.openSession("reader", Interface::Grpc, static_cast<std::uint32_t>(Permission::Read), kDefaultRemotePermissions);
        CallContext c;
        c.sessionId = opened.value().id;
        c.source = Interface::Grpc;
        return c;
    }
    double resistance(const std::string& id)
    {
        auto w = coupling::bellWorkspaceOf(session.project());
        EXPECT_TRUE(w.ok());
        const auto* found = w.value().find(id);
        return found ? found->circuit.resistance : -1.0;
    }
};

}  // namespace

TEST(ElectricBellServices, TheCatalogTheSystemsAndEvaluationsThatChangeNothing)
{
    BellFixture f;
    auto catalog = f.s.electricBell.catalog(f.local());
    ASSERT_TRUE(catalog);
    EXPECT_TRUE(catalog.value().contains("reference"));
    auto systems = f.s.electricBell.systems(f.local());
    ASSERT_TRUE(systems);
    ASSERT_EQ(systems.value()["systems"].size(), 1u);
    EXPECT_EQ(systems.value()["systems"][0]["id"], "electric-bell-reference");
    const json before = serializeProject(f.session.project());
    auto steady = f.s.electricBell.evaluate(f.local(), {{"operation", "harmonic"}, {"system", "electric-bell-reference"}, {"changes", {{"circuit.resistance", 9e3}}}});
    ASSERT_TRUE(steady) << steady.error().message;
    EXPECT_EQ(steady.value()["fidelity"], "reduced-order");
    EXPECT_EQ(steady.value()["definition"]["circuit"]["resistance"], 9e3);
    EXPECT_EQ(serializeProject(f.session.project()), before);  // an evaluation is read-only
    EXPECT_EQ(f.resistance("electric-bell-reference"), 36e3);
    // A reader may evaluate; an unknown system or operation is refused with the reason.
    EXPECT_TRUE(f.s.electricBell.evaluate(f.reader(), {{"operation", "describe"}, {"system", "electric-bell-reference"}}));
    auto unknown = f.s.electricBell.evaluate(f.local(), {{"operation", "harmonic"}, {"system", "no-such-bell"}});
    ASSERT_FALSE(unknown);
    EXPECT_NE(unknown.error().message.find("no-such-bell"), std::string::npos);
    EXPECT_FALSE(f.s.electricBell.evaluate(f.local(), {{"operation", "telepathy"}, {"system", "electric-bell-reference"}}));
}

TEST(ElectricBellServices, SystemsAndRevisionsAreUndoableChanges)
{
    BellFixture f;
    auto described = f.s.electricBell.evaluate(f.local(), {{"operation", "describe"}, {"system", "electric-bell-reference"}, {"changes", {{"circuit.resistance", 18e3}}}});
    ASSERT_TRUE(described);
    json definition = described.value()["definition"];
    definition["id"] = "bell-half-load";
    // A reader may not change the project.
    EXPECT_FALSE(f.s.electricBell.setSystem(f.reader(), definition));
    ASSERT_TRUE(f.s.electricBell.setSystem(f.local(), definition));
    EXPECT_EQ(f.resistance("bell-half-load"), 18e3);
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(f.resistance("bell-half-load"), -1.0);
    ASSERT_TRUE(f.s.project.redo(f.local()));
    EXPECT_EQ(f.resistance("bell-half-load"), 18e3);
    // A revision is kept once; its id cannot be reused.
    ASSERT_TRUE(f.s.electricBell.keepRevision(f.local(), {{"id", "rev-a"}, {"label", "half load"}, {"system", "bell-half-load"}}));
    EXPECT_FALSE(f.s.electricBell.keepRevision(f.local(), {{"id", "rev-a"}, {"system", "bell-half-load"}}));
    EXPECT_EQ(f.s.electricBell.systems(f.local()).value()["revisions"].size(), 1u);
    // Delete, and refuse to delete what is not there.
    ASSERT_TRUE(f.s.electricBell.deleteSystem(f.local(), "bell-half-load"));
    EXPECT_EQ(f.resistance("bell-half-load"), -1.0);
    EXPECT_FALSE(f.s.electricBell.deleteSystem(f.local(), "bell-half-load"));
    // A definition without an id is refused.
    json unnamed = definition;
    unnamed.erase("id");
    EXPECT_FALSE(f.s.electricBell.setSystem(f.local(), unnamed));
}
