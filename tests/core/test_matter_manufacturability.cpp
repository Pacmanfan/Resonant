// Manufacturability of internal geometry (REQ-CHAT-20261128-104, RES-FAM-049): known valid
// and known invalid reference geometries against stated process descriptions - feature sizes,
// overhangs by strut directions, bridges, enclosed voids, tool access, the build orientation
// and the expected deviation - each answered, violated or said not to be assessed.
#include "MatterFixture.h"

#include "matter/Families.h"
#include "matter/Manufacturability.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace matter_test;
using namespace resonant::matter;

namespace {

const double kPi = 3.14159265358979323846;

SourcedValue metres(double v)
{
    SourcedValue s;
    s.value = v;
    s.unit = "m";
    s.provenance = "assumed";
    return s;
}

// The multimaterial example with a lattice in its core, made by its powder-bed process as described here.
struct Printed {
    std::unique_ptr<Project> project = example("f-multimaterial-structure.resonant");
    Architecture a = architecture(*project, "arch-multi");

    Printed(const std::string& family, const std::string& shape, const char* thin, double thinValue)
    {
        Feature f;
        f.id = "cells";
        f.kind = "lattice";
        f.region = "core";
        f.materialId = "mat-fam-al6061";
        f.shape = shape;
        f.family = family;
        f.dimensions["cellSize"] = metres(4e-3);
        f.dimensions[thin] = metres(thinValue);
        f.distribution = "periodic";
        a.features = {f};
        process().parameters["buildDirection"] = {0.0, 0.0, 1.0};
        process().constraints = {{"minStrutDiameter", 3e-4},
                                 {"minWallThickness", 2.5e-4},
                                 {"minSelfSupportingAngle", 40.0 * kPi / 180.0},
                                 {"emptiesEnclosedVoids", false},
                                 {"featureKinds", {"lattice", "cellular", "channel"}},
                                 {"dimensionalTolerance", 5e-5},
                                 {"materialClasses", {"metal"}},
                                 {"source", "the machine's design guide (illustrative)"}};
    }
    Process& process()
    {
        for (auto& p : a.processes)
            if (p.id == "proc-pbf-al")
                return p;
        return a.processes.front();
    }
    const ManufacturabilityFinding* finding(const ManufacturabilityReport& r, const std::string& question, const std::string& element = "cells") const
    {
        for (const auto& f : r.findings)
            if (f.question == question && f.element == element)
                return &f;
        return nullptr;
    }
};

}  // namespace

TEST(MatterManufacturability, StrutDirectionsAgainstTheBuildDirection)
{
    // The octet truss built along z: struts at 45 degrees stand, the four in the layer plane lie flat.
    const Family& octet = *findFamily("octet-truss");
    int flat = 0, inclined = 0;
    for (const auto& m : strutInclinations(octet, {0.0, 0.0, 1.0})) {
        EXPECT_NEAR(m.length, std::sqrt(0.5), 1e-12);
        if (m.inclination < 1e-9) {
            flat += m.count;
        } else {
            EXPECT_NEAR(m.inclination, kPi / 4.0, 1e-12);
            inclined += m.count;
        }
    }
    EXPECT_EQ(flat, 8);       // (1,1,0) and (1,-1,0), four of each per cell
    EXPECT_EQ(inclined, 16);
    // The cubic lattice built along the body diagonal: every strut at asin(1 / sqrt(3)) = 35.26 degrees.
    for (const auto& m : strutInclinations(*findFamily("cubic"), {1.0, 1.0, 1.0}))
        EXPECT_NEAR(m.inclination, std::asin(1.0 / std::sqrt(3.0)), 1e-12);
    // The tetrahedral lattice built along z: every strut at the same 35.26 degrees.
    for (const auto& m : strutInclinations(*findFamily("tetrahedral"), {0.0, 0.0, 1.0}))
        EXPECT_NEAR(m.inclination, std::asin(1.0 / std::sqrt(3.0)), 1e-12);
    // Closed cubic cells built along z: the walls normal to z, a third of all, lie in a layer.
    EXPECT_NEAR(flatAreaShare(*findFamily("closed-cell-cubic"), {{"cellSize", 1.0}, {"wallThickness", 0.1}}, {0.0, 0.0, 1.0}, 0.5).value(), 1.0 / 3.0, 1e-12);
    EXPECT_TRUE(enclosesVoids(*findFamily("closed-cell-cubic")));
    EXPECT_FALSE(enclosesVoids(*findFamily("gyroid")));
    // A gyroid sheet has little area near the layer plane: about what a sphere would have within 10 degrees of a pole.
    auto gyroid = flatAreaShare(*findFamily("gyroid"), {{"cellSize", 1.0}, {"wallThickness", 0.05}}, {0.0, 0.0, 1.0}, 10.0 * kPi / 180.0);
    ASSERT_TRUE(gyroid) << gyroid.message();
    EXPECT_LT(gyroid.value(), 0.05);
    EXPECT_FALSE(flatAreaShare(*findFamily("cubic"), {{"cellSize", 1.0}, {"strutDiameter", 0.1}}, {0.0, 0.0, 1.0}, 0.5));
}

