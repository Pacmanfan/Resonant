// Multiphysics of architected materials (REQ-CHAT-20261128-106, RES-FAM-051): every behaviour
// the milestone names with the analysis that gives it and how its domains are connected; the
// coverage of a stack; buckling, heat capacity and the electrostatic field in closed form.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "coupling/MatterMicrostructure.h"
#include "coupling/MatterMultiphysics.h"
#include "matter/PropertyResolution.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace matter_test;
using namespace resonant::matter;

TEST(MatterMultiphysics, EveryBehaviourNamesAnAnalysisThatExistsOrSaysThatNoneDoes)
{
    std::set<std::string> ids, groups;
    std::set<std::string> known{"interfaces"};
    for (const auto& c : coupling::matterCapabilities())
        known.insert(c.id);
    for (const auto& b : coupling::physicalBehaviours()) {
        EXPECT_TRUE(ids.insert(b.id).second) << b.id;
        groups.insert(b.group);
        for (const auto& analysis : b.analyses)
            EXPECT_TRUE(known.count(analysis)) << b.id << " names the analysis " << analysis;
        for (const auto& key : b.metrics) {
            const auto dot = key.find('.');
            ASSERT_NE(dot, std::string::npos) << key;
            const std::string analysis = key.substr(0, dot);
            const auto& metrics = coupling::matterMetrics(analysis);
            bool found = false;
            for (const auto& m : metrics)
                found = found || m.key == key.substr(dot + 1);
            EXPECT_TRUE(found) << b.id << " names the metric " << key << ", which no analysis gives";
        }
        // Nothing is implied: a behaviour without an analysis or an evaluation says that it is not modeled.
        if (b.analyses.empty() && b.evaluation.empty()) {
            EXPECT_EQ(b.coupling, "not modeled") << b.id;
        }
        // Two domains: how they are connected is stated.
        if (!b.domains.empty()) {
            EXPECT_TRUE(b.coupling == "coupled" || b.coupling == "one-way" || b.coupling == "independent" || b.coupling == "not modeled") << b.id;
        }
    }
    EXPECT_EQ(groups, (std::set<std::string>{"structural", "thermal", "acoustic-wave", "electrical", "energy-transformation", "coupled"}));
    // Every item of the request is there.
    for (const char* id : {"stiffness", "strength", "deformation", "stress", "strain", "buckling", "modal", "dynamic-response", "vibration-isolation",
                           "thermal-conduction", "temperature-distribution", "thermal-expansion", "thermal-gradients", "thermal-stress", "thermal-contact",
                           "thermal-storage", "acoustic-propagation", "elastic-waves", "resonant-inclusions", "wave-localization", "attenuation", "dispersion",
                           "energy-focusing", "electrical-conductivity", "dielectric", "electrical-insulation", "charge-distribution", "field-concentration",
                           "piezoelectric-coupling", "piezoelectric-harvesting", "thermoelectric", "electromechanical-composite", "acoustic-harvester",
                           "thermomechanical", "acoustic-structural", "piezoelectric-response", "expansion-with-interfaces"})
        EXPECT_TRUE(ids.count(id)) << id;
}

TEST(MatterMultiphysics, TheCoverageOfAStackSaysWhatIsCoupledWhatIsOneWayAndWhatIsRefused)
{
    auto project = example("b-energy-converter.resonant");
    ASSERT_TRUE(project);
    const Architecture a = architecture(*project, "arch-bonded");
    const json coverage = coupling::multiphysicsCoverage(a, "st-beam", project->materials);
    std::map<std::string, json> by;
    for (const json& row : coverage["behaviours"])
        by[row["id"].get<std::string>()] = row;
    // The piezoelectric response is solved with both domains together; the thermal expansion is one-way.
    EXPECT_EQ(by["piezoelectric-response"]["coupling"], "coupled");
    EXPECT_EQ(by["piezoelectric-response"]["status"], "available");
    EXPECT_EQ(by["thermomechanical"]["coupling"], "one-way");
    EXPECT_EQ(by["thermomechanical"]["domains"], "thermal -> mechanical");
    // Acoustic-structural interaction is not modeled, and the wave behaviours are another subsystem's.
    EXPECT_EQ(by["acoustic-structural"]["status"], "elsewhere");
    EXPECT_EQ(by["acoustic-structural"]["coupling"], "not modeled");
    EXPECT_EQ(by["dispersion"]["status"], "elsewhere");
    EXPECT_EQ(by["charge-distribution"]["status"], "not modeled");
    EXPECT_EQ(by["elastic-waves"]["status"], "evaluation");
    // The three-dimensional solid refuses this stack (a cohesive zone, a segmented electrode): deformation
    // rests on it alone, and the reasons are given.
    EXPECT_EQ(by["deformation"]["status"], "refused");
    ASSERT_FALSE(by["deformation"]["analyses"][0]["reasons"].empty());
    // Stiffness is still available through the laminate.
    EXPECT_EQ(by["stiffness"]["status"], "available");
    EXPECT_GT(coverage["groups"]["structural"]["available"].get<int>(), 3);
    // Without a stack nothing of a stack is available, and that is said.
    const json bare = coupling::multiphysicsCoverage(a, "st-none", project->materials);
    for (const json& row : bare["behaviours"])
        EXPECT_NE(row["status"], "available") << row["id"];
}

