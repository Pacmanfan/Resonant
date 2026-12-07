#include "fabrication/FabricationJob.h"

#include "fabrication/MeshExport.h"
#include "fabrication/ReliefExport.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <system_error>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;

std::string micro(double metres)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.3g µm", metres * 1e6);
    return b;
}

std::string modeOf(const ProcessProfile& process, const DeviceProfile& device)
{
    if (process.type == "subtractive" || process.type == "machining")
        return "subtractive";
    if (process.type == "lithographic")
        return "lithographic";
    if (process.type == "additive")
        return "additive";
    if (process.type == "replication")
        return "replication";
    if (device.kind == "lithography")
        return "lithographic";
    if (device.kind == "additive")
        return "additive";
    return "subtractive";
}

Status writeText(const std::filesystem::path& path, const std::string& text)
{
    std::error_code ec;
    if (!path.parent_path().empty())
        std::filesystem::create_directories(path.parent_path(), ec);
    const std::filesystem::path temporary = path.string() + ".partial";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out)
            return Status::failure("cannot write " + path.string());
        out << text;
        if (!out)
            return Status::failure("cannot write " + path.string());
    }
    std::filesystem::rename(temporary, path, ec);
    if (ec)
        return Status::failure("cannot write " + path.string() + ": " + ec.message());
    return Status::success();
}

const ProfileValue* stated(const DeviceProfile& device, const char* id)
{
    const DeviceParameter* p = findDeviceParameter(device, id);
    return p && p->value.known() ? &p->value : nullptr;
}

}  // namespace

const std::vector<std::string>& jobFormats()
{
    static const std::vector<std::string> f = {"lumaforge-job-json", "svg-hatch",  "png-layers", "png-height-map",
                                               "csv-height-grid",    "stl",        "3mf"};
    return f;
}

json JobSettings::toJson() const
{
    return {{"format", format},
            {"material", material},
            {"hatchSpacing", hatchSpacing},
            {"alongY", alongY},
            {"alternate", alternate},
            {"depthPerPass", depthPerPass},
            {"levels", levels},
            {"origin", {originX, originY}},
            {"baseThickness", baseThickness}};
}

Result<JobSettings> jobSettingsFromJson(const json& j)
{
    using R = Result<JobSettings>;
    JobSettings s;
    if (j.is_null())
        return s;
    if (!j.is_object())
        return R::failure("job settings are a JSON object");
    try {
        s.format = j.value("format", s.format);
        s.material = j.value("material", s.material);
        s.hatchSpacing = j.value("hatchSpacing", 0.0);
        s.alongY = j.value("alongY", false);
        s.alternate = j.value("alternate", true);
        s.depthPerPass = j.value("depthPerPass", 0.0);
        s.levels = j.value("levels", 8);
        s.baseThickness = j.value("baseThickness", 0.0);
        if (j.contains("origin")) {
            const json& o = j["origin"];
            if (!o.is_array() || o.size() != 2)
                return R::failure("origin is [x, y] in metres");
            s.originX = o[0].get<double>();
            s.originY = o[1].get<double>();
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("a job setting has the wrong type: ") + e.what());
    }
    if (std::find(jobFormats().begin(), jobFormats().end(), s.format) == jobFormats().end())
        return R::failure("unknown job format '" + s.format + "'");
    if (!(s.hatchSpacing >= 0.0) || !(s.depthPerPass >= 0.0) || !(s.baseThickness >= 0.0) || !std::isfinite(s.originX) ||
        !std::isfinite(s.originY))
        return R::failure("the hatch spacing, depth per pass and base are not negative; the origin is finite");
    if (s.levels < 2 || s.levels > 256)
        return R::failure("a continuous relief is quantized to 2 to 256 levels");
    return s;
}

