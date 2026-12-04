// EPEWL-1, the electrically programmable elastic-wave lens (Prompt 36 stage 9, REQ-CHAT-20261128-161,
// RES-FPCM-033..036): the lens law against an independent closed-form laminate, the study's fields,
// focus and second configuration, the control energy and the voltage-driven alternative, and the
// studio's evaluations. The expectations are closed forms (the laminate's bending stiffness, the
// tensioned plate's dispersion), symmetry (a symmetric configuration focuses on its axis, mirrored
// configurations mirror their focus) and the solver's own power balance - no focus is assigned.
#include "coupling/FpcmLens.h"
#include "coupling/FpcmOperations.h"
#include "coupling/FpcmWaves.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "mechanics/PiezoelectricMaterials.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const std::string kExample = std::string(RESONANT_SOURCE_DIR) + "/examples/fpcm/epewl-1.resonant";

std::unique_ptr<Project> example()
{
    auto loaded = loadProjectFile(kExample);
    EXPECT_TRUE(loaded) << loaded.message();
    return std::move(loaded.value().project);
}

fpcm::Workspace workspace(const Project& p)
{
    auto w = fpcm::workspaceOf(p);
    EXPECT_TRUE(w.ok()) << w.message();
    return w.value();
}

// The laminate's bending stiffness by classical lamination theory, written out here from the
// tabulated PZT-5A constants: the patch's plane-stress stiffness with the shunt's dilatational
// term e31p^2 / (eps33p + C t / A), the substrate's, about the neutral axis. `substrate` receives the
// substrate layer's share.
double closedFormD11(const FpcmPlate& plate, double tp, double area, double capacitance, bool open, double* substrate = nullptr)
{
    const auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    const double Y = red.youngsModulus, nu = red.poissonRatio, d31 = red.d31, epsT = red.eps33T * 8.8541878128e-12;
    const double e31p = d31 * Y / (1.0 - nu), eps33p = epsT - 2.0 * d31 * d31 * Y / (1.0 - nu);
    const double delta = open ? e31p * e31p / eps33p : e31p * e31p / (eps33p + capacitance * tp / area);
    const double Qp = Y / (1.0 - nu * nu) + delta;
    const double Qs = plate.youngsModulus / (1.0 - plate.poissonRatio * plate.poissonRatio);
    const double hs = plate.thickness;
    const double zn = (Qs * hs * hs / 2.0 + Qp * ((hs + tp) * (hs + tp) - hs * hs) / 2.0) / (Qs * hs + Qp * tp);
    auto cube = [&](double a, double b) { return (std::pow(b - zn, 3) - std::pow(a - zn, 3)) / 3.0; };
    if (substrate)
        *substrate = Qs * cube(0.0, hs);
    return Qs * cube(0.0, hs) + Qp * cube(hs, hs + tp);
}

}  // namespace

