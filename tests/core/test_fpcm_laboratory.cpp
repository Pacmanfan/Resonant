// Field-responsive materials in the Experimental Laboratory (Prompt 36 stage 10, REQ-CHAT-20261128-162,
// RES-FPCM-037..040): the three laboratory models against their closed forms; a material calibrated
// on one labelled synthetic run into a calibrated copy beside the original and validated on another;
// the characterization of what the mechanisms do not model (a loop, cycling, temperature, switching)
// against closed forms of the synthetic truth. No hardware and no physical measurement: every file is
// synthetic, so nothing here is experimentally validated, and the copy's status says so.
// REQ-CRASH-20261204-001: applying a calibration never reads a material through storage it has grown.
#include "LaboratoryFixture.h"

#include "coupling/FpcmLaboratory.h"
#include "coupling/FpcmMechanisms.h"
#include "coupling/FpcmOperations.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <cctype>
#include <cmath>
#include <map>
#include <numbers>
#include <sstream>
#include <string>
#if defined(__GLIBC__)
#include <malloc.h>
#endif

using namespace laboratory_test;
using namespace resonant::coupling;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kEps0 = 8.8541878128e-12;

std::vector<double> range(double from, double to, double step)
{
    std::vector<double> v;
    for (double x = from; x <= to + 1e-9 * std::abs(step); x += step)
        v.push_back(x);
    return v;
}

// While it lives, glibc fills every heap block freed outside its small per-thread cache with a pattern,
// so a read through a pointer into freed storage sees garbage every time instead of only when the block
// happens to have been reused. The sanitizer runtimes ignore the setting: they report such a read anyway.
class PerturbedHeap {
public:
    PerturbedHeap() { set(0xa5); }
    ~PerturbedHeap() { set(0); }
    PerturbedHeap(const PerturbedHeap&) = delete;
    PerturbedHeap& operator=(const PerturbedHeap&) = delete;

private:
    static void set([[maybe_unused]] int byte)
    {
#if defined(__GLIBC__) && defined(M_PERTURB)
        mallopt(M_PERTURB, byte);
#endif
    }
};

}  // namespace

