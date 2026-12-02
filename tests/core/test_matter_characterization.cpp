// Characterization of architected materials (REQ-CHAT-20261128-108, RES-FAM-052):
// the specimen record of a study, which model each kind of measurement is compared with, the
// cell-property model against the homogenization it wraps, the specimen against the model's
// revision, and measured geometry as an as-built plan.
#include "MatterFixture.h"

#include "coupling/LaboratoryModels.h"
#include "coupling/MatterAnalyses.h"
#include "coupling/MatterCharacterization.h"
#include "coupling/MatterMicrostructure.h"
#include "laboratory/Laboratory.h"
#include "laboratory/Validation.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace matter_test;
using namespace resonant::matter;
namespace lab = resonant::laboratory;

namespace {

SourcedValue metres(double v)
{
    SourcedValue s;
    s.value = v;
    s.unit = "m";
    s.provenance = "assumed";
    return s;
}

std::unique_ptr<Project> latticeProject()
{
    auto project = example("f-multimaterial-structure.resonant");
    Architecture a = architecture(*project, "arch-multi");
    Feature f;
    f.id = "cells";
    f.kind = "lattice";
    f.region = "core";
    f.materialId = "mat-fam-al6061";
    f.shape = "strut-network";
    f.family = "cubic";
    f.dimensions["cellSize"] = metres(4e-3);
    f.dimensions["strutDiameter"] = metres(8e-4);
    f.distribution = "periodic";
    a.features = {f};
    Stack skin;
    skin.id = "st-skin";
    skin.object = a.objects.front();
    Layer face;
    face.id = "face";
    face.region = "frame";
    face.thickness = 1e-3;
    skin.layers = {face};
    a.stacks = {skin};
    put(*project, a);
    return project;
}

lab::Study studyOf(const Project& project)
{
    lab::Study s;
    s.id = "study-lattice";
    s.specimen = "LAT-007";
    s.models = {{"matter-architecture", "arch-multi", "", "", ""}};
    lab::Specimen record;
    record.id = "LAT-007";
    record.materialRevision = revision(architecture(project, "arch-multi"));
    record.process = "proc-pbf-al";
    record.buildOrientation = "z";
    record.method = "compression between platens, 1 mm/min";
    record.instrument = "universal testing machine, 10 kN cell (illustrative)";
    record.calibrationStatus = "calibrated";
    record.loading = "uniaxial compression along z";
    record.temperature = 295.0;
    record.uncertainty = {{"force", {{"standard", 5.0}, {"unit", "N"}}}};
    s.specimenRecord = record;
    return s;
}

}  // namespace

TEST(MatterCharacterization, ASpecimenRecordIsValidatedKeptAndSaysWhatItDoesNotState)
{
    auto project = latticeProject();
    lab::Study s = studyOf(*project);
    // It survives the study's document, and a study without one writes none.
    auto back = lab::Study::fromJson(s.toJson());
    ASSERT_TRUE(back) << back.message();
    ASSERT_TRUE(back.value().specimenRecord);
    EXPECT_EQ(back.value().specimenRecord->toJson(), s.specimenRecord->toJson());
    lab::Study bare;
    bare.id = "bare";
    EXPECT_FALSE(bare.toJson().contains("specimenRecord"));
    // What is not stated is listed, never filled in.
    const auto missing = s.specimenRecord->notStated();
    EXPECT_EQ(std::set<std::string>(missing.begin(), missing.end()), (std::set<std::string>{"geometry revision", "environmental conditions", "frequency"}));
    EXPECT_EQ(lab::Specimen{}.notStated().size(), 12u);
    // Refused: no identifier, an unknown calibration status, a temperature that is not absolute, a negative uncertainty.
    json doc = s.specimenRecord->toJson();
    doc["id"] = "";
    EXPECT_FALSE(lab::Specimen::fromJson(doc));
    doc = s.specimenRecord->toJson();
    doc["calibrationStatus"] = "probably";
    EXPECT_FALSE(lab::Specimen::fromJson(doc));
    doc = s.specimenRecord->toJson();
    doc["temperature"] = -20.0;
    EXPECT_FALSE(lab::Specimen::fromJson(doc));
    doc = s.specimenRecord->toJson();
    doc["uncertainty"]["force"]["standard"] = -1.0;
    EXPECT_FALSE(lab::Specimen::fromJson(doc));
    json study = s.toJson();
    study["specimenRecord"]["calibrationStatus"] = "probably";
    EXPECT_FALSE(lab::Study::fromJson(study));
}

