// Scale separation, finite cells and the multiscale transfer (REQ-CHAT-20261128-102,
// RES-FAM-045, -046): where a homogenized description is valid, how far a finite number of
// cells is from the periodic medium, and the path from a detailed cell to an effective
// description of a region, to a component-scale analysis, and back to the cell.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "coupling/MatterMicrostructure.h"
#include "matter/ArchitectureElements.h"
#include "matter/PropertyResolution.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace matter_test;
using namespace resonant::matter;

namespace {

SourcedValue metres(double v)
{
    SourcedValue s;
    s.value = v;
    s.unit = "m";
    s.provenance = "assumed";
    return s;
}

Feature lattice(const std::string& region, double cell, double strut)
{
    Feature f;
    f.id = "cells";
    f.kind = "lattice";
    f.region = region;
    f.materialId = "mat-fam-al6061";
    f.shape = "strut-network";
    f.family = "cubic";
    f.dimensions["cellSize"] = metres(cell);
    f.dimensions["strutDiameter"] = metres(strut);
    f.distribution = "periodic";
    return f;
}

const json* criterion(const json& assessment, const std::string& id)
{
    for (const json& c : assessment["criteria"])
        if (c["id"] == id)
            return &c;
    return nullptr;
}

}  // namespace

TEST(MatterTransfer, TheValidityOfAHomogenizedCellWhereItIsUsed)
{
    auto project = example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-multi");
    a.features = {lattice("core", 4e-3, 9.9e-4)};
    // The core is a whole object: its size is not given by the architecture, and that is said.
    auto unknown = coupling::scaleSeparationOf(a, *project, {{"feature", "cells"}});
    ASSERT_TRUE(unknown) << unknown.message();
    EXPECT_EQ(unknown.value()["verdict"], "not-assessed");
    EXPECT_EQ((*criterion(unknown.value(), "component"))["status"], "not-assessed");
    EXPECT_NEAR(unknown.value()["inputs"]["cellSize"].get<double>(), 4e-3, 1e-12);
    // Ten cells across, static: valid. The periodicity is the feature's own statement.
    auto valid = coupling::scaleSeparationOf(a, *project, {{"feature", "cells"}, {"componentSize", 0.04}});
    ASSERT_TRUE(valid);
    EXPECT_EQ(valid.value()["verdict"], "valid");
    EXPECT_EQ((*criterion(valid.value(), "periodicity"))["status"], "satisfied");
    EXPECT_NE(valid.value()["inputs"]["origins"]["periodic"].get<std::string>().find("distribution"), std::string::npos);
    // 500 kHz at 3000 m/s: a wavelength of 6 mm over a 4 mm cell. The wave resolves the cell.
    auto wave = coupling::scaleSeparationOf(a, *project, {{"feature", "cells"}, {"componentSize", 0.04}, {"frequency", 5e5}, {"waveSpeed", 3000.0}});
    ASSERT_TRUE(wave);
    EXPECT_EQ(wave.value()["verdict"], "invalid");
    EXPECT_EQ((*criterion(wave.value(), "wavelength"))["status"], "violated");

    // The same cells of half a millimetre in the sensor patch, 1 mm thick: two cells across. The
    // component size comes from the region's own extent.
    a.features = {lattice("sensor", 5e-4, 1.2e-4)};
    auto thin = coupling::scaleSeparationOf(a, *project, {{"feature", "cells"}});
    ASSERT_TRUE(thin) << thin.message();
    EXPECT_NEAR(thin.value()["inputs"]["componentSize"].get<double>(), 1e-3, 1e-12);
    EXPECT_NE(thin.value()["inputs"]["origins"]["componentSize"].get<std::string>().find("sensor"), std::string::npos);
    EXPECT_EQ((*criterion(thin.value(), "component"))["status"], "violated");
    EXPECT_EQ(thin.value()["verdict"], "invalid");
}