json FabricationJob::toJson(bool withHatch) const
{
    json list = json::array();
    for (const JobLayer& l : layers) {
        json j = {{"index", l.index},
                  {"level", l.level},
                  {"thickness", l.thickness},
                  {"passes", l.passes > 0 ? json(l.passes) : json(nullptr)},
                  {"area", l.area},
                  {"lines", l.hatch.size()},
                  {"length", l.length}};
        if (withHatch) {
            json h = json::array();
            for (const HatchLine& x : l.hatch)
                h.push_back({x.x0, x.y0, x.x1, x.y1});
            j["hatch"] = h;
        }
        list.push_back(j);
    }
    return {{"kind", "lumaforge-fabrication-job"},
            {"version", 1},
            {"device", device},
            {"deviceVersion", deviceVersion},
            {"process", process},
            {"material", material},
            {"format", format},
            {"mode", mode},
            {"grid", {{"nx", nx}, {"ny", ny}, {"dx", dx}, {"dy", dy}}},
            {"extent", {width, height}},
            {"settings", settings.toJson()},
            {"hatchSpacing", hatchSpacing},
            {"layers", list},
            {"totalLength", totalLength},
            {"markingTime", markingTime >= 0.0 ? json(markingTime) : json(nullptr)},
            {"statements", statements},
            {"executes", false}};
}

