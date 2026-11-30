// The Electric Bell in the experimental laboratory (Prompt 30, Part IX; REQ-CHAT-20261128-072;
// RES-BELL-032, -033): the bell's predictions as a laboratory model; imported measurements
// (synthetic, labelled so) compared with the simulation with their residuals; a parameter
// calibrated with its identifiability, validated on independent data only, and applied only as a
// new system and revision of the project - the measured file and the original system unchanged.
#include "LaboratoryFixture.h"

#include "coupling/ElectricBellLaboratory.h"
#include "coupling/ElectricBellResponse.h"
#include "coupling/ElectricBellWorkspace.h"
#include "coupling/LaboratoryModels.h"
#include "project/Project.h"

#include <fstream>
#include <sstream>

using namespace laboratory_test;
using namespace resonant::coupling;

namespace {

json configuration(const char* output = "voltage")
{
    return {{"system", "electric-bell-reference"}, {"output", output}};
}

json study()
{
    return {{"id", "st-bell"},
            {"name", "The electric bell's terminal voltage over frequency"},
            {"objective", "Identify the cantilever's modal damping from the voltage near resonance"},
            {"hypothesis", "The reduced-order chain describes the voltage between 200 and 250 Hz"},
            {"domain", "electrical"},
            {"specimen", "the reference electric bell (synthetic data)"},
            {"status", "planned"},
            {"models", json::array()},
            {"conditions", {{"model", {{"id", kBellLabModel}, {"configuration", configuration()}}}}},
            {"datasets", json::array()},
            {"notes", json::array()}};
}

std::string contents(const fs::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

}  // namespace

// The model is the chain's own harmonic solution; its outputs are consistent with each other.
TEST(BellLaboratory, TheModelIsTheChainsHarmonicSolution)
{
    const LabModel* model = findLaboratoryModel(kBellLabModel);
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(model->axis, "frequency (Hz)");
    EXPECT_GE(model->parameters.size(), 4u);
    auto project = Project::createNew("bell");
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const std::vector<double> f{0.95 * s.source.frequency, s.source.frequency, 1.05 * s.source.frequency};
    const json inline_{{"inline", s.toJson()}};
    auto predict = [&](const char* output, const std::map<std::string, double>& p = {}) {
        json c = inline_;
        c["output"] = output;
        auto r = predictLaboratoryModel(kBellLabModel, c, p, f, *project, nullptr);
        EXPECT_TRUE(r.ok()) << r.message();
        return r.ok() ? r.value() : Prediction{};
    };
    const Prediction v = predict("voltage"), i = predict("current"), w = predict("power");
    ASSERT_EQ(v.values.size(), 3u);
    for (size_t k = 0; k < f.size(); ++k) {
        auto h = solveBellHarmonic(s, f[k]);
        ASSERT_TRUE(h.ok());
        EXPECT_DOUBLE_EQ(v.values[k].real(), std::abs(h.value().voltage));
        EXPECT_NEAR(i.values[k].real(), v.values[k].real() / s.circuit.resistance, 1e-9 * i.values[k].real());
        EXPECT_NEAR(w.values[k].real(), 0.5 * std::pow(v.values[k].real(), 2) / s.circuit.resistance, 1e-9 * w.values[k].real());
    }
    EXPECT_EQ(v.axisQuantity, "frequency");
    EXPECT_EQ(v.quantity.quantity, experiments::Quantity::Voltage);
    // More damping, less voltage at resonance.
    const double damping = s.resonator.dampingRatio;
    EXPECT_LT(predict("voltage", {{"resonator.dampingRatio", 2.0 * damping}}).values[1].real(), v.values[1].real());
    // What it cannot do is refused with the reason.
    json bad = inline_;
    bad["output"] = "temperature";
    EXPECT_FALSE(predictLaboratoryModel(kBellLabModel, bad, {}, f, *project, nullptr).ok());
    EXPECT_FALSE(predictLaboratoryModel(kBellLabModel, inline_, {{"source.frequency", 100.0}}, f, *project, nullptr).ok());  // not a parameter a measurement informs
    json spatial = inline_;
    spatial["fidelity"] = "spatially resolved";
    EXPECT_FALSE(predictLaboratoryModel(kBellLabModel, spatial, {}, f, *project, nullptr).ok());
}

TEST(BellLaboratory, SyntheticMeasurementsAreComparedCalibratedValidatedAndApplied)
{
    Fixture f("electric-bell.resonant", "conversion");
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), study()));
    const std::string before = contents(f.dir / "data" / "bell-voltage-run1.csv");
    const std::string run1 = Fixture::datasetOf(f.import("data/bell-voltage-run1.csv", "st-bell", "calibration"), "voltage");
    const std::string run2 = Fixture::datasetOf(f.import("data/bell-voltage-run2.csv", "st-bell", "validation"), "voltage");
    ASSERT_FALSE(run1.empty());
    ASSERT_FALSE(run2.empty());

    // The nominal model against the measurement: the residuals, and the verdict.
    auto nominal = f.s.laboratory.compare(f.local(), {{"id", "cmp-bell-nominal"}, {"study", "st-bell"}, {"kind", "sweep"}, {"measured", run1},
                                                      {"predicted", {{"model", kBellLabModel}, {"configuration", configuration()}}}});
    ASSERT_TRUE(nominal) << nominal.error().message;
    const json& n = nominal.value().result;
    EXPECT_EQ(n["result"]["axis"]["quantity"], "frequency") << n.dump().substr(0, 800);
    EXPECT_NE(n["verdict"].get<std::string>().find("inconsistent"), std::string::npos) << n.dump().substr(0, 800);
    EXPECT_NE(n["notes"].dump().find("synthetic"), std::string::npos);

    // The damping calibrated from the first run: the generator's value recovered, identified.
    const json cal = f.calibrate({{"id", "cal-bell"}, {"study", "st-bell"}, {"model", kBellLabModel}, {"configuration", configuration()},
                                  {"parameters", {{{"id", "resonator.dampingRatio"}}}}, {"datasets", {run1}}, {"observable", "value"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 800);
    const json* zeta = parameter(cal, "resonator.dampingRatio");
    ASSERT_NE(zeta, nullptr);
    EXPECT_LE(std::abs((*zeta)["estimate"].get<double>() - 0.013), 3.0 * (*zeta)["standardError"].get<double>()) << zeta->dump();
    EXPECT_EQ((*zeta)["identifiability"], "identified");
    EXPECT_NE(cal["notes"].dump().find("synthetic"), std::string::npos);

    // The wrong parameters: the two layer moduli move the resonance together, so the data determine a
    // combination of them, not each one - and they cannot explain the measured peak, which the fit says.
    const json both = f.calibrate({{"id", "cal-bell-moduli"}, {"study", "st-bell"}, {"model", kBellLabModel}, {"configuration", configuration()},
                                   {"parameters", {{{"id", "resonator.layers.0.youngsModulus"}}, {{"id", "resonator.layers.1.youngsModulus"}}}},
                                   {"datasets", {run1}}, {"observable", "value"}});
    const std::string notes = both["notes"].dump();
    EXPECT_NE(notes.find("are correlated"), std::string::npos) << notes;
    EXPECT_NE(notes.find("a combination of them"), std::string::npos) << notes;
    EXPECT_NE(notes.find("does not explain the data"), std::string::npos) << notes;

    // Validation on independent data only.
    auto same = f.s.laboratory.validate(f.local(), "cal-bell", {run1}, "val-bell-same");
    ASSERT_FALSE(same);
    EXPECT_NE(same.error().message.find("not independent"), std::string::npos);
    auto val = f.s.laboratory.validate(f.local(), "cal-bell", {run2}, "val-bell");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_EQ(val.value().result["status"], "validated within uncertainty") << val.value().result.dump().substr(0, 800);

    // Applied only as a new system and revision; the original system and the measured file unchanged.
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-bell", json::object());
    ASSERT_TRUE(applied) << applied.error().message;
    const std::string created = applied.value().result["system"].get<std::string>();
    auto w = bellWorkspaceOf(f.session.project());
    ASSERT_TRUE(w.ok());
    const ElectricBellSystem* original = w.value().find("electric-bell-reference");
    const ElectricBellSystem* calibrated = w.value().find(created);
    ASSERT_NE(original, nullptr);
    ASSERT_NE(calibrated, nullptr);
    EXPECT_EQ(original->resonator.dampingRatio, ElectricBellSystem::reference().resonator.dampingRatio);
    EXPECT_DOUBLE_EQ(calibrated->resonator.dampingRatio, (*zeta)["estimate"].get<double>());
    const BellRevision* revision = w.value().revision(applied.value().result["revision"].get<std::string>());
    ASSERT_NE(revision, nullptr);
    EXPECT_NE(revision->provenance.find("cal-bell"), std::string::npos);
    EXPECT_EQ(contents(f.dir / "data" / "bell-voltage-run1.csv"), before);
    // Undoable like every change.
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(bellWorkspaceOf(f.session.project()).value().find(created), nullptr);
}
