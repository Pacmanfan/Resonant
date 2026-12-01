// The energy harvester in the experimental laboratory (Prompt 33 stage 7, REQ-CHAT-20261128-120; RES-REH-039..042): the
// device's predictions as a laboratory model; imported measurements (synthetic, labelled so) with their acquisition
// records, compared with the simulation with their residuals; parameters calibrated with their identifiability,
// validated on independent data only, applied only as a new device and revision; and the device's status against
// experiment, which synthetic data never turns into "validated against experiment".
#include "LaboratoryFixture.h"

#include "coupling/EnergyHarvesterResponse.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "coupling/HarvesterLaboratory.h"
#include "coupling/LaboratoryModels.h"
#include "experiments/ExperimentProject.h"
#include "project/Project.h"

#include <fstream>
#include <sstream>

using namespace laboratory_test;
using namespace resonant::coupling;

namespace {

json configuration(const char* output = "voltage")
{
    return {{"device", "reh-1"}, {"output", output}};
}

json study()
{
    return {{"id", "st-harvester"},
            {"name", "REH-1's load voltage over frequency"},
            {"objective", "Identify the cantilever's modal damping and the transducer's d31 from the voltage across the two coupled resonances"},
            {"hypothesis", "The reduced-order coupled device describes the voltage between 195 and 255 Hz"},
            {"domain", "electrical"},
            {"specimen", "REH-1 (synthetic data)"},
            {"status", "planned"},
            {"models", json::array()},
            {"conditions", {{"model", {{"id", kHarvesterLabModel}, {"configuration", configuration()}}}}},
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

// The model is the device's coupled harmonic solution; its outputs are consistent with each other and with a separate
// code path (the load sweep's optimum is the terminals' impedance).
TEST(HarvesterLaboratory, TheModelIsTheDevicesCoupledSolution)
{
    const LabModel* model = findLaboratoryModel(kHarvesterLabModel);
    ASSERT_NE(model, nullptr);
    EXPECT_EQ(model->axis, "frequency (Hz)");
    EXPECT_EQ(model->parameters.size(), 6u);  // REH-1 has a Helmholtz cavity and two layers
    auto project = Project::createNew("harvester");
    const HarvesterDevice d = HarvesterDevice::reference();
    const std::vector<double> f{205.0, 212.0, 240.0};
    const json inline_{{"inline", d.toJson()}};
    auto predict = [&](const char* output, const std::map<std::string, double>& p = {}, json extra = json::object()) {
        json c = inline_;
        c["output"] = output;
        for (auto& [k, v] : extra.items())
            c[k] = v;
        auto r = predictLaboratoryModel(kHarvesterLabModel, c, p, f, *project, nullptr);
        EXPECT_TRUE(r.ok()) << output << ": " << r.message();
        return r.ok() ? r.value() : Prediction{};
    };
    const Prediction v = predict("voltage"), i = predict("current"), w = predict("power"), x = predict("displacement"), a = predict("acceleration");
    const Prediction pc = predict("cavity-pressure"), pi = predict("incident-pressure"), z = predict("impedance");
    ASSERT_EQ(v.values.size(), 3u);
    for (size_t k = 0; k < f.size(); ++k) {
        auto h = solveHarvesterHarmonic(d, f[k]);
        ASSERT_TRUE(h.ok());
        const auto& c = h.value().resonators.front();
        EXPECT_DOUBLE_EQ(v.values[k].real(), std::abs(c.voltage));
        EXPECT_NEAR(i.values[k].real(), v.values[k].real() / d.system.circuit.resistance, 1e-9 * i.values[k].real());
        EXPECT_NEAR(w.values[k].real(), 0.5 * std::pow(v.values[k].real(), 2) / d.system.circuit.resistance, 1e-9 * w.values[k].real());
        const double omega = 2.0 * 3.14159265358979323846 * f[k];
        EXPECT_NEAR(a.values[k].real(), omega * omega * x.values[k].real(), 1e-12 * a.values[k].real());
        EXPECT_DOUBLE_EQ(pc.values[k].real(), std::abs(h.value().cavityPressure));
        EXPECT_NEAR(pi.values[k].real(), d.system.source.amplitude, 1e-12);
        // A resistor of the terminals' impedance draws the most power (a resistive load on a complex source): the load
        // sweep, a separate solution, finds it.
        std::vector<double> loads;
        for (int n = 0; n <= 60; ++n)
            loads.push_back(3e3 * std::pow(100.0, n / 60.0));
        auto sweep = harvesterLoadSweep(d, f[k], loads);
        ASSERT_TRUE(sweep.ok()) << sweep.message();
        EXPECT_NEAR(z.values[k].real(), sweep.value().optimalResistance, 0.01 * z.values[k].real()) << f[k];
    }
    EXPECT_EQ(v.quantity.quantity, experiments::Quantity::Voltage);
    EXPECT_EQ(z.quantity.quantity, experiments::Quantity::Impedance);
    // More damping, less voltage at the coupled resonance; the setup's load is a change, not a parameter.
    EXPECT_LT(predict("voltage", {{"resonator.dampingRatio", 0.02}}).values[1].real(), v.values[1].real());
    EXPECT_NE(predict("voltage", {}, {{"changes", {{"circuit.resistance", 9e3}}}}).values[1].real(), v.values[1].real());
    // What it cannot do is refused with the reason.
    json bad = inline_;
    bad["output"] = "temperature";
    auto t = predictLaboratoryModel(kHarvesterLabModel, bad, {}, f, *project, nullptr);
    ASSERT_FALSE(t.ok());
    EXPECT_NE(t.message().find("thermal"), std::string::npos) << t.message();
    EXPECT_FALSE(predictLaboratoryModel(kHarvesterLabModel, inline_, {{"circuit.resistance", 9e3}}, f, *project, nullptr).ok());
    auto baffle = withHarvesterStage(d, HarvesterStage::Collection, {{"kind", "baffle"}});
    ASSERT_TRUE(baffle.ok());
    json face{{"inline", baffle.value().toJson()}, {"output", "cavity-pressure"}};
    EXPECT_FALSE(predictLaboratoryModel(kHarvesterLabModel, face, {}, f, *project, nullptr).ok());
    // A baffled face has no cavity length to calibrate.
    auto faceParameters = laboratoryModelParameters(kHarvesterLabModel, {{"inline", baffle.value().toJson()}}, *project);
    ASSERT_TRUE(faceParameters.ok());
    EXPECT_EQ(faceParameters.value().size(), 5u);
}

TEST(HarvesterLaboratory, SyntheticMeasurementsAreComparedCalibratedValidatedAndApplied)
{
    Fixture f("energy-harvester.resonant", "conversion");
    // Nothing measured: the device is unvalidated against experiment.
    EXPECT_EQ(harvesterValidationStatus(f.session.project(), "reh-1").status, "unvalidated against experiment");
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), study()));
    const std::string before = contents(f.dir / "data" / "harvester-voltage-run1.csv");
    const json imported = f.import("data/harvester-voltage-run1.csv", "st-harvester", "calibration");
    const std::string run1 = Fixture::datasetOf(imported, "voltage");
    const std::string run2 = Fixture::datasetOf(f.import("data/harvester-voltage-run2.csv", "st-harvester", "validation"), "voltage");
    ASSERT_FALSE(run1.empty());
    ASSERT_FALSE(run2.empty());
    // The original file is kept with its SHA-256; the acquisition record carries what the file states.
    auto ew = experiments::loadExperiments(f.session.project());
    ASSERT_TRUE(ew.ok());
    const experiments::MeasurementRecord* rec = ew.value().measurement(run1);
    ASSERT_NE(rec, nullptr);
    EXPECT_TRUE(rec->simulatedDevice);
    EXPECT_EQ(rec->acquisition["source"]["sha256"].get<std::string>().size(), 64u);
    for (const char* key : {"instrument", "acquisition", "calibration", "uncertainty", "sensor", "excitation", "environment", "frequency reference"})
        EXPECT_TRUE(rec->acquisition["metadata"].contains(key)) << key;

