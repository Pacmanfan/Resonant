// The laboratory examples (RES-LAB-018): each study's files imported with their roles and
// its analysis run, against the known ground truth of the synthetic data.
#include "LaboratoryFixture.h"

#include <cmath>

using namespace laboratory_test;

namespace {

// Imports the study's files; the ids by role (several files per role are kept in order).
std::map<std::string, std::vector<json>> importStudy(Fixture& f, const std::string& study)
{
    std::map<std::string, std::vector<json>> out;
    const json st = f.s.laboratory.study(f.local(), study).value();
    for (const json& file : st["conditions"]["files"])
        out[file["role"].get<std::string>()].push_back(f.import(file["path"], study, file["role"]));
    return out;
}

}  // namespace

TEST(LaboratoryExamples, EveryExampleLoadsWithItsStudies)
{
    for (const char* file : {"a-resonator-frf.resonant", "b-ring-down.resonant", "c-thermal-slab.resonant", "d-dielectric-reflection.resonant",
                             "e-stress-strain.resonant", "f-energy-balance.resonant", "g-invalid-data.resonant", "h-thermoelectric-bench.resonant"}) {
        Fixture f(file);
        auto studies = f.s.laboratory.studies(f.local());
        ASSERT_TRUE(studies) << file;
        ASSERT_EQ(studies.value().size(), 1u) << file;
        EXPECT_FALSE(studies.value()[0]["objective"].get<std::string>().empty()) << file;
    }
}

