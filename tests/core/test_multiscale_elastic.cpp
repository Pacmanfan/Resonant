// The elastic stiffness of an RVE as a multiscale derivation (REQ-CHAT-20261128-101,
// RES-MSC-019): the document of a laminate against the Backus average from the library's own
// values; a lattice cell with an empty phase; what is refused and what is said.
#include "coupling/MultiscaleDerivations.h"
#include "matter/Families.h"
#include "mechanics/ElasticMaterial.h"
#include "multiscale/ModelCards.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>

using namespace resonant;
namespace ms = resonant::multiscale;
using nlohmann::json;

namespace {

std::unique_ptr<Project> matterExample()
{
    auto loaded = loadProjectFile(std::filesystem::path(RESONANT_SOURCE_DIR) / "examples" / "matter" / "f-multimaterial-structure.resonant");
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

ms::Representation laminate()
{
    ms::Representation r;
    r.id = "rve-laminate";
    r.name = "Aluminium and PZT in layers";
    r.scale = ms::Scale::Microstructure;
    r.kind = "rve.voxel";
    r.data = {{"rve",
               {{"generator", "layered"}, {"voxels", {2, 2, 8}}, {"size", {1e-3, 1e-3, 1e-3}}, {"phases", {"al", "pzt"}}, {"axis", 2},
                {"fractions", {0.25, 0.75}}, {"periods", 1}}},
              {"phaseMaterials", {"mat-fam-al6061", "mat-fam-pzt5a"}}};
    r.constituents = {"mat-fam-al6061", "mat-fam-pzt5a"};
    return r;
}

}  // namespace

TEST(MultiscaleElastic, TheStiffnessOfALaminateIsTheBackusAverageOfTheLibrarysValues)
{
    auto p = matterExample();
    ASSERT_TRUE(p);
    ASSERT_NE(coupling::findDerivationMethod("rve.elastic-stiffness"), nullptr);
    ASSERT_NE(ms::findModelCard("rve.elastic-fe"), nullptr);
    const ms::Representation r = laminate();
    EXPECT_TRUE(coupling::applicability(*coupling::findDerivationMethod("rve.elastic-stiffness"), r, *p, json::object()).empty());
    auto d = coupling::derive(r, *p, "rve.elastic-stiffness", json::object(), nullptr);
    ASSERT_TRUE(d) << d.message();
    const json& doc = d.value();

    // The exact laminate values from the two materials as the library has them.
    const auto al = mechanics::elasticMaterialOf(*p->materials.find(Id("mat-fam-al6061"))).value();
    const auto pzt = mechanics::elasticMaterialOf(*p->materials.find(Id("mat-fam-pzt5a"))).value();
    auto lame = [](double E, double nu, double& lambda, double& mu) {
        lambda = E * nu / ((1 + nu) * (1 - 2 * nu));
        mu = E / (2 * (1 + nu));
    };
    double l1, m1, l2, m2;
    lame(al.youngsModulus, al.poissonsRatio, l1, m1);
    lame(pzt.youngsModulus, pzt.poissonsRatio, l2, m2);
    const double f1 = 0.25, f2 = 0.75;
    const double C33 = 1.0 / (f1 / (l1 + 2 * m1) + f2 / (l2 + 2 * m2));
    const double Cshear = 1.0 / (f1 / m1 + f2 / m2), Cxy = f1 * m1 + f2 * m2;
    EXPECT_NEAR(doc["tensor"][2][2].get<double>(), C33, 1e-6 * C33);
    EXPECT_NEAR(doc["tensor"][4][4].get<double>(), Cshear, 1e-6 * C33);
    EXPECT_NEAR(doc["tensor"][3][3].get<double>(), Cxy, 1e-6 * C33);
    EXPECT_EQ(doc["symmetry"]["class"], "transversely-isotropic");
    EXPECT_EQ(doc["symmetry"]["axis"], 2);
    // The density is the volume average, exactly.
    const double rho = f1 * al.density + f2 * pzt.density;
    double derivedDensity = 0.0, meanE = 0.0, Exx = 0.0, Ezz = 0.0;
    for (const json& prop : doc["properties"]) {
        if (prop["key"] == "density")
            derivedDensity = prop["value"].get<double>();
        if (prop["key"] == "youngsModulus" && prop["component"] == "mean")
            meanE = prop["value"].get<double>();
        if (prop["key"] == "youngsModulus" && prop["component"] == "xx")
            Exx = prop["value"].get<double>();
        if (prop["key"] == "youngsModulus" && prop["component"] == "zz")
            Ezz = prop["value"].get<double>();
    }
    EXPECT_NEAR(derivedDensity, rho, 1e-9 * rho);
    // Along the layers stiffer than across them; the isotropic average is of their order (the
    // two materials are close in stiffness); and the document says that the scalar discards
    // the anisotropy.
    EXPECT_GT(Exx, Ezz);
    EXPECT_GT(meanE, 0.95 * Ezz);
    EXPECT_LT(meanE, 1.05 * Exx);
    bool warned = false;
    for (const json& w : doc["warnings"])
        warned = warned || w.get<std::string>().find("discards the anisotropy") != std::string::npos;
    EXPECT_TRUE(warned);
    // The longitudinal wave across the layers at long wavelength: sqrt(C33 / rho).
    double fastest = 0.0;
    for (const json& w : doc["waves"]["axes"])
        if (w["direction"] == "z")
            fastest = w["speeds"][2].get<double>();
    EXPECT_NEAR(fastest, std::sqrt(C33 / rho), 1e-6 * fastest);
    EXPECT_NE(doc["waves"]["validity"].get<std::string>().find("quasi-static"), std::string::npos);
    EXPECT_NE(doc["fidelity"].get<std::string>().find("homogenized"), std::string::npos);
    EXPECT_LT(doc["convergence"]["hillMandel"].get<double>(), 1e-6);
    // Two voxels across the thin layer: not resolved by the default requirement, and said so.
    EXPECT_FALSE(doc["resolution"]["resolved"].get<bool>());
    EXPECT_FALSE(doc["reliable"].get<bool>());
    // With the requirement lowered to what a laminate needs (the solution is piecewise uniform), it is reliable.
    auto exact = coupling::derive(r, *p, "rve.elastic-stiffness", {{"requiredVoxels", 2}}, nullptr);
    ASSERT_TRUE(exact) << exact.message();
    EXPECT_TRUE(exact.value()["reliable"].get<bool>());
}

TEST(MultiscaleElastic, ALatticeCellWithAnEmptyPhaseAndWhatIsRefused)
{
    auto p = matterExample();
    ASSERT_TRUE(p);
    // The cubic family cell, 16 voxels per edge, struts of 4: aluminium and nothing.
    ms::Representation r;
    r.id = "rve-lattice";
    r.name = "Cubic aluminium lattice";
    r.scale = ms::Scale::Microstructure;
    r.kind = "rve.voxel";
    r.data = {{"rve", matter::rveSpecification({{"cubic", {{"cellSize", 4e-3}, {"strutDiameter", 9.9e-4}}}}, 16, "al", "void").value()},
              {"phaseMaterials", {"void", "mat-fam-al6061"}}};
    r.constituents = {"mat-fam-al6061"};
    auto d = coupling::derive(r, *p, "rve.elastic-stiffness", json::object(), nullptr);
    ASSERT_TRUE(d) << d.message();
    const json& doc = d.value();
    EXPECT_EQ(doc["symmetry"]["class"], "cubic");
    // The empty phase's stated stiffness barely matters: the struts carry the load.
    EXPECT_NEAR(doc["emptyPhase"]["stiffnessRatio"].get<double>(), 1e-6, 1e-18);
    EXPECT_LT(doc["emptyPhase"]["changeWithTenTimesTheRatio"].get<double>(), 1e-3);
    const double E = mechanics::elasticMaterialOf(*p->materials.find(Id("mat-fam-al6061"))).value().youngsModulus;
    const double rho = doc["observables"]["volumeFractions"][1].get<double>();
    EXPECT_NEAR(doc["engineeringConstants"]["E1"].get<double>() / E, rho / 3.0, 0.35 * rho / 3.0);
    EXPECT_LT(doc["bounds"]["reussE1"].get<double>(), doc["engineeringConstants"]["E1"].get<double>());
    EXPECT_GT(doc["bounds"]["voigtE1"].get<double>(), doc["engineeringConstants"]["E1"].get<double>());

    // Refused: an RVE that is not periodic; a phase without a library material; a ratio that is not small.
    ms::Representation open = r;
    open.data["rve"]["periodic"] = false;
    EXPECT_FALSE(coupling::derive(open, *p, "rve.elastic-stiffness", json::object(), nullptr));
    ms::Representation unknown = r;
    unknown.data["phaseMaterials"] = {"void", "mat-none"};
    unknown.constituents = {"mat-none"};
    EXPECT_FALSE(coupling::derive(unknown, *p, "rve.elastic-stiffness", json::object(), nullptr));
    EXPECT_FALSE(coupling::derive(r, *p, "rve.elastic-stiffness", {{"voidStiffnessRatio", 0.5}}, nullptr));
    // A generated laminate can be refined; stored voxels cannot.
    auto refined = coupling::derive(laminate(), *p, "rve.elastic-stiffness", {{"sizes", {4}}, {"requiredVoxels", 2}}, nullptr);
    ASSERT_TRUE(refined) << refined.message();
    ASSERT_EQ(refined.value()["convergence"]["refinement"].size(), 2u);
    EXPECT_LT(std::abs(refined.value()["convergence"]["refinement"][1]["changeFromPrevious"].get<double>()), 1e-6);  // a laminate is exact at any voxel size
    EXPECT_FALSE(coupling::derive(r, *p, "rve.elastic-stiffness", {{"sizes", {24}}}, nullptr));
}
