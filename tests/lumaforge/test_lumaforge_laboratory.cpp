// LumaForge's laboratory (REQ-CHAT-20261206-028; RES-LUMA-032, RES-LUMA-033, RES-OFAB-009,
// RES-OFAB-010): experiments created from a design with its forward simulation's prediction,
// measurement files imported with their provenance, analyses compared with the prediction, the
// history kept, experiments compared side by side and reported, calibration runs and their
// deviations applied to a calibration; all through the service as automation reaches them.
//
// Every measurement here is SYNTHETIC: written by the test from the prediction (a camera frame of
// the predicted orders, the predicted far field displaced) and imported with provenance
// "synthetic"; no part was made and nothing was measured on a bench.
#include "LumaLaboratory.h"
#include "LaboratoryOperations.h"
#include "LumaForgeService.h"

#include "optics/OpticalMeasurement.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace lumaforge;
using nlohmann::json;
namespace fs = std::filesystem;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.14159265358979323846;

struct LabDir {
    fs::path path;
    LabDir() : path(fs::temp_directory_path() / ("lumaforge-lab-" + std::to_string(::getpid()) + "-" + std::to_string(std::rand())))
    {
        fs::create_directories(path);
    }
    ~LabDir()
    {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

json ok(const json& reply)
{
    EXPECT_TRUE(reply.value("ok", false)) << reply.dump().substr(0, 800);
    return reply.value("result", json());
}

std::string errorOf(const json& reply)
{
    return reply.value("error", json::object()).value("message", std::string());
}

std::string base64(const std::string& in)
{
    static const char* chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int value = 0, bits = -6;
    for (unsigned char c : in) {
        value = (value << 8) + c;
        bits += 8;
        while (bits >= 0) {
            out.push_back(chars[(value >> bits) & 0x3f]);
            bits -= 6;
        }
    }
    if (bits > -6)
        out.push_back(chars[((value << 8) >> (bits + 8)) & 0x3f]);
    while (out.size() % 4)
        out.push_back('=');
    return out;
}

// A 16-bit PGM (first row the top) of a raster scaled to `top`.
std::string pgm16(const optics::Raster& r, double top)
{
    double peak = 0.0;
    for (double v : r.v)
        peak = std::max(peak, v);
    std::string s = "P5\n" + std::to_string(r.nx) + " " + std::to_string(r.ny) + "\n65535\n";
    for (int j = r.ny - 1; j >= 0; --j)
        for (int i = 0; i < r.nx; ++i) {
            const auto v = static_cast<unsigned>(std::lround(std::clamp(r.at(i, j) / peak * top, 0.0, 65535.0)));
            s.push_back(char(v >> 8));
            s.push_back(char(v & 0xff));
        }
    return s;
}

// A diffractive grating project: 10° first order at 633 nm, binary (two levels) so that its
// zeroth and first orders both carry light.
void openGrating(LumaForgeService& service, double deflectionDeg = 10.0)
{
    ok(service.call("project.new", {{"name", "Lab grating"}, {"kind", "diffractive"}}));
    json design = ok(service.call("diffractive.get"))["design"];
    design["goal"] = "grating";
    design["target"]["deflection"] = deflectionDeg * kPi / 180.0;
    design["levels"] = 2;
    ok(service.call("diffractive.set", {{"design", design}}));
}

// A synthetic camera frame of the experiment's predicted orders on a screen `distance` away.
optics::Raster cameraOfOrders(const json& experiment, double distance, double pixel, int nx, int ny)
{
    optics::Raster r(nx, ny, 0.0);
    for (const json& o : experiment["prediction"]["simulation"]["orders"]) {
        if (!o.value("propagating", false) || o.value("efficiency", 0.0) < 1e-4)
            continue;
        const double sx = std::sin(o.value("angleX", 0.0)), sy = std::sin(o.value("angleY", 0.0));
        const double sz = std::sqrt(1.0 - sx * sx - sy * sy);
        const double x = 0.5 * nx + distance * sx / sz / pixel, y = 0.5 * ny + distance * sy / sz / pixel;
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                r.at(i, j) += o.value("efficiency", 0.0) * std::exp(-(std::pow(i + 0.5 - x, 2) + std::pow(j + 0.5 - y, 2)) / (2.0 * 2.5 * 2.5));
    }
    for (double& v : r.v)
        v += 0.002;  // a camera's dark level
    return r;
}

const json* analysisOf(const json& experiment, const std::string& kind)
{
    const json* found = nullptr;
    for (const json& a : experiment["analyses"])
        if (a.value("kind", std::string()) == kind)
            found = &a;
    return found;
}

}  // namespace

TEST(LumaService, LaboratoryExperimentsArePredictedMeasuredAnalysedAndKept)
{
    LabDir dir;
    LumaForgeService service;
    EXPECT_EQ(operationAccess("experiment.create"), "modify");
    EXPECT_EQ(operationAccess("measurement.analyze"), "modify");
    EXPECT_EQ(operationAccess("experiment.list"), "read");
    EXPECT_EQ(operationAccess("experiment.report"), "read");
    EXPECT_EQ(requiredAccess("measurement.import", {{"path", "/x.png"}}), "files");
    EXPECT_EQ(requiredAccess("experiment.report", {{"directory", "/x"}}), "files");
    EXPECT_EQ(requiredAccess("calibration.apply", {{"scope", "user"}}), "files");
    EXPECT_NE(errorOf(service.call("experiment.create")).find("no project"), std::string::npos);

    openGrating(service);
    ok(service.call("fabrication.select", {{"process", "uv-laser"}, {"device", "uv-laser-generic"}, {"material", "pmma"}}));
    json e = ok(service.call("experiment.create", {{"name", "Grating, first coupon"}, {"conditions", {{"distance", 0.02}}}}));
    const std::string id = e.value("id", std::string());
    EXPECT_EQ(id.rfind("exp-", 0), 0u);
    EXPECT_EQ(e["revision"], 1);
    EXPECT_EQ(e["status"], "planned");
    // The design as it was, and its prediction from the forward simulation.
    EXPECT_EQ(e["design"]["kind"], "diffractive");
    EXPECT_EQ(e["design"]["goal"], "grating");
    EXPECT_EQ(e["design"]["fingerprint"].get<std::string>().size(), 64u);
    EXPECT_EQ(e["simulation"]["fingerprint"].get<std::string>().size(), 64u);
    EXPECT_NEAR(e["source"]["wavelength"].get<double>(), 633e-9, 1e-15);
    EXPECT_EQ(e["process"], "uv-laser");
    EXPECT_EQ(e["device"]["id"], "uv-laser-generic");
    EXPECT_EQ(e["material"], "pmma");
    const json& sim = e["prediction"]["simulation"];
    EXPECT_FALSE(sim["orders"].empty());
    EXPECT_GT(sim["figure"]["value"].get<double>(), 0.2);
    ASSERT_FALSE(e["prediction"]["views"].empty());
    for (const json& v : e["prediction"]["views"])
        EXPECT_TRUE(service.project().blobs.count(v["file"].get<std::string>())) << v.dump();

    // A synthetic camera frame of the predicted orders, imported with its provenance.
    const double distance = 0.02, pixel = 5e-6;
    const optics::Raster frame = cameraOfOrders(e, distance, pixel, 1400, 80);
    EXPECT_NE(errorOf(service.call("measurement.import", {{"experiment", id}, {"data", base64(pgm16(frame, 60000))}, {"fileName", "orders.pgm"}}))
                  .find("provenance"),
              std::string::npos);
    json imported = ok(service.call("measurement.import", {{"experiment", id},
                                                           {"data", base64(pgm16(frame, 60000))},
                                                           {"fileName", "orders.pgm"},
                                                           {"provenance", "synthetic"},
                                                           {"pixelPitch", pixel}}));
    const json m1 = imported["measurement"];
    EXPECT_EQ(m1["id"], "m1");
    EXPECT_EQ(m1["kind"], "image");
    EXPECT_EQ(m1["summary"]["bitDepth"], 16);
    EXPECT_EQ(m1["sha256"].get<std::string>().size(), 64u);
    EXPECT_TRUE(service.project().blobs.count(m1["file"].get<std::string>()));
    EXPECT_EQ(imported["revision"], 2);

    // The orders analysis against the prediction: the period, and the shares as predicted.
    json analysed = ok(service.call("measurement.analyze", {{"experiment", id}, {"kind", "orders"}, {"measurement", "m1"}}));
    const json& orders = analysed["analysis"]["result"];
    const double period = 633e-9 / std::sin(10.0 * kPi / 180.0);
    EXPECT_NEAR(orders["periodX"].get<double>(), period, 0.01 * period);
    bool firstCompared = false;
    for (const json& row : analysed["analysis"]["comparison"]["orders"])
        if (row["order"] == "1,0" && row["predictedShare"].is_number()) {
            EXPECT_NEAR(row["measuredShare"].get<double>(), row["predictedShare"].get<double>(), 0.05);
            firstCompared = true;
        }
    EXPECT_TRUE(firstCompared);
    EXPECT_TRUE(analysed["measured"].contains("grating period along x"));
    bool saysSynthetic = false;
    for (const json& s : analysed["analysis"]["statements"])
        saysSynthetic = saysSynthetic || s.get<std::string>().find("synthetic") != std::string::npos;
    EXPECT_TRUE(saysSynthetic);

    // The predicted far field, displaced, as a synthetic CSV "measurement": the reconstruction
    // compares it after registration.
    auto predicted = predictedRaster(ok(service.call("experiment.get", {{"id", id}})), "far-field",
                                     [&](const std::string& p) -> const std::string* {
                                         auto it = service.project().blobs.find(p);
                                         return it == service.project().blobs.end() ? nullptr : &it->second;
                                     });
    ASSERT_TRUE(predicted) << predicted.message();
    const optics::Raster shifted = optics::translated(predicted.value(), 3.0, -2.0);
    ok(service.call("measurement.import", {{"experiment", id},
                                           {"data", base64(optics::measurementGridCsv(shifted, {{"provenance", "synthetic"}}))},
                                           {"fileName", "far-field.csv"},
                                           {"provenance", "synthetic"}}));
    json rec = ok(service.call("measurement.analyze", {{"experiment", id},
                                                      {"kind", "reconstruction"},
                                                      {"measurement", "m2"},
                                                      {"settings", {{"view", "far-field"}, {"background", "none"}}}}));
    EXPECT_GT(rec["analysis"]["comparison"]["ncc"].get<double>(), 0.95);
    EXPECT_NEAR(rec["analysis"]["result"]["registration"]["dx"].get<double>(), 3.0, 0.3);
    const std::string errorFile = rec["analysis"]["files"]["error"]["file"];
    EXPECT_TRUE(service.project().blobs.count(errorFile));

    // A value measured by hand against the design's figure of merit.
    const std::string figureName = sim["figure"]["name"];
    json scalar = ok(service.call("measurement.analyze", {{"experiment", id},
                                                         {"kind", "scalar"},
                                                         {"settings", {{"quantity", figureName}, {"value", 0.3}, {"standard", 0.02},
                                                                       {"provenance", "synthetic"}}}}));
    EXPECT_TRUE(scalar["analysis"]["comparison"].contains("verdict"));

    // Without recording, nothing changes.
    const int before = ok(service.call("experiment.get", {{"id", id}}))["revision"];
    ok(service.call("measurement.analyze", {{"experiment", id}, {"kind", "image"}, {"measurement", "m1"}, {"record", false}}));
    EXPECT_EQ(ok(service.call("experiment.get", {{"id", id}}))["revision"], before);

    // The making recorded: a new revision, the earlier one in the history.
    json updated = ok(service.call("experiment.update", {{"id", id},
                                                        {"changes", {{"fabricationDate", "2026-12-07"},
                                                                     {"processSettings", {{"power", 1.5}, {"speed", 0.2}, {"passes", 3}}},
                                                                     {"notes", "Cut in one session."}}}}));
    EXPECT_EQ(updated["revision"], before + 1);
    EXPECT_EQ(updated["history"].size(), std::size_t(before));
    EXPECT_EQ(updated["processSettings"]["passes"], 3);
    EXPECT_NE(errorOf(service.call("experiment.update", {{"id", id}, {"changes", {{"measurements", json::array()}}}})).find("never edited"),
              std::string::npos);
    EXPECT_NE(errorOf(service.call("experiment.update", {{"id", id}, {"changes", {{"status", "finished"}}}})).find("status"),
              std::string::npos);
    // An earlier revision as it was.
    const json first = ok(service.call("experiment.get", {{"id", id}, {"revision", 1}}));
    EXPECT_EQ(first["revision"], 1);
    EXPECT_TRUE(first["measurements"].empty());

    // A changed design does not touch the experiment; it says the design has changed since.
    json design = ok(service.call("diffractive.get"))["design"];
    const double oldDeflection = design["target"]["deflection"];
    design["target"]["deflection"] = 15.0 * kPi / 180.0;
    ok(service.call("diffractive.set", {{"design", design}}));
    const json kept = ok(service.call("experiment.get", {{"id", id}}));
    EXPECT_TRUE(kept["designChanged"].get<bool>());
    EXPECT_DOUBLE_EQ(kept["design"]["snapshot"]["target"]["deflection"].get<double>(), oldDeflection);
    EXPECT_EQ(kept["analyses"].size(), 3u);
    ASSERT_NE(analysisOf(kept, "orders"), nullptr);
    EXPECT_EQ((*analysisOf(kept, "orders"))["inputs"][0], "m1");

    // A second experiment of the changed design, compared side by side.
    const json e2 = ok(service.call("experiment.create", {{"name", "Grating, 15°"}}));
    const json cmp = ok(service.call("experiment.compare", {{"a", id}, {"b", e2["id"]}}));
    bool fingerprintDiffers = false;
    for (const json& row : cmp["rows"])
        if (row["field"] == "design: fingerprint")
            fingerprintDiffers = !row["same"].get<bool>();
    EXPECT_TRUE(fingerprintDiffers);
    EXPECT_GT(cmp["differences"].get<int>(), 3);
    const json listed = ok(service.call("experiment.list"));
    EXPECT_EQ(listed["experiments"].size(), 2u);

    // Reports: markdown and html, and written with the record.
    const json md = ok(service.call("experiment.report", {{"id", id}}));
    const std::string text = md["report"];
    EXPECT_NE(text.find("# Grating, first coupon"), std::string::npos);
    EXPECT_NE(text.find(m1["sha256"].get<std::string>()), std::string::npos);
    EXPECT_NE(text.find("synthetic"), std::string::npos);
    EXPECT_NE(text.find("History"), std::string::npos);
    const json html = ok(service.call("experiment.report", {{"id", id}, {"format", "html"}, {"directory", (dir.path / "reports").string()}}));
    EXPECT_EQ(html["report"].get<std::string>().rfind("<!DOCTYPE html>", 0), 0u);
    ASSERT_EQ(html["files"].size(), 2u);
    for (const json& f : html["files"])
        EXPECT_TRUE(fs::exists(f.get<std::string>()));
    EXPECT_FALSE(service.call("experiment.report", {{"id", id}, {"format", "pdf"}}).value("ok", true));

    // Saved and opened again: the experiments, their files and their history come back intact.
    const fs::path file = dir.path / "lab.lumaforge";
    ok(service.call("project.save", {{"path", file.string()}}));
    LumaForgeService again;
    ok(again.call("project.open", {{"path", file.string()}}));
    const json back = ok(again.call("experiment.get", {{"id", id}}));
    EXPECT_EQ(back["revision"], updated["revision"].get<int>() + 0);
    EXPECT_EQ(back["measurements"].size(), 2u);
    EXPECT_TRUE(again.project().blobs.count(m1["file"].get<std::string>()));
    EXPECT_TRUE(again.project().blobs.count(errorFile));
    // The analysis reads the reopened file again.
    ok(again.call("measurement.analyze", {{"experiment", id}, {"kind", "beam"}, {"measurement", "m1"}}));
}

TEST(LumaService, CalibrationRunsGiveDeviationsThatRevisetheCalibration)
{
    LabDir dir;
    LumaForgeService service;
    service.setFabricationLibraryDirectory((dir.path / "library").string());
    openGrating(service);
    // Without a device the run is refused: a calibration is of a machine.
    ok(service.call("fabrication.select", {{"process", "uv-laser"}}));
    EXPECT_NE(errorOf(service.call("calibration.run", {{"artifact", "line-ladder"}, {"steps", json::array()}})).find("device"),
              std::string::npos);
    ok(service.call("fabrication.select", {{"process", "uv-laser"}, {"device", "uv-laser-generic"}, {"material", "pmma"}}));
    const json artifacts = ok(service.call("calibration.artifacts"));
    EXPECT_EQ(artifacts["artifacts"].size(), 11u);
    const json* lines = nullptr;
    for (const json& a : artifacts["artifacts"])
        if (a["id"] == "line-ladder")
            lines = &a;
    ASSERT_NE(lines, nullptr);
    EXPECT_FALSE((*lines)["measure"].get<std::string>().empty());
    const std::vector<double> widths = (*lines)["steps"];
    // The two narrowest lines did not stand; the others came out 2 µm wider (synthetic values).
    json steps = json::array({nullptr, nullptr});
    for (std::size_t k = 2; k < widths.size(); ++k)
        steps.push_back(widths[k] + 2e-6);
    const json run = ok(service.call("calibration.run", {{"artifact", "line-ladder"},
                                                         {"parameters", {{"power", 0.8}, {"speed", 0.05}, {"frequency", 40e3}}},
                                                         {"method", "optical microscope (synthetic values)"},
                                                         {"by", "test"},
                                                         {"steps", steps}}));
    const std::string id = run["id"];
    EXPECT_EQ(id.rfind("cal-", 0), 0u);
    EXPECT_EQ(run["kind"], "calibration");
    EXPECT_EQ(run["run"]["device"], "uv-laser-generic");
    EXPECT_EQ(run["run"]["parameters"]["power"], 0.8);
    EXPECT_FALSE(run["run"]["steps"][0]["present"].get<bool>());
    EXPECT_NEAR(run["deviation"]["bias"].get<double>(), 2e-6, 1e-12);
    ASSERT_EQ(run["deviation"]["measurements"].size(), 1u);
    EXPECT_NEAR(run["deviation"]["measurements"][0]["value"].get<double>(), widths[2] + 2e-6, 1e-12);
    EXPECT_TRUE(run["measured"].contains("minFeature"));

    // Applied: the calibration of this device, process and material gets its first revision.
    const json applied = ok(service.call("calibration.apply", {{"experiment", id}}));
    EXPECT_EQ(applied["calibration"]["revision"], 1);
    EXPECT_EQ(applied["calibration"]["device"], "uv-laser-generic");
    EXPECT_EQ(service.project().calibrations.size(), 1u);
    EXPECT_EQ(applied["experiment"]["applied"].size(), 1u);
    // The process resolved on the device now has the demonstrated feature, with its source.
    const json resolved = ok(service.call("fabrication.resolve"));
    EXPECT_NE(resolved.dump().find("demonstrated"), std::string::npos);

    // New measurements of the same coupon: a revised run, the earlier one kept.
    steps[2] = widths[2] + 1e-6;
    const json revised = ok(service.call("calibration.analyze", {{"experiment", id}, {"steps", steps}}));
    EXPECT_EQ(revised["revision"], 3);
    EXPECT_EQ(revised["history"].size(), 2u);
    // Applying again makes revision 2 of the calibration, revision 1 in its history.
    const json again = ok(service.call("calibration.apply", {{"experiment", id}}));
    EXPECT_EQ(again["calibration"]["revision"], 2);
    EXPECT_EQ(again["calibration"]["history"].size(), 1u);

    // Refused: a run with the wrong number of steps, an unknown artifact, a design experiment.
    EXPECT_FALSE(service.call("calibration.run", {{"artifact", "line-ladder"}, {"steps", {1e-6}}}).value("ok", true));
    EXPECT_FALSE(service.call("calibration.run", {{"artifact", "nothing"}, {"steps", json::array()}}).value("ok", true));
    const json design = ok(service.call("experiment.create", {{"predict", false}}));
    EXPECT_FALSE(service.call("calibration.apply", {{"experiment", design["id"]}}).value("ok", true));
    // The calibrated feature is demonstrated now: the next ladder is centred on it.
    const json next = ok(service.call("calibration.artifacts"))["artifacts"][0];
    EXPECT_EQ(next["id"], "line-ladder");
    EXPECT_NE(next["steps"].size(), widths.size());
    // A run that supports no value cannot be applied.
    json none = json::array();
    for (std::size_t k = 0; k < next["steps"].size(); ++k)
        none.push_back(nullptr);
    const json failed = ok(service.call("calibration.run", {{"artifact", "line-ladder"}, {"steps", none}}));
    EXPECT_TRUE(failed["deviation"]["measurements"].empty());
    EXPECT_NE(errorOf(service.call("calibration.apply", {{"experiment", failed["id"]}})).find("nothing to apply"), std::string::npos);
    // The report of a calibration run lists its steps.
    const std::string report = ok(service.call("experiment.report", {{"id", id}}))["report"];
    EXPECT_NE(report.find("Deviations"), std::string::npos);
}
