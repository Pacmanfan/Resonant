// Numerical convergence and failure reporting of the full-wave experiments on engineered structures
// (REQ-CHAT-20261128-093, RES-META-035, section 11.2 and 11.7 of the request): mesh refinement against the
// transfer matrices at the scheme's second order; time-step refinement at a fixed cell converging at second
// order to the semi-discrete solution; the absorbing ends not setting the result; the frequency resolution
// of the record (a long periodic stack's band-edge resonances ring longer than the automatic duration's first
// estimate: the record is lengthened, or, when the duration was set, the shortfall is reported); and the
// convergence study of the analysis `acoustic.structure-transmission`, which reports a failure to converge.
// Every expectation is a closed form (the transfer matrices of the layered stack, a lossless stack's zero
// remainder) or the order of the scheme (second order in space and in time), never the code's own output.
#include "acoustics/LayeredAcoustics.h"
#include "coupling/EngineeredStructureAnalyses.h"
#include "fdtd/FdtdGrid.h"
#include "fdtd/StructureExperiment.h"
#include "functional/FunctionalStudy.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

using namespace resonant;
using namespace resonant::metastructure;
using namespace resonant::acoustics;
using nlohmann::json;

namespace {

StructureMaterial fluid(const std::string& id, double density, double speed)
{
    StructureMaterial m;
    m.id = id;
    m.name = id;
    m.density = density;
    m.soundSpeed = speed;
    return m;
}

StructureMaterials materials()
{
    StructureMaterials m;
    for (const StructureMaterial& s : {fluid("air", 1.2, 343.0), fluid("heavy", 4.8, 200.0), fluid("heavier", 12.0, 150.0)})
        m.byId.emplace(s.id, s);
    return m;
}

// `cells` cells of 30 mm air and 10 mm of `layer`, and the same stack as transfer-matrix layers.
Assembly stack(int cells, const std::string& layer)
{
    Assembly s;
    s.cell = layeredCell(0.03, 0.01, "air", layer);
    s.counts = {cells, 1, 1};
    return s;
}

std::vector<AcousticLayer> stackLayers(int cells, double density, double speed)
{
    std::vector<AcousticLayer> layers;
    for (int n = 0; n < cells; ++n) {
        layers.push_back({0.03, 1.2, 343.0, 0.0});
        layers.push_back({0.01, density, speed, 0.0});
    }
    return layers;
}

fdtd::PlaneWaveOptions options(std::vector<double> frequencies, double maxFrequency, double cellSize)
{
    fdtd::PlaneWaveOptions o;
    o.frequenciesHz = std::move(frequencies);
    o.maxFrequencyHz = maxFrequency;
    o.pointsPerWavelength = 8.0;
    o.cellSize = cellSize;
    o.background = fluid("air", 1.2, 343.0);
    return o;
}

const AcousticHalfSpace kAir{1.2, 343.0};

// The largest |T - T_tmm| over the frequencies.
double largestError(const fdtd::PlaneWaveSpectrum& m, const std::vector<AcousticLayer>& layers)
{
    double worst = 0.0;
    for (size_t n = 0; n < m.frequenciesHz.size(); ++n)
        worst = std::max(worst, std::abs(m.transmittedPower[n] - layeredResponse(layers, kAir, kAir, m.frequenciesHz[n]).transmittedPower));
    return worst;
}

double largestChange(const std::vector<double>& a, const std::vector<double>& b)
{
    double worst = 0.0;
    for (size_t n = 0; n < a.size(); ++n)
        worst = std::max(worst, std::abs(a[n] - b[n]));
    return worst;
}

double metric(const json& d, const std::string& key)
{
    for (const json& m : d["metrics"])
        if (m["key"] == key)
            return m["value"].get<double>();
    ADD_FAILURE() << "no metric " << key;
    return 0.0;
}

}  // namespace

