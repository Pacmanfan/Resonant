// Architectural families (REQ-CHAT-20261128-097, RES-FAM-035..038): the geometry of each
// family against independent values - an exact closed form, a first-order closed form in
// its limit, a count; conduction through the voxelized cells against the families' own
// relations; the composites' estimates against their limits; declared functions.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "matter/ArchitectureElements.h"
#include "matter/Families.h"
#include "multiscale/Microstructure.h"
#include "multiscale/PotentialHomogenization.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace matter_test;
using namespace resonant::matter;

namespace {

const double kPi = std::numbers::pi;

FamilyParameters strut(double a, double d)
{
    return {{"cellSize", a}, {"strutDiameter", d}};
}
FamilyParameters sheet(double a, double t)
{
    return {{"cellSize", a}, {"wallThickness", t}};
}

// The conductivity of a voxelized cell along x, the solid at 1 and the pores at `pore`.
double conductivityAlongX(const std::vector<std::uint8_t>& voxels, int n, double pore)
{
    multiscale::PotentialProblem problem;
    problem.n = {n, n, n};
    problem.size = {1.0, 1.0, 1.0};
    problem.periodic = true;
    problem.K.reserve(voxels.size());
    for (auto v : voxels)
        problem.K.push_back(Eigen::Matrix3d::Identity() * (v ? 1.0 : pore));
    auto solved = multiscale::homogenize(problem, multiscale::Boundary::Periodic, 1e-9);
    EXPECT_TRUE(solved) << solved.message();
    return solved ? solved.value().effective(0, 0) : 0.0;
}

}  // namespace

TEST(MatterFamilies, EveryFamilyOfTheRequestIsThereWithItsOwnParametersAndRelations)
{
    for (const char* id : {"cubic", "octet-truss", "tetrahedral", "gyroid", "diamond", "primitive", "closed-cell-cubic", "custom-implicit"}) {
        const Family* f = findFamily(id);
        ASSERT_NE(f, nullptr) << id;
        EXPECT_FALSE(f->parameters.empty()) << id;
        EXPECT_FALSE(f->notes.empty()) << id;
    }
    // Families do not share one behaviour: the relations differ, and one is never borrowed.
    EXPECT_EQ(findFamily("octet-truss")->behaviour, "stretch-dominated");
    EXPECT_EQ(findFamily("tetrahedral")->behaviour, "bending-dominated");
    auto law = [](const char* family, const char* property) -> const ScalingLaw* {
        for (const auto& l : findFamily(family)->laws)
            if (l.property == property)
                return &l;
        return nullptr;
    };
    ASSERT_NE(law("cubic", "stiffness"), nullptr);
    ASSERT_NE(law("octet-truss", "stiffness"), nullptr);
    EXPECT_NEAR(law("cubic", "stiffness")->at(0.1), 0.1 / 3.0, 1e-15);
    EXPECT_NEAR(law("octet-truss", "stiffness")->at(0.1), 0.1 / 9.0, 1e-15);
    EXPECT_EQ(law("tetrahedral", "stiffness"), nullptr);       // none is claimed for it
    EXPECT_NEAR(law("gyroid", "conductivity")->at(0.3), 0.2, 1e-15);
    EXPECT_NEAR(law("octet-truss", "conductivity")->at(0.3), 0.1, 1e-15);
    for (const auto& f : families())
        for (const auto& l : f.laws) {
            EXPECT_FALSE(l.validity.empty()) << f.id;
            EXPECT_FALSE(l.source.empty()) << f.id;
        }
    // Parameters are checked: missing, not positive, too thick for the description.
    EXPECT_FALSE(checkParameters(*findFamily("cubic"), {{"cellSize", 1e-3}}));
    EXPECT_FALSE(checkParameters(*findFamily("cubic"), strut(1e-3, -1e-4)));
    EXPECT_FALSE(checkParameters(*findFamily("cubic"), strut(1e-3, 3e-4)));
    EXPECT_TRUE(checkParameters(*findFamily("cubic"), strut(1e-3, 2e-4)));
}

