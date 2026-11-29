// The hierarchy of a material architecture (REQ-CHAT-20261128-096, RES-FAM-033, -034):
// levels that descend, references that are never copies, where a description is
// used, stale and missing references, and the constructions of user-defined geometry.
#include "MatterFixture.h"

#include "matter/Hierarchy.h"

#include <gtest/gtest.h>

using namespace matter_test;
using namespace resonant::matter;

namespace {

bool hasCode(const std::vector<Issue>& issues, const std::string& code, const std::string& severity = "error")
{
    for (const auto& i : issues)
        if (i.code == code && i.severity == severity)
            return true;
    return false;
}

Reference to(const std::string& id, const std::string& kind, const std::string& target)
{
    Reference r;
    r.id = id;
    r.kind = kind;
    r.target = target;
    return r;
}

// The multimaterial example as a component, and a unit cell beside it in the project.
struct Hierarchy {
    std::unique_ptr<Project> project = example("f-multimaterial-structure.resonant");
    Architecture component = architecture(*project, "arch-multi");
    Architecture cell = component;

    Hierarchy()
    {
        cell.id = "cell-core";
        cell.name = "Core unit cell";
        cell.description = "THE-CELL-DEFINITION";
        cell.level = "unit-cell";
        put(*project, cell);
        component.level = "component";
        Reference r = to("ref-core", "architecture", "cell-core");
        r.regions = {"core"};
        r.role = "the unit cell of the core";
        r.construction = "unit-cell-assembly";
        r.placement = {{"counts", {10, 10, 2}}};
        component.references = {r};
        put(*project, component);
    }
    Workspace workspace() const { return workspaceOf(*project).value(); }
};

}  // namespace

TEST(MatterHierarchy, ALowerLevelIsReferencedAndNeverCopied)
{
    Hierarchy h;
    ASSERT_TRUE(h.project);
    const auto issues = validate(h.component, h.project.get());
    for (const auto& i : issues)
        EXPECT_NE(i.severity, "error") << i.message;

    // The component holds the cell's id, not its definition; it survives the round trip.
    const std::string stored = h.component.toJson().dump();
    EXPECT_EQ(stored.find("THE-CELL-DEFINITION"), std::string::npos);
    EXPECT_NE(stored.find("cell-core"), std::string::npos);
    auto back = Architecture::fromJson(h.component.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), h.component.toJson());

    json tree = hierarchyOf(h.workspace(), h.project.get(), "arch-multi");
    EXPECT_EQ(tree["level"], "component");
    ASSERT_EQ(tree["children"].size(), 1u);
    EXPECT_EQ(tree["children"][0]["target"], "cell-core");
    EXPECT_EQ(tree["children"][0]["level"], "unit-cell");
    EXPECT_EQ(tree["children"][0]["revision"], revision(h.cell));
    EXPECT_EQ(tree["children"][0]["placement"]["counts"], json::array({10, 10, 2}));
    EXPECT_EQ(tree["definitions"], 1);
    EXPECT_EQ(tree["depth"], 1);

    // The same cell in two regions of a second component: still one definition.
    Architecture second = architecture(*h.project, "arch-multi");
    second.id = "arch-second";
    Reference frame = to("ref-frame", "architecture", "cell-core");
    frame.regions = {"frame"};
    second.references.push_back(frame);
    put(*h.project, second);
    tree = hierarchyOf(h.workspace(), h.project.get(), "arch-second");
    EXPECT_EQ(tree["references"], 2);
    EXPECT_EQ(tree["definitions"], 1);
    EXPECT_EQ(usedBy(h.workspace(), "cell-core"), (std::vector<std::string>{"arch-multi", "arch-second"}));

    // Changing the cell changes what both components resolve to, not their own content.
    const std::string own = revision(h.component);
    const std::string deep = hierarchyOf(h.workspace(), h.project.get(), "arch-multi")["deepRevision"];
    Architecture changedCell = h.cell;
    changedCell.note = "struts thickened";
    put(*h.project, changedCell);
    tree = hierarchyOf(h.workspace(), h.project.get(), "arch-multi");
    EXPECT_EQ(tree["revision"], own);
    EXPECT_NE(tree["deepRevision"], deep);
    EXPECT_EQ(tree["children"][0]["revision"], revision(changedCell));
}