TEST(StructureConvergence, MeshRefinementBringsAPeriodicStackToItsTransferMatricesAtSecondOrder)
{
    // Six cells of 30 mm air and 10 mm of a heavy gas, in the first pass band and up to its edge (the stop band
    // starts at 2737 Hz), where the transmission is most sensitive to the phase the grid gets wrong. The cell
    // halves from 5 mm (two cells across the heavy layer) to 1.25 mm; the layers always fall on whole cells.
    const std::vector<double> f{800.0, 1300.0, 1800.0, 2200.0, 2500.0, 2650.0};
    const std::vector<AcousticLayer> layers = stackLayers(6, 4.8, 200.0);
    std::vector<double> errors;
    for (double dx : {5e-3, 2.5e-3, 1.25e-3}) {
        const auto m = fdtd::planeWaveResponse(stack(6, "heavy"), materials(), options(f, 3000.0, dx));
        ASSERT_TRUE(m) << m.message();
        EXPECT_NEAR(m.value().dx, dx, 1e-15);
        errors.push_back(largestError(m.value(), layers));
        // Inadequate resolution of the geometry is reported (section 11.7): two cells across the layer.
        const bool flagged = std::any_of(m.value().warnings.begin(), m.value().warnings.end(),
                                         [](const std::string& w) { return w.find("smallest feature") != std::string::npos; });
        EXPECT_EQ(flagged, dx > 4e-3) << dx;
    }
    // The staggered scheme is second order in space: each halving divides the error by about four.
    for (size_t n = 1; n < errors.size(); ++n) {
        const double ratio = errors[n - 1] / errors[n];
        EXPECT_GT(ratio, 3.0) << n;
        EXPECT_LT(ratio, 5.5) << n;
        EXPECT_NEAR(std::log2(ratio), 2.0, 0.5) << n;
    }
    EXPECT_LT(errors.back(), 3e-3);
}

TEST(StructureConvergence, TimeStepRefinementAtAFixedCellConvergesAtSecondOrderToTheSemiDiscreteSolution)
{
    // At a fixed cell size the leapfrog's error falls with the square of the time step: the changes between
    // successive halvings fall by about four. The limit is the semi-discrete solution, whose remaining error is
    // that of the cell (the mesh refinement above), not of the time step.
    const std::vector<double> f{800.0, 1300.0, 1800.0, 2200.0, 2500.0, 2650.0};
    const std::vector<AcousticLayer> layers = stackLayers(6, 4.8, 200.0);
    std::vector<std::vector<double>> transmitted;
    double finestError = 0.0;
    for (double fraction : {0.9, 0.45, 0.225, 0.1125}) {
        fdtd::PlaneWaveOptions o = options(f, 3000.0, 2.5e-3);
        o.timeStepFraction = fraction;
        const auto m = fdtd::planeWaveResponse(stack(6, "heavy"), materials(), o);
        ASSERT_TRUE(m) << m.message();
        EXPECT_NEAR(m.value().timeStepFraction, fraction, 1e-15);
        EXPECT_EQ(m.value().toJson()["grid"]["timeStepFraction"], fraction);
        transmitted.push_back(m.value().transmittedPower);
        finestError = largestError(m.value(), layers);
    }
    std::vector<double> changes;
    for (size_t n = 1; n < transmitted.size(); ++n)
        changes.push_back(largestChange(transmitted[n - 1], transmitted[n]));
    for (size_t n = 1; n < changes.size(); ++n)
        EXPECT_NEAR(changes[n - 1] / changes[n], 4.0, 0.6) << n;
    // The semi-discrete limit lies within the cell's error of the transfer matrices (7.2e-3 at 2.5 mm and the
    // default step, about four times the 1.8e-3 at 1.25 mm).
    EXPECT_LT(finestError, 7.2e-3);
    // A time step that the scheme cannot take, or none, is refused (section 11.7).
    for (double bad : {0.0, -0.5, 1.2}) {
        fdtd::PlaneWaveOptions o = options(f, 3000.0, 2.5e-3);
        o.timeStepFraction = bad;
        const auto refused = fdtd::planeWaveResponse(stack(6, "heavy"), materials(), o);
        ASSERT_FALSE(refused) << bad;
        EXPECT_NE(refused.message().find("stability limit"), std::string::npos);
    }
}