TEST(MatterMultiphysics, BucklingHeatCapacityAndTheElectrostaticFieldInClosedForm)
{
    // The homogeneous plate: N_cr = pi^2 D / L^2 with D = E h^3 / (12 (1 - nu^2)), per width.
    auto plate = example("a-homogeneous-plate.resonant");
    ASSERT_TRUE(plate);
    const Architecture a = architecture(*plate, "arch-plate");
    const Stack& s = a.stacks.front();
    ASSERT_GT(s.length, 0.0);
    const FunctionalRegion& r = *a.region(s.layers.front().region);
    const double E = resolve(a, r, "mechanical.youngsModulus", 0.5, plate->materials).value, nu = resolve(a, r, "mechanical.poissonsRatio", 0.5, plate->materials).value;
    const double h = s.layers.front().thickness, pi = 3.14159265358979323846;
    const double D = E * h * h * h / (12.0 * (1.0 - nu * nu));
    auto pinned = coupling::analyzeStack(a, s.id, "laminate", json::object(), plate->materials);
    ASSERT_TRUE(pinned) << pinned.message();
    EXPECT_NEAR(pinned.value()["metrics"]["bucklingLoad"].get<double>(), pi * pi * D / (s.length * s.length), 1e-9 * pi * pi * D / (s.length * s.length));
    // A cantilevered column buckles at a quarter of that, a clamped one at four times.
    auto free = coupling::analyzeStack(a, s.id, "laminate", {{"endCondition", "clamped-free"}}, plate->materials);
    auto clamped = coupling::analyzeStack(a, s.id, "laminate", {{"endCondition", "clamped-clamped"}}, plate->materials);
    ASSERT_TRUE(free && clamped);
    EXPECT_NEAR(free.value()["metrics"]["bucklingLoad"].get<double>() * 4.0, pinned.value()["metrics"]["bucklingLoad"].get<double>(), 1e-6 * D);
    EXPECT_NEAR(clamped.value()["metrics"]["bucklingLoad"].get<double>(), 4.0 * pinned.value()["metrics"]["bucklingLoad"].get<double>(), 1e-6 * D);
    EXPECT_FALSE(coupling::analyzeStack(a, s.id, "laminate", {{"endCondition", "floating"}}, plate->materials));

    // The thermal barrier: the heat capacity per area is the sum of rho c h over its layers.
    auto barrier = example("c-thermal-barrier.resonant");
    ASSERT_TRUE(barrier);
    const Architecture b = architecture(*barrier, "arch-tbc");
    double capacity = 0.0;
    for (const auto& layer : b.stack("st-wall")->layers) {
        const FunctionalRegion& region = *b.region(layer.region);
        capacity += resolve(b, region, "thermal.density", 0.5, barrier->materials).value * resolve(b, region, "thermal.specificHeat", 0.5, barrier->materials).value * layer.thickness;
    }
    auto thermal = coupling::analyzeStack(b, "st-wall", "thermal", json::object(), barrier->materials);
    ASSERT_TRUE(thermal) << thermal.message();
    ASSERT_GT(capacity, 0.0);
    EXPECT_NEAR(thermal.value()["metrics"]["heatCapacityPerArea"].get<double>(), capacity, 1e-9 * capacity);

    // The electric field in closed cubic cells of a dielectric under a field along z: the walls
    // normal to z are in series with the cavity. The field concentrates in the empty cells, since
    // the displacement is continuous: E_void / E_wall = eps_r across the flat walls.
    Architecture c = b;
    Feature pores;
    pores.id = "pores";
    pores.kind = "cellular";
    pores.region = "topcoat";
    pores.materialId = c.region("topcoat")->materialId;
    pores.shape = "sheet-network";
    pores.family = "closed-cell-cubic";
    SourcedValue cell, wall;
    cell.value = 50e-6;
    cell.unit = wall.unit = "m";
    cell.provenance = wall.provenance = "assumed";
    wall.value = 10e-6;
    pores.dimensions["cellSize"] = cell;
    pores.dimensions["wallThickness"] = wall;
    c.features = {pores};
    auto field = coupling::explicitMicrostructure(c, *barrier, {{"feature", "pores"}, {"voxels", 10}, {"solve", "electrostatic"}, {"gradient", {0.0, 0.0, 1.0}}});
    ASSERT_TRUE(field) << field.message();
    const json local = field.value()["localFields"];
    EXPECT_EQ(local["gradientUnit"], "V/m");
    double epsWall = 0.0;
    for (const json& p : local["permittivities"])
        if (p["phase"] != "void") {
            epsWall = p["relativePermittivity"].get<double>();
        } else {
            EXPECT_EQ(p["relativePermittivity"], 1.0);  // an empty phase is vacuum
        }
    ASSERT_GT(epsWall, 1.5);
    // The mean field is the applied one; the largest is in the cavity and above it.
    EXPECT_GT(local["fieldConcentration"].get<double>(), 1.05);
    EXPECT_LT(local["fieldConcentration"].get<double>(), epsWall);  // bounded by the series limit, reached only for flat layers
    for (const json& p : local["phases"]) {
        if (p["phase"] == "void") {
            EXPECT_GT(p["meanGradient"][2].get<double>(), 1.0);
        } else {
            EXPECT_LT(p["meanGradient"][2].get<double>(), 1.0);
        }
    }
    EXPECT_FALSE(coupling::explicitMicrostructure(c, *barrier, {{"feature", "pores"}, {"voxels", 10}, {"solve", "magnetostatic"}}));
}
