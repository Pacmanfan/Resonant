// The laboratory's experiment records (REQ-CHAT-20261206-028). See LumaLaboratory.h.
#include "LumaLaboratory.h"

#include "DiffractiveDesign.h"
#include "SimulationRecord.h"

#include "foundation/Id.h"
#include "foundation/Time.h"
#include "laboratory/Sha256.h"
#include "laboratory/Validation.h"
#include "optics/ImageFile.h"
#include "optics/OpticalMeasurement.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string extensionOf(const std::string& name)
{
    const auto dot = name.find_last_of('.');
    return dot == std::string::npos ? std::string() : lower(name.substr(dot + 1));
}

std::string safeName(const std::string& name)
{
    std::string out;
    for (char c : name.substr(name.find_last_of("/\\") == std::string::npos ? 0 : name.find_last_of("/\\") + 1))
        out.push_back(std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '_' ? c : '_');
    if (out.empty() || out[0] == '.')
        out = "file" + out;
    return out.substr(0, 80);
}

std::string bytesOf(const std::vector<double>& v)
{
    std::string s(v.size() * sizeof(double), '\0');
    if (!v.empty())
        std::memcpy(s.data(), v.data(), s.size());
    return s;
}

double number(const json& args, const char* key, double fallback)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_number())
        throw std::invalid_argument(std::string("'") + key + "' must be a number");
    return it->get<double>();
}

std::string text(const json& args, const char* key, const std::string& fallback = {})
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_string())
        throw std::invalid_argument(std::string("'") + key + "' must be a string");
    return it->get<std::string>();
}

std::string fixed(double v, int digits)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.*f", digits, v);
    return b;
}

std::string shownLength(double m)
{
    if (!std::isfinite(m))
        return "—";
    const double a = std::abs(m);
    if (a >= 1e-3)
        return fixed(m * 1e3, a >= 1e-2 ? 2 : 3) + " mm";
    if (a >= 1e-6 || a == 0.0)
        return fixed(m * 1e6, a >= 1e-5 ? 1 : 2) + " µm";
    return fixed(m * 1e9, 1) + " nm";
}

// The axis unit of a predicted view in metres ("x [µm]" → 1e-6), 0 for directions.
double metresPerUnit(const std::string& label)
{
    if (label.find("[µm]") != std::string::npos)
        return 1e-6;
    if (label.find("[mm]") != std::string::npos)
        return 1e-3;
    if (label.find("[nm]") != std::string::npos)
        return 1e-9;
    if (label.find("[m]") != std::string::npos)
        return 1.0;
    return 0.0;
}

json viewRecord(const DemoView& v, const std::string& file)
{
    const double mpu = metresPerUnit(v.xLabel);
    return {{"id", v.id},         {"title", v.title},   {"quantity", v.quantity}, {"unit", v.unit},
            {"normalization", v.normalization}, {"method", v.method}, {"nx", v.nx}, {"ny", v.ny},
            {"x0", v.x0},         {"dx", v.dx},         {"y0", v.y0},             {"dy", v.dy},
            {"xLabel", v.xLabel}, {"yLabel", v.yLabel}, {"axis", mpu > 0.0 ? "length" : "direction"},
            {"metresPerUnit", mpu}, {"file", file}};
}

std::string revisionOf(const LumaProject& p)
{
    return p.revisions.empty() ? std::string() : p.revisions.back().id;
}

json calibrationFor(const LumaProject& project, const std::string& device, const std::string& process, const std::string& material)
{
    for (const json& c : project.calibrations)
        if (c.value("device", std::string()) == device && c.value("process", std::string()) == process &&
            (material.empty() || c.value("material", std::string()) == material))
            return {{"id", c.value("id", std::string())}, {"revision", c.value("revision", 0)}};
    return nullptr;
}

json deviceFor(const LumaProject& project, const std::string& device)
{
    if (device.empty())
        return nullptr;
    for (const json& d : project.fabricationEngineering.value("devices", json::array()))
        if (d.value("id", std::string()) == device)
            return {{"id", device}, {"version", d.value("version", 1)}, {"origin", "project"}};
    return {{"id", device}, {"version", nullptr}, {"origin", "library"}};
}

}  // namespace

const json* findExperiment(const json& experiments, const std::string& id)
{
    if (!experiments.is_array())
        return nullptr;
    for (const json& e : experiments)
        if (e.is_object() && e.value("id", std::string()) == id)
            return &e;
    return nullptr;
}

std::string newExperimentId(const json& experiments, const std::string& prefix)
{
    for (;;) {
        std::string hex;
        const std::string raw = resonant::Id::generate().str();
        for (char c : raw)
            if (std::isxdigit(static_cast<unsigned char>(c)) && hex.size() < 8)
                hex.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        const std::string id = prefix + "-" + hex;
        if (!findExperiment(experiments, id))
            return id;
    }
}

json revisedExperiment(const json& previous, const json& changes, const std::string& summary)
{
    json next = previous;
    json old = previous;
    old.erase("history");
    if (!next.contains("history") || !next["history"].is_array())
        next["history"] = json::array();
    next["history"].push_back(old);
    for (const auto& [k, v] : changes.items())
        next[k] = v;
    next["revision"] = previous.value("revision", 1) + 1;
    next["modifiedUtc"] = resonant::utcNowIso8601();
    next["summary"] = summary;
    return next;
}

std::string designFingerprint(const LumaProject& project)
{
    json s = project.designSnapshot();
    s.erase("fabricationEngineering");
    return resonant::laboratory::sha256Hex(s.dump());
}