TEST(MatterFamilies, TheCubicLatticeMatchesItsExactClosedForm)
{
    // Three orthogonal cylinders: 3 pi rho^2 - 8 sqrt(2) rho^3 (the pairwise intersections are
    // 16/3 r^3 each and the triple one 8 (2 - sqrt(2)) r^3). Against the count on the cell.
    const Family& cubic = *findFamily("cubic");
    for (double d : {0.10, 0.16, 0.24}) {
        const auto p = strut(1.0, d);
        const double rho = 0.5 * d;
        const double exact = 3.0 * kPi * rho * rho - 8.0 * std::sqrt(2.0) * rho * rho * rho;
        auto closed = closedFormDensity(cubic, p);
        ASSERT_TRUE(closed) << closed.message();
        EXPECT_TRUE(closed.value().exact);
        EXPECT_NEAR(closed.value().value, exact, 1e-14);
        auto counted = sampledDensity(cubic, p, 96);
        ASSERT_TRUE(counted) << counted.message();
        EXPECT_NEAR(counted.value().value, exact, 0.01 * exact) << d;
        EXPECT_LT(counted.value().change, 0.02 * exact);
    }
}

TEST(MatterFamilies, StrutAndSheetLatticesApproachTheirFirstOrderFormsWhenSlender)
{
    // Octet: 12 sqrt(2) pi (r/a)^2; tetrahedral: 4 sqrt(3) pi (r/a)^2. First order: the count is
    // below (node volumes are shared), and closer for the thinner strut.
    for (const char* id : {"octet-truss", "tetrahedral"}) {
        const Family& f = *findFamily(id);
        double previous = 1.0;
        for (double d : {0.12, 0.06}) {
            const auto p = strut(1.0, d);
            const double first = closedFormDensity(f, p).value().value;
            const double counted = sampledDensity(f, p, 96).value().value;
            EXPECT_LT(counted, first) << id;
            const double deficit = (first - counted) / first;
            EXPECT_LT(deficit, previous) << id;
            previous = deficit;
        }
        EXPECT_LT(previous, 0.12) << id;
        EXPECT_FALSE(closedFormDensity(f, strut(1.0, 0.06)).value().exact);
    }
    EXPECT_NEAR(closedFormDensity(*findFamily("octet-truss"), strut(1.0, 0.1)).value().value, 12.0 * std::sqrt(2.0) * kPi * 0.0025, 1e-14);
    EXPECT_NEAR(closedFormDensity(*findFamily("tetrahedral"), strut(1.0, 0.1)).value().value, 4.0 * std::sqrt(3.0) * kPi * 0.0025, 1e-14);

    // Sheets: the area of the minimal surface per cell (gyroid 3.0915, diamond 3.8378,
    // primitive 2.3451, from the literature) times the thickness; the level sets used here
    // are within about one per cent of those areas.
    const std::pair<const char*, double> areas[] = {{"gyroid", 3.0915}, {"diamond", 3.8378}, {"primitive", 2.3451}};
    for (const auto& [id, area] : areas) {
        const Family& f = *findFamily(id);
        const auto p = sheet(1.0, 0.04);
        const double counted = sampledDensity(f, p, 128).value().value;
        EXPECT_NEAR(counted, area * 0.04, 0.03 * area * 0.04) << id;
        EXPECT_NEAR(closedFormDensity(f, p).value().value, area * 0.04, 1e-14) << id;
    }
    // Closed cubic cells: 1 - (1 - t/a)^3, exactly.
    const Family& closedCell = *findFamily("closed-cell-cubic");
    EXPECT_NEAR(closedFormDensity(closedCell, sheet(1.0, 0.125)).value().value, 1.0 - std::pow(0.875, 3), 1e-14);
    EXPECT_NEAR(sampledDensity(closedCell, sheet(1.0, 0.125), 96).value().value, 1.0 - std::pow(0.875, 3), 0.002);
}