TEST(MatterManufacturability, AValidLatticeIsFeasibleOnlyWhenEveryQuestionIsAnswered)
{
    // A tetrahedral lattice with 0.6 mm struts; the overhang limit of 30 degrees lets its 35.26 degree struts stand.
    Printed p("tetrahedral", "strut-network", "strutDiameter", 6e-4);
    ASSERT_TRUE(p.project);
    p.process().constraints["minSelfSupportingAngle"] = 30.0 * kPi / 180.0;
    ASSERT_FALSE(hasErrors(validate(p.a, p.project.get())));
    const ManufacturabilityReport r = manufacturabilityReport(p.a);
    EXPECT_EQ(p.finding(r, "geometry")->status, "satisfied");
    EXPECT_EQ(p.finding(r, "feature-size")->status, "satisfied");
    EXPECT_NEAR(p.finding(r, "feature-size")->values["margin"].get<double>(), 2.0, 1e-9);
    EXPECT_EQ(p.finding(r, "support")->status, "satisfied");
    EXPECT_EQ(p.finding(r, "access")->status, "not-applicable");
    // The expected deviation: struts within 50 um, and what that does to the solid fraction (first-order form).
    const auto* deviation = p.finding(r, "deviation");
    ASSERT_NE(deviation, nullptr);
    EXPECT_EQ(deviation->status, "satisfied");
    const double lo = 4.0 * std::sqrt(3.0) * kPi * std::pow(0.275e-3 / 4e-3, 2), hi = 4.0 * std::sqrt(3.0) * kPi * std::pow(0.325e-3 / 4e-3, 2);
    EXPECT_NEAR(deviation->values["solidFraction"]["low"].get<double>(), lo, 1e-12);
    EXPECT_NEAR(deviation->values["solidFraction"]["high"].get<double>(), hi, 1e-12);
    // The features are answered; what the layer check cannot assess keeps the design from being called feasible.
    EXPECT_EQ(r.count("", "violated"), 0);
    if (r.count("", "not-assessed") == 0)
        EXPECT_EQ(r.status, "feasible");
    else
        EXPECT_EQ(r.status, "not-assessed");

    // Without the constraints the same geometry is not feasible: it is not assessed.
    Printed bare("tetrahedral", "strut-network", "strutDiameter", 6e-4);
    bare.process().constraints = json::object();
    bare.process().parameters.erase("buildDirection");
    const ManufacturabilityReport unknown = manufacturabilityReport(bare.a);
    EXPECT_EQ(bare.finding(unknown, "geometry")->status, "not-assessed");
    EXPECT_EQ(bare.finding(unknown, "feature-size")->status, "not-assessed");
    EXPECT_EQ(bare.finding(unknown, "support")->status, "not-assessed");
    EXPECT_EQ(bare.finding(unknown, "deviation")->status, "not-assessed");
    EXPECT_EQ(unknown.status, "not-assessed");
    EXPECT_NE(unknown.toJson()["note"].get<std::string>().find("never reported feasible"), std::string::npos);
}