TEST(LaboratoryExamples, RingDownDielectricAndCoupon)
{
    {
        Fixture f("b-ring-down.resonant");
        auto files = importStudy(f, "st-ring-down");
        const std::string id = Fixture::datasetOf(files["raw"][0]);
        const json predicted = f.s.laboratory.study(f.local(), "st-ring-down").value()["conditions"]["predicted"];
        auto c = f.s.laboratory.compare(f.local(), {{"id", "cmp-fork"}, {"study", "st-ring-down"}, {"kind", "resonance"}, {"measured", id},
                                                    {"predicted", predicted}, {"options", {{"minHz", 100.0}, {"maxHz", 1000.0}}}});
        ASSERT_TRUE(c) << c.error().message;
        EXPECT_NEAR(c.value().result["extracted"]["frequencyHz"].get<double>(), 440.0, 0.05);
        EXPECT_EQ(c.value().result["result"]["frequency"]["verdict"], "consistent");
        EXPECT_EQ(c.value().result["result"]["quality"]["verdict"], "inconsistent");  // Q 220 measured against 300 +- 10 predicted
    }
    {
        Fixture f("d-dielectric-reflection.resonant");
        auto files = importStudy(f, "st-dielectric");
        const json model = f.s.laboratory.study(f.local(), "st-dielectric").value()["conditions"]["model"];
        const json cal = f.calibrate({{"id", "cal-sheet"}, {"study", "st-dielectric"}, {"model", model["id"]}, {"configuration", model["configuration"]},
                                      {"parameters", {{{"id", "sheet.permittivity"}}, {{"id", "sheet.lossTangent"}}}},
                                      {"datasets", {Fixture::datasetOf(files["calibration"][0])}}, {"observable", "real-imag"}});
        EXPECT_NEAR((*parameter(cal, "sheet.permittivity"))["estimate"].get<double>(), 4.2, 0.02);
        auto v = f.s.laboratory.validate(f.local(), "cal-sheet", {Fixture::datasetOf(files["validation"][0])}, "val-sheet");
        ASSERT_TRUE(v) << v.error().message;
        EXPECT_EQ(v.value().result["status"], "validated within uncertainty");
    }
    Fixture f("e-stress-strain.resonant");
    auto files = importStudy(f, "st-coupon");
    const json cal = f.calibrate({{"id", "cal-coupon"}, {"study", "st-coupon"}, {"model", "material-state.j2-uniaxial"},
                                  {"parameters", {{{"id", "yieldStress"}}, {{"id", "isotropicHardening"}}}},
                                  {"datasets", {Fixture::datasetOf(files["calibration"][0], "stress")}},
                                  {"axisDatasets", {Fixture::datasetOf(files["calibration"][0], "strain")}}, {"observable", "value"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 600);
    auto v = f.s.laboratory.validate(f.local(), "cal-coupon", {Fixture::datasetOf(files["validation"][0], "stress")}, "val-coupon",
                                     {Fixture::datasetOf(files["validation"][0], "strain")});
    ASSERT_TRUE(v) << v.error().message;
    EXPECT_EQ(v.value().result["status"], "validated within uncertainty") << v.value().result.dump();
}

// REQ-CHAT-20261204-003 (regression): example d's S11 files declare '# quantity: ScatteringParameter'. The
// importer did not recognise the identifier, read the [1] columns as strain [m/m], and the response
// comparison with the layered model was refused ("cannot compare strain [m/m] with s-parameter [1]").
// They are S-parameters, and the comparison weighs them: the parameters the synthetic data was
// generated with (a 5 mm sheet, permittivity 4.2, loss tangent 0.02, on metal) agree within the
// stated uncertainty, the data sheet's (4.0, 0.01) do not.
TEST(LaboratoryExamples, TheDielectricReflectionIsComparedWithTheLayeredModel)
{
    Fixture f("d-dielectric-reflection.resonant");
    auto files = importStudy(f, "st-dielectric");
    const json model = f.s.laboratory.study(f.local(), "st-dielectric").value()["conditions"]["model"];
    json truth = model["configuration"];
    truth["layers"][0]["permittivity"] = 4.2;
    truth["layers"][0]["lossTangent"] = 0.02;
    for (const auto& role : {"calibration", "validation"}) {
        const std::string id = Fixture::datasetOf(files[role][0]);
        auto record = f.s.laboratory.dataset(f.local(), id, 0);
        ASSERT_TRUE(record) << record.error().message;
        EXPECT_EQ(record.value()["record"]["quantity"]["quantity"], "s-parameter") << role;
        EXPECT_EQ(record.value()["record"]["quantity"]["unit"], "1") << role;
        auto agrees = f.s.laboratory.compare(f.local(), {{"id", std::string("cmp-truth-") + role}, {"study", "st-dielectric"}, {"kind", "response"},
                                                         {"measured", id}, {"predicted", {{"model", model["id"]}, {"configuration", truth}}}});
        ASSERT_TRUE(agrees) << role << ": " << agrees.error().message;
        const json& r = agrees.value().result;
        EXPECT_EQ(r["verdict"], "consistent within the combined uncertainty") << role << ": " << r["result"].dump().substr(0, 400);
        EXPECT_EQ(r["result"]["base"]["points"], 201) << role;  // 2 to 12 GHz, every point compared
        EXPECT_GT(r["result"]["spectralSimilarity"].get<double>(), 0.999) << role;
        auto sheet = f.s.laboratory.compare(f.local(), {{"id", std::string("cmp-sheet-") + role}, {"study", "st-dielectric"}, {"kind", "response"},
                                                        {"measured", id}, {"predicted", {{"model", model["id"]}, {"configuration", model["configuration"]}}}});
        ASSERT_TRUE(sheet) << role << ": " << sheet.error().message;
        EXPECT_EQ(sheet.value().result["verdict"].get<std::string>().rfind("inconsistent", 0), 0u) << sheet.value().result["verdict"];
    }
}

// Example d's first run as a network analyser writes it (REQ-CHAT-20261204-007): Touchstone 1.1 in GHz,
// dB and angle. Imported by the laboratory, it is the CSV's s-parameter, and the layered-reflection
// model at the parameters the synthetic data were generated with is consistent with it within the
// stated uncertainty; at the data sheet's values it is not.
TEST(LaboratoryExamples, TheDielectricReflectionImportedFromTouchstoneAgreesWithTheModelAtItsGeneratingParameters)
{
    Fixture f("d-dielectric-reflection.resonant");
    const json report = f.import("data/d-s11.s1p", "st-dielectric", "calibration");
    ASSERT_TRUE(report.value("accepted", false)) << report.dump().substr(0, 600);
    EXPECT_EQ(report["format"], "touchstone");
    EXPECT_EQ(report["provenance"], "synthetic");
    const std::string s11 = Fixture::datasetOf(report);
    auto record = f.s.laboratory.dataset(f.local(), s11, 0);
    ASSERT_TRUE(record) << record.error().message;
    EXPECT_EQ(record.value()["record"]["quantity"]["quantity"], "s-parameter");
    EXPECT_EQ(record.value()["record"]["acquisition"]["touchstone"]["format"], "DB");
    EXPECT_EQ(record.value()["record"]["acquisition"]["touchstone"]["frequencyUnit"], "GHZ");

    // The same numbers as the CSV run, to the precision the file is written with.
    const json csv = f.import("data/d-s11.csv", "st-dielectric", "raw");
    auto fromCsv = f.s.laboratory.compare(f.local(), {{"id", "cmp-formats"}, {"study", "st-dielectric"}, {"kind", "response"},
                                                       {"measured", s11}, {"predicted", {{"dataset", Fixture::datasetOf(csv)}}}});
    ASSERT_TRUE(fromCsv) << fromCsv.error().message;
    const json& same = fromCsv.value().result["result"]["base"];
    EXPECT_EQ(same["points"], 201);
    EXPECT_LT(same["maxMagnitudeErrorDb"].get<double>(), 1e-5) << same.dump();
    EXPECT_LT(same["rmsPhaseErrorDeg"].get<double>(), 1e-4) << same.dump();

    const json model = f.s.laboratory.study(f.local(), "st-dielectric").value()["conditions"]["model"];
    auto generating = f.s.laboratory.compare(f.local(), {{"id", "cmp-generating"}, {"study", "st-dielectric"}, {"kind", "response"}, {"measured", s11},
                                                         {"predicted", {{"model", model["id"]}, {"configuration", model["configuration"]},
                                                                        {"parameters", {{"sheet.permittivity", 4.2}, {"sheet.lossTangent", 0.02}}}}}});
    ASSERT_TRUE(generating) << generating.error().message;
    const json& r = generating.value().result;
    EXPECT_EQ(r["verdict"], "consistent within the combined uncertainty") << r["result"].dump().substr(0, 400);
    EXPECT_EQ(r["result"]["base"]["points"], 201);
    EXPECT_GE(r["result"]["fractionWithinCombined"].get<double>(), 0.91);
    auto sheet = f.s.laboratory.compare(f.local(), {{"id", "cmp-data-sheet"}, {"study", "st-dielectric"}, {"kind", "response"}, {"measured", s11},
                                                    {"predicted", {{"model", model["id"]}, {"configuration", model["configuration"]}}}});
    ASSERT_TRUE(sheet) << sheet.error().message;
    EXPECT_EQ(sheet.value().result["verdict"].get<std::string>().rfind("inconsistent", 0), 0u) << sheet.value().result["verdict"];
}

// Example h (REQ-CHAT-20261128-009, RES-LAB-019, -020): a thermoelectric module across
// domains - Seebeck coefficient and resistivity calibrated from a load sweep and validated on
// a repeat, the temperature profile through its spreader against layered conduction, and its
// energy by domain, the synthetic data named.
TEST(LaboratoryExamples, ThermoelectricBenchAcrossDomains)
{
    Fixture f("h-thermoelectric-bench.resonant");
    auto files = importStudy(f, "st-teg");
    const json st = f.s.laboratory.study(f.local(), "st-teg").value();
    const std::string sweep = Fixture::datasetOf(files["calibration"][0]), repeat = Fixture::datasetOf(files["validation"][0]);
    const std::string profile = Fixture::datasetOf(files["raw"][0]);
    const json cal = f.calibrate({{"id", "cal-teg"}, {"study", "st-teg"}, {"model", "electrical.thermoelectric-generator"},
                                  {"configuration", st["conditions"]["teg"]},
                                  {"parameters", {{{"id", "seebeckP"}}, {{"id", "resistivityP"}}}}, {"datasets", {sweep}}, {"observable", "value"}});
    ASSERT_EQ(cal["status"], "calibrated") << cal.dump().substr(0, 800);
    // The generator's values within three standard errors (the two are correlated: one noise
    // realization moves both).
    for (const auto& [id, truth] : std::vector<std::pair<std::string, double>>{{"seebeckP", 2.1e-4}, {"resistivityP", 1.2e-5}}) {
        const json* p = parameter(cal, id);
        ASSERT_NE(p, nullptr) << id;
        EXPECT_LE(std::abs((*p)["estimate"].get<double>() - truth), 3.0 * (*p)["standardError"].get<double>()) << p->dump();
        EXPECT_EQ((*p)["identifiability"], "identified") << id;
    }
    EXPECT_NE(cal["notes"].dump().find("synthetic"), std::string::npos);
    // Independent data only.
    auto same = f.s.laboratory.validate(f.local(), "cal-teg", {sweep}, "val-same");
    ASSERT_FALSE(same);
    EXPECT_NE(same.error().message.find("not independent"), std::string::npos);
    auto val = f.s.laboratory.validate(f.local(), "cal-teg", {repeat}, "val-teg");
    ASSERT_TRUE(val) << val.error().message;
    EXPECT_EQ(val.value().result["status"], "validated within uncertainty") << val.value().result.dump().substr(0, 800);
    // The model predicting a current is not fitted to a voltage.
    json current = st["conditions"]["teg"];
    current["output"] = "current";
    auto wrong = f.s.laboratory.calibrate(f.local(), {{"model", "electrical.thermoelectric-generator"}, {"configuration", current},
                                                      {"parameters", {{{"id", "seebeckP"}}}}, {"datasets", {sweep}}, {"observable", "value"}});
    ASSERT_TRUE(wrong);
    ASSERT_TRUE(f.waitForJobs());
    auto view = f.s.jobs.get(f.local(), wrong.value().id);
    EXPECT_EQ(view.value().state, "failed");
    ASSERT_TRUE(view.value().error.has_value());
    EXPECT_NE(view.value().error->message.find("measures voltage"), std::string::npos) << view.value().error->message;

    // The temperature profile: a sweep over depth against steady layered conduction.
    auto cmp = f.s.laboratory.compare(f.local(), {{"study", "st-teg"}, {"kind", "sweep"}, {"measured", profile},
                                                  {"predicted", {{"model", "thermal.layered-conduction"}, {"configuration", st["conditions"]["profile"]}}}});
    ASSERT_TRUE(cmp) << cmp.error().message;
    EXPECT_EQ(cmp.value().result["verdict"], "consistent within the combined uncertainty") << cmp.value().result.dump().substr(0, 800);
    EXPECT_EQ(cmp.value().result["result"]["axis"]["quantity"], "displacement");
    // The gradient is not a temperature.
    json gradient = st["conditions"]["profile"];
    gradient["output"] = "gradient";
    auto refused = f.s.laboratory.compare(f.local(), {{"kind", "sweep"}, {"measured", profile},
                                                      {"predicted", {{"model", "thermal.layered-conduction"}, {"configuration", gradient}}}});
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.error().message.find("temperature-gradient"), std::string::npos) << refused.error().message;

    // Energy by domain: the electrical term from the synthetic load sweep.
    json balance = st["conditions"]["balance"];
    balance["terms"][1]["datasets"] = {sweep};
    auto b = f.s.laboratory.energyBalance(f.local(), balance);
    ASSERT_TRUE(b) << b.error().message;
    const json cross = b.value()["crossDomain"];
    EXPECT_EQ(cross["closure"], "verified") << cross.dump().substr(0, 800);
    EXPECT_EQ(cross["synthetic"], json::array({"electrical"}));
    ASSERT_EQ(cross["conversions"].size(), 1u);
    EXPECT_EQ(cross["conversions"][0]["from"], json::array({"thermal"}));
    EXPECT_EQ(cross["conversions"][0]["to"], "electrical");
    EXPECT_NEAR(cross["conversions"][0]["fraction"].get<double>(), 1.91 / 44.3, 1e-12);
    EXPECT_NE(cross["markdown"].get<std::string>().find("Synthetic data"), std::string::npos);
    // A dataset the project does not hold is named.
    balance["terms"][0]["datasets"] = {"no-such-dataset"};
    EXPECT_NE(f.s.laboratory.energyBalance(f.local(), balance).value()["crossDomain"]["notes"].dump().find("not in the project"), std::string::npos);
}