Result<FabricationJob> prepareJob(const MicroRelief& relief, const DeviceProfile& device, const ProcessProfile& process,
                                  const JobSettings& settings)
{
    using R = Result<FabricationJob>;
    if (Status v = validateRelief(relief); !v)
        return R::failure(v.message());
    FabricationJob job;
    job.mode = modeOf(process, device);
    if (job.mode == "replication")
        return R::failure("a replication process makes no job of its own: prepare the master's (or the negative mold's) job on the "
                          "process that makes it");
    job.device = device.id;
    job.deviceVersion = device.version;
    job.process = process.id;
    job.material = settings.material;
    job.format = settings.format;
    job.settings = settings;
    job.nx = relief.nx;
    job.ny = relief.ny;
    job.dx = relief.dx;
    job.dy = relief.dy;
    job.width = static_cast<double>(relief.nx) * relief.dx;
    job.height = static_cast<double>(relief.ny) * relief.dy;

    MicroRelief r = relief;
    if (r.levels.size() < 2) {
        const auto [lo, hi] = std::minmax_element(r.height.begin(), r.height.end());
        std::vector<double> levels;
        const int n = std::max(2, settings.levels);
        for (int k = 0; k < n; ++k)
            levels.push_back(*lo + (*hi - *lo) * k / (n - 1));
        double change = 0.0;
        r = snapToLevels(r, levels, &change);
        job.statements.push_back("The continuous relief is quantized to " + std::to_string(n) + " levels (the largest change " +
                                 micro(change) + ").");
    }
    const std::vector<double>& L = r.levels;
    const double tol = 1e-6 * std::max(1e-12, L.back() - L.front());

    const ProfileValue* spot = stated(device, "spotSize");
    job.hatchSpacing = settings.hatchSpacing > 0.0 ? settings.hatchSpacing : spot ? spot->value : std::max(r.dx, r.dy);
    job.statements.push_back(std::string("Hatch spacing ") + micro(job.hatchSpacing) +
                             (settings.hatchSpacing > 0.0 ? " (as set)." : spot ? " (the device's spot size)." : " (the relief's sampling: no spot size is stated)."));

    const std::size_t layerCount = L.size() - 1;
    for (std::size_t k = 1; k <= layerCount; ++k) {
        JobLayer layer;
        layer.index = k;
        layer.mask.assign(r.nx * r.ny, 0);
        if (job.mode == "subtractive") {
            // Removed down to L[n − 1 − k]: where the relief lies at or below it.
            const double target = L[layerCount - k];
            layer.level = target;
            layer.thickness = L[layerCount - k + 1] - target;
            for (std::size_t s = 0; s < r.height.size(); ++s)
                layer.mask[s] = r.height[s] <= target + tol ? 1 : 0;
        } else {
            layer.level = L[k];
            layer.thickness = L[k] - L[k - 1];
            for (std::size_t s = 0; s < r.height.size(); ++s)
                layer.mask[s] = r.height[s] >= L[k] - tol ? 1 : 0;
        }
        if (job.mode == "lithographic")
            layer.passes = 1;
        else if (settings.depthPerPass > 0.0)
            layer.passes = std::max(1, static_cast<int>(std::ceil(layer.thickness / settings.depthPerPass - 1e-9)));
        std::size_t inside = 0;
        for (unsigned char m : layer.mask)
            inside += m;
        layer.area = static_cast<double>(inside) * r.dx * r.dy;

        // The hatch: lines along x (rows) or y (columns), clipped to the layer's region.
        const bool alongY = settings.alongY != (settings.alternate && (k - 1) % 2 == 1);
        const std::size_t lines = alongY ? r.nx : r.ny, length = alongY ? r.ny : r.nx;
        const double across = alongY ? r.dx : r.dy, along = alongY ? r.dy : r.dx;
        const double extent = static_cast<double>(lines) * across;
        const std::size_t count = std::max<std::size_t>(1, static_cast<std::size_t>(std::floor(extent / job.hatchSpacing + 1e-9)));
        for (std::size_t q = 0; q < count; ++q) {
            // The grid's edge lies half a sample before sample 0 (samples centred on (i − n/2) pitch).
            const double edge = -(static_cast<double>(lines / 2) + 0.5) * across;
            const double c = edge + (static_cast<double>(q) + 0.5) * extent / static_cast<double>(count);
            const long line = std::clamp(static_cast<long>(std::floor(c / across + static_cast<double>(lines / 2) + 0.5)), 0L,
                                         static_cast<long>(lines) - 1);
            std::size_t s = 0;
            while (s < length) {
                auto in = [&](std::size_t t) {
                    return layer.mask[alongY ? static_cast<std::size_t>(line) + r.nx * t : t + r.nx * static_cast<std::size_t>(line)] != 0;
                };
                if (!in(s)) {
                    ++s;
                    continue;
                }
                std::size_t e = s;
                while (e < length && in(e))
                    ++e;
                const double a = (static_cast<double>(s) - static_cast<double>(length / 2) - 0.5) * along;
                const double b = (static_cast<double>(e - 1) - static_cast<double>(length / 2) + 0.5) * along;
                HatchLine h;
                if (alongY)
                    h = {c + settings.originX, a + settings.originY, c + settings.originX, b + settings.originY};
                else
                    h = {a + settings.originX, c + settings.originY, b + settings.originX, c + settings.originY};
                layer.hatch.push_back(h);
                layer.length += b - a;
                s = e;
            }
        }
        job.layers.push_back(std::move(layer));
    }

    bool passesKnown = true;
    double onePass = 0.0;
    for (const JobLayer& l : job.layers) {
        passesKnown = passesKnown && l.passes > 0;
        onePass += l.length;
        job.totalLength += l.length * std::max(1, l.passes);
    }
    const ProfileValue* speed = stated(device, "scanSpeed");
    if (job.mode != "lithographic") {
        if (speed && speed->value > 0.0 && passesKnown) {
            job.markingTime = job.totalLength / speed->value;
            char b[200];
            std::snprintf(b, sizeof b, "Marking time %.1f s at %.4g m/s: the lines only (jumps, delays and acceleration are not included).",
                          job.markingTime, speed->value);
            job.statements.push_back(b);
        } else if (speed && speed->value > 0.0) {
            char b[200];
            std::snprintf(b, sizeof b, "One pass of every layer marks for %.1f s; the passes per layer are unknown (the depth per pass "
                                       "is not stated).",
                          onePass / speed->value);
            job.statements.push_back(b);
        } else {
            job.statements.push_back("The marking time is unknown: the device's scan speed is not stated.");
        }
    }
    if (job.mode == "lithographic")
        job.statements.push_back("One mask per level (the layers of a layered process); a binary 2^k mask set for etching is not derived.");
    job.statements.push_back("Prepared for review and export only: LumaForge never sends a job to a machine.");
    return job;
}

json Preflight::toJson() const
{
    json list = json::array();
    for (const PreflightItem& i : items)
        list.push_back({{"id", i.id}, {"label", i.label}, {"result", i.result}, {"explanation", i.explanation}});
    return {{"items", list}, {"ready", ready}, {"summary", summary}};
}