TEST(MatterFamilies, TheCellSizeScalesTheGeometryAndADensityIsReachedThroughItsParameter)
{
    const Family& octet = *findFamily("octet-truss");
    // Relative density depends on the ratio only.
    EXPECT_NEAR(sampledDensity(octet, strut(1.0, 0.1), 48).value().value, sampledDensity(octet, strut(4e-3, 4e-4), 48).value().value, 1e-12);
    // The strut diameter for a relative density of 0.2, and back.
    auto d = parameterForDensity(octet, strut(5e-3, 1e-4), "strutDiameter", 0.2);
    ASSERT_TRUE(d) << d.message();
    EXPECT_NEAR(sampledDensity(octet, strut(5e-3, d.value()), 80).value().value, 0.2, 0.004);
    // The first-order closed form would have given a thinner strut: it overestimates the density.
    EXPECT_GT(closedFormDensity(octet, strut(5e-3, d.value())).value().value, 0.2);
    // Where the closed form is exact it is used, to rounding.
    const Family& cubic = *findFamily("cubic");
    auto dc = parameterForDensity(cubic, strut(5e-3, 1e-4), "strutDiameter", 0.1);
    ASSERT_TRUE(dc) << dc.message();
    EXPECT_NEAR(closedFormDensity(cubic, strut(5e-3, dc.value())).value().value, 0.1, 1e-9);
    // What the description cannot reach is refused, with the largest it can.
    auto dense = parameterForDensity(octet, strut(5e-3, 1e-4), "strutDiameter", 0.95);
    ASSERT_FALSE(dense);
    EXPECT_NE(dense.message().find("does not reach"), std::string::npos);
    EXPECT_FALSE(parameterForDensity(octet, strut(5e-3, 1e-4), "cellSize", 0.2));

    // A graded lattice: the strut diameter grows along ten cells; the density follows its square.
    FamilyGrading grading{"strutDiameter", 2e-4, 6e-4, 1.0, 10};
    auto profile = gradedDensity(octet, strut(5e-3, 2e-4), grading);
    ASSERT_TRUE(profile) << profile.message();
    ASSERT_EQ(profile.value().size(), 10u);
    for (size_t c = 1; c < 10; ++c)
        EXPECT_GT(profile.value()[c], profile.value()[c - 1]);
    // The density follows the square of the diameter to the first order, and falls below it
    // as the struts thicken (the nodes are shared).
    const double first = 2e-4 + 4e-4 * 0.05, last = 2e-4 + 4e-4 * 0.95;
    const double square = (last * last) / (first * first), ratio = profile.value()[9] / profile.value()[0];
    EXPECT_LT(ratio, square);
    EXPECT_GT(ratio, 0.85 * square);
}

TEST(MatterFamilies, HybridsCustomSurfacesAndTheCellAsAnRve)
{
    // A hybrid: the union of the cubic and the octet lattice has more solid than either and
    // less than their sum (they share the cell's corners).
    const int n = 48;
    const FamilyInstance cubic{"cubic", strut(1.0, 0.12)}, octet{"octet-truss", strut(1.0, 0.08)};
    const double a = solidFraction(voxelize({cubic}, n).value()), b = solidFraction(voxelize({octet}, n).value());
    const double both = solidFraction(voxelize({cubic, octet}, n).value());
    EXPECT_GT(both, std::max(a, b));
    EXPECT_LT(both, a + b);
    EXPECT_FALSE(voxelize({{"no-such-family", {}}}, n));

    // A custom implicit surface: a sphere of radius 0.3 given as a sampled field; 4/3 pi r^3.
    const int m = 64;
    std::vector<double> field(static_cast<size_t>(m) * m * m);
    size_t index = 0;
    for (int k = 0; k < m; ++k)
        for (int j = 0; j < m; ++j)
            for (int i = 0; i < m; ++i, ++index) {
                const double x = (i + 0.5) / m - 0.5, y = (j + 0.5) / m - 0.5, z = (k + 0.5) / m - 0.5;
                field[index] = std::sqrt(x * x + y * y + z * z);
            }
    auto sphere = voxelizeImplicit(field, m, 0.3);
    ASSERT_TRUE(sphere) << sphere.message();
    EXPECT_NEAR(solidFraction(sphere.value()), 4.0 / 3.0 * kPi * 0.027, 0.01 * 4.0 / 3.0 * kPi * 0.027);
    EXPECT_FALSE(voxelizeImplicit(field, m + 1, 0.3));

    // The cell as a voxel RVE of the multiscale model: generated by the existing generator.
    auto spec = rveSpecification({octet}, 24, "al", "air");
    ASSERT_TRUE(spec) << spec.message();
    auto rve = multiscale::generateRve(spec.value());
    ASSERT_TRUE(rve) << rve.message();
    EXPECT_TRUE(rve.value().periodic);
    EXPECT_EQ(rve.value().phases, (std::vector<std::string>{"air", "al"}));
    EXPECT_NEAR(rve.value().volumeFractions()[1], spec.value()["relativeDensity"].get<double>(), 1e-12);
}

