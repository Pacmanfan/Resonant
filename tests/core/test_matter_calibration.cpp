// Calibration of an architecture's parameters and the calibrated revision
// (REQ-CHAT-20261128-109, RES-FAM-053): identified parameters become a derived revision with
// their uncertainty and evidence; parameters the data do not determine are not applied;
// validation data stay apart from calibration data; the source is never modified.
// Every "measurement" here is synthetic: generated from the model with stated parameters.
#include "LaboratoryFixture.h"
#include "MatterFixture.h"

#include "coupling/LaboratoryModels.h"
#include "coupling/MatterCharacterization.h"
#include "laboratory/ParameterEstimation.h"
#include "laboratory/Validation.h"
#include "matter/ArchitectureElements.h"
#include "matter/MatterArchitecture.h"

#include <gtest/gtest.h>

#include <cmath>
#include <sstream>

using namespace laboratory_test;
namespace fam = resonant::matter;

namespace {

const char* kContact = "interface.i-bond-top.thermal-contact-resistance.resistance";
const json kConfig{{"architecture", "arch-tbc"}, {"stack", "st-wall"}, {"analysis", "thermal"}, {"metric", "temperatureDrop"}, {"axisOption", "heatFlux"}};
const std::vector<double> kFluxes{1e5, 2e5, 3e5, 4e5};

fam::Architecture architectureOf(const Project& project, const std::string& id)
{
    auto w = fam::workspaceOf(project);
    EXPECT_TRUE(w) << w.message();
    const fam::Architecture* a = w ? w.value().find(id) : nullptr;
    EXPECT_NE(a, nullptr);
    return a ? *a : fam::Architecture{};
}

// The temperature drops of the coated wall with a contact resistance of 5e-5 m^2 K/W (the record
// says 2e-5), with a fixed pattern of 0.2 K offsets: a synthetic run.
std::vector<double> syntheticDrops(const Project& project, int run)
{
    auto truth = coupling::predictLaboratoryModel("matter.stack-metric", kConfig, {{kContact, 5e-5}}, kFluxes, project, nullptr);
    EXPECT_TRUE(truth) << truth.message();
    static const double pattern[2][4] = {{0.15, -0.2, 0.1, -0.05}, {-0.1, 0.2, -0.15, 0.05}};
    std::vector<double> out;
    for (size_t k = 0; truth && k < truth.value().values.size(); ++k)
        out.push_back(truth.value().values[k].real() + pattern[run][k]);
    return out;
}

std::string csvOf(const std::vector<double>& drops)
{
    std::ostringstream text;
    text.precision(12);
    text << "# provenance: synthetic\n# note: generated from the model with a contact resistance of 5e-5 m^2 K/W - not a physical measurement\n"
         << "# uncertainty: 0.2\nheat flux [W/m^2], temperature [K]\n";
    for (size_t k = 0; k < drops.size(); ++k)
        text << kFluxes[k] << ", " << drops[k] << "\n";
    return text.str();
}

}  // namespace

TEST(MatterCalibration, RepeatabilityIsTheSampleStatisticOfRepeatedMeasurements)
{
    auto r = laboratory::repeatability({9.8, 10.0, 10.2}, "GPa");
    ASSERT_TRUE(r) << r.message();
    EXPECT_EQ(r.value().count, 3u);
    EXPECT_NEAR(r.value().mean, 10.0, 1e-12);
    EXPECT_NEAR(r.value().standardDeviation, 0.2, 1e-12);            // sqrt((0.04 + 0 + 0.04) / 2)
    EXPECT_NEAR(r.value().standardOfMean, 0.2 / std::sqrt(3.0), 1e-12);
    EXPECT_NEAR(*r.value().relative, 0.02, 1e-12);
    EXPECT_EQ(r.value().minimum, 9.8);
    EXPECT_EQ(r.value().maximum, 10.2);
    // One measurement has no repeatability; nothing is assumed for it.
    EXPECT_FALSE(laboratory::repeatability({10.0}));
    EXPECT_FALSE(laboratory::repeatability({}));
    EXPECT_FALSE(laboratory::repeatability({1.0, std::nan("")}));
    auto zero = laboratory::repeatability({-1.0, 1.0});
    ASSERT_TRUE(zero);
    EXPECT_FALSE(zero.value().relative);
}