Preflight preflightJob(const FabricationJob& job, const DeviceProfile& device, const ProcessProfile& process, const ReliefInspection& relief)
{
    Preflight p;
    auto add = [&](const std::string& id, const std::string& label, const std::string& result, const std::string& explanation) {
        p.items.push_back({id, label, result, explanation});
    };
    const bool runs = device.process.empty() || device.process == process.id || process.device == device.id;
    add("process", "Process", runs ? "pass" : "fail",
        runs ? device.name + " runs the process '" + process.id + "'" : device.name + " runs '" + device.process + "', not '" + process.id + "'");
    const bool reads = std::find(device.outputFormats.begin(), device.outputFormats.end(), job.format) != device.outputFormats.end();
    add("format", "Job format", reads ? "pass" : "fail",
        reads ? "The device reads " + job.format : "The device does not read " + job.format + " (it reads " +
                                                         [&] {
                                                             std::string s;
                                                             for (const std::string& f : device.outputFormats)
                                                                 s += (s.empty() ? "" : ", ") + f;
                                                             return s.empty() ? std::string("no format stated") : s;
                                                         }() +
                                                         ")");
    if (device.workingX.known() && device.workingY.known()) {
        const double x = std::abs(job.settings.originX) + 0.5 * job.width, y = std::abs(job.settings.originY) + 0.5 * job.height;
        const bool fits = x <= 0.5 * device.workingX.value * (1 + 1e-9) && y <= 0.5 * device.workingY.value * (1 + 1e-9);
        add("working-area", "Working area", fits ? "pass" : "fail",
            (fits ? std::string("The part fits the working area (") : std::string("The part leaves the working area (")) +
                micro(device.workingX.value) + " × " + micro(device.workingY.value) + ", centred on the field)");
    } else {
        add("working-area", "Working area", "unknown", "The device's working area is not stated");
    }
    if (process.maxLevels > 0 && job.layers.size() + 1 > static_cast<std::size_t>(process.maxLevels))
        add("levels", "Levels", "fail",
            std::to_string(job.layers.size() + 1) + " levels; the process makes at most " + std::to_string(process.maxLevels));
    const ProfileValue* spot = stated(device, "spotSize");
    if (device.kind == "laser") {
        for (const char* id : {"spotSize", "scanSpeed", "averagePower", "pulseDuration", "repetitionRate"}) {
            const DeviceParameter* q = findDeviceParameter(device, id);
            const std::string label = q ? q->label : id;
            if (q && q->value.known())
                add(std::string("parameter-") + id, label, "pass", label + " stated (" + q->value.basis + ")");
            else if (q && std::string(id) == "averagePower" && q->max.known()) {
                char maximum[48];
                std::snprintf(maximum, sizeof maximum, "%.4g", q->max.value);
                add(std::string("parameter-") + id, label, "pass",
                    label + ": the job's setting is not stated; the device's maximum is " + maximum + " " + q->unit + " (" + q->max.basis +
                        ")");
            }
            else
                add(std::string("parameter-") + id, label, "unknown", label + " is not stated: state it from the machine's documentation or "
                                                                           "measure it");
        }
        if (spot) {
            const bool overlap = job.hatchSpacing <= spot->value * (1 + 1e-9);
            add("hatch-overlap", "Hatch overlap", overlap ? "pass" : "fail",
                overlap ? "Lines " + micro(job.hatchSpacing) + " apart under a " + micro(spot->value) + " spot overlap"
                        : "Lines " + micro(job.hatchSpacing) + " apart leave gaps under a " + micro(spot->value) + " spot");
            const double narrowest = relief.smallestFeature > 0.0 && relief.smallestGap > 0.0 ? std::min(relief.smallestFeature, relief.smallestGap)
                                                                                              : std::max(relief.smallestFeature, relief.smallestGap);
            if (narrowest > 0.0) {
                const bool ok = narrowest >= spot->value * (1 - 1e-9);
                add("feature-spot", "Smallest feature against the spot", ok ? "pass" : "fail",
                    "The narrowest feature or gap is " + micro(narrowest) + "; the spot is " + micro(spot->value));
            }
        } else {
            add("hatch-overlap", "Hatch overlap", "unknown", "The spot size is not stated: the overlap of the lines cannot be checked");
        }
    }
    if (job.mode != "lithographic") {
        if (job.settings.depthPerPass > 0.0)
            add("depth-per-pass", "Depth per pass", "pass", micro(job.settings.depthPerPass) + " per pass (as set)");
        else
            add("depth-per-pass", "Depth per pass", "unknown",
                "The depth one pass makes is unknown: the passes per layer cannot be set (characterize it with a depth-per-pass ladder)");
    }
    if (device.positioning.known()) {
        const double narrowest = std::max(relief.smallestFeature, relief.smallestGap) > 0.0
                                     ? std::min(relief.smallestFeature > 0.0 ? relief.smallestFeature : 1e300,
                                                relief.smallestGap > 0.0 ? relief.smallestGap : 1e300)
                                     : 0.0;
        if (narrowest > 0.0) {
            const bool ok = device.positioning.value <= narrowest / 5.0 * (1 + 1e-9);
            add("positioning", "Positioning accuracy", ok ? "pass" : "warning",
                "Positioning " + micro(device.positioning.value) + " against a fifth of the narrowest feature (" + micro(narrowest / 5.0) + ")");
        }
    } else {
        add("positioning", "Positioning accuracy", "warning", "The device's positioning accuracy is not stated");
    }
    if (job.material.empty()) {
        add("material", "Material", "unknown", "No material is chosen for the job");
    } else {
        // Names match without regard to case, either containing the other ("stainless steel" and
        // "Stainless steel (austenitic, polished)").
        auto lower = [](std::string t) {
            for (char& c : t)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            return t;
        };
        auto listed = [&](const std::vector<std::string>& list) {
            const std::string want = lower(job.material);
            for (const std::string& m : list) {
                const std::string have = lower(m);
                if (!have.empty() && (have == want || have.find(want) != std::string::npos || want.find(have) != std::string::npos))
                    return true;
            }
            return false;
        };
        const bool known = listed(device.materials) || listed(process.materials);
        add("material", "Material", known ? "pass" : "warning",
            known ? job.material + " is a material the device or process is used on"
                  : job.material + " is not among the materials the device or process is used on: characterize it first");
    }
    add("calibration", "Calibration", device.calibrationRevision > 0 ? "pass" : "warning",
        device.calibrationRevision > 0 ? "Calibrated: " + device.calibration + " revision " + std::to_string(device.calibrationRevision)
                                       : "Uncalibrated: nothing is demonstrated on this device yet");
    for (const std::string& s : device.safety)
        add("safety", "Safety", "info", s);
    add("integration", "Machine integration", "info",
        device.validatedFormat.empty() ? "No validated machine integration: the job is exported for review; LumaForge never runs it"
                                       : "The device's validated integration reads " + device.validatedFormat +
                                             "; LumaForge still never runs the job");

    std::size_t fails = 0, unknowns = 0, warnings = 0;
    for (const PreflightItem& i : p.items) {
        fails += i.result == "fail";
        unknowns += i.result == "unknown";
        warnings += i.result == "warning";
    }
    p.ready = fails == 0 && unknowns == 0;
    p.summary = p.ready ? (warnings ? "Ready for review, with " + std::to_string(warnings) + " warnings" : std::string("Ready for review"))
                        : "Not ready: " + std::to_string(fails) + " failed, " + std::to_string(unknowns) + " unknown";
    return p;
}