TEST(MatterFamilies, ConductionThroughTheCellsFollowsEachFamilysOwnRelation)
{
    // Independent of the relations: the voxelized cell solved by the potential homogenization
    // (trilinear elements, periodic), with nearly empty pores.
    const int n = 32;
    const double pore = 1e-4;
    // Cubic struts along x: the aligned strut conducts with its cross-section, pi r^2 / a^2.
    {
        const FamilyInstance cubic{"cubic", strut(1.0, 0.20)};
        const auto voxels = voxelize({cubic}, n).value();
        const double k = conductivityAlongX(voxels, n, pore);
        const double section = kPi * 0.01;
        EXPECT_GT(k, section * 0.95);         // the staircase of the round strut
        EXPECT_LT(k, section * 1.25);         // plus the spreading into the transverse struts at the nodes
        // The relation rho/3 is the same number to first order.
        EXPECT_NEAR(findFamily("cubic")->laws[1].at(solidFraction(voxels)), k, 0.25 * k);
    }
    // Closed cubic cells: walls parallel to the flow conduct fully. With walls of t/a = 1/8 the
    // parallel walls occupy 1 - (1 - t)^2 of the cross-section; the cross walls add a little.
    {
        const FamilyInstance cells{"closed-cell-cubic", sheet(1.0, 0.125)};
        const auto voxels = voxelize({cells}, n).value();
        const double k = conductivityAlongX(voxels, n, pore);
        const double parallel = 1.0 - 0.875 * 0.875;
        EXPECT_GT(k, parallel * 0.999);
        EXPECT_LT(k, parallel * 1.05);
        // 2 rho / 3 to first order in t/a (here t/a is not small: within 15 %).
        EXPECT_NEAR(findFamily("closed-cell-cubic")->laws[0].at(solidFraction(voxels)), k, 0.15 * k);
    }
    // A sheet lattice conducts about twice as well as a strut lattice of the same density.
    {
        const FamilyInstance gyroid{"gyroid", sheet(1.0, 0.06)};
        const auto sheetVoxels = voxelize({gyroid}, n).value();
        const double rho = solidFraction(sheetVoxels);
        const double kSheet = conductivityAlongX(sheetVoxels, n, pore);
        EXPECT_LT(kSheet, 2.0 * rho / (3.0 - rho) * 1.02);   // the upper Hashin-Shtrikman bound
        EXPECT_GT(kSheet, 0.75 * 2.0 * rho / 3.0);
        auto d = parameterForDensity(*findFamily("octet-truss"), strut(1.0, 0.05), "strutDiameter", rho);
        ASSERT_TRUE(d) << d.message();
        const auto strutVoxels = voxelize({{"octet-truss", strut(1.0, d.value())}}, n).value();
        const double kStrut = conductivityAlongX(strutVoxels, n, pore);
        EXPECT_GT(kSheet / rho, 1.3 * kStrut / solidFraction(strutVoxels));
    }
}