TEST(MatterManufacturability, InvalidReferenceGeometriesAreViolations)
{
    // Struts of 0.2 mm where 0.3 mm is the minimum.
    Printed thin("tetrahedral", "strut-network", "strutDiameter", 2e-4);
    ASSERT_TRUE(thin.project);
    thin.process().constraints["minSelfSupportingAngle"] = 30.0 * kPi / 180.0;
    const ManufacturabilityReport t = manufacturabilityReport(thin.a);
    EXPECT_EQ(thin.finding(t, "feature-size")->status, "violated");
    EXPECT_EQ(thin.finding(t, "feature-size")->code, "feature-too-small");
    EXPECT_EQ(t.status, "infeasible");

    // The cubic lattice along z: its struts in the layer plane overhang by a whole cell.
    Printed cubic("cubic", "strut-network", "strutDiameter", 6e-4);
    const ManufacturabilityReport c = manufacturabilityReport(cubic.a);
    EXPECT_EQ(cubic.finding(c, "support")->status, "violated");
    EXPECT_EQ(cubic.finding(c, "support")->values["unsupported"], 2);
    EXPECT_EQ(c.status, "infeasible");
    // A process that bridges 5 mm builds them; one that bridges 2 mm does not.
    cubic.process().constraints["maxBridgeLength"] = 5e-3;
    EXPECT_EQ(cubic.finding(manufacturabilityReport(cubic.a), "support")->status, "satisfied");
    cubic.process().constraints["maxBridgeLength"] = 2e-3;
    EXPECT_EQ(cubic.finding(manufacturabilityReport(cubic.a), "support")->status, "violated");
    // Supports allowed: whether they can be taken out of the cells is not assessed - not feasible either.
    cubic.process().constraints["supportsAllowed"] = true;
    EXPECT_EQ(cubic.finding(manufacturabilityReport(cubic.a), "support")->status, "not-assessed");

    // The orientation matters for the octet truss with a 40 degree limit: no direction tried frees it
    // (it always has struts in or near a layer), and the report says how many do.
    Printed octet("octet-truss", "strut-network", "strutDiameter", 6e-4);
    const ManufacturabilityReport o = manufacturabilityReport(octet.a);
    EXPECT_EQ(octet.finding(o, "support")->status, "violated");
    ASSERT_EQ(o.orientations.size(), 1u);
    EXPECT_EQ(o.orientations[0]["directions"].size(), 7u);
    ASSERT_NE(octet.finding(o, "orientation"), nullptr);
    EXPECT_EQ(octet.finding(o, "orientation")->values["tried"], 7);
    // The tetrahedral lattice with a 30 degree limit stands along z but not along every direction: sensitive.
    Printed tetra("tetrahedral", "strut-network", "strutDiameter", 6e-4);
    tetra.process().constraints["minSelfSupportingAngle"] = 30.0 * kPi / 180.0;
    const ManufacturabilityReport s = manufacturabilityReport(tetra.a);
    EXPECT_TRUE(tetra.finding(s, "orientation")->values["sensitive"].get<bool>());

    // Closed cells in a powder bed: the powder cannot be taken out, and the flat walls span the cell.
    Printed closed("closed-cell-cubic", "sheet-network", "wallThickness", 4e-4);
    const ManufacturabilityReport k = manufacturabilityReport(closed.a);
    int trapped = 0, unsupported = 0;
    for (const auto& f : k.findings) {
        trapped += f.code == "enclosed-voids-trapped";
        unsupported += f.code == "unsupported";
    }
    EXPECT_EQ(trapped, 1);
    EXPECT_EQ(unsupported, 1);
    // A kind of feature the process does not make.
    closed.process().constraints["featureKinds"] = {"channel"};
    EXPECT_EQ(closed.finding(manufacturabilityReport(closed.a), "geometry")->code, "feature-kind-not-made");
    // A tolerance as large as the wall.
    closed.process().constraints["dimensionalTolerance"] = 5e-4;
    EXPECT_EQ(closed.finding(manufacturabilityReport(closed.a), "deviation")->code, "tolerance-as-large-as-feature");
}

TEST(MatterManufacturability, ToolAccessAndTheLayerCheckAreInTheSameReport)
{
    // The plate example is machined: a drilled channel is held against the tool, a lattice has no access.
    auto project = example("a-homogeneous-plate.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-plate");
    ASSERT_EQ(a.processes.size(), 1u);
    a.processes[0].constraints["minToolDiameter"] = 1e-3;
    a.processes[0].constraints["maxToolDepthRatio"] = 8.0;
    Feature hole;
    hole.id = "hole";
    hole.kind = "channel";
    hole.region = a.regions[0].id;
    hole.shape = "cylinder";
    hole.dimensions["radius"] = metres(1e-3);
    hole.dimensions["length"] = metres(10e-3);
    hole.count = 1;
    hole.distribution = "single";
    a.features = {hole};
    auto find = [](const ManufacturabilityReport& r, const std::string& question, const std::string& element) -> const ManufacturabilityFinding* {
        for (const auto& f : r.findings)
            if (f.question == question && f.element == element)
                return &f;
        return nullptr;
    };
    ManufacturabilityReport r = manufacturabilityReport(a);
    ASSERT_NE(find(r, "access", "hole"), nullptr);
    EXPECT_EQ(find(r, "access", "hole")->status, "satisfied");  // 2 mm wide, 5 diameters deep
    EXPECT_EQ(find(r, "support", "hole")->status, "not-applicable");
    a.features[0].dimensions["length"] = metres(30e-3);         // 15 diameters: beyond the reach
    EXPECT_EQ(find(manufacturabilityReport(a), "access", "hole")->code, "tool-does-not-reach");
    a.features[0].dimensions["radius"] = metres(2e-4);          // narrower than the smallest tool
    EXPECT_EQ(find(manufacturabilityReport(a), "access", "hole")->status, "violated");
    Feature lattice;
    lattice.id = "cells";
    lattice.kind = "lattice";
    lattice.region = a.regions[0].id;
    lattice.materialId = a.regions[0].materialId;
    lattice.shape = "strut-network";
    lattice.family = "cubic";
    lattice.dimensions["cellSize"] = metres(4e-3);
    lattice.dimensions["strutDiameter"] = metres(6e-4);
    a.features = {lattice};
    EXPECT_EQ(find(manufacturabilityReport(a), "access", "cells")->code, "no-tool-access");
    // The layer check of the stacks is part of the report, unchanged.
    auto film = example("b-energy-converter.resonant");
    ASSERT_TRUE(film);
    const Architecture b = architecture(*film, "arch-film");
    const ManufacturabilityReport layers = manufacturabilityReport(b);
    EXPECT_EQ(layers.layers.status, checkManufacturing(b).status);
    EXPECT_EQ(layers.count("layers", "violated"), static_cast<int>(checkManufacturing(b).violations.size()));
    EXPECT_NE(layers.status, "feasible");
    const json j = layers.toJson();
    EXPECT_TRUE(j["questions"].contains("layers"));
}