TEST(MatterCharacterization, EveryKindOfMeasurementNamesAModelThatExistsOrSaysThatNoneDoes)
{
    std::set<std::string> ids;
    for (const auto& k : coupling::characterizationKinds()) {
        EXPECT_TRUE(ids.insert(k.id).second);
        EXPECT_TRUE(k.status == "supported" || k.status == "partial" || k.status == "not modeled") << k.id;
        if (k.model.empty()) {
            EXPECT_NE(k.status, "supported") << k.id;
            EXPECT_FALSE(k.note.empty()) << k.id;
            continue;
        }
        EXPECT_NE(coupling::findLaboratoryModel(k.model), nullptr) << k.id << " names the model " << k.model;
        if (k.model == "matter.stack-metric") {
            bool found = false;
            for (const auto& m : coupling::matterMetrics(k.analysis))
                found = found || m.key == k.metric;
            EXPECT_TRUE(found) << k.id << " names " << k.analysis << "." << k.metric;
        }
        if (k.status == "partial") {
            EXPECT_FALSE(k.note.empty()) << k.id;
        }
    }
    for (const char* id : {"stress-strain", "force-displacement", "dynamic-mechanical", "frequency-response", "modal-frequencies", "thermal-conductivity",
                           "temperature-dependent", "acoustic-transmission", "acoustic-absorption", "electrical-response", "piezoelectric-response",
                           "microscopy-geometry"})
        EXPECT_TRUE(ids.count(id)) << id;
}

TEST(MatterCharacterization, TheCellPropertyModelIsTheHomogenizationAndComparesWithAMeasuredModulus)
{
    auto project = latticeProject();
    const json cfg{{"architecture", "arch-multi"}, {"feature", "cells"}, {"quantity", "E1"}, {"voxels", 10}};
    auto parameters = coupling::laboratoryModelParameters("matter.cell-property", cfg, *project);
    ASSERT_TRUE(parameters) << parameters.message();
    std::set<std::string> ids;
    for (const auto& p : parameters.value())
        ids.insert(p.id);
    EXPECT_EQ(ids, (std::set<std::string>{"feature.cells.cellSize", "feature.cells.strutDiameter"}));
    auto nominal = coupling::predictLaboratoryModel("matter.cell-property", cfg, {}, {}, *project, nullptr);
    ASSERT_TRUE(nominal) << nominal.message();
    ASSERT_TRUE(nominal.value().scalar);
    EXPECT_EQ(nominal.value().unit, "Pa");
    // The same number as the evaluation it wraps.
    const Architecture a = architecture(*project, "arch-multi");
    auto direct = coupling::homogenizeMicrostructure(a, *project, {{"feature", "cells"}, {"property", "elastic"}, {"voxels", 10}, {"partialVolumes", true}});
    ASSERT_TRUE(direct) << direct.message();
    const double e1 = direct.value()["derivation"]["engineeringConstants"]["E1"].get<double>();
    EXPECT_NEAR(nominal.value().values[0].real(), e1, 1e-9 * e1);
    // A thicker strut is stiffer, and the parameter does not touch the project.
    auto thicker = coupling::predictLaboratoryModel("matter.cell-property", cfg, {{"feature.cells.strutDiameter", 9.5e-4}}, {}, *project, nullptr);
    ASSERT_TRUE(thicker) << thicker.message();
    EXPECT_GT(thicker.value().values[0].real(), 1.2 * e1);
    EXPECT_EQ(architecture(*project, "arch-multi").feature("cells")->dimensions.at("strutDiameter").value, 8e-4);
    // Compared with a measured modulus (synthetic here: the prediction less 4 %, with a 3 % standard uncertainty).
    lab::ScalarValue measured{0.96 * e1, 0.03 * e1, 2.0, "Pa", "synthetic measurement"};
    lab::ScalarValue predicted{nominal.value().values[0].real(), 0.0, 2.0, "Pa", "matter.cell-property"};
    auto comparison = lab::compareScalars(measured, predicted);
    ASSERT_TRUE(comparison) << comparison.message();
    EXPECT_EQ(comparison.value().verdict, "consistent");
    EXPECT_NEAR(*comparison.value().relative, -0.04 / 0.96, 1e-9);
    // The quantities must be the same: a modulus is not compared with a temperature, and a
    // measurement in MPa is compared after an explicit conversion, which is noted.
    lab::ScalarValue wrong = measured;
    wrong.unit = "K";
    EXPECT_FALSE(lab::compareScalars(wrong, predicted));
    lab::ScalarValue mega{0.96 * e1 / 1e6, 0.03 * e1 / 1e6, 2.0, "MPa", "synthetic measurement"};
    auto converted = lab::compareScalars(mega, predicted);
    ASSERT_TRUE(converted) << converted.message();
    EXPECT_EQ(converted.value().verdict, "consistent");
    EXPECT_FALSE(converted.value().notes.empty());
    // Refused: an unknown quantity, a parameter that is not a dimension, a feature that does not exist.
    json bad = cfg;
    bad["quantity"] = "strength";
    EXPECT_FALSE(coupling::predictLaboratoryModel("matter.cell-property", bad, {}, {}, *project, nullptr));
    EXPECT_FALSE(coupling::predictLaboratoryModel("matter.cell-property", cfg, {{"feature.cells.youngsModulus", 1e9}}, {}, *project, nullptr));
    bad = cfg;
    bad["feature"] = "none";
    EXPECT_FALSE(coupling::laboratoryModelParameters("matter.cell-property", bad, *project));
}