Result<ExperimentDraft> createDesignExperiment(const LumaProject& project, const json& selection, const json& args,
                                               resonant::compute::ThreadPool* pool)
{
    using R = Result<ExperimentDraft>;
    ExperimentDraft d;
    const std::string id = newExperimentId(project.experiments, "exp");
    const std::string now = resonant::utcNowIso8601();
    json e = {{"id", id},
              {"kind", "design"},
              {"name", text(args, "name", project.info.name + " — experiment")},
              {"createdUtc", now},
              {"modifiedUtc", now},
              {"revision", 1},
              {"status", "planned"},
              {"summary", "created from the design"},
              {"notes", text(args, "notes")},
              {"conditions", args.value("conditions", json::object())},
              {"processSettings", args.value("processSettings", json::object())},
              {"fabricationDate", text(args, "fabricationDate")},
              {"job", args.value("job", json::object())},
              {"measurements", json::array()},
              {"photographs", json::array()},
              {"analyses", json::array()},
              {"measured", json::object()},
              {"history", json::array()}};
    if (!e["conditions"].is_object() || !e["processSettings"].is_object() || !e["job"].is_object())
        return R::failure("'conditions', 'processSettings' and 'job' are objects");
    json design = {{"project", project.info.id},
                   {"projectName", project.info.name},
                   {"kind", project.kind},
                   {"revision", revisionOf(project)},
                   {"fingerprint", designFingerprint(project)}};
    const std::string process = selection.value("process", std::string()), device = selection.value("device", std::string()),
                      material = selection.value("material", std::string());
    e["process"] = process;
    e["device"] = deviceFor(project, device);
    e["material"] = material;
    e["calibration"] = device.empty() || process.empty() ? json(nullptr) : calibrationFor(project, device, process, material);
    json prediction = {{"statements", json::array()}};
    const bool predict = !args.contains("predict") || args["predict"].is_null() || args["predict"].get<bool>();
    if (project.kind == "diffractive" || project.kind == "hologram") {
        auto dd = diffractiveDesignFromJson(project.diffractive);
        if (!dd)
            return R::failure("the project's design: " + dd.message());
        const DiffractiveDesign& dsg = dd.value();
        design["snapshot"] = project.diffractive;
        design["goal"] = dsg.goal;
        e["source"] = {{"wavelength", dsg.wavelength}, {"beam", dsg.beam},          {"beamWaist", dsg.beamWaist},
                       {"incidence", dsg.incidence},   {"mode", dsg.mode},          {"environmentIndex", dsg.environmentIndex}};
        if (e["material"].get<std::string>().empty())
            e["material"] = dsg.material;
        if (e["process"].get<std::string>().empty())
            e["process"] = dsg.process;
        const json configuration = {{"function", "simulateDiffractive"}, {"preview", false}, {"design", project.diffractive}};
        e["simulation"] = {{"configuration", configuration}, {"fingerprint", resonant::laboratory::sha256Hex(configuration.dump())}};
        if (predict) {
            auto sim = simulateDiffractive(dsg, false, pool);
            if (!sim)
                return R::failure("the design's forward simulation failed: " + sim.message());
            const DiffractiveSimulation& s = sim.value();
            json views = json::array();
            for (const DemoView& v : s.views) {
                if (v.kind != "intensity" || v.ny < 2 || v.values.size() != v.nx * v.ny)
                    continue;
                const std::string file = "experiments/" + id + "/predicted/" + safeName(v.id) + ".f64";
                d.blobs[file] = bytesOf(v.values);
                views.push_back(viewRecord(v, file));
            }
            prediction["simulation"] = s.toJson(false);
            prediction["views"] = views;
            prediction["createdUtc"] = now;
            prediction["statements"].push_back("Predicted by the design's forward simulation (" + s.figureName + " " +
                                               fixed(s.figure, 3) + "), computed when the experiment was created.");
        }
    } else if (project.kind == "freeform") {
        design["snapshot"] = project.designSnapshot();
        e["source"] = toJson(project.light);
        e["simulation"] = nullptr;
        const json* run = latestSimulation(project);
        if (predict && run && simulationCurrent(project, *run)) {
            auto img = simulationImage(project, *run);
            if (img) {
                const ScreenImage& s = img.value();
                const std::string file = "experiments/" + id + "/predicted/screen.f64";
                d.blobs[file] = bytesOf(s.irradiance);
                DemoView v;
                v.id = "screen";
                v.title = "The traced picture on the screen";
                v.kind = "intensity";
                v.method = "the shared engine's ray trace";
                v.quantity = "irradiance";
                v.unit = "W/m²";
                v.nx = std::size_t(s.nx);
                v.ny = std::size_t(s.ny);
                v.dx = s.width / s.nx * 1e3;
                v.dy = s.height / s.ny * 1e3;
                v.x0 = -0.5 * s.width * 1e3 + 0.5 * v.dx;
                v.y0 = -0.5 * s.height * 1e3 + 0.5 * v.dy;
                v.xLabel = "x [mm]";
                v.yLabel = "y [mm]";
                prediction["views"] = json::array({viewRecord(v, file)});
                prediction["simulation"] = {{"id", run->value("id", std::string())}, {"summary", run->value("summary", json::object())}};
                e["simulation"] = {{"configuration", {{"function", "forward-simulation"}, {"run", run->value("id", std::string())}}},
                                   {"fingerprint", run->value("configurationHash", std::string())}};
                prediction["statements"].push_back("Predicted by the project's newest forward simulation (" +
                                                   run->value("id", std::string()) + "), current for this design.");
            }
        } else if (predict) {
            prediction["statements"].push_back("No prediction: the project has no forward simulation of its current design (simulate "
                                               "it, then create the experiment).");
        }
    } else {
        design["snapshot"] = project.diffractive;
        e["source"] = nullptr;
        e["simulation"] = nullptr;
        prediction["statements"].push_back("No prediction is recorded for a hybrid assembly's experiment: simulate the assembly in its "
                                           "workspace and enter the predicted values with the measured ones.");
    }
    e["design"] = design;
    e["prediction"] = prediction;
    d.experiment = e;
    return d;
}