TEST(StructureConvergence, TheAbsorbingEndsDoNotSetTheResult)
{
    // Boundary-condition sensitivity: the matched layers at the duct's ends are 8 to 40 cells thick. The
    // spectra stay put, and what a lossless stack leaves unexplained (its remainder 1 - R - T must be zero: no
    // material absorbs) is the layers' residual reflection, which falls as they thicken.
    const std::vector<double> f{800.0, 1800.0, 2650.0};
    std::vector<std::vector<double>> transmitted;
    std::vector<double> remainders;
    for (int cells : {8, 20, 40}) {
        fdtd::PlaneWaveOptions o = options(f, 3000.0, 2.5e-3);
        o.absorbingCells = cells;
        const auto m = fdtd::planeWaveResponse(stack(6, "heavy"), materials(), o);
        ASSERT_TRUE(m) << m.message();
        EXPECT_EQ(m.value().absorbingCells, cells);
        transmitted.push_back(m.value().transmittedPower);
        double worst = 0.0;
        for (double r : m.value().remainder)
            worst = std::max(worst, std::abs(r));
        remainders.push_back(worst);
    }
    EXPECT_LT(largestChange(transmitted[0], transmitted[1]), 1e-4);
    EXPECT_LT(largestChange(transmitted[1], transmitted[2]), 1e-4);
    EXPECT_GT(remainders[0], remainders[1]);
    EXPECT_GT(remainders[1], remainders[2]);
    EXPECT_LT(remainders[2], 1e-5);
    fdtd::PlaneWaveOptions thin = options(f, 3000.0, 2.5e-3);
    thin.absorbingCells = 4;
    EXPECT_FALSE(fdtd::planeWaveResponse(stack(6, "heavy"), materials(), thin));
}

TEST(StructureConvergence, TheRecordResolvesTheBandEdgesOfALongStackOrSaysThatItDoesNot)
{
    // Twelve cells of 30 mm air and 10 mm of a heavier gas: just below the stop band the stack has narrow
    // resonances that ring long after the pulse (their width falls with the number of cells). A spectrum is
    // only as fine as its record: a record that ends while they ring smooths them, and the reflection can
    // even exceed one.
    const std::vector<double> f{1800.0, 1825.0, 1850.0, 1875.0, 1900.0};
    const std::vector<AcousticLayer> layers = stackLayers(12, 12.0, 150.0);

    // With the duration set too short the result is kept as asked, and the shortfall is reported with a bound
    // on what the record misses that is not smaller than the actual error.
    fdtd::PlaneWaveOptions shortRun = options(f, 3000.0, 1.25e-3);
    shortRun.duration = 0.1;
    const auto truncated = fdtd::planeWaveResponse(stack(12, "heavier"), materials(), shortRun);
    ASSERT_TRUE(truncated) << truncated.message();
    const fdtd::PlaneWaveSpectrum& t = truncated.value();
    EXPECT_EQ(t.durationBasis, "as set");
    double worst = 0.0;
    for (size_t n = 0; n < f.size(); ++n) {
        const LayeredResponse e = layeredResponse(layers, kAir, kAir, f[n]);
        worst = std::max({worst, std::abs(t.reflectedPower[n] - e.reflectedPower), std::abs(t.transmittedPower[n] - e.transmittedPower)});
    }
    EXPECT_GT(worst, 0.05);
    EXPECT_GT(t.recordLengthChange, 0.01);
    EXPECT_GE(t.recordLengthChange, worst);
    EXPECT_TRUE(std::any_of(t.warnings.begin(), t.warnings.end(), [](const std::string& w) { return w.find("the record misses") == 0; }));

    // With the automatic duration the record is lengthened until it resolves them: the spectra follow the
    // transfer matrices within the cell's error, and no reflection exceeds one.
    const auto automatic = fdtd::planeWaveResponse(stack(12, "heavier"), materials(), options(f, 3000.0, 1.25e-3));
    ASSERT_TRUE(automatic) << automatic.message();
    const fdtd::PlaneWaveSpectrum& a = automatic.value();
    EXPECT_NE(a.durationBasis.find("doubled"), std::string::npos) << a.durationBasis;
    EXPECT_GT(a.duration, 0.1);
    EXPECT_LE(a.recordLengthChange, 0.01);
    for (size_t n = 0; n < f.size(); ++n) {
        const LayeredResponse e = layeredResponse(layers, kAir, kAir, f[n]);
        EXPECT_NEAR(a.transmittedPower[n], e.transmittedPower, 0.015) << f[n];
        EXPECT_NEAR(a.reflectedPower[n], e.reflectedPower, 0.015) << f[n];
        EXPECT_LT(a.reflectedPower[n], 1.0 + 1e-3) << f[n];
    }
    EXPECT_TRUE(std::none_of(a.warnings.begin(), a.warnings.end(), [](const std::string& w) { return w.find("the record misses") == 0; }));
    EXPECT_EQ(a.toJson()["recordLengthChange"], a.recordLengthChange);
}