TEST(MatterCharacterization, TheSpecimenIsHeldAgainstTheModelItWasMadeTo)
{
    auto project = latticeProject();
    lab::Study s = studyOf(*project);
    auto codes = [](const json& assessment) {
        std::set<std::string> out;
        for (const json& f : assessment["findings"])
            out.insert(f["code"].get<std::string>());
        return out;
    };
    json ok = coupling::specimenAssessment(s, *project);
    EXPECT_EQ(ok["models"][0]["revision"], "current");
    EXPECT_EQ(ok["models"][0]["process"]["kind"], architecture(*project, "arch-multi").processes.front().kind);
    EXPECT_FALSE(codes(ok).count("revision-changed"));
    EXPECT_FALSE(ok["complete"].get<bool>());  // three members are not stated
    // The model changes after the specimen was made: the prediction is of another material.
    Architecture a = architecture(*project, "arch-multi");
    a.features.front().dimensions["strutDiameter"].value = 9e-4;
    put(*project, a);
    json changed = coupling::specimenAssessment(s, *project);
    EXPECT_EQ(changed["models"][0]["revision"], "changed");
    EXPECT_TRUE(codes(changed).count("revision-changed"));
    // A process the architecture does not describe, an uncalibrated instrument, no uncertainty.
    s.specimenRecord->process = "proc-casting";
    s.specimenRecord->calibrationStatus = "expired";
    s.specimenRecord->uncertainty = json::object();
    s.specimenRecord->buildOrientation.clear();
    const auto found = codes(coupling::specimenAssessment(s, *project));
    for (const char* code : {"process-not-in-architecture", "calibration-expired", "uncertainty-not-stated", "orientation-not-stated"})
        EXPECT_TRUE(found.count(code)) << code;
    // No record at all, and a link to an architecture that is not there.
    s.specimenRecord.reset();
    EXPECT_TRUE(codes(coupling::specimenAssessment(s, *project)).count("no-specimen-record"));
    s = studyOf(*project);
    s.models[0].id = "arch-gone";
    EXPECT_TRUE(codes(coupling::specimenAssessment(s, *project)).count("missing-architecture"));
}