TEST(MatterFamilies, FibreCompositesKeepTheFibreDirectionAndReduceToTheirLimits)
{
    // Carbon-like fibres in an epoxy-like matrix (illustrative values).
    FibreComposite c;
    c.fibreModulus = 230e9;
    c.matrixModulus = 3.5e9;
    c.fibrePoisson = 0.2;
    c.matrixPoisson = 0.35;
    c.fibreFraction = 0.6;
    auto lamina = unidirectionalLamina(c);
    ASSERT_TRUE(lamina) << lamina.message();
    const Lamina& l = lamina.value();
    // E1: the rule of mixtures, by hand.
    EXPECT_NEAR(l.E1, 0.6 * 230e9 + 0.4 * 3.5e9, 1.0);
    EXPECT_NEAR(l.nu12, 0.6 * 0.2 + 0.4 * 0.35, 1e-15);
    // E2 lies between the series (Reuss) and the parallel (Voigt) combinations, far below E1.
    const double reuss = 1.0 / (0.6 / 230e9 + 0.4 / 3.5e9);
    EXPECT_GT(l.E2, reuss);
    EXPECT_LT(l.E2, l.E1);
    EXPECT_GT(l.E1 / l.E2, 5.0);
    // Halpin-Tsai, by hand: eta = (r - 1) / (r + xi), M = (1 + xi eta V) / (1 - eta V).
    const double r = 230e9 / 3.5e9, eta = (r - 1.0) / (r + 2.0);
    EXPECT_NEAR(l.E2, 3.5e9 * (1.0 + 2.0 * eta * 0.6) / (1.0 - eta * 0.6), 1.0);
    // Its limits: xi -> 0 is the series combination, xi -> infinity the parallel one.
    EXPECT_NEAR(3.5e9 * halpinTsai(r, 0.6, 1e-12), reuss, 1e-3 * reuss);
    EXPECT_NEAR(3.5e9 * halpinTsai(r, 0.6, 1e12), 0.6 * 230e9 + 0.4 * 3.5e9, 1e3);
    // No fibres: the matrix; only fibres: the fibre.
    c.fibreFraction = 0.0;
    EXPECT_NEAR(unidirectionalLamina(c).value().E2, 3.5e9, 1e-3);
    c.fibreFraction = 1.0;
    EXPECT_NEAR(unidirectionalLamina(c).value().E2, 230e9, 1.0);
    // Discontinuous fibres are less stiff along the fibres than continuous ones, and approach
    // them as the fibres get longer.
    c.fibreFraction = 0.6;
    c.aspectRatio = 20.0;
    const double shortE1 = unidirectionalLamina(c).value().E1;
    c.aspectRatio = 2000.0;
    const double longE1 = unidirectionalLamina(c).value().E1;
    EXPECT_LT(shortE1, longE1);
    EXPECT_LT(longE1, l.E1);
    EXPECT_NEAR(longE1, l.E1, 0.01 * l.E1);
    // Refused: no moduli, a fraction above one.
    c.fibreFraction = 1.2;
    EXPECT_FALSE(unidirectionalLamina(c));

    // The lamina becomes a region's in-plane orthotropic set: the laminate analysis turns it
    // with the layer's angle, so the fibre direction is explicit.
    auto project = example("h-oriented-film.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-pvdf");
    const Stack* stack = &a.stacks.front();
    FunctionalRegion* region = a.region(stack->layers.front().region);
    ASSERT_NE(region, nullptr);
    region->anisotropic["elastic"] = elasticSetOf(l);
    EXPECT_EQ(region->anisotropic["elastic"].values.at("E1").provenance, "estimated");
    auto along = coupling::analyzeStack(a, stack->id, "laminate", json::object(), project->materials);
    ASSERT_TRUE(along) << along.message();
    Architecture turned = a;
    turned.stacks.front().layers.front().angle = kPi / 2.0;
    auto across = coupling::analyzeStack(turned, turned.stacks.front().id, "laminate", json::object(), project->materials);
    ASSERT_TRUE(across) << across.message();
    EXPECT_GT(along.value()["metrics"]["Ex"].get<double>(), across.value()["metrics"]["Ex"].get<double>());
    EXPECT_NEAR(along.value()["metrics"]["Ex"].get<double>(), across.value()["metrics"]["Ey"].get<double>(),
                1e-6 * along.value()["metrics"]["Ex"].get<double>());
}

TEST(MatterFamilies, ADeclaredFunctionIsAMeasurableObjectiveAnIntentOrOnlyALabel)
{
    // Every function of the request has its measure, and every metric named exists.
    for (const char* id : {"stiffness", "flexibility", "vibration-isolation", "acoustic-absorption", "wave-redirection", "thermal-insulation",
                           "thermal-conduction", "electrical-conduction", "electrical-insulation", "energy-storage", "energy-conversion",
                           "structural-health-monitoring"})
        ASSERT_NE(findFunctionKind(id), nullptr) << id;
    for (const auto& kind : functionKinds())
        for (const auto& key : kind.metrics) {
            const auto dot = key.find('.');
            ASSERT_NE(dot, std::string::npos) << key;
            bool found = false;
            const std::string analysis = key.substr(0, dot);
            const auto& metrics = coupling::matterMetrics(analysis);
            for (const auto& m : metrics)
                found = found || m.key == key.substr(dot + 1);
            EXPECT_TRUE(found) << kind.id << " names the metric " << key << ", which no analysis gives";
        }
    // No analysis here measures acoustic absorption: it has no metric, and that is said.
    EXPECT_TRUE(findFunctionKind("acoustic-absorption")->metrics.empty());

    auto project = example("b-energy-converter.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-bonded");
    std::map<std::string, FunctionSupport> by;
    for (const auto& s : functionSupport(a))
        by[s.function] = s;
    EXPECT_EQ(by["f-harvest"].status, "measurable");  // it states a target frequency
    EXPECT_EQ(by["f-carry"].status, "label");         // nothing is inferred from "load-bearing"
    a.functions[1].intent = "carry the tip mass without yielding; no limit has been set yet";
    Function absorb;
    absorb.id = "f-quiet";
    absorb.kind = "acoustic-absorption";
    absorb.targets = {{"absorption", 0.8}, {"frequency", 1000.0}};
    a.functions.push_back(absorb);
    by.clear();
    for (const auto& s : functionSupport(a))
        by[s.function] = s;
    EXPECT_EQ(by[a.functions[1].id].status, "intent");
    EXPECT_EQ(by["f-quiet"].status, "stated");
    // The intent survives the round trip, and architectures without one are stored as before.
    auto back = Architecture::fromJson(a.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().functions[1].intent, a.functions[1].intent);
    EXPECT_FALSE(architecture(*project, "arch-bonded").toJson()["functions"][0].contains("intent"));
    // A label is warned about by the validation.
    bool warned = false;
    for (const auto& i : validate(architecture(*project, "arch-bonded"), project.get()))
        warned = warned || i.code == "function-is-a-label";
    EXPECT_TRUE(warned);
}