TEST(FpcmLens, TheLensLawMeetsEachCellsTargetOnTheSolversOwnLaminate)
{
    auto p = example();
    const fpcm::Workspace w = workspace(*p);
    const FpcmLensDesign d = epewl1Design();
    auto plate = lensPlate(w, d);
    ASSERT_TRUE(plate.ok()) << plate.message();
    // The plate is laid out around the region on the element grid: border, gap, region, focal zone, border.
    EXPECT_NEAR(plate.value().regionX, 0.07, 1e-12);
    EXPECT_NEAR(plate.value().length, 0.07 + 0.14 + 0.2 + 0.045, 1e-12);
    EXPECT_NEAR(plate.value().width, 0.045 + 0.12 + 0.045, 1e-12);

    auto prog = programLens(w, "epewl-lens", plate.value(), d.frequency, {"on-axis", 0.0, 0.06, 1.0});
    ASSERT_TRUE(prog.ok()) << prog.message();
    const FpcmLensProgram& lens = prog.value();
    ASSERT_EQ(lens.cells.size(), 168u);
    ASSERT_EQ(lens.configuration.cells.size(), 168u);
    // Open patches are stiffer and so faster: the achievable range of the wavenumber, a few per cent.
    EXPECT_LT(lens.openWavenumber, lens.shortWavenumber);
    const double range = 1.0 - lens.openWavenumber / lens.shortWavenumber;
    EXPECT_GT(range, 0.02);
    EXPECT_LT(range, 0.08);
    EXPECT_LT(lens.largestMismatch, 1e-6);
    // Every cell's capacitance, put into the closed-form laminate, gives the target wavenumber.
    const double area = 1e-4, tp = 0.5e-3, omega = 2.0 * kPi * d.frequency;
    const double mass = plate.value().density * plate.value().thickness + mechanics::piezoelectricMaterial("PZT-5A").value().density * tp;
    for (const auto& c : lens.cells) {
        ASSERT_EQ(c.shunt.kind, "capacitance") << c.iy;  // no row lies on the axis or reaches the half-aperture
        double Dsub = 0.0;
        const double D = closedFormD11(plate.value(), tp, area, c.shunt.capacitance, false, &Dsub);
        EXPECT_NEAR(D / c.bendingStiffness, 1.0, 1e-9);
        EXPECT_NEAR(std::pow(mass * omega * omega / D, 0.25) / c.targetWavenumber, 1.0, 1e-6);
        EXPECT_GT(c.openFraction, 0.0);
        EXPECT_LT(c.openFraction, 1.0);
        // A capacitance dissipates nothing: the laminate's loss is the substrate's alone.
        EXPECT_EQ(c.shuntLossFactor, 0.0);
        EXPECT_NEAR(c.lossFactor * c.bendingStiffness / (plate.value().lossFactor * Dsub), 1.0, 1e-9);
    }
    EXPECT_NEAR(closedFormD11(plate.value(), tp, area, 0.0, true) / (mass * omega * omega / std::pow(lens.openWavenumber, 4)), 1.0, 1e-9);
    // Symmetric about the axis (the region's centre line), the capacitance falling away from it.
    for (int iy = 0; iy < 6; ++iy) {
        const double a = lens.cells[size_t(iy * 14)].shunt.capacitance, b = lens.cells[size_t((11 - iy) * 14)].shunt.capacitance;
        EXPECT_NEAR(a / b, 1.0, 1e-9);
        if (iy > 0) {
            EXPECT_GT(a, lens.cells[size_t((iy - 1) * 14)].shunt.capacitance);
        }
    }
    // Along the propagation direction every cell of a row is alike.
    for (int ix = 1; ix < 14; ++ix)
        EXPECT_EQ(lens.cells[size_t(3 * 14 + ix)].shunt.capacitance, lens.cells[size_t(3 * 14)].shunt.capacitance);
    // The end states: a row on the axis is shorted, a row beyond the half-aperture opened.
    auto narrow = programLens(w, "epewl-lens", plate.value(), d.frequency, {"narrow", 0.005, 0.02, 1.0});
    ASSERT_TRUE(narrow.ok());
    EXPECT_EQ(narrow.value().cells[size_t(6 * 14)].shunt.kind, "short");  // the row centred at 65 mm, on the axis
    EXPECT_EQ(narrow.value().cells.front().shunt.kind, "open");
    // What does not fit is refused.
    EXPECT_FALSE(programLens(w, "epewl-lens", plate.value(), d.frequency, {"x", 0.0, 0.06, 0.0}).ok());
    EXPECT_FALSE(programLens(w, "epewl-lens", plate.value(), d.frequency, {"x", 0.0, 0.06, 1.5}).ok());
    EXPECT_FALSE(programLens(w, "epewl-lens", plate.value(), 0.0, {"x", 0.0, 0.06, 1.0}).ok());
    EXPECT_FALSE(programLens(w, "epewl-driven-cell", plate.value(), d.frequency, {"x", 0.0, 0.0, 1.0}).ok());
    // The configuration kind "lens" and the evaluation "lens" are the same law.
    json plateJson{{"length", plate.value().length}, {"width", plate.value().width}, {"regionX", plate.value().regionX}, {"regionY", plate.value().regionY},
                   {"youngsModulus", 70e9}, {"poissonRatio", 0.33}, {"density", 2700.0}, {"thickness", 1e-3}, {"lossFactor", 0.002},
                   {"elementsPerCell", 4}, {"border", 0.045}, {"borderLoss", 2.0}};
    auto cfg = configurationFromJson(w, {{"region", "epewl-lens"}, {"frequency", d.frequency},
                                         {"lens", {{"plate", plateJson}, {"axisOffset", 0.0}, {"halfAperture", 0.06}}}});
    ASSERT_TRUE(cfg.ok()) << cfg.message();
    EXPECT_NEAR(cfg.value().cells[17].shunt->capacitance / lens.cells[17].shunt.capacitance, 1.0, 1e-12);
    auto ev = evaluateFpcm({{"operation", "lens"}, {"region", "epewl-lens"}, {"plate", plateJson}, {"frequency", d.frequency},
                            {"profile", {{"axisOffset", 0.0}, {"halfAperture", 0.06}}}},
                           p.get());
    ASSERT_TRUE(ev.ok()) << ev.message();
    EXPECT_EQ(ev.value()["result"]["cells"].size(), 168u);
    // A lens configuration is saved as a commanded state with its capacitances.
    auto saved = editFpcm(w, {{"operation", "saveState"}, {"region", "epewl-lens"}, {"id", "lens-a"}, {"kind", "commanded"},
                              {"configuration", {{"region", "epewl-lens"}, {"frequency", d.frequency},
                                                 {"lens", {{"plate", plateJson}, {"halfAperture", 0.06}}}}}});
    ASSERT_TRUE(saved.ok()) << saved.message();
    ASSERT_EQ(saved.value().history.size(), 1u);
    EXPECT_EQ(saved.value().history.front().cells[17].at("shunt").front(), 3.0);  // capacitance
}