TEST(StructureConvergence, TheTransmissionAnalysisReportsItsConvergenceAndAFailureToConverge)
{
    // The six-cell stack of the tests above through the analysis: its heavy gas is the library's rubber with its
    // density and speed overridden by the settings (a stated what-if: the library holds no heavy gas). A
    // cell-size refinement from 5 mm (two cells across the heavy layer) and a time-step refinement, each of
    // three levels. (A stack of water layers in air would do as well for the study, but its transmission of
    // 1e-9 to 1e-15 lies below the spectra's noise of about 1e-4: the changes would be noise, and so would
    // their order.)
    const auto project = Project::createNew("convergence");
    Assembly a;
    a.cell = layeredCell(0.03, 0.01, "mat-air", "mat-rubber");
    a.counts = {6, 1, 1};
    const auto structure = [&](json settings) {
        functional::FunctionalStructure s;
        s.id = "fs-stack";
        s.name = "Layered stack";
        s.domains = {"acoustic"};
        s.frequencyLow = 500.0;
        s.frequencyHigh = 3000.0;
        s.analysis.kind = coupling::kStructureTransmissionAnalysis;
        s.analysis.settings = std::move(settings);
        s.analysis.settings["structure"] = a.toJson();
        s.analysis.settings["materialOverrides"] = {{"mat-rubber", {{"density", 4.8}, {"soundSpeed", 200.0}}}};
        s.analysis.settings["frequenciesHz"] = {800.0, 1800.0, 2500.0, 2650.0};
        s.analysis.settings["maxFrequencyHz"] = 3000.0;
        s.analysis.settings["pointsPerWavelength"] = 8.0;
        s.analysis.settings["cellSize"] = 0.005;
        return s;
    };
    const auto analyze = [&](json settings) {
        return functional::analyzeDocument(structure(std::move(settings)), *project, functional::AnalysisRegistry::instance(),
                                           coupling::kFullWaveTransmissionModel, nullptr);
    };

    auto loose = analyze({{"convergence", {{"refine", "cellSize"}, {"levels", 3}, {"tolerance", 0.01}}}});
    ASSERT_TRUE(loose) << loose.message();
    const json& c = loose.value()["details"]["convergence"];
    ASSERT_TRUE(c.is_object());
    ASSERT_EQ(c["steps"].size(), 3u);
    EXPECT_NEAR(c["steps"][1].get<double>(), 0.0025, 1e-12);
    EXPECT_NEAR(c["steps"][2].get<double>(), 0.00125, 1e-12);
    EXPECT_EQ(c["quantities"].size(), 8u);  // T and R at four frequencies
    EXPECT_EQ(metric(loose.value(), "convergence.converged"), 1.0);
    EXPECT_LE(metric(loose.value(), "convergence.largestChange"), 0.01);
    EXPECT_NEAR(metric(loose.value(), "convergence.observedOrder"), 2.0, 0.5);  // second order in space
    // The reported spectra are those of the settings (the first level).
    EXPECT_NEAR(loose.value()["curves"][0]["y"][0].get<double>(), c["quantities"][0]["values"][0].get<double>(), 1e-15);

    // The same study held to a tolerance the coarse levels cannot meet: reported as not converged, with the
    // quantity and its change in a warning (section 11.7: a failed convergence is never silent).
    auto tight = analyze({{"convergence", {{"refine", "cellSize"}, {"levels", 3}, {"tolerance", 1e-3}}}});
    ASSERT_TRUE(tight) << tight.message();
    EXPECT_EQ(metric(tight.value(), "convergence.converged"), 0.0);
    bool warned = false;
    for (const json& w : tight.value()["warnings"])
        warned = warned || w.get<std::string>().find("the spectra are not converged") == 0;
    EXPECT_TRUE(warned);

    auto steps = analyze({{"convergence", {{"refine", "timeStep"}, {"levels", 3}, {"tolerance", 0.01}}}});
    ASSERT_TRUE(steps) << steps.message();
    const json& s = steps.value()["details"]["convergence"];
    EXPECT_NEAR(s["steps"][0].get<double>(), 0.9, 1e-12);
    EXPECT_NEAR(s["steps"][2].get<double>(), 0.225, 1e-12);
    EXPECT_EQ(s["stepUnit"], "fraction of the stability limit");
    EXPECT_NEAR(metric(steps.value(), "convergence.observedOrder"), 2.0, 0.5);  // second order in time

    for (const json& bad : {json{{"refine", "frequency"}}, json{{"levels", 1}}, json{{"levels", 6}}, json{{"tolerance", 0.0}}, json("yes")}) {
        auto refused = analyze({{"convergence", bad}});
        EXPECT_FALSE(refused) << bad.dump();
    }
}