TEST(MatterTransfer, AFiniteBlockOfCellsLiesBetweenItsTwoApparentValuesAndTheGapClosesWithTheCount)
{
    auto project = example("f-multimaterial-structure.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-multi");
    a.features = {lattice("core", 4e-3, 9.9e-4)};
    auto study = coupling::finiteCellStudy(a, *project, {{"feature", "cells"}, {"voxels", 8}, {"voidConductivity", 5.0}, {"counts", {1, 2, 3}}});
    ASSERT_TRUE(study) << study.message();
    const double periodic = study.value()["periodic"].get<double>();
    ASSERT_EQ(study.value()["finite"].size(), 3u);
    double previousGap = 1e300;
    for (const json& row : study.value()["finite"]) {
        // The uniform-flux value is below and the uniform-gradient value above the periodic one.
        EXPECT_LE(row["uniformFlux"].get<double>(), periodic * (1.0 + 1e-6));
        EXPECT_GE(row["uniformGradient"].get<double>(), periodic * (1.0 - 1e-6));
        const double gap = row["relativeGap"].get<double>();
        EXPECT_GT(gap, 0.0);
        EXPECT_LT(gap, previousGap);  // the boundary effect shrinks with the number of cells
        previousGap = gap;
    }
    EXPECT_NEAR(study.value()["finite"][2]["surfaceCellShare"].get<double>(), 1.0 - 1.0 / 27.0, 1e-12);
    // Refused without the pores' conductivity, and beyond what the study solves.
    EXPECT_FALSE(coupling::finiteCellStudy(a, *project, {{"feature", "cells"}, {"voxels", 8}}));
    EXPECT_FALSE(coupling::finiteCellStudy(a, *project, {{"feature", "cells"}, {"voxels", 40}, {"voidConductivity", 5.0}, {"counts", {3}}}));
}