TEST(MatterHierarchy, AReferencePinnedToARevisionTheTargetHasLeftIsStale)
{
    Hierarchy h;
    ASSERT_TRUE(h.project);
    h.component.references[0].revision = revision(h.cell);
    put(*h.project, h.component);
    EXPECT_FALSE(hasCode(validate(h.component, h.project.get()), "stale-reference", "warning"));
    Architecture changedCell = h.cell;
    changedCell.note = "struts thickened";
    put(*h.project, changedCell);
    EXPECT_TRUE(hasCode(validate(h.component, h.project.get()), "stale-reference", "warning"));
    const json tree = hierarchyOf(h.workspace(), h.project.get(), "arch-multi");
    EXPECT_EQ(tree["stale"], 1);
    EXPECT_TRUE(tree["children"][0]["stale"].get<bool>());
    EXPECT_EQ(tree["children"][0]["pinnedRevision"], revision(h.cell));
}

TEST(MatterHierarchy, WhatDoesNotDescendIsRefused)
{
    Hierarchy h;
    ASSERT_TRUE(h.project);
    for (const char* level : {"constituent", "microstructure", "unit-cell", "mesostructure", "component", "assembly"})
        EXPECT_GE(levelRank(level), 0) << level;
    EXPECT_LT(levelRank("unit-cell"), levelRank("mesostructure"));
    EXPECT_LT(levelRank("component"), levelRank("assembly"));

    // A component referring to a component; an unknown level.
    Architecture peer = h.cell;
    peer.id = "arch-peer";
    peer.level = "component";
    put(*h.project, peer);
    Architecture bad = h.component;
    bad.references[0].target = "arch-peer";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "level-not-lower"));
    bad = h.component;
    bad.level = "galactic";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-level"));

    // A cycle: the cell refers back to the component; and a reference to itself.
    Architecture loop = h.cell;
    loop.level.clear();  // so that only the cycle is wrong
    loop.references = {to("ref-up", "architecture", "arch-multi")};
    EXPECT_TRUE(hasCode(validate(loop, h.project.get()), "reference-cycle"));
    bad = h.component;
    bad.references[0].target = "arch-multi";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "reference-cycle"));

    // Nothing there; a kind that does not exist; a region that does not exist; nothing named.
    bad = h.component;
    bad.references[0].target = "cell-none";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-reference-target"));
    bad = h.component;
    bad.references[0].kind = "idea";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-reference-kind"));
    bad = h.component;
    bad.references[0].regions = {"nowhere"};
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-region"));
    bad = h.component;
    bad.references[0].target.clear();
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "empty-reference"));
    // An assembly of cells says how many.
    bad = h.component;
    bad.references[0].placement = json::object();
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "assembly-without-counts"));
}