    // The nominal model against the measurement: the residuals and the verdict.
    auto nominal = f.s.laboratory.compare(f.local(), {{"id", "cmp-harvester-nominal"}, {"study", "st-harvester"}, {"kind", "sweep"}, {"measured", run1},
                                                      {"predicted", {{"model", kHarvesterLabModel}, {"configuration", configuration()}}}});
    ASSERT_TRUE(nominal) << nominal.error().message;
    const json& n = nominal.value().result;
    EXPECT_EQ(n["result"]["axis"]["quantity"], "frequency") << n.dump().substr(0, 800);
    EXPECT_NE(n["verdict"].get<std::string>().find("inconsistent"), std::string::npos) << n.dump().substr(0, 800);
    EXPECT_NE(n["notes"].dump().find("synthetic"), std::string::npos);

    // The damping and d31 calibrated from the first run: the generator's values recovered, identified.
    const json cal = f.calibrate({{"id", "cal-harvester"}, {"study", "st-harvester"}, {"model", kHarvesterLabModel}, {"configuration", configuration()},
                                  {"parameters", {{{"id", "resonator.dampingRatio"}}, {{"id", "transducers.0.d31"}}}}, {"datasets", {run1}},
                                  {"observable", "value"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 1200);
    const json* zeta = parameter(cal, "resonator.dampingRatio");
    const json* d31 = parameter(cal, "transducers.0.d31");
    ASSERT_NE(zeta, nullptr);
    ASSERT_NE(d31, nullptr);
    EXPECT_LE(std::abs((*zeta)["estimate"].get<double>() - 0.013), 3.0 * (*zeta)["standardError"].get<double>()) << zeta->dump();
    EXPECT_LE(std::abs((*d31)["estimate"].get<double>() + 160e-12), 3.0 * (*d31)["standardError"].get<double>()) << d31->dump();
    EXPECT_EQ((*zeta)["identifiability"], "identified");
    EXPECT_NE(cal["notes"].dump().find("synthetic"), std::string::npos);
    EXPECT_EQ(harvesterValidationStatus(f.session.project(), "reh-1").status, "calibrated, not independently validated: unvalidated against experiment");

    // Validation on independent data only.
    auto same = f.s.laboratory.validate(f.local(), "cal-harvester", {run1}, "val-harvester-same");
    ASSERT_FALSE(same);
    EXPECT_NE(same.error().message.find("not independent"), std::string::npos);
    auto val = f.s.laboratory.validate(f.local(), "cal-harvester", {run2}, "val-harvester");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_EQ(val.value().result["status"], "validated within uncertainty") << val.value().result.dump().substr(0, 800);
    // Agreement with synthetic data is not experimental validation.
    const auto status = harvesterValidationStatus(f.session.project(), "reh-1");
    EXPECT_EQ(status.status, "validated against synthetic data only (not experimental): unvalidated against experiment");
    ASSERT_EQ(status.validations.size(), 1u);
    EXPECT_TRUE(status.validations.front()["synthetic"].get<bool>());

    // Applied only as a new device and revision; the original device and the measured file unchanged.
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-harvester", json::object());
    ASSERT_TRUE(applied) << applied.error().message;
    const std::string created = applied.value().result["device"].get<std::string>();
    auto w = harvesterWorkspaceOf(f.session.project());
    ASSERT_TRUE(w.ok());
    const HarvesterDevice* original = w.value().find("reh-1");
    const HarvesterDevice* calibrated = w.value().find(created);
    ASSERT_NE(original, nullptr);
    ASSERT_NE(calibrated, nullptr);
    EXPECT_EQ(original->system.resonator.dampingRatio, HarvesterDevice::reference().system.resonator.dampingRatio);
    EXPECT_DOUBLE_EQ(calibrated->system.resonator.dampingRatio, (*zeta)["estimate"].get<double>());
    const HarvesterParameterSource* basis = calibrated->sourceOf("resonator.dampingRatio");
    ASSERT_NE(basis, nullptr);
    EXPECT_EQ(basis->basis, ParameterBasis::Derived);
    EXPECT_NE(basis->source.find("cal-harvester"), std::string::npos);
    const HarvesterRevision* revision = w.value().revision(applied.value().result["revision"].get<std::string>());
    ASSERT_NE(revision, nullptr);
    EXPECT_NE(revision->provenance.find("cal-harvester"), std::string::npos);
    EXPECT_EQ(contents(f.dir / "data" / "harvester-voltage-run1.csv"), before);
    // Undoable like every change.
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_EQ(harvesterWorkspaceOf(f.session.project()).value().find(created), nullptr);
}