TEST(FpcmLaboratory, TheModelsPredictTheMechanismsClosedForms)
{
    Fixture f("epewl-1.resonant", "fpcm");
    const Project& p = f.session.project();
    int found = 0;
    for (const auto& m : laboratoryModels())
        found += isFpcmLabModel(m.id) ? 1 : 0;
    EXPECT_EQ(found, 3);
    const auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    // The actuator states its own d31 (with its uncertainty): the laboratory's parameter starts from it.
    const json strain{{"material", "pzt5a-actuator"}, {"thickness", 0.5e-3}, {"output", "strain"}};
    auto params = laboratoryModelParameters(kFpcmStrainModel, strain, p);
    ASSERT_TRUE(params) << params.message();
    ASSERT_EQ(params.value().size(), 1u);
    EXPECT_EQ(params.value()[0].id, "material:pzt5a-actuator.d31");
    EXPECT_DOUBLE_EQ(params.value()[0].value, -1.71e-10);
    // S1 = d31 V / t, S3 = d33 V / t, T = -d31 (V / t) / (s11 + s12).
    const std::vector<double> volts{-100.0, 0.0, 50.0, 150.0};
    auto s1 = predictLaboratoryModel(kFpcmStrainModel, strain, {{"material:pzt5a-actuator.d31", -2e-10}}, volts, p, nullptr);
    ASSERT_TRUE(s1) << s1.message();
    EXPECT_EQ(s1.value().axisQuantity, "voltage");
    for (size_t i = 0; i < volts.size(); ++i)
        EXPECT_NEAR(s1.value().values[i].real(), -2e-10 * volts[i] / 0.5e-3, 1e-18);
    json s3 = strain;
    s3["output"] = "thickness-strain";
    auto t3 = predictLaboratoryModel(kFpcmStrainModel, s3, {}, volts, p, nullptr);
    ASSERT_TRUE(t3) << t3.message();
    EXPECT_NEAR(t3.value().values[3].real(), red.d33 * 150.0 / 0.5e-3, 1e-15);
    json prestress = strain;
    prestress["output"] = "prestress";
    auto tp = predictLaboratoryModel(kFpcmStrainModel, prestress, {}, volts, p, nullptr);
    ASSERT_TRUE(tp) << tp.message();
    const double s11 = 1.0 / red.youngsModulus, s12 = -red.poissonRatio * s11;
    EXPECT_NEAR(tp.value().values[3].real(), 1.71e-10 * (150.0 / 0.5e-3) / (s11 + s12), 1.0);
    // The shunted layer: open, |Y| = Y^E / (1 - k31^2); a resistance at x = omega R C^T = 1 / sqrt(1 - k31^2)
    // gives the largest loss factor k31^2 / (2 sqrt(1 - k31^2)).
    const double area = 1e-4, t = 0.5e-3, k2 = red.k31Squared, CT = red.eps33T * kEps0 * area / t;
    const json open{{"material", "pzt5a-patch"}, {"thickness", t}, {"area", area}, {"shunt", "open"}, {"strainAmplitude", 1e-4}};
    auto so = predictLaboratoryModel(kFpcmShuntModel, open, {}, {1000.0}, p, nullptr);
    ASSERT_TRUE(so) << so.message();
    EXPECT_NEAR(so.value().values[0].real() / (red.youngsModulus / (1.0 - k2) * 1e-4), 1.0, 1e-12);
    const double f0 = 5000.0, R = 1.0 / (2.0 * kPi * f0 * CT * std::sqrt(1.0 - k2));
    const json lossy{{"material", "pzt5a-patch"}, {"thickness", t}, {"area", area}, {"shunt", {{"kind", "resistance"}, {"resistance", R}}}, {"output", "loss-factor"}};
    auto eta = predictLaboratoryModel(kFpcmShuntModel, lossy, {}, {0.5 * f0, f0, 2.0 * f0}, p, nullptr);
    ASSERT_TRUE(eta) << eta.message();
    EXPECT_NEAR(eta.value().values[1].real(), k2 / (2.0 * std::sqrt(1.0 - k2)), 1e-9);
    EXPECT_LT(eta.value().values[0].real(), eta.value().values[1].real());
    EXPECT_LT(eta.value().values[2].real(), eta.value().values[1].real());
    auto shuntParams = laboratoryModelParameters(kFpcmShuntModel, open, p);
    ASSERT_TRUE(shuntParams);
    EXPECT_EQ(shuntParams.value().size(), 3u);
    // Switching: V(t) = V2 + (V1 - V2) exp(-(t - t0) / tau) with the material's first-order tau (0.1 ms).
    const json step{{"material", "pzt5a-actuator"}, {"from", 0.0}, {"to", 100.0}, {"stepTime", 1e-4}};
    auto sw = predictLaboratoryModel(kFpcmSwitchingModel, step, {}, {0.0, 2e-4, 6e-4}, p, nullptr);
    ASSERT_TRUE(sw) << sw.message();
    EXPECT_DOUBLE_EQ(sw.value().values[0].real(), 0.0);
    EXPECT_NEAR(sw.value().values[1].real(), 100.0 * (1.0 - std::exp(-1.0)), 1e-9);
    EXPECT_NEAR(sw.value().values[2].real(), 100.0 * (1.0 - std::exp(-5.0)), 1e-9);
    // Only the material's constants are parameters: a shunt state's stiffness, another material or the
    // wrong mechanism is refused.
    EXPECT_FALSE(predictLaboratoryModel(kFpcmShuntModel, open, {{"material:pzt5a-patch.stiffness", 1e9}}, {1000.0}, p, nullptr));
    EXPECT_FALSE(predictLaboratoryModel(kFpcmStrainModel, strain, {{"material:pzt5a-patch.d31", -2e-10}}, volts, p, nullptr));
    EXPECT_FALSE(predictLaboratoryModel(kFpcmStrainModel, {{"material", "pzt5a-patch"}, {"thickness", t}}, {}, volts, p, nullptr));
    EXPECT_FALSE(predictLaboratoryModel(kFpcmSwitchingModel, {{"material", "pzt5a-patch"}, {"to", 1.0}}, {}, {0.0}, p, nullptr));  // instantaneous law
}