TEST(MatterCalibration, ParametersTheDataDoNotDetermineAreReportedAndNotApplied)
{
    // Two contact resistances in series, and only the total temperature drop measured: their sum is
    // determined, each of them is not. (The example states one; the second is added here.)
    auto loaded = matter_test::example("c-thermal-barrier.resonant");
    ASSERT_TRUE(loaded);
    {
        fam::Architecture two = architectureOf(*loaded, "arch-tbc");
        for (auto& in : two.interfaces)
            if (in.id == "i-wall-bond") {
                fam::InterfaceModel contact;
                contact.kind = "thermal-contact-resistance";
                fam::SourcedValue r;
                r.value = 1e-5;
                r.unit = "m^2 K/W";
                r.provenance = "assumed";
                contact.parameters["resistance"] = r;
                in.models = {contact};
            }
        matter_test::put(*loaded, two);
    }
    const Project& project = *loaded;
    const fam::Architecture a = architectureOf(project, "arch-tbc");
    std::vector<std::string> contacts;
    auto listed = coupling::laboratoryModelParameters("matter.stack-metric", kConfig, project);
    ASSERT_TRUE(listed);
    for (const auto& p : listed.value())
        if (p.id.find("thermal-contact-resistance.resistance") != std::string::npos)
            contacts.push_back(p.id);
    ASSERT_GE(contacts.size(), 2u) << "the example states two contact resistances";
    laboratory::Observation o;
    o.dataset = "synthetic-total";
    o.axis = kFluxes;
    o.values = syntheticDrops(project, 0);
    o.standard.assign(o.values.size(), 0.2);
    auto predictor = [&](const std::vector<double>& x, size_t) -> Result<std::vector<double>> {
        auto pr = coupling::predictLaboratoryModel("matter.stack-metric", kConfig, {{contacts[0], x[0]}, {contacts[1], x[1]}}, kFluxes, project, nullptr);
        if (!pr)
            return Result<std::vector<double>>::failure(pr.message());
        std::vector<double> out;
        for (const auto& v : pr.value().values)
            out.push_back(v.real());
        return out;
    };
    laboratory::EstimatedParameter r0{contacts[0], "", "m^2 K/W", "", 2e-5, 0.0, 1e-3, std::nullopt, std::nullopt};
    laboratory::EstimatedParameter r1{contacts[1], "", "m^2 K/W", "", 2e-5, 0.0, 1e-3, std::nullopt, std::nullopt};
    auto fit = laboratory::estimateParameters({r0, r1}, {o}, predictor);
    ASSERT_TRUE(fit) << fit.message();
    EXPECT_FALSE(fit.value().identified());
    // The record of such a calibration is refused as a whole ...
    json record{{"id", "cal-both"}, {"model", "matter.stack-metric"}, {"configuration", kConfig}, {"datasets", {"synthetic-total"}},
                {"method", fit.value().method}, {"status", "not identifiable"}, {"result", fit.value().toJson()}};
    auto refused = coupling::calibratedRevisionPlan(a, record, json::array());
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("do not determine"), std::string::npos) << refused.message();
    // ... and where only one parameter of a kept calibration is not identified, that one keeps the
    // source's value and the other is applied.
    json mixed = record;
    mixed["status"] = "calibrated";
    mixed["result"]["parameters"] = json::array({{{"id", contacts[0]}, {"estimate", 5e-5}, {"standardError", 2e-6}, {"identifiability", "identified"}},
                                                 {{"id", contacts[1]}, {"estimate", 9e-5}, {"standardError", 4e-4}, {"identifiability", "not identifiable"}},
                                                 {{"id", "region.wall.thermal.thermalConductivity"}, {"estimate", 20.0}, {"standardError", 9.0}, {"identifiability", "poorly identified"}}});
    auto plan = coupling::calibratedRevisionPlan(a, mixed, json::array());
    ASSERT_TRUE(plan) << plan.message();
    ASSERT_EQ(plan.value()["applied"].size(), 1u);
    EXPECT_EQ(plan.value()["applied"][0]["parameter"], contacts[0]);
    ASSERT_EQ(plan.value()["notApplied"].size(), 2u);
    auto changed = fam::Architecture::fromJson(plan.value()["architecture"]);
    ASSERT_TRUE(changed);
    auto before = coupling::laboratoryModelParameters("matter.stack-metric", kConfig, project);
    double original = 0.0;
    for (const auto& p : before.value())
        if (p.id == contacts[1])
            original = p.value;
    for (const auto& in : changed.value().interfaces)
        for (const auto& m : in.models)
            for (const auto& [key, v] : m.parameters) {
                const std::string id = "interface." + in.id + "." + m.kind + "." + key;
                if (id == contacts[1]) {
                    EXPECT_EQ(v.value, original);  // kept
                    EXPECT_NE(v.provenance, "calibrated");
                }
                if (id == contacts[0]) {
                    EXPECT_EQ(v.value, 5e-5);
                    EXPECT_EQ(v.provenance, "calibrated");
                    ASSERT_TRUE(v.uncertainty);
                    EXPECT_EQ(*v.uncertainty, 2e-6);
                    EXPECT_NE(v.source.find("cal-both"), std::string::npos);
                }
            }
    // Without a validation the plan says so: calibration data do not validate.
    EXPECT_EQ(plan.value()["validation"]["status"], "none");
    EXPECT_NE(plan.value()["warnings"].dump().find("calibrated, not validated"), std::string::npos);
    // With one, it is evidence beside the calibration data, and another calibration's is not counted.
    const json validations = json::array({{{"id", "val-1"}, {"calibration", "cal-both"}, {"status", "validated within uncertainty"}, {"datasets", {"synthetic-held-out"}}},
                                          {{"id", "val-x"}, {"calibration", "cal-other"}, {"status", "validated within uncertainty"}, {"datasets", {"x"}}}});
    auto validated = coupling::calibratedRevisionPlan(a, mixed, validations);
    ASSERT_TRUE(validated);
    EXPECT_EQ(validated.value()["validation"]["status"], "validated within uncertainty");
    EXPECT_EQ(validated.value()["validation"]["records"].size(), 1u);
    const std::string evidence = validated.value()["request"]["evidence"].dump();
    EXPECT_NE(evidence.find("calibration data: synthetic-total"), std::string::npos);
    EXPECT_NE(evidence.find("validation val-1"), std::string::npos);
    EXPECT_EQ(evidence.find("val-x"), std::string::npos);
    // Refused: another architecture's calibration, a model with no parameters here.
    json other = mixed;
    other["configuration"]["architecture"] = "arch-else";
    EXPECT_FALSE(coupling::calibratedRevisionPlan(a, other, json::array()));
    other = mixed;
    other["model"] = "resonator.lumped";
    EXPECT_FALSE(coupling::calibratedRevisionPlan(a, other, json::array()));
}