TEST(MatterHierarchy, ConstituentsGeometryAndTheConstructionsOfUserDefinedArchitecture)
{
    Hierarchy h;
    ASSERT_TRUE(h.project);
    Architecture a = h.component;

    // A library material is the constituent level.
    a.references.push_back(to("ref-al", "material", "mat-fam-al6061"));
    // Parametric geometry: a scene object's engineering geometry, with its content key.
    Reference frame = to("ref-frame-geometry", "geometry", "ex-fam-frame");
    frame.construction = "parametric";
    const std::string key = geometryRevision(*h.project, "ex-fam-frame");
    ASSERT_EQ(key.size(), 16u);
    frame.revision = key;
    a.references.push_back(frame);
    // Imported geometry: the file and its checksum.
    Reference imported;
    imported.id = "ref-bracket";
    imported.kind = "geometry";
    imported.construction = "imported";
    imported.source = "bracket.step";
    imported.sourceRevision = "sha256:0f3a";
    a.references.push_back(imported);
    // A Boolean construction is recorded, and said not to be evaluated.
    Reference cut = to("ref-cut", "geometry", "ex-fam-frame");
    cut.construction = "boolean";
    cut.parameters = {{"operation", "difference"}, {"operands", {"ex-fam-frame", "ex-fam-core"}}};
    a.references.push_back(cut);
    // A wave-structure unit cell is named, not looked up here.
    Reference wave = to("ref-wave", "unit-cell", "cell-phononic");
    wave.construction = "procedural";
    a.references.push_back(wave);

    auto issues = validate(a, h.project.get());
    for (const auto& i : issues)
        EXPECT_NE(i.severity, "error") << i.message;
    EXPECT_TRUE(hasCode(issues, "boolean-not-evaluated", "info"));
    EXPECT_TRUE(hasCode(issues, "unverified-reference", "info"));
    EXPECT_FALSE(hasCode(issues, "stale-reference", "warning"));

    put(*h.project, a);
    const json tree = hierarchyOf(h.workspace(), h.project.get(), "arch-multi");
    EXPECT_EQ(tree["references"], 6);
    EXPECT_EQ(tree["definitions"], 5);  // the frame's geometry is referenced twice
    std::map<std::string, json> byId;
    for (const json& c : tree["children"])
        byId[c["reference"].get<std::string>()] = c;
    EXPECT_EQ(byId["ref-al"]["level"], "constituent");
    EXPECT_TRUE(byId["ref-al"]["found"].get<bool>());
    EXPECT_EQ(byId["ref-frame-geometry"]["revision"], key);
    EXPECT_EQ(byId["ref-bracket"]["revision"], "sha256:0f3a");
    EXPECT_FALSE(byId["ref-bracket"]["verified"].get<bool>());
    EXPECT_FALSE(byId["ref-wave"]["verified"].get<bool>());

    // What is missing from a construction is refused.
    Architecture bad = a;
    bad.references[3].source.clear();  // the imported one
    bad.references[3].target = "ex-fam-frame";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "import-without-source"));
    bad = a;
    bad.references[4].parameters = json::object();
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "boolean-without-operands"));
    bad = a;
    bad.references[2].kind = "material";
    bad.references[2].target = "mat-fam-al6061";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "parametric-without-geometry"));
    bad = a;
    bad.references[1].target = "mat-none";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-reference-target"));
    bad = a;
    bad.references.push_back(to("ref-rve", "representation", "rep-none"));
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-reference-target"));
    bad = a;
    bad.references[2].construction = "sculpted";
    EXPECT_TRUE(hasCode(validate(bad, h.project.get()), "unknown-construction"));

    // The geometry's key follows its parameters.
    SceneObject* object = h.project->scene.find(Id("ex-fam-frame"));
    ASSERT_NE(object, nullptr);
    ASSERT_TRUE(object->state.geometry);
    const auto parameters = object->state.geometry->parameters();
    ASSERT_FALSE(parameters.empty());
    const auto first = *parameters.begin();
    ASSERT_TRUE(object->state.geometry->setParameter(first.first, first.second * 1.5));
    EXPECT_NE(geometryRevision(*h.project, "ex-fam-frame"), key);
    EXPECT_TRUE(hasCode(validate(a, h.project.get()), "stale-reference", "warning"));
}

TEST(MatterHierarchy, ArchitecturesWithoutAHierarchyAreUnchanged)
{
    auto project = example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    const Architecture a = architecture(*project, "arch-multi");
    const json j = a.toJson();
    EXPECT_FALSE(j.contains("level"));
    EXPECT_FALSE(j.contains("references"));
    const json tree = hierarchyOf(workspaceOf(*project).value(), project.get(), "arch-multi");
    EXPECT_TRUE(tree["children"].empty());
    EXPECT_EQ(tree["definitions"], 0);
    EXPECT_TRUE(hierarchyOf(workspaceOf(*project).value(), project.get(), "arch-none").empty());
}