TEST(FpcmLaboratory, AMaterialIsCalibratedIntoACopyAndValidatedOnHeldOutSyntheticData)
{
    Fixture f("epewl-1.resonant", "fpcm");
    const std::string revisionBefore = fpcm::workspaceOf(f.session.project()).value().material("pzt5a-actuator")->revision();
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), {{"id", "st-d31"},
                                                     {"name", "d31 of the actuator layer"},
                                                     {"objective", "estimate the actuator layer's d31 from its free strain over voltage"},
                                                     {"domain", "mechanical"},
                                                     {"models", {{{"kind", "field-responsive-material"}, {"id", "pzt5a-actuator"}}}}}));
    // Two synthetic runs of a "built" layer whose d31 is 10 % larger in magnitude than the material states.
    const json cfg{{"material", "pzt5a-actuator"}, {"thickness", 0.5e-3}, {"output", "strain"}};
    std::vector<std::string> ids;
    for (int run : {1, 2}) {
        auto file = evaluateFpcm({{"operation", "synthetic"},
                                  {"spec", {{"model", kFpcmStrainModel}, {"configuration", cfg}, {"axis", range(-100.0, 150.0, 10.0)},
                                            {"truth", {{"material:pzt5a-actuator.d31", -1.881e-10}}}, {"noise", 0.01}, {"seed", 40 + run},
                                            {"fileName", "d31-run" + std::to_string(run) + ".csv"}}}},
                                 &f.session.project());
        ASSERT_TRUE(file) << file.message();
        EXPECT_EQ(file.value()["result"]["label"], "synthetic");
        auto imported = f.s.laboratory.importDataset(f.local(), {{"content", file.value()["result"]["content"]},
                                                                 {"fileName", file.value()["result"]["fileName"]},
                                                                 {"provenance", "synthetic"},
                                                                 {"study", "st-d31"},
                                                                 {"role", run == 1 ? "calibration" : "validation"}});
        ASSERT_TRUE(imported) << imported.error().message;
        ids.push_back(Fixture::datasetOf(imported.value().result, "strain"));
    }
    // The prediction against run 1, then the calibration recovers the built d31.
    auto cmp = f.s.laboratory.compare(f.local(), {{"study", "st-d31"}, {"kind", "sweep"}, {"measured", ids[0]},
                                                  {"predicted", {{"model", kFpcmStrainModel}, {"configuration", cfg}}}});
    ASSERT_TRUE(cmp) << cmp.error().message;
    EXPECT_NE(cmp.value().result["verdict"], "consistent within the combined uncertainty") << cmp.value().result.dump().substr(0, 600);
    const json cal = f.calibrate({{"id", "cal-d31"}, {"study", "st-d31"}, {"model", kFpcmStrainModel}, {"configuration", cfg},
                                  {"parameters", {{{"id", "material:pzt5a-actuator.d31"}}}}, {"datasets", {ids[0]}}, {"observable", "value"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 1200);
    const json* d31 = parameter(cal, "material:pzt5a-actuator.d31");
    ASSERT_NE(d31, nullptr);
    EXPECT_NEAR((*d31)["estimate"].get<double>(), -1.881e-10, 0.01 * 1.881e-10) << d31->dump();
    bool notedSynthetic = false;
    for (const json& n : cal["notes"])
        notedSynthetic = notedSynthetic || n.get<std::string>().find("synthetic") != std::string::npos;
    EXPECT_TRUE(notedSynthetic);
    // Validation on the calibration's own data is refused; on the held-out run it passes.
    EXPECT_FALSE(f.s.laboratory.validate(f.local(), "cal-d31", {ids[0]}, "val-same"));
    auto val = f.s.laboratory.validate(f.local(), "cal-d31", {ids[1]}, "val-d31");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_EQ(val.value().result["status"], "validated within uncertainty") << val.value().result.dump().substr(0, 800);
    // Applied: a calibrated copy beside the original, its status "calibrated" because the data are synthetic.
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-d31", json::object());
    ASSERT_TRUE(applied) << applied.error().message;
    const json& a = applied.value().result;
    ASSERT_EQ(a["kind"], "fpcm-material-revision") << a.dump().substr(0, 600);
    const std::string copy = a["materialCopies"]["pzt5a-actuator"]["id"];
    EXPECT_EQ(a.at("from").value("pzt5a-actuator", std::string()), revisionBefore);  // the original's revision it was made from
    auto after = fpcm::workspaceOf(f.session.project());
    ASSERT_TRUE(after);
    EXPECT_EQ(after.value().material("pzt5a-actuator")->revision(), revisionBefore);  // the original is unchanged
    const fpcm::FieldResponsiveMaterial* calibrated = after.value().material(copy);
    ASSERT_NE(calibrated, nullptr);
    EXPECT_EQ(calibrated->parameters.at("d31").provenance, "fitted");
    EXPECT_NEAR(calibrated->parameters.at("d31").value, (*d31)["estimate"].get<double>(), 1e-20);
    EXPECT_TRUE(calibrated->parameters.at("d31").uncertainty.has_value());
    EXPECT_EQ(calibrated->calibration.calibration, "cal-d31");
    EXPECT_EQ(calibrated->calibration.status, "calibrated");
    EXPECT_EQ(calibrated->calibration.producedRevision, calibrated->revision());
    EXPECT_NE(calibrated->note.find("synthetic"), std::string::npos) << calibrated->note;
    // The copy's own prediction is the built layer's within the estimate.
    auto mine = evaluateMechanism(*calibrated, {{{"voltage", 100.0}}, 0.5e-3, 0.0, 0.0, std::nullopt});
    ASSERT_TRUE(mine);
    EXPECT_NEAR(mine.value().property("mechanical.strain")->values[0], -1.881e-10 * 100.0 / 0.5e-3, 0.01 * 1.881e-10 * 100.0 / 0.5e-3);
    // The studio cannot write a calibration status by hand.
    json edited = calibrated->toJson();
    edited["calibration"]["status"] = "validated";
    EXPECT_FALSE(editFpcm(after.value(), {{"operation", "setMaterial"}, {"item", edited}}));
    json renamed = after.value().material("pzt5a-actuator")->toJson();
    renamed["name"] = "renamed";
    EXPECT_TRUE(editFpcm(after.value(), {{"operation", "setMaterial"}, {"item", renamed}}));
    // Undo removes the copy; nothing changed the measured data.
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(fpcm::workspaceOf(f.session.project()).value().material(copy), nullptr);
}

// REQ-CRASH-20261204-001: applying a calibration appends each calibrated copy to the workspace's materials,
// which reallocates them. The original's revision (the result's "from") was read through a pointer into the
// storage that append had just freed, so the core suite crashed (signal 11) inside the case above only when
// that block had already been reused. Here the freed block is always overwritten - more materials than the
// per-thread cache holds, and a perturbed heap - so such a read fails every time; the sanitizer builds
// report it as a heap use after free.
TEST(FpcmLaboratory, ApplyingACalibrationNeverReadsAMaterialThroughStorageItGrew)
{
    auto loaded = loadProjectFile(fs::path(RESONANT_SOURCE_DIR) / "examples" / "fpcm" / "epewl-1.resonant");
    ASSERT_TRUE(loaded) << loaded.message();
    Project& p = *loaded.value().project;
    fpcm::Workspace w = fpcm::workspaceOf(p).value();
    ASSERT_NE(w.material("pzt5a-actuator"), nullptr);
    ASSERT_NE(w.material("pzt5a-patch"), nullptr);
    const fpcm::FieldResponsiveMaterial spare = *w.material("pzt5a-patch");
    for (int k = 1; k <= 6; ++k) {
        fpcm::FieldResponsiveMaterial extra = spare;
        extra.id = "pzt5a-patch-spare-" + std::to_string(k);
        w.materials.push_back(extra);
    }
    fpcm::storeWorkspace(p, w);
    std::map<std::string, std::string> before;
    const fpcm::Workspace stored = fpcm::workspaceOf(p).value();  // named: a range-for over a temporary's member dangles
    for (const auto& m : stored.materials)
        before[m.id] = m.revision();
    ASSERT_EQ(before.size(), 8u);
    // A kept calibration that estimated two materials: a copy of each is appended.
    const json estimates = json::array({json{{"id", "material:pzt5a-actuator.d31"}, {"estimate", -1.9e-10}, {"standardError", 2e-12}},
                                        json{{"id", "material:pzt5a-patch.d31"}, {"estimate", -1.8e-10}, {"standardError", 2e-12}}});
    const json cal{{"id", "cal-heap"}, {"model", kFpcmStrainModel}, {"datasets", json::array({"run-1"})}, {"result", {{"parameters", estimates}}}};
    Result<json> applied = Result<json>::failure("not run");
    {
        PerturbedHeap perturbed;
        applied = calibratedFpcmRevision(p, cal, {}, [](const std::string&) { return true; }, "cal-heap", "2026-12-04");
    }
    ASSERT_TRUE(applied) << applied.message();
    const json& r = applied.value();
    // "from" is each original's revision before the copies were added; the originals are unchanged.
    for (const std::string id : {"pzt5a-actuator", "pzt5a-patch"}) {
        EXPECT_EQ(r.at("from").value(id, std::string()), before.at(id)) << id;
        EXPECT_EQ(r.at("materialCopies").at(id).value("id", std::string()), id + "-cal-heap");
    }
    auto revised = fpcm::Workspace::fromJson(r.at("workspace"));
    ASSERT_TRUE(revised) << revised.message();
    EXPECT_EQ(revised.value().materials.size(), before.size() + 2);
    for (const auto& [id, revision] : before) {
        const fpcm::FieldResponsiveMaterial* m = revised.value().material(id);
        ASSERT_NE(m, nullptr) << id;
        EXPECT_EQ(m->revision(), revision) << id;
    }
    const fpcm::FieldResponsiveMaterial* copy = revised.value().material("pzt5a-actuator-cal-heap");
    ASSERT_NE(copy, nullptr);
    EXPECT_DOUBLE_EQ(copy->parameters.at("d31").value, -1.9e-10);
    EXPECT_EQ(copy->calibration.status, "calibrated");
    EXPECT_NE(copy->provenance.find(before.at("pzt5a-actuator")), std::string::npos) << copy->provenance;
}

TEST(FpcmLaboratory, CharacterizationReportsWhatTheMechanismsDoNotModel)
{
    Fixture f("epewl-1.resonant", "fpcm");
    const fpcm::Workspace w = fpcm::workspaceOf(f.session.project()).value();
    auto readColumns = [](const std::string& csv, int a, int b, std::vector<double>& x, std::vector<double>& y) {
        std::istringstream in(csv);
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#' || !(std::isdigit(static_cast<unsigned char>(line[0])) || line[0] == '-'))
                continue;
            std::vector<double> v;
            std::istringstream row(line);
            std::string cell;
            while (std::getline(row, cell, ','))
                v.push_back(std::stod(cell));
            x.push_back(v[size_t(a)]);
            y.push_back(v[size_t(b)]);
        }
    };
    // A loop: a phase lag phi draws an ellipse whose area is pi sin(phi) / 4 of its bounding box and whose
    // least-squares slope is cos(phi) of the response's.
    for (double lag : {0.0, 0.2}) {
        auto loop = fpcmSyntheticMeasurement(w, {{"kind", "hysteresis"}, {"material", "pzt5a-actuator"}, {"thickness", 0.5e-3}, {"amplitude", 100.0},
                                                 {"phaseLag", lag}, {"points", 400}, {"noise", 0.0}});
        ASSERT_TRUE(loop) << loop.message();
        std::vector<double> V, S;
        readColumns(loop.value()["content"].get<std::string>(), 1, 2, V, S);
        auto c = characterizeFpcm(w, {{"kind", "hysteresis"}, {"material", "pzt5a-actuator"}, {"thickness", 0.5e-3}, {"voltage", V}, {"strain", S}});
        ASSERT_TRUE(c) << c.message();
        const json& r = c.value()["result"];
        EXPECT_NEAR(r["relativeLoopArea"].get<double>(), kPi * std::sin(lag) / 4.0, 1e-3);
        EXPECT_NEAR(r["slopeRatio"].get<double>(), std::cos(lag), 1e-3);
        EXPECT_EQ(c.value()["finding"].get<std::string>().find("consistent") != std::string::npos, lag == 0.0) << c.value()["finding"];
    }
    // Cycling: a drift of 1e-3 per cycle against the model's none; the actuator states no cycle limit.
    auto cycling = fpcmSyntheticMeasurement(w, {{"kind", "cycling"}, {"material", "pzt5a-actuator"}, {"cycles", 50}, {"amplitude", 3e-5},
                                                {"driftPerCycle", -1e-3}, {"noise", 0.0}});
    ASSERT_TRUE(cycling) << cycling.message();
    std::vector<double> n, amp;
    readColumns(cycling.value()["content"].get<std::string>(), 0, 1, n, amp);
    ASSERT_EQ(n.size(), 50u);
    auto cy = characterizeFpcm(w, {{"kind", "cycling"}, {"material", "pzt5a-actuator"}, {"cycle", n}, {"amplitude", amp}});
    ASSERT_TRUE(cy) << cy.message();
    EXPECT_NEAR(cy.value()["result"]["relativeDriftPerCycle"].get<double>(), -1e-3, 1e-6);
    EXPECT_EQ(cy.value()["result"]["cyclesEnvelope"], "physically unsupported");
    // Temperature: a coefficient of -2e-3 / K recovered; no temperature range is stated, so each is unsupported.
    auto hot = fpcmSyntheticMeasurement(w, {{"kind", "temperature"}, {"material", "pzt5a-actuator"}, {"temperatures", {253.15, 293.15, 333.15, 373.15}},
                                            {"value", 3e-5}, {"coefficient", -2e-3}, {"reference", 293.15}, {"noise", 0.0}});
    ASSERT_TRUE(hot) << hot.message();
    std::vector<double> T, v;
    readColumns(hot.value()["content"].get<std::string>(), 0, 1, T, v);
    auto th = characterizeFpcm(w, {{"kind", "temperature"}, {"material", "pzt5a-actuator"}, {"temperature", T}, {"value", v}, {"reference", 293.15}});
    ASSERT_TRUE(th) << th.message();
    EXPECT_NEAR(th.value()["result"]["coefficient"].get<double>(), -2e-3, 1e-9);
    EXPECT_NEAR(th.value()["result"]["points"][3]["modelError"].get<double>(), 1.0 / (1.0 - 2e-3 * 80.0) - 1.0, 1e-9);
    EXPECT_EQ(th.value()["result"]["points"][0]["envelope"], "physically unsupported");
    // Switching: the step through the first-order law; 10-90 % rise in tau ln 9, the fitted tau the law's.
    std::vector<double> times;
    for (int i = 0; i <= 200; ++i)
        times.push_back(i * 5e-6);
    auto sw = fpcmSyntheticMeasurement(w, {{"model", kFpcmSwitchingModel}, {"configuration", {{"material", "pzt5a-actuator"}, {"from", 0.0}, {"to", 100.0}}},
                                           {"axis", times}, {"noise", 0.0}});
    ASSERT_TRUE(sw) << sw.message();
    std::vector<double> t, volts;
    readColumns(sw.value()["content"].get<std::string>(), 0, 1, t, volts);
    auto c = characterizeFpcm(w, {{"kind", "switching"}, {"material", "pzt5a-actuator"}, {"time", t}, {"voltage", volts}, {"from", 0.0}, {"to", 100.0}});
    ASSERT_TRUE(c) << c.message();
    EXPECT_NEAR(c.value()["result"]["tauRatio"].get<double>(), 1.0, 1e-6);
    EXPECT_NEAR(c.value()["result"]["riseTime"].get<double>(), 1e-4 * std::log(9.0), 2e-6);
    // Every synthetic file says what it is.
    EXPECT_NE(sw.value()["content"].get<std::string>().find("# provenance: synthetic"), std::string::npos);
    EXPECT_NE(sw.value()["content"].get<std::string>().find("not a physical measurement"), std::string::npos);
    EXPECT_FALSE(characterizeFpcm(w, {{"kind", "creep"}, {"material", "pzt5a-actuator"}}));
}