TEST(MatterCalibration, AnAcceptedCalibrationBecomesARevisionAndTheSourceStays)
{
    Fixture f("c-thermal-barrier.resonant", "matter");
    const json source = f.s.matter.architecture(f.local(), "arch-tbc").value();
    ASSERT_TRUE(f.s.laboratory.setStudy(f.local(), {{"id", "st-tbc"}, {"specimen", "TBC-1"}, {"models", {{{"kind", "matter-architecture"}, {"id", "arch-tbc"}}}}}));
    auto import = [&](const std::string& name, int run, const std::string& role) {
        auto r = f.s.laboratory.importDataset(f.local(), {{"content", csvOf(syntheticDrops(f.host.project(), run))}, {"fileName", name}, {"study", "st-tbc"}, {"role", role}});
        EXPECT_TRUE(r) << (r ? "" : r.error().message);
        return r ? Fixture::datasetOf(r.value().result) : std::string();
    };
    const std::string run1 = import("tbc-run1.csv", 0, "calibration"), run2 = import("tbc-run2.csv", 1, "validation");
    ASSERT_FALSE(run1.empty());
    ASSERT_FALSE(run2.empty());
    const json cal = f.calibrate({{"id", "cal-rc"}, {"study", "st-tbc"}, {"model", "matter.stack-metric"}, {"configuration", kConfig},
                                  {"parameters", {{{"id", kContact}, {"lower", 0.0}, {"upper", 1e-3}}}}, {"datasets", {run1}}, {"observable", "value"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 800);
    const json* rc = parameter(cal, kContact);
    ASSERT_NE(rc, nullptr);
    EXPECT_EQ((*rc)["identifiability"], "identified");
    EXPECT_NEAR((*rc)["estimate"].get<double>(), 5e-5, 4.0 * (*rc)["standardError"].get<double>());
    // Part XV (REQ-CHAT-20261128-113), in closed form: the drop q (S + R) is linear in R, so with equal
    // uncertainties the least-squares estimate is the truth plus sum(q p) / sum(q^2) of the run's offsets p,
    // and the validation's residuals on the other run are its offsets less q times that shift (calibrated)
    // and plus q times the truth less the record's 2e-5 (original), each over the stated uncertainty 0.2 K.
    const double offsets[2][4] = {{0.15, -0.2, 0.1, -0.05}, {-0.1, 0.2, -0.15, 0.05}};
    double qp = 0.0, qq = 0.0;
    for (size_t k = 0; k < kFluxes.size(); ++k) {
        qp += kFluxes[k] * offsets[0][k];
        qq += kFluxes[k] * kFluxes[k];
    }
    const double shift = qp / qq;  // -5e-8 m^2 K/W
    EXPECT_NEAR((*rc)["estimate"].get<double>(), 5e-5 + shift, 1e-3 * std::abs(shift));
    double calibratedSquares = 0.0, originalSquares = 0.0;
    for (size_t k = 0; k < kFluxes.size(); ++k) {
        calibratedSquares += std::pow((offsets[1][k] - kFluxes[k] * shift) / 0.2, 2);
        originalSquares += std::pow((offsets[1][k] + kFluxes[k] * (5e-5 - 2e-5)) / 0.2, 2);
    }
    // The calibration data are not validation data.
    EXPECT_FALSE(f.s.laboratory.validate(f.local(), "cal-rc", {run1}, "val-same"));
    auto val = f.s.laboratory.validate(f.local(), "cal-rc", {run2}, "val-rc");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_EQ(val.value().result["status"], "validated within uncertainty") << val.value().result.dump();
    const json& performance = val.value().result["validationPerformance"][0];
    EXPECT_NEAR(performance["calibratedRms"].get<double>(), std::sqrt(calibratedSquares / 4.0), 1e-3 * std::sqrt(calibratedSquares / 4.0));
    EXPECT_NEAR(performance["originalRms"].get<double>(), std::sqrt(originalSquares / 4.0), 1e-6 * std::sqrt(originalSquares / 4.0));
    // A preview changes nothing.
    const auto revision = f.s.project.get(f.local()).value().revision;
    auto preview = f.s.matter.evaluate(f.local(), "arch-tbc", "characterization", {{"calibration", "cal-rc"}});
    ASSERT_TRUE(preview) << preview.error().message;
    EXPECT_EQ(preview.value()["calibration"]["applied"].size(), 1u);
    EXPECT_EQ(preview.value()["calibration"]["validation"]["status"], "validated within uncertainty");
    EXPECT_EQ(f.s.project.get(f.local()).value().revision, revision);
    // Applied explicitly: a derived revision with the estimate; the source is as it was.
    auto applied = f.s.laboratory.applyCalibration(f.local(), "cal-rc", {{"newId", "arch-tbc-cal"}});
    ASSERT_TRUE(applied) << applied.error().message;
    EXPECT_EQ(applied.value().result["kind"], "matter-architecture");
    EXPECT_EQ(applied.value().result["parent"], "arch-tbc");
    const json after = f.s.matter.architecture(f.local(), "arch-tbc").value();
    EXPECT_EQ(after["revision"], source["revision"]);
    const fam::Architecture derived = architectureOf(f.host.project(), "arch-tbc-cal");
    EXPECT_EQ(derived.parent, "arch-tbc");
    bool found = false;
    for (const auto& in : derived.interfaces)
        for (const auto& m : in.models)
            for (const auto& [key, v] : m.parameters)
                if ("interface." + in.id + "." + m.kind + "." + key == kContact) {
                    found = true;
                    EXPECT_NEAR(v.value, (*rc)["estimate"].get<double>(), 1e-18);
                    EXPECT_EQ(v.provenance, "calibrated");
                    EXPECT_TRUE(v.uncertainty.has_value());
                }
    EXPECT_TRUE(found);
    // Its history holds the calibration, its data and the validation, kept apart.
    auto history = f.s.matter.evaluate(f.local(), "arch-tbc-cal", "history", json::object());
    ASSERT_TRUE(history) << history.error().message;
    const json& record = history.value()["history"].back();
    EXPECT_EQ(record["reason"], "calibrated");
    EXPECT_NE(record["basis"].get<std::string>().find("cal-rc"), std::string::npos);
    const std::string evidence = record["evidence"].dump();
    EXPECT_NE(evidence.find("calibration data: " + run1), std::string::npos);
    EXPECT_NE(evidence.find("validation val-rc"), std::string::npos);
    // The calibration record names what it was applied to, and the same id is not derived twice.
    auto kept = f.s.laboratory.records(f.local(), "calibrations");
    ASSERT_TRUE(kept);
    EXPECT_EQ(kept.value()[0]["applied"][0]["architecture"], "arch-tbc-cal");
    EXPECT_FALSE(f.s.laboratory.applyCalibration(f.local(), "cal-rc", {{"newId", "arch-tbc-cal"}}));
    // One undo removes the revision; the source was never touched.
    ASSERT_TRUE(f.s.project.undo(f.local()));
    EXPECT_FALSE(f.s.matter.architecture(f.local(), "arch-tbc-cal"));
    EXPECT_EQ(f.s.matter.architecture(f.local(), "arch-tbc").value()["revision"], source["revision"]);
}