Result<MeasurementFile> readMeasurementFile(const json& experiment, const std::string& bytes, const json& args)
{
    using R = Result<MeasurementFile>;
    if (bytes.empty())
        return R::failure("the measurement file is empty");
    if (bytes.size() > (std::size_t(256) << 20))
        return R::failure("the measurement file is larger than 256 MB");
    const std::string name = text(args, "fileName");
    if (name.empty())
        return R::failure("'fileName' (the original name) is required");
    const std::string ext = extensionOf(name);
    static const std::set<std::string> images = {"png", "jpg", "jpeg", "bmp", "tga", "pgm", "ppm", "pnm", "hdr", "gif", "psd"};
    std::string kind = lower(text(args, "kind"));
    if (kind.empty())
        kind = images.count(ext) ? "image" : (ext == "csv" || ext == "tsv" || ext == "txt") ? "grid" : "";
    if (kind != "image" && kind != "grid" && kind != "spectrum" && kind != "photograph")
        return R::failure("the measurement kind is image, grid, spectrum or photograph (not known for '." + ext + "')");
    const std::string provenance = lower(text(args, "provenance"));
    if (kind != "photograph" && provenance != "measured" && provenance != "synthetic")
        return R::failure("'provenance' is measured or synthetic: a measurement says which it is");
    std::size_t count = experiment.value("measurements", json::array()).size() + experiment.value("photographs", json::array()).size();
    const std::string mid = (kind == "photograph" ? "p" : "m") + std::to_string(count + 1);
    MeasurementFile f;
    f.path = "measurements/" + experiment.value("id", std::string("experiment")) + "/" + mid + "-" + safeName(name);
    f.bytes = bytes;
    json entry = {{"id", mid},
                  {"kind", kind},
                  {"file", f.path},
                  {"originalName", name},
                  {"bytes", bytes.size()},
                  {"sha256", resonant::laboratory::sha256Hex(bytes)},
                  {"provenance", provenance},
                  {"importedUtc", resonant::utcNowIso8601()},
                  {"conditions", args.value("conditions", json::object())},
                  {"note", text(args, "note")}};
    if (kind == "photograph") {
        auto img = optics::decodeImage(std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
        if (!img)
            return R::failure(name + ": " + img.message());
        entry["width"] = img.value().width;
        entry["height"] = img.value().height;
        entry["caption"] = text(args, "caption");
    } else if (kind == "spectrum") {
        auto s = optics::importSpectrum(bytes, name, provenance);
        if (!s)
            return R::failure(name + ": " + s.message());
        entry["summary"] = s.value().toJson(false);
    } else {
        optics::MeasurementImportOptions o;
        o.fileName = name;
        o.format = kind == "grid" ? (ext == "tsv" ? "tsv" : "csv") : "image";
        o.channel = text(args, "channel", "luminance");
        o.decodeSrgb = args.value("decodeSrgb", false);
        o.pixelPitch = number(args, "pixelPitch", 0.0);
        o.provenance = provenance;
        auto m = optics::importMeasurement(bytes, o);
        if (!m)
            return R::failure(name + ": " + m.message());
        entry["format"] = o.format;
        entry["channel"] = o.channel;
        entry["decodeSrgb"] = o.decodeSrgb;
        entry["pixelPitch"] = m.value().pixelPitch;
        entry["summary"] = m.value().toJson(false);
        entry["role"] = text(args, "role", "measurement");
        if (args.contains("z"))
            entry["z"] = number(args, "z", 0.0);
    }
    f.entry = entry;
    return f;
}

Result<optics::Raster> measurementRaster(const json& m, const BlobLookup& blobs, double* pixelPitch)
{
    using R = Result<optics::Raster>;
    const std::string kind = m.value("kind", std::string());
    if (kind != "image" && kind != "grid")
        return R::failure("the measurement '" + m.value("id", std::string()) + "' is not a picture (" + kind + ")");
    const std::string* bytes = blobs(m.value("file", std::string()));
    if (!bytes)
        return R::failure("the measurement's file '" + m.value("file", std::string()) + "' is missing from the project");
    if (resonant::laboratory::sha256Hex(*bytes) != m.value("sha256", std::string()))
        return R::failure("the measurement's file has changed since it was imported (its SHA-256 differs)");
    optics::MeasurementImportOptions o;
    o.fileName = m.value("originalName", std::string());
    o.format = m.value("format", std::string());
    o.channel = m.value("channel", std::string("luminance"));
    o.decodeSrgb = m.value("decodeSrgb", false);
    o.pixelPitch = m.value("pixelPitch", 0.0);
    o.provenance = m.value("provenance", std::string());
    auto r = optics::importMeasurement(*bytes, o);
    if (!r)
        return R::failure(r.message());
    if (pixelPitch)
        *pixelPitch = r.value().pixelPitch;
    return r.value().values;
}

Result<optics::Raster> predictedRaster(const json& experiment, const std::string& view, const BlobLookup& blobs, double* metresPerCell,
                                       std::string* chosen)
{
    using R = Result<optics::Raster>;
    const json views = experiment.value("prediction", json::object()).value("views", json::array());
    const json* found = nullptr;
    for (const json& v : views)
        if ((view.empty() && !found) || v.value("id", std::string()) == view)
            found = &v;
    if (view.empty())
        for (const json& v : views)
            if (v.value("id", std::string()) == "output") {
                found = &v;
                break;
            }
    if (!found)
        return R::failure(views.empty() ? "the experiment has no predicted picture" : "the experiment has no predicted picture '" + view + "'");
    const int nx = found->value("nx", 0), ny = found->value("ny", 0);
    const std::string* bytes = blobs(found->value("file", std::string()));
    if (!bytes || nx <= 0 || ny <= 0 || bytes->size() != std::size_t(nx) * std::size_t(ny) * sizeof(double))
        return R::failure("the predicted picture's file is missing or of another size");
    optics::Raster r(nx, ny);
    std::memcpy(r.v.data(), bytes->data(), bytes->size());
    if (metresPerCell)
        *metresPerCell = found->value("metresPerUnit", 0.0) * found->value("dx", 0.0);
    if (chosen)
        *chosen = found->value("id", std::string());
    return r;
}

namespace {

// A pointer into the experiment itself (never into a copy).
const json* measurementById(const json& experiment, const std::string& id)
{
    if (!experiment.is_object() || !experiment.contains("measurements") || !experiment["measurements"].is_array())
        return nullptr;
    for (const json& m : experiment["measurements"])
        if (m.is_object() && m.value("id", std::string()) == id)
            return &m;
    return nullptr;
}

json figure(double value, const std::string& unit, const std::string& analysis, double standard = 0.0)
{
    json j = {{"value", value}, {"unit", unit}, {"analysis", analysis}};
    if (standard > 0.0)
        j["standard"] = standard;
    return j;
}

Result<optics::Raster> cleaned(const optics::Raster& r, const json& settings, const json& experiment, const BlobLookup& blobs, json& applied)
{
    optics::BackgroundOptions b;
    b.method = text(settings, "background", "border");
    b.band = static_cast<int>(number(settings, "band", 0.0));
    b.percentile = number(settings, "percentile", 5.0);
    b.clampNegative = settings.value("clampNegative", false);
    optics::Raster dark;
    if (b.method == "dark") {
        const std::string id = text(settings, "dark");
        const json* m = measurementById(experiment, id);
        if (!m)
            return Result<optics::Raster>::failure("the dark frame '" + id + "' is not a measurement of this experiment");
        auto d = measurementRaster(*m, blobs);
        if (!d)
            return Result<optics::Raster>::failure(d.message());
        dark = d.take();
        b.dark = &dark;
    }
    optics::BackgroundCorrection c;
    auto out = optics::correctBackground(r, b, &c);
    if (out)
        applied = c.toJson();
    return out;
}

}  // namespace

Result<AnalysisDraft> analyzeExperiment(const json& experiment, const json& args, const BlobLookup& blobs)
{
    using R = Result<AnalysisDraft>;
    AnalysisDraft out;
    const std::string kind = text(args, "kind");
    const json settings = args.value("settings", json::object());
    const std::size_t count = experiment.value("analyses", json::array()).size();
    const std::string aid = "a" + std::to_string(count + 1);
    const std::string expId = experiment.value("id", std::string());
    json a = {{"id", aid}, {"kind", kind}, {"createdUtc", resonant::utcNowIso8601()}, {"settings", settings}, {"inputs", json::array()},
              {"statements", json::array()}, {"files", json::object()}};
    json& statements = a["statements"];
    const json prediction = experiment.value("prediction", json::object());
    const json simulation = prediction.value("simulation", json::object());
    auto oneMeasurement = [&](double* pitch) -> Result<optics::Raster> {
        const std::string id = text(args, "measurement");
        const json* m = measurementById(experiment, id);
        if (!m)
            return Result<optics::Raster>::failure(id.empty() ? std::string("'measurement' (an id of the experiment's measurements) is required")
                                                              : "the experiment has no measurement '" + id + "'");
        a["inputs"].push_back(id);
        if (m->value("provenance", std::string()) == "synthetic")
            statements.push_back("The measurement " + id + " is synthetic (stated at import): this analysis is not evidence of a made part.");
        return measurementRaster(*m, blobs, pitch);
    };
    if (kind == "image") {
        double pitch = 0.0;
        auto r = oneMeasurement(&pitch);
        if (!r)
            return R::failure(r.message());
        json bg;
        auto c = cleaned(r.value(), settings, experiment, blobs, bg);
        if (!c)
            return R::failure(c.message());
        const optics::ContrastStatistics stats = optics::contrastStatistics(r.value());
        auto f = optics::spatialFrequencies(c.value());
        json result = {{"background", bg}, {"contrast", stats.toJson()}, {"size", {r.value().nx, r.value().ny}}, {"pixelPitch", pitch}};
        if (f) {
            json fj = f.value().toJson();
            if (pitch > 0.0 && f.value().period > 0.0)
                fj["periodMetres"] = f.value().period * pitch;
            result["frequencies"] = fj;
            if (f.value().period > 0.0)
                out.measured["dominant period"] = pitch > 0.0 ? figure(f.value().period * pitch, "m", aid) : figure(f.value().period, "pixels", aid);
        }
        out.measured["Michelson contrast"] = figure(stats.michelson, "", aid);
        a["result"] = result;
    } else if (kind == "orders") {
        double pitch = 0.0;
        auto r = oneMeasurement(&pitch);
        if (!r)
            return R::failure(r.message());
        json bg;
        auto c = cleaned(r.value(), settings, experiment, blobs, bg);
        if (!c)
            return R::failure(c.message());
        const json conditions = experiment.value("conditions", json::object());
        optics::ScreenGeometry g;
        g.distance = number(settings, "distance", conditions.value("distance", 0.0));
        g.pixelPitch = number(settings, "pixelPitch", pitch > 0.0 ? pitch : conditions.value("pixelPitch", 0.0));
        g.wavelength = number(settings, "wavelength", experiment.value("source", json::object()).is_object()
                                                          ? experiment["source"].value("wavelength", 0.0)
                                                          : 0.0);
        g.periodX = number(settings, "periodX", 0.0);
        g.periodY = number(settings, "periodY", 0.0);
        if (settings.contains("zeroX") && settings.contains("zeroY")) {
            g.zeroX = number(settings, "zeroX", 0.0);
            g.zeroY = number(settings, "zeroY", 0.0);
        }
        if (g.periodX <= 0.0 && g.periodY <= 0.0)
            for (const json& o : simulation.value("orders", json::array())) {
                if (!o.value("propagating", false))
                    continue;
                optics::PredictedOrder p;
                p.mx = o.value("mx", 0);
                p.my = o.value("my", 0);
                p.sx = std::sin(o.value("angleX", 0.0));
                p.sy = std::sin(o.value("angleY", 0.0));
                p.efficiency = o.value("efficiency", -1.0);
                g.predicted.push_back(p);
            }
        optics::PeakOptions po;
        po.threshold = number(settings, "threshold", 0.02);
        po.separation = static_cast<int>(number(settings, "separation", 6.0));
        po.radius = static_cast<int>(number(settings, "radius", 0.0));
        auto o = optics::analyzeOrders(c.value(), g, po);
        if (!o)
            return R::failure(o.message());
        a["result"] = o.value().toJson();
        a["result"]["background"] = bg;
        json rows = json::array();
        for (const optics::MeasuredOrder& m : o.value().orders) {
            double predictedAngle = std::nan("");
            for (const optics::PredictedOrder& p : g.predicted)
                if (p.mx == m.mx && p.my == m.my)
                    predictedAngle = std::asin(std::clamp(p.sx, -1.0, 1.0));
            json row = {{"order", std::to_string(m.mx) + "," + std::to_string(m.my)},
                        {"measuredShare", m.share},
                        {"measuredAngleX", std::asin(std::clamp(m.sx, -1.0, 1.0))},
                        {"positionError", m.positionError}};
            row["predictedShare"] = m.predictedShare >= 0.0 ? json(m.predictedShare) : json(nullptr);
            row["predictedAngleX"] = std::isfinite(predictedAngle) ? json(predictedAngle) : json(nullptr);
            rows.push_back(row);
            if (m.mx == 1 && m.my == 0)
                out.measured["first-order share of the detected orders"] = figure(m.share, "", aid);
            if (m.mx == 0 && m.my == 0)
                out.measured["zeroth-order share of the detected orders"] = figure(m.share, "", aid);
        }
        a["comparison"] = {{"orders", rows}};
        if (o.value().periodX > 0.0)
            out.measured["grating period along x"] = figure(o.value().periodX, "m", aid, o.value().periodXSpread);
        if (o.value().periodY > 0.0)
            out.measured["grating period along y"] = figure(o.value().periodY, "m", aid, o.value().periodYSpread);
        for (const std::string& s : o.value().statements)
            statements.push_back(s);
        statements.push_back("Shares are of the detected orders' power; an efficiency of the incident power also needs the incident "
                             "power, measured on the same camera without the element.");
    } else if (kind == "beam") {
        double pitch = 0.0;
        auto r = oneMeasurement(&pitch);
        if (!r)
            return R::failure(r.message());
        pitch = number(settings, "pixelPitch", pitch);
        json bg;
        auto c = cleaned(r.value(), settings, experiment, blobs, bg);
        if (!c)
            return R::failure(c.message());
        auto b = optics::beamProfile(c.value(), pitch);
        if (!b)
            return R::failure(b.message());
        a["result"] = b.value().toJson();
        a["result"]["background"] = bg;
        const std::string unit = pitch > 0.0 ? "m" : "pixels";
        const double d4 = 0.5 * (b.value().d4SigmaX + b.value().d4SigmaY);
        out.measured["spot diameter (D4σ)"] = figure(d4, unit, aid);
        // The predicted spot by the same definition, on the predicted focal plane.
        double mpc = 0.0;
        auto p = predictedRaster(experiment, text(settings, "view", "focal-plane"), blobs, &mpc);
        if (p && mpc > 0.0 && pitch > 0.0) {
            auto pb = optics::beamProfile(p.value(), mpc);
            if (pb) {
                const double pd4 = 0.5 * (pb.value().d4SigmaX + pb.value().d4SigmaY);
                a["comparison"] = {{"predicted", pd4}, {"measured", d4}, {"ratio", pd4 > 0.0 ? d4 / pd4 : 0.0}, {"unit", "m"}};
            }
        } else {
            statements.push_back(pitch > 0.0 ? "The prediction has no focal-plane picture to compare with."
                                             : "Without the pixel pitch the spot is in pixels and is not compared with the prediction.");
        }
    } else if (kind == "focus") {
        std::vector<optics::Raster> frames;
        std::vector<double> z;
        double pitch = number(settings, "pixelPitch", 0.0);
        json list = args.value("frames", json::array());
        if (list.empty())
            for (const json& m : experiment.value("measurements", json::array()))
                if (m.value("role", std::string()) == "zstack" && m.contains("z"))
                    list.push_back({{"measurement", m.value("id", std::string())}, {"z", m["z"]}});
        if (list.size() < 2)
            return R::failure("a focus scan needs at least two frames: 'frames' [{measurement, z}] or measurements imported with role "
                              "zstack and their z");
        for (const json& f : list) {
            const std::string id = f.value("measurement", std::string());
            const json* m = measurementById(experiment, id);
            if (!m)
                return R::failure("the experiment has no measurement '" + id + "'");
            double p = 0.0;
            auto r = measurementRaster(*m, blobs, &p);
            if (!r)
                return R::failure(r.message());
            if (pitch <= 0.0)
                pitch = p;
            frames.push_back(r.take());
            z.push_back(number(f, "z", 0.0));
            a["inputs"].push_back(id);
            if (m->value("provenance", std::string()) == "synthetic" && a["inputs"].size() == 1)
                statements.push_back("The frames are synthetic (stated at import): this analysis is not evidence of a made part.");
        }
        optics::BackgroundOptions b;
        b.method = text(settings, "background", "border");
        auto s = optics::focusFromStack(frames, z, pitch, b);
        if (!s)
            return R::failure(s.message());
        a["result"] = s.value().toJson();
        const std::string unit = pitch > 0.0 ? "m" : "pixels";
        out.measured["focal position"] = figure(s.value().focus, "m", aid);
        out.measured["waist (D4σ)"] = figure(s.value().waist, unit, aid);
        const double f = simulation.value("focus", json::object()).value("focalLength", 0.0);
        if (f > 0.0)
            a["comparison"] = {{"predictedFocalLength", f}, {"measuredFocus", s.value().focus}, {"difference", s.value().focus - f},
                               {"relative", (s.value().focus - f) / f}};
        statements.push_back("The frames' z are distances from the element as entered; the focus is " + s.value().method + ".");
    } else if (kind == "reconstruction") {
        double pitch = 0.0;
        auto r = oneMeasurement(&pitch);
        if (!r)
            return R::failure(r.message());
        pitch = number(settings, "pixelPitch", pitch);
        json bg;
        auto c = cleaned(r.value(), settings, experiment, blobs, bg);
        if (!c)
            return R::failure(c.message());
        double mpc = 0.0;
        std::string chosen;
        auto p = predictedRaster(experiment, text(settings, "view"), blobs, &mpc, &chosen);
        if (!p)
            return R::failure(p.message());
        optics::Raster predicted = p.take();
        const optics::Raster& measured = c.value();
        bool scaled = false;
        if (pitch > 0.0 && mpc > 0.0) {
            // The prediction sampled at the measured pixels' positions, both centred.
            optics::Raster onGrid(measured.nx, measured.ny, 0.0);
            for (int j = 0; j < measured.ny; ++j)
                for (int i = 0; i < measured.nx; ++i) {
                    const double x = (i + 0.5 - 0.5 * measured.nx) * pitch / mpc + 0.5 * predicted.nx;
                    const double y = (j + 0.5 - 0.5 * measured.ny) * pitch / mpc + 0.5 * predicted.ny;
                    onGrid.at(i, j) = optics::sampleBilinear(predicted, x, y);
                }
            predicted = onGrid;
            scaled = true;
        } else {
            statements.push_back("The measured picture is taken to frame the predicted one exactly (no pixel pitch or no physical "
                                 "scale of the prediction): the prediction is resampled over the same rectangle.");
        }
        optics::ReconstructionOptions ro;
        ro.registerShift = settings.value("register", true);
        auto cmp = optics::compareReconstruction(measured, predicted, ro);
        if (!cmp)
            return R::failure(cmp.message());
        const std::string file = "experiments/" + expId + "/analysis/" + aid + "-error.f64";
        out.blobs[file] = bytesOf(cmp.value().error.v);
        a["files"] = {{"error", {{"file", file}, {"nx", cmp.value().error.nx}, {"ny", cmp.value().error.ny}}}};
        a["result"] = cmp.value().toJson(false);
        a["result"]["background"] = bg;
        a["result"]["view"] = chosen;
        a["result"]["physicalScale"] = scaled;
        out.measured["reconstruction NCC"] = figure(cmp.value().metrics.ncc, "", aid);
        out.measured["reconstruction SSIM"] = figure(cmp.value().metrics.ssim, "", aid);
        a["comparison"] = cmp.value().metrics.toJson();
        statements.push_back("Compared after a translation (phase correlation) of " + fixed(cmp.value().registration.dx, 2) + ", " +
                             fixed(cmp.value().registration.dy, 2) + " pixels; the measurement was scaled to the prediction's total.");
    } else if (kind == "spectrum") {
        const std::string id = text(args, "measurement");
        const json* m = measurementById(experiment, id);
        if (!m || m->value("kind", std::string()) != "spectrum")
            return R::failure("'measurement' is the id of an imported spectrum");
        a["inputs"].push_back(id);
        const std::string* bytes = blobs(m->value("file", std::string()));
        if (!bytes)
            return R::failure("the spectrum's file is missing from the project");
        auto s = optics::importSpectrum(*bytes, m->value("originalName", std::string()), m->value("provenance", std::string()));
        if (!s)
            return R::failure(s.message());
        auto sum = optics::summarizeSpectrum(s.value());
        if (!sum)
            return R::failure(sum.message());
        a["result"] = {{"spectrum", s.value().toJson(false)}, {"summary", sum.value().toJson()}};
        out.measured["peak wavelength"] = figure(sum.value().peakWavelength, "m", aid);
        if (sum.value().fwhm > 0.0)
            out.measured["spectral FWHM"] = figure(sum.value().fwhm, "m", aid);
        const json ps = simulation.value("metrics", json::object()).value("spectrum", json());
        if (ps.is_object() && ps.contains("wavelength") && ps.contains("value")) {
            optics::MeasuredSpectrum p;
            p.wavelength = ps["wavelength"].get<std::vector<double>>();
            p.value = ps["value"].get<std::vector<double>>();
            auto cmp = optics::compareSpectra(s.value(), p);
            if (cmp)
                a["comparison"] = cmp.value().toJson();
        } else {
            statements.push_back("The prediction has no spectrum to compare with: the summary is the measurement's alone.");
        }
        if (m->value("provenance", std::string()) == "synthetic")
            statements.push_back("The spectrum is synthetic (stated at import).");
    } else if (kind == "scalar") {
        const std::string quantity = text(settings, "quantity");
        if (quantity.empty() || !settings.contains("value"))
            return R::failure("a scalar measurement needs 'quantity' and 'value' (and 'unit', 'standard' for its uncertainty)");
        resonant::laboratory::ScalarValue mv;
        mv.value = number(settings, "value", 0.0);
        mv.standard = number(settings, "standard", 0.0);
        mv.unit = text(settings, "unit");
        mv.label = quantity;
        json result = {{"quantity", quantity}, {"value", mv.value}, {"unit", mv.unit}, {"standard", mv.standard},
                       {"provenance", text(settings, "provenance", "measured")}};
        // The prediction: given, or the design's figure of merit when the quantity is its name.
        double predicted = std::nan("");
        if (settings.contains("predicted"))
            predicted = number(settings, "predicted", 0.0);
        else if (simulation.contains("figure") && simulation["figure"].value("name", std::string()) == quantity)
            predicted = simulation["figure"].value("value", 0.0);
        if (std::isfinite(predicted)) {
            resonant::laboratory::ScalarValue pv;
            pv.value = predicted;
            pv.standard = number(settings, "predictedStandard", 0.0);
            pv.unit = mv.unit;
            pv.label = quantity + " (predicted)";
            auto cmp = resonant::laboratory::compareScalars(mv, pv);
            if (cmp)
                a["comparison"] = cmp.value().toJson();
        } else {
            statements.push_back("No predicted value for '" + quantity + "': recorded without a comparison.");
        }
        a["result"] = result;
        out.measured[quantity] = figure(mv.value, mv.unit, aid, mv.standard);
        if (result["provenance"] == "synthetic")
            statements.push_back("The value is synthetic (stated): not evidence of a made part.");
    } else {
        return R::failure("the analysis kind is image, orders, beam, focus, reconstruction, spectrum or scalar, not '" + kind + "'");
    }
    out.analysis = a;
    return out;
}

json compareExperiments(const json& a, const json& b)
{
    json rows = json::array();
    auto row = [&](const std::string& field, const json& x, const json& y) {
        rows.push_back({{"field", field}, {"a", x}, {"b", y}, {"same", x == y}});
    };
    auto at = [](const json& e, std::initializer_list<const char*> path) {
        const json* p = &e;
        for (const char* k : path) {
            if (!p->is_object() || !p->contains(k))
                return json(nullptr);
            p = &(*p)[k];
        }
        return *p;
    };
    for (const char* f : {"name", "kind", "status", "revision", "createdUtc", "modifiedUtc"})
        row(f, at(a, {f}), at(b, {f}));
    row("design: project", at(a, {"design", "projectName"}), at(b, {"design", "projectName"}));
    row("design: kind", at(a, {"design", "kind"}), at(b, {"design", "kind"}));
    row("design: goal", at(a, {"design", "goal"}), at(b, {"design", "goal"}));
    row("design: revision", at(a, {"design", "revision"}), at(b, {"design", "revision"}));
    row("design: fingerprint", at(a, {"design", "fingerprint"}), at(b, {"design", "fingerprint"}));
    row("simulation: fingerprint", at(a, {"simulation", "fingerprint"}), at(b, {"simulation", "fingerprint"}));
    row("artifact", at(a, {"artifact", "id"}), at(b, {"artifact", "id"}));
    for (const char* f : {"source", "material", "process", "device", "calibration", "job", "fabricationDate"})
        row(f, at(a, {f}), at(b, {f}));
    std::set<std::string> keys;
    for (const char* section : {"processSettings", "conditions", "measured"}) {
        keys.clear();
        for (const json* e : {&a, &b})
            if (e->contains(section) && (*e)[section].is_object())
                for (const auto& [k, v] : (*e)[section].items())
                    keys.insert(k);
        for (const std::string& k : keys) {
            json x = at(a, {section, k.c_str()}), y = at(b, {section, k.c_str()});
            if (std::string(section) == "measured") {
                x = x.is_object() ? x.value("value", json()) : x;
                y = y.is_object() ? y.value("value", json()) : y;
            }
            row(std::string(section) + ": " + k, x, y);
        }
    }
    row("predicted figure", at(a, {"prediction", "simulation", "figure"}), at(b, {"prediction", "simulation", "figure"}));
    row("measurements", a.value("measurements", json::array()).size(), b.value("measurements", json::array()).size());
    row("photographs", a.value("photographs", json::array()).size(), b.value("photographs", json::array()).size());
    row("analyses", a.value("analyses", json::array()).size(), b.value("analyses", json::array()).size());
    if (a.contains("deviation") || b.contains("deviation")) {
        row("deviation: bias", at(a, {"deviation", "bias"}), at(b, {"deviation", "bias"}));
        row("deviation: rms", at(a, {"deviation", "rms"}), at(b, {"deviation", "rms"}));
    }
    return {{"a", a.value("id", std::string())}, {"b", b.value("id", std::string())}, {"rows", rows},
            {"differences", std::count_if(rows.begin(), rows.end(), [](const json& r) { return !r["same"].get<bool>(); })}};
}

namespace {

std::string escape(const std::string& s)
{
    std::string o;
    for (char c : s) {
        switch (c) {
        case '&': o += "&amp;"; break;
        case '<': o += "&lt;"; break;
        case '>': o += "&gt;"; break;
        case '"': o += "&quot;"; break;
        default: o.push_back(c);
        }
    }
    return o;
}

std::string shown(const json& v)
{
    if (v.is_null())
        return "—";
    if (v.is_string())
        return v.get<std::string>().empty() ? "—" : v.get<std::string>();
    if (v.is_number_float()) {
        char b[48];
        std::snprintf(b, sizeof b, "%.6g", v.get<double>());
        return b;
    }
    // An object as "key value, ..." (nested values by the same rule), null fields left out.
    if (v.is_object()) {
        std::string out;
        for (const auto& [k, x] : v.items()) {
            if (x.is_null())
                continue;
            out += (out.empty() ? "" : ", ") + k + " " + shown(x);
        }
        return out.empty() ? "—" : out;
    }
    if (v.is_array() && std::all_of(v.begin(), v.end(), [](const json& x) { return x.is_primitive(); })) {
        std::string out;
        for (const json& x : v)
            out += (out.empty() ? "" : ", ") + shown(x);
        return out.empty() ? "—" : out;
    }
    return v.dump();
}

std::string figureText(const json& f)
{
    if (!f.is_object())
        return shown(f);
    const double v = f.value("value", 0.0);
    const std::string unit = f.value("unit", std::string());
    std::string s = unit == "m" ? shownLength(v) : shown(f["value"]) + (unit.empty() ? "" : " " + unit);
    if (f.contains("standard"))
        s += " ± " + (unit == "m" ? shownLength(f.value("standard", 0.0)) : shown(f["standard"]));
    return s;
}

}  // namespace

Result<std::string> experimentReport(const json& e, const std::string& format)
{
    if (format != "markdown" && format != "html")
        return Result<std::string>::failure("the report format is markdown or html, not '" + format + "'");
    const bool html = format == "html";
    std::string out;
    auto heading = [&](int level, const std::string& t) {
        out += html ? "<h" + std::to_string(level) + ">" + escape(t) + "</h" + std::to_string(level) + ">\n"
                    : std::string(std::size_t(level), '#') + " " + t + "\n\n";
    };
    auto para = [&](const std::string& t) { out += html ? "<p>" + escape(t) + "</p>\n" : t + "\n\n"; };
    auto table = [&](const std::vector<std::string>& head, const std::vector<std::vector<std::string>>& rows) {
        if (rows.empty())
            return;
        if (html) {
            out += "<table><tr>";
            for (const std::string& h : head)
                out += "<th>" + escape(h) + "</th>";
            out += "</tr>\n";
            for (const auto& r : rows) {
                out += "<tr>";
                for (const std::string& c : r)
                    out += "<td>" + escape(c) + "</td>";
                out += "</tr>\n";
            }
            out += "</table>\n";
        } else {
            out += "|";
            for (const std::string& h : head)
                out += " " + h + " |";
            out += "\n|";
            for (std::size_t k = 0; k < head.size(); ++k)
                out += "---|";
            out += "\n";
            for (const auto& r : rows) {
                out += "|";
                for (const std::string& c : r) {
                    std::string cell = c;
                    std::replace(cell.begin(), cell.end(), '|', '/');
                    std::replace(cell.begin(), cell.end(), '\n', ' ');
                    out += " " + cell + " |";
                }
                out += "\n";
            }
            out += "\n";
        }
    };
    const std::string title = e.value("name", std::string("Experiment"));
    if (html)
        out += "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>" + escape(title) +
               "</title><style>body{font-family:sans-serif;max-width:60em;margin:2em auto;color:#222}table{border-collapse:collapse;"
               "margin:.5em 0 1.5em}td,th{border:1px solid #bbb;padding:.25em .6em;text-align:left;vertical-align:top}th{background:#eee}"
               ".note{color:#555}</style></head><body>\n";
    heading(1, title);
    para("Experiment " + e.value("id", std::string()) + ", revision " + std::to_string(e.value("revision", 1)) + " (" +
         e.value("modifiedUtc", std::string()) + "), " + e.value("kind", std::string()) + " experiment, status " +
         e.value("status", std::string()) + ". Created " + e.value("createdUtc", std::string()) + ". Written by LumaForge.");
    std::vector<std::vector<std::string>> rows;
    const json design = e.value("design", json::object());
    if (e.value("kind", std::string()) == "design") {
        heading(2, "Design and prediction");
        rows = {{"project", shown(design.value("projectName", json())) + " (" + shown(design.value("project", json())) + ")"},
                {"kind", shown(design.value("kind", json()))},
                {"goal", shown(design.value("goal", json()))},
                {"revision", shown(design.value("revision", json()))},
                {"design fingerprint (SHA-256)", shown(design.value("fingerprint", json()))},
                {"simulation fingerprint", shown(e.value("simulation", json::object()).is_object()
                                                     ? e["simulation"].value("fingerprint", json())
                                                     : json())}};
        table({"field", "value"}, rows);
        const json sim = e.value("prediction", json::object()).value("simulation", json::object());
        if (sim.contains("figure"))
            para("Predicted " + shown(sim["figure"].value("name", json())) + ": " + shown(sim["figure"].value("value", json())) + ". " +
                 sim.value("summary", std::string()));
        for (const json& s : e.value("prediction", json::object()).value("statements", json::array()))
            para(s.get<std::string>());
    } else {
        heading(2, "Calibration artifact");
        const json art = e.value("artifact", json::object());
        para(art.value("label", std::string()) + ": " + art.value("description", std::string()));
    }
    heading(2, "Making");
    rows = {{"light", shown(e.value("source", json()))},
            {"material", shown(e.value("material", json()))},
            {"process", shown(e.value("process", json()))},
            {"device", shown(e.value("device", json()))},
            {"calibration", shown(e.value("calibration", json()))},
            {"job", shown(e.value("job", json()))},
            {"fabrication date", shown(e.value("fabricationDate", json()))}};
    table({"field", "value"}, rows);
    rows.clear();
    const json settingsOf = e.value("processSettings", json::object());  // items() would dangle on a temporary
    for (const auto& [k, v] : settingsOf.items())
        rows.push_back({k, shown(v)});
    if (!rows.empty()) {
        heading(3, "Process settings as set on the machine");
        table({"setting", "value"}, rows);
    }
    rows.clear();
    const json conditionsOf = e.value("conditions", json::object());  // items() would dangle on a temporary
    for (const auto& [k, v] : conditionsOf.items())
        rows.push_back({k, shown(v)});
    if (!rows.empty()) {
        heading(3, "Measurement conditions");
        table({"condition", "value"}, rows);
    }
    heading(2, "Measurements");
    rows.clear();
    bool synthetic = false;
    for (const json& m : e.value("measurements", json::array())) {
        synthetic = synthetic || m.value("provenance", std::string()) == "synthetic";
        rows.push_back({m.value("id", std::string()), m.value("kind", std::string()), m.value("originalName", std::string()),
                        m.value("provenance", std::string()), std::to_string(m.value("bytes", 0)), m.value("sha256", std::string())});
    }
    if (rows.empty())
        para("No measurement file was imported.");
    table({"id", "kind", "file", "provenance", "bytes", "SHA-256"}, rows);
    if (synthetic)
        para("Some measurements are synthetic (stated at import): what they show is not evidence of a made part.");
    rows.clear();
    for (const json& p : e.value("photographs", json::array()))
        rows.push_back({p.value("id", std::string()), p.value("originalName", std::string()), p.value("caption", std::string())});
    if (!rows.empty()) {
        heading(3, "Photographs");
        table({"id", "file", "caption"}, rows);
    }
    heading(2, "Measured");
    rows.clear();
    const json measuredOf = e.value("measured", json::object());  // items() would dangle on a temporary
    for (const auto& [k, v] : measuredOf.items())
        rows.push_back({k, figureText(v), v.is_object() ? v.value("analysis", std::string()) : std::string()});
    if (rows.empty())
        para("Nothing measured yet.");
    table({"quantity", "value", "from analysis"}, rows);
    if (e.contains("deviation")) {
        heading(2, "Deviations");
        const json dv = e["deviation"];
        rows.clear();
        for (const json& s : dv.value("steps", json::array()))
            rows.push_back({s.value("label", std::string()), shown(s.value("nominal", json())), s.value("present", true) ? "yes" : "no",
                            shown(s.value("measured", json())), shown(s.value("error", json()))});
        table({"step", "nominal", "came out", "measured", "error"}, rows);
        for (const json& s : dv.value("statements", json::array()))
            para(s.get<std::string>());
    }
    heading(2, "Analyses");
    const json analyses = e.value("analyses", json::array());
    if (analyses.empty())
        para("No analysis yet.");
    for (const json& a : analyses) {
        heading(3, a.value("id", std::string()) + ": " + a.value("kind", std::string()) + " (" + a.value("createdUtc", std::string()) + ")");
        if (a.contains("comparison"))
            para("Comparison with the prediction: " + a["comparison"].dump());
        for (const json& s : a.value("statements", json::array()))
            para(s.get<std::string>());
    }
    if (!e.value("notes", std::string()).empty()) {
        heading(2, "Notes");
        para(e.value("notes", std::string()));
    }
    heading(2, "History");
    rows.clear();
    for (const json& h : e.value("history", json::array()))
        rows.push_back({std::to_string(h.value("revision", 1)), h.value("modifiedUtc", std::string()), h.value("summary", std::string())});
    rows.push_back({std::to_string(e.value("revision", 1)), e.value("modifiedUtc", std::string()), e.value("summary", std::string()) + " (this revision)"});
    table({"revision", "time", "change"}, rows);
    if (html)
        out += "</body></html>\n";
    return out;
}

}  // namespace lumaforge