TEST(FpcmLens, TheStudyFocusesTheWaveAndTheSecondConfigurationMovesTheFocus)
{
    auto p = example();
    const fpcm::Workspace w = workspace(*p);
    const FpcmLensDesign d = epewl1Design();
    auto run = runLensStudy(w, d);
    ASSERT_TRUE(run.ok()) << run.message();
    const FpcmLensStudy& s = run.value();
    const double centre = s.plate.regionY + 0.06, regionEnd = s.plate.regionX + 0.14;
    // Every field is resolved and balances its power: the source's input is what the losses take.
    EXPECT_GE(s.baselineField.elementsPerWavelength, 8.0);
    EXPECT_NEAR(s.baselineField.dissipatedPower / s.baselineField.inputPower, 1.0, 1e-6);
    ASSERT_EQ(s.cases.size(), 2u);
    for (const auto& c : s.cases) {
        EXPECT_NEAR(c.field.dissipatedPower / c.field.inputPower, 1.0, 1e-6) << c.profile.id;
        EXPECT_TRUE(c.field.warnings.empty()) << c.field.warnings.front();
        // The material state: a commanded snapshot of the region at the material's revision, capacitances held.
        EXPECT_EQ(c.state.kind, "commanded");
        EXPECT_EQ(c.state.materialRevision, w.material("pzt5a-patch")->revision());
        EXPECT_EQ(c.state.cells.size(), 168u);
        // The property distribution: the shunted modulus varies across the region and not along it.
        const FpcmPropertyMap* stiffness = nullptr;
        for (const auto& m : c.maps)
            if (m.property == "mechanical.stiffness" && m.component == 0)
                stiffness = &m;
        ASSERT_NE(stiffness, nullptr);
        EXPECT_EQ(stiffness->kind, "effective");
        EXPECT_NE(stiffness->value(0, 0), stiffness->value(0, 5));
        EXPECT_EQ(stiffness->value(0, 3), stiffness->value(13, 3));
        // The control energy: a reactive shunt dissipates nothing, so it takes no power from the wave or a supply.
        EXPECT_EQ(c.shuntLoss, 0.0);
    }
    // The symmetric configuration focuses on its axis, behind the region, above the baseline.
    const FpcmLensCase& a = s.cases[0];
    EXPECT_NEAR(a.focus.peakY, centre, 1.5 * s.baselineField.dy);
    EXPECT_GT(a.focus.peakX, regionEnd);
    EXPECT_GT(a.focus.gain, 1.3);
    EXPECT_GT(a.focus.windowRatio, 1.2);
    EXPECT_GT(a.focus.width, 0.0);
    EXPECT_LT(a.focus.width, 0.12);
    for (size_t k = 0; k < a.focus.transverse.size(); ++k)  // the transverse cut is symmetric about the axis
        for (size_t m = 0; m < a.focus.transverse.size(); ++m)
            if (std::abs(a.focus.transverseY[m] - (2.0 * centre - a.focus.transverseY[k])) < 0.25 * s.baselineField.dy) {
                EXPECT_NEAR(a.focus.transverse[k], a.focus.transverse[m], 1e-6 * a.focus.peakEnergyDensity) << a.focus.transverseY[k];
            }
    EXPECT_NEAR(a.focus.centroidY, centre, 1e-6);
    // The second configuration moves the focus towards its axis: a different field, calculated.
    EXPECT_NEAR(s.axisShift, 0.03, 1e-12);
    EXPECT_GT(s.focusShiftY, 2.0 * s.baselineField.dy);
    EXPECT_LT(s.focusShiftY, s.axisShift + s.baselineField.dy);
    EXPECT_GT(s.fieldDifference, 0.1);
    // The voltage-driven alternative: the solved field's energy closes, the resultant follows the closed
    // forms, and its wavenumber change is far below the shunts'.
    ASSERT_TRUE(s.prestress.has_value()) << s.prestressNote;
    const FpcmPrestressAssessment& pr = *s.prestress;
    EXPECT_NEAR(pr.storedEnergy / pr.suppliedEnergy, 1.0, 1e-6);
    EXPECT_EQ(pr.freeResultant, 0.0);
    EXPECT_NEAR(pr.restrainedResultant, pr.prestress * 0.5e-3, 1e-9 * std::abs(pr.prestress));
    const auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    const double s11 = 1.0 / red.youngsModulus, s12 = -red.poissonRatio * s11;
    EXPECT_NEAR(std::abs(pr.prestress), std::abs(red.d31 * pr.meanField / (s11 + s12)), 0.05 * std::abs(pr.prestress));
    EXPECT_NEAR(std::abs(pr.meanField), 150.0 / 0.5e-3, 0.05 * 150.0 / 0.5e-3);  // full electrodes: V / t
    const double D = s.baselineField.cellBendingStiffness.front(), k = pr.wavenumber;
    EXPECT_NEAR(pr.relativeChange, -pr.restrainedResultant / (4.0 * D * k * k), 0.02 * std::abs(pr.relativeChange));  // small-N limit
    EXPECT_GT(pr.ratio, 10.0);
    EXPECT_EQ(pr.envelope.at("bias"), "within the validated operating range");
    EXPECT_NEAR(pr.cycleEnergyPerArea, 2.0 * pr.suppliedEnergy / 1e-4, 1e-9 * pr.cycleEnergyPerArea);
    // The conclusions are formed from the numbers, and the limitations state the range.
    ASSERT_GE(s.conclusions.size(), 5u);
    EXPECT_NE(s.conclusions[3].find("follows the electrical configuration"), std::string::npos) << s.conclusions[3];
    EXPECT_FALSE(s.limitations.empty());
    const json j = s.toJson();
    EXPECT_EQ(j["format"], kFpcmLensStudyFormat);
    EXPECT_EQ(j["cases"].size(), 2u);
}