TEST(ValidationFailures, InvalidBoundaryConditionsAreRefusedWithTheirReasonNotRepaired)
{
    // Section 11.7: a boundary the scheme cannot represent is refused before anything runs; nothing is
    // replaced by a nearby valid value.
    fdtd::GridSpec g;
    g.nx = 40;
    g.ny = 4;
    g.dx = 1e-3;
    g.dt = 0.5 * fdtd::stabilityLimit(g.dx, 343.0, 2);
    g.materials = {fdtd::CellMaterial{"air", 1.2, 343.0, 0.0, false, false}};
    ASSERT_TRUE(g.validate().ok()) << g.validate().message();
    for (double z : {0.0, -400.0, std::nan("")}) {
        fdtd::GridSpec bad = g;
        bad.boundary[fdtd::XMax] = fdtd::BoundaryKind::Impedance;
        bad.impedance[fdtd::XMax] = z;
        const Status s = bad.validate();
        ASSERT_FALSE(s.ok()) << z;
        EXPECT_NE(s.message().find("positive impedance"), std::string::npos);
    }
    for (int cells : {2, 300}) {
        fdtd::GridSpec bad = g;
        bad.pmlCells = cells;
        const Status s = bad.validate();
        ASSERT_FALSE(s.ok()) << cells;
        EXPECT_NE(s.message().find("absorbing layer"), std::string::npos);
    }
    fdtd::GridSpec unstable = g;
    unstable.dt = 1.1 * fdtd::stabilityLimit(g.dx, 343.0, 2);
    EXPECT_FALSE(unstable.validate().ok());
}