TEST(MatterTransfer, FromACellToAnEffectiveRegionToAComponentAnalysisAndBack)
{
    // The thermal barrier's top coat (0.3 mm) with closed cubic pores of 50 um: zirconia walls, air inside.
    auto project = example("c-thermal-barrier.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-tbc");
    Feature pores;
    pores.id = "pores";
    pores.kind = "cellular";
    pores.region = "topcoat";
    pores.materialId = a.region("topcoat")->materialId;
    pores.shape = "sheet-network";
    pores.family = "closed-cell-cubic";
    pores.dimensions["cellSize"] = metres(50e-6);
    pores.dimensions["wallThickness"] = metres(10e-6);
    pores.distribution = "periodic";
    a.features = {pores};
    ASSERT_FALSE(hasErrors(validate(a, project.get())));
    put(*project, a);
    const json options{{"feature", "pores"}, {"property", "thermal"}, {"voxels", 20}, {"voidConductivity", 0.026}};

    // 1-4: the cell is homogenized, and its validity where it is used is assessed: six cells across
    // the coat (marginal: the boundary layers are a noticeable share).
    auto plan = coupling::transferPlan(a, *project, options);
    ASSERT_TRUE(plan) << plan.message();
    EXPECT_EQ(plan.value()["transfer"]["validity"], "marginal");
    EXPECT_FALSE(plan.value()["warnings"].empty());
    EXPECT_EQ(plan.value()["request"]["reason"], "derived");
    // 5: the effective description becomes a computed, homogenized field of the region, in a new revision.
    auto changed = Architecture::fromJson(plan.value()["architecture"]);
    ASSERT_TRUE(changed) << changed.message();
    ASSERT_EQ(changed.value().materialFields.size(), 1u);
    const auto& field = changed.value().materialFields[0];
    EXPECT_EQ(field.region, "topcoat");
    EXPECT_EQ(field.property, "thermal.conductivity");
    EXPECT_EQ(field.source, "computed");
    EXPECT_EQ(field.provenance, "homogenized");
    RevisionRequest request;
    request.newId = "arch-tbc-porous";
    request.reason = plan.value()["request"]["reason"];
    request.basis = plan.value()["request"]["basis"];
    auto derived = deriveRevision(a, changed.value(), request);
    ASSERT_TRUE(derived) << derived.message();
    EXPECT_FALSE(hasErrors(validate(derived.value(), project.get())));
    ASSERT_EQ(derived.value().transfers.size(), 1u);
    EXPECT_EQ(derived.value().transfers[0].assigned, std::vector<std::string>{field.id});
    EXPECT_TRUE(a.transfers.empty());  // the source is as it was
    put(*project, derived.value());

    // 6: the component-scale analysis reads the effective tensor. Through the flat wall the heat
    // flux is that of the series model with the coat's effective k_zz in place of the dense one.
    const json thermal{{"thermal", {{"innerTemperature", 373.15}, {"outerTemperature", 293.15}}}};
    auto dense = coupling::analyzeStack(a, "st-wall", "layered-solid-thermal", thermal, project->materials);
    auto porous = coupling::analyzeStack(derived.value(), "st-wall", "layered-solid-thermal", thermal, project->materials);
    ASSERT_TRUE(dense) << dense.message();
    ASSERT_TRUE(porous) << porous.message();
    const double qDense = dense.value()["metrics"]["heatFluxIn"].get<double>(), qPorous = porous.value()["metrics"]["heatFluxIn"].get<double>();
    EXPECT_LT(qPorous, qDense);  // the pores insulate
    const double kzz = field.value0[2];
    const double kDense = resolve(a, *a.region("topcoat"), "thermal.thermalConductivity", 0.5, project->materials).value;
    ASSERT_LT(kzz, kDense);
    // R_porous - R_dense = h (1 / k_zz - 1 / k_dense), with the 80 K across the wall.
    const double h = 0.0003;
    EXPECT_NEAR(80.0 / qPorous - 80.0 / qDense, h * (1.0 / kzz - 1.0 / kDense), 0.02 * h / kzz);

    // 7: back to the detailed model at that place: the gradient in the coat from the component
    // analysis, q / k_zz, applied to the cell. The local flux in the walls is above the mean.
    const double gradient = qPorous / kzz;
    auto local = coupling::explicitMicrostructure(derived.value(), *project,
                                                  {{"feature", "pores"}, {"voxels", 20}, {"solve", "thermal"}, {"voidConductivity", 0.026},
                                                   {"gradient", {0.0, 0.0, gradient}}});
    ASSERT_TRUE(local) << local.message();
    EXPECT_NEAR(local.value()["localFields"]["meanFlux"][2].get<double>(), qPorous, 0.02 * qPorous);
    EXPECT_GT(local.value()["localFields"]["concentration"].get<double>(), 1.05);

    // The mapping is kept, and a changed cell makes the transfer stale.
    const json status = coupling::transferStatus(derived.value(), *project);
    ASSERT_EQ(status["transfers"].size(), 1u);
    EXPECT_TRUE(status["transfers"][0]["current"].get<bool>());
    EXPECT_EQ(status["stale"], 0);
    Architecture thinner = derived.value();
    thinner.features[0].dimensions["wallThickness"] = metres(5e-6);
    const json later = coupling::transferStatus(thinner, *project);
    EXPECT_FALSE(later["transfers"][0]["current"].get<bool>());
    EXPECT_EQ(later["stale"], 1);

    // An invalid homogenization is not transferred: cells as large as half the coat.
    Architecture coarse = a;
    coarse.features[0].dimensions["cellSize"] = metres(150e-6);
    coarse.features[0].dimensions["wallThickness"] = metres(30e-6);
    auto refused = coupling::transferPlan(coarse, *project, options);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("has to be resolved"), std::string::npos);
    // A transfer that names a field the architecture does not hold is an error of the validation.
    Architecture broken = derived.value();
    broken.materialFields.clear();
    bool reported = false;
    for (const auto& i : validate(broken, project.get()))
        reported = reported || i.code == "transfer-without-field";
    EXPECT_TRUE(reported);
}