TEST(FpcmLens, MirroredConfigurationsMirrorTheirFocusAndTheStudioRunsTheStudy)
{
    auto p = example();
    const fpcm::Workspace w = workspace(*p);
    // A coarser, cheaper variant of the reference design through the studio's evaluation: the design's
    // changes are applied to the reference, two mirrored axes, no voltage-driven region.
    const json changes{{"frequency", 10000.0},
                       {"focalLength", 0.1},
                       {"drivenRegion", ""},
                       {"substrate", {{"elementsPerCell", 2}}},
                       {"profiles", json::array({{{"id", "down"}, {"axisOffset", -0.03}}, {{"id", "up"}, {"axisOffset", 0.03}}})}};
    auto design = lensDesignFromJson(changes, epewl1Design());
    ASSERT_TRUE(design.ok()) << design.message();
    EXPECT_EQ(design.value().substrate.thickness, 1e-3);  // what the changes do not name is the reference's
    auto r = evaluateFpcm({{"operation", "lensStudy"}, {"design", changes}}, p.get());
    ASSERT_TRUE(r.ok()) << r.message();
    const json& s = r.value()["result"];
    EXPECT_EQ(s["format"], kFpcmLensStudyFormat);
    ASSERT_EQ(s["cases"].size(), 2u);
    const double centre = s["plate"]["regionY"].get<double>() + 0.06;
    const double down = s["cases"][0]["focus"]["peak"]["y"].get<double>(), up = s["cases"][1]["focus"]["peak"]["y"].get<double>();
    EXPECT_LT(down, centre);
    EXPECT_GT(up, centre);
    EXPECT_NEAR(up - centre, centre - down, 1e-9);  // mirrored configurations, mirrored foci: nothing is assigned
    EXPECT_NE(s["prestress"]["note"].get<std::string>().find("not investigated"), std::string::npos);
    // The design round-trips through its JSON.
    auto again = lensDesignFromJson(design.value().toJson(), FpcmLensDesign{});
    ASSERT_TRUE(again.ok());
    EXPECT_EQ(again.value().toJson(), design.value().toJson());
    // The catalog names the reference application; what does not fit is refused.
    const json catalog = fpcmCatalog();
    EXPECT_EQ(catalog["referenceApplications"][0]["id"], "EPEWL-1");
    EXPECT_FALSE(evaluateFpcm({{"operation", "lensStudy"}, {"design", {{"region", "nowhere"}}}}, p.get()).ok());
    EXPECT_FALSE(evaluateFpcm({{"operation", "lensStudy"}, {"design", {{"profiles", json::array()}}}}, p.get()).ok());
    EXPECT_FALSE(evaluateFpcm({{"operation", "lensStudy"}, {"design", {{"region", "epewl-driven-cell"}}}}, p.get()).ok());
}