TEST(MatterFamilies, AFeatureOfAFamilyTakesItsRelativeDensityFromIt)
{
    auto project = example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-multi");
    auto metres = [](double v) {
        SourcedValue s;
        s.value = v;
        s.unit = "m";
        s.provenance = "assumed";
        return s;
    };
    Feature lattice;
    lattice.id = "core-lattice";
    lattice.kind = "lattice";
    lattice.region = "core";
    lattice.materialId = "mat-fam-al6061";
    lattice.shape = "strut-network";
    lattice.family = "cubic";
    lattice.dimensions["cellSize"] = metres(4e-3);
    lattice.dimensions["strutDiameter"] = metres(8e-4);
    lattice.distribution = "periodic";
    a.features = {lattice};
    auto issues = validate(a, project.get());
    for (const auto& i : issues)
        EXPECT_NE(i.severity, "error") << i.message;
    // The fraction is the family's: 3 pi rho^2 - 8 sqrt(2) rho^3 with rho = r / a = 0.1.
    const FeatureFraction fraction = featureFraction(a, a.features[0]);
    ASSERT_TRUE(fraction.value);
    EXPECT_EQ(fraction.basis, "family");
    EXPECT_NEAR(*fraction.value, 3.0 * kPi * 0.01 - 8.0 * std::sqrt(2.0) * 0.001, 1e-12);
    // The core's microstructure states a porosity of 0.8; the lattice leaves 0.917 empty, and
    // the two are different statements (the porosity is of the solid's voids, not checked here).

    // A family the shape does not fit, struts too stout for it, and a family that does not exist.
    Architecture bad = a;
    bad.features[0].family = "gyroid";
    bool refused = false;
    for (const auto& i : validate(bad, project.get()))
        refused = refused || (i.code == "family-does-not-fit" && i.severity == "error");
    EXPECT_TRUE(refused);
    bad = a;
    bad.features[0].dimensions["strutDiameter"] = metres(9.9e-4);
    bad.features[0].dimensions["cellSize"] = metres(3.9e-3);
    refused = false;
    for (const auto& i : validate(bad, project.get()))
        refused = refused || i.code == "family-does-not-fit";
    EXPECT_TRUE(refused);
    bad = a;
    bad.features[0].family = "hexagonal-dreams";
    refused = false;
    for (const auto& i : validate(bad, project.get()))
        refused = refused || i.code == "unknown-family";
    EXPECT_TRUE(refused);

    // A sheet family is counted (its closed form is first order), with the count's own error.
    Feature sheetFeature = lattice;
    sheetFeature.id = "core-gyroid";
    sheetFeature.shape = "sheet-network";
    sheetFeature.family = "gyroid";
    sheetFeature.dimensions.erase("strutDiameter");
    sheetFeature.dimensions["wallThickness"] = metres(2e-4);
    auto density = familyDensityOf(sheetFeature);
    ASSERT_TRUE(density) << density.message();
    EXPECT_EQ(density.value().method, "counted on the cell");
    EXPECT_NEAR(density.value().value, 3.0915 * 0.05, 0.03 * 3.0915 * 0.05);
    EXPECT_LT(density.value().error, 0.02 * density.value().value);
}