std::string jobSvg(const FabricationJob& job)
{
    const double mm = 1e3;
    const double minX = job.settings.originX - (static_cast<double>(job.nx / 2) + 0.5) * job.dx;
    const double minY = job.settings.originY - (static_cast<double>(job.ny / 2) + 0.5) * job.dy;
    char b[512];
    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    std::snprintf(b, sizeof b,
                  "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.6fmm\" height=\"%.6fmm\" viewBox=\"%.6f %.6f %.6f %.6f\">\n",
                  job.width * mm, job.height * mm, minX * mm, -(minY + job.height) * mm, job.width * mm, job.height * mm);
    s += b;
    s += "<!-- LumaForge fabrication job: device " + job.device + " v" + job.deviceVersion + ", process " + job.process + ", " +
         job.mode + "; y up is drawn as -y. Never executed by LumaForge. -->\n";
    for (const JobLayer& l : job.layers) {
        std::snprintf(b, sizeof b, "<g id=\"layer-%zu\" data-level=\"%.9g\" data-passes=\"%d\" stroke=\"black\" fill=\"none\" stroke-width=\"%.6f\">\n",
                      l.index, l.level, l.passes, job.hatchSpacing * mm * 0.5);
        s += b;
        for (const HatchLine& h : l.hatch) {
            std::snprintf(b, sizeof b, "<line x1=\"%.6f\" y1=\"%.6f\" x2=\"%.6f\" y2=\"%.6f\"/>\n", h.x0 * mm, -h.y0 * mm, h.x1 * mm, -h.y1 * mm);
            s += b;
        }
        s += "</g>\n";
    }
    s += "</svg>\n";
    return s;
}