TEST(MatterCharacterization, MeasuredGeometryBecomesAnAsBuiltPlanAndNothingElseChanges)
{
    auto project = latticeProject();
    const Architecture a = architecture(*project, "arch-multi");
    lab::Study s = studyOf(*project);
    const Stack& stack = a.stacks.front();
    lab::Deviation strut;
    strut.id = "d1";
    strut.parameter = "feature.cells.strutDiameter";
    strut.unit = "m";
    strut.nominal = 8e-4;
    strut.measured = 7.4e-4;
    strut.uncertainty = 2e-5;
    strut.method = "optical microscopy, 12 struts";
    lab::Deviation layer;
    layer.id = "d2";
    layer.parameter = "layer." + stack.id + "." + stack.layers.front().id + ".thickness";
    layer.unit = "m";
    layer.measured = 1.05 * stack.layers.front().thickness;
    lab::Deviation offset;
    offset.id = "d3";
    offset.parameter = "sensor.offset";
    offset.measured = 0.1;
    lab::Deviation inches;
    inches.id = "d4";
    inches.parameter = "feature.cells.cellSize";
    inches.unit = "mm";
    inches.measured = 4.1;
    s.deviations = {strut, layer, offset, inches};
    auto plan = coupling::asBuiltPlan(a, s);
    ASSERT_TRUE(plan) << plan.message();
    EXPECT_EQ(plan.value()["applied"].size(), 2u);
    ASSERT_EQ(plan.value()["notApplied"].size(), 2u);
    EXPECT_NE(plan.value()["notApplied"][1]["reason"].get<std::string>().find("nothing is converted silently"), std::string::npos);
    EXPECT_EQ(plan.value()["request"]["reason"], "as-built");
    auto built = Architecture::fromJson(plan.value()["architecture"]);
    ASSERT_TRUE(built) << built.message();
    EXPECT_EQ(built.value().representation, "as-built");
    const SourcedValue& d = built.value().feature("cells")->dimensions.at("strutDiameter");
    EXPECT_EQ(d.value, 7.4e-4);
    EXPECT_EQ(d.provenance, "measured");
    EXPECT_NE(d.source.find("LAT-007"), std::string::npos);
    EXPECT_NE(d.source.find("optical microscopy"), std::string::npos);
    ASSERT_TRUE(d.uncertainty);
    EXPECT_EQ(*d.uncertainty, 2e-5);
    // What was not measured is still nominal, and the source architecture is untouched.
    EXPECT_EQ(built.value().feature("cells")->dimensions.at("cellSize").value, 4e-3);
    EXPECT_EQ(built.value().feature("cells")->dimensions.at("cellSize").provenance, "assumed");
    EXPECT_EQ(a.feature("cells")->dimensions.at("strutDiameter").value, 8e-4);
    EXPECT_EQ(a.representation, architecture(*project, "arch-multi").representation);
    for (const auto& issue : validate(built.value(), project.get()))
        EXPECT_NE(issue.severity, "error") << issue.message;
    // A thinner strut as built: the homogenized modulus is lower than the nominal one.
    Project& p = *project;
    Architecture asBuilt = built.value();
    asBuilt.id = "arch-multi-built";
    put(p, asBuilt);
    const json nominalCfg{{"architecture", "arch-multi"}, {"feature", "cells"}, {"quantity", "E1"}, {"voxels", 10}};
    json builtCfg = nominalCfg;
    builtCfg["architecture"] = "arch-multi-built";
    auto e0 = coupling::predictLaboratoryModel("matter.cell-property", nominalCfg, {}, {}, p, nullptr);
    auto e1 = coupling::predictLaboratoryModel("matter.cell-property", builtCfg, {}, {}, p, nullptr);
    ASSERT_TRUE(e0 && e1);
    EXPECT_LT(e1.value().values[0].real(), 0.95 * e0.value().values[0].real());
    // Nothing measured, nothing to record.
    s.deviations = {offset};
    EXPECT_FALSE(coupling::asBuiltPlan(a, s));
}