Result<std::vector<std::filesystem::path>> exportJob(const FabricationJob& job, const MicroRelief& relief, const std::filesystem::path& directory,
                                                     const std::string& stem)
{
    using R = Result<std::vector<std::filesystem::path>>;
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    std::filesystem::create_directories(directory, ec);
    const std::filesystem::path jsonPath = directory / (stem + ".job.json");
    if (Status w = writeText(jsonPath, job.toJson(true).dump(1)); !w)
        return R::failure(w.message());
    files.push_back(jsonPath);
    if (job.format == "svg-hatch") {
        const std::filesystem::path p = directory / (stem + ".svg");
        if (Status w = writeText(p, jobSvg(job)); !w)
            return R::failure(w.message());
        files.push_back(p);
    } else if (job.format == "png-layers") {
        for (const JobLayer& l : job.layers) {
            std::vector<std::uint16_t> samples(job.nx * job.ny);
            for (std::size_t j = 0; j < job.ny; ++j)
                for (std::size_t i = 0; i < job.nx; ++i)
                    samples[i + job.nx * (job.ny - 1 - j)] = l.mask[i + job.nx * j] ? 255 : 0;
            const std::filesystem::path p = directory / (stem + "-layer-" + std::to_string(l.index) + ".png");
            if (Status w = writeText(p, encodeGrayPng(job.nx, job.ny, 8, samples)); !w)
                return R::failure(w.message());
            files.push_back(p);
        }
    } else if (job.format == "png-height-map") {
        const std::filesystem::path p = directory / (stem + ".png");
        auto w = writeHeightMapPng(relief, p);
        if (!w)
            return R::failure(w.message());
        files.push_back(p);
        files.push_back(p.string() + ".json");
    } else if (job.format == "csv-height-grid") {
        const std::filesystem::path p = directory / (stem + ".csv");
        if (Status w = writeHeightCsv(relief, p); !w)
            return R::failure(w.message());
        files.push_back(p);
    } else if (job.format == "stl" || job.format == "3mf") {
        const auto [lo, hi] = std::minmax_element(relief.height.begin(), relief.height.end());
        const double base = job.settings.baseThickness > 0.0 ? job.settings.baseThickness : std::max(*hi - *lo, 1e-6);
        auto solid = reliefSolid(relief, base);
        if (!solid)
            return R::failure(solid.message());
        const auto format = meshFormatFromId(job.format == "stl" ? "stl-binary" : job.format);
        if (!format)
            return R::failure("no mesh writer for " + job.format);
        const std::filesystem::path p = directory / (stem + "." + job.format);
        ExportHeader header;
        header.description = "LumaForge fabrication job relief: device " + job.device + ", process " + job.process;
        if (Status w = writeMeshFile(p, {solid.value()}, *format, header); !w)
            return R::failure(w.message());
        files.push_back(p);
    }
    return files;
}

}  // namespace resonant::fabrication
