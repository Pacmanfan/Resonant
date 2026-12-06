#include "SimulationRecord.h"

#include "foundation/Id.h"
#include "foundation/Time.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

static_assert(std::endian::native == std::endian::little, "the package's .f64 grids are little-endian");

namespace {

std::string percent(double fraction)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, fraction >= 0.995 || fraction < 0.1 ? "%.1f %%" : "%.0f %%", 100.0 * fraction);
    return buf;
}

std::string number(double v, const char* unit)
{
    char buf[48];
    if (std::abs(v) >= 100 || v == 0)
        std::snprintf(buf, sizeof buf, "%.0f %s", v, unit);
    else
        std::snprintf(buf, sizeof buf, "%.3g %s", v, unit);
    return buf;
}

std::string runFiles(const std::string& id, const char* name)
{
    return "results/" + id + "/" + name;
}

}  // namespace

Result<PreparedSimulation> prepareSimulation(const LumaProject& project, const SceneOptions& options)
{
    using R = Result<PreparedSimulation>;
    auto built = buildScene(project, options);
    if (!built)
        return R::failure(built.message());
    auto compiled = optics::compile(built.value().scene);
    if (!compiled)
        return R::failure("the optical engine refused the scene: " + compiled.message());
    PreparedSimulation p;
    p.built = built.take();
    p.compiled = compiled.take();
    return p;
}

Result<json> recordSimulation(LumaProject& project, const PreparedSimulation& prepared, const optics::TraceResult& result)
{
    using R = Result<json>;
    if (result.cancelled)
        return R::failure("the simulation was cancelled; nothing was recorded");
    const optics::IrradianceMap* map = result.map("screen");
    if (!map || map->cells() == 0)
        return R::failure("the simulation produced no irradiance on the screen");

    int count = 0;
    for (const json& h : project.history)
        if (h.value("kind", std::string()) == "forward-simulation")
            ++count;
    const std::string id = "sim-" + std::to_string(count + 1) + "-" + resonant::Id::generate().str().substr(0, 8);

    // Release the previous runs' files: the newest run keeps its grid and paths.
    for (json& h : project.history) {
        if (h.value("kind", std::string()) != "forward-simulation" || !h.contains("files"))
            continue;
        for (auto it = h["files"].begin(); it != h["files"].end(); ++it)
            if (it->is_string())
                project.blobs.erase(it->get<std::string>());
        h["files"] = json::object();
        h["filesReleased"] = true;
    }

    const std::vector<double> e = map->irradiance();
    std::string grid(e.size() * sizeof(double), '\0');
    std::memcpy(grid.data(), e.data(), grid.size());
    double strongest = 0;
    for (const optics::PathSegment& s : result.paths)
        strongest = std::max(strongest, s.power);
    json paths = json::array();
    for (const optics::PathSegment& s : result.paths)
        paths.push_back({s.from.x(), s.from.y(), s.from.z(), s.to.x(), s.to.y(), s.to.z(), std::round(s.wavelength * 1e10) / 10.0,
                         strongest > 0 ? s.power / strongest : 0.0});
    project.blobs[runFiles(id, "irradiance.f64")] = std::move(grid);
    project.blobs[runFiles(id, "paths.json")] = paths.dump();

    const BuiltScene& b = prepared.built;
    json entry = {
        {"kind", "forward-simulation"},
        {"id", id},
        {"createdUtc", resonant::utcNowIso8601()},
        {"quality", b.quality},
        {"fidelity", optics::toString(result.settings.fidelity)},
        {"seed", result.settings.seed},
        {"rays", result.rays},
        {"configurationHash", b.configurationHash},
        {"blank", isBlank(b.assembly)},
        {"assembly", b.assembly.toJson()},
        {"screen",
         {{"shape", b.screen.shape},
          {"nx", map->nx},
          {"ny", map->ny},
          {"width", map->width},
          {"height", map->height},
          {"imageWidth", b.screen.imageWidth},
          {"imageHeight", b.screen.imageHeight}}},
        {"summary", result.summary(prepared.compiled)},
        {"notes", b.notes},
        {"files", {{"irradiance", runFiles(id, "irradiance.f64")}, {"paths", runFiles(id, "paths.json")}}},
    };
    project.history.push_back(entry);
    return entry;
}

const json* latestSimulation(const LumaProject& project)
{
    for (auto it = project.history.rbegin(); it != project.history.rend(); ++it)
        if (it->is_object() && it->value("kind", std::string()) == "forward-simulation")
            return &*it;
    return nullptr;
}

const json* findSimulation(const LumaProject& project, const std::string& id)
{
    for (const json& h : project.history)
        if (h.is_object() && h.value("kind", std::string()) == "forward-simulation" && h.value("id", std::string()) == id)
            return &h;
    return nullptr;
}

bool simulationCurrent(const LumaProject& project, const json& run)
{
    SceneOptions o;
    o.quality = run.value("quality", std::string());
    o.seed = run.value("seed", std::uint64_t(0));
    o.resolution = run.value("screen", json::object()).value("nx", 0);  // a design's validation records a finer screen
    auto built = buildScene(project, o);
    if (!built)
        return false;
    // The ray count is part of the hash: a run with an explicit count compares with that count.
    optics::OpticalScene s = built.value().scene;
    const std::uint64_t rays = run.value("rays", std::uint64_t(0));
    if (configurationHash(s) == run.value("configurationHash", std::string()))
        return true;
    s.settings.rays = rays;
    return configurationHash(s) == run.value("configurationHash", std::string());
}

double ScreenImage::peak() const
{
    return irradiance.empty() ? 0.0 : *std::max_element(irradiance.begin(), irradiance.end());
}

double ScreenImage::mean() const
{
    if (irradiance.empty())
        return 0.0;
    double s = 0;
    for (double v : irradiance)
        s += v;
    return s / double(irradiance.size());
}

Result<ScreenImage> simulationImage(const LumaProject& project, const json& run)
{
    using R = Result<ScreenImage>;
    const json files = run.value("files", json::object());
    const std::string path = files.value("irradiance", std::string());
    if (path.empty())
        return R::failure("only the newest simulation keeps its irradiance grid; simulate again to see this one");
    const auto blob = project.blobs.find(path);
    if (blob == project.blobs.end())
        return R::failure("the simulation's irradiance grid '" + path + "' is missing from the project");
    const json screen = run.value("screen", json::object());
    ScreenImage img;
    img.nx = screen.value("nx", 0);
    img.ny = screen.value("ny", 0);
    img.width = screen.value("width", 0.0);
    img.height = screen.value("height", 0.0);
    img.imageWidth = screen.value("imageWidth", 0.0);
    img.imageHeight = screen.value("imageHeight", 0.0);
    if (img.nx <= 0 || img.ny <= 0 || blob->second.size() != std::size_t(img.nx) * std::size_t(img.ny) * sizeof(double))
        return R::failure("the simulation's irradiance grid does not match its size");
    img.irradiance.resize(std::size_t(img.nx) * std::size_t(img.ny));
    std::memcpy(img.irradiance.data(), blob->second.data(), blob->second.size());
    return img;
}

Result<std::vector<RaySegment>> simulationPaths(const LumaProject& project, const json& run)
{
    using R = Result<std::vector<RaySegment>>;
    const std::string path = run.value("files", json::object()).value("paths", std::string());
    if (path.empty())
        return R::failure("only the newest simulation keeps its ray paths");
    const auto blob = project.blobs.find(path);
    if (blob == project.blobs.end())
        return R::failure("the simulation's ray paths '" + path + "' are missing from the project");
    const json list = json::parse(blob->second, nullptr, false);
    if (!list.is_array())
        return R::failure("the simulation's ray paths are not a list");
    std::vector<RaySegment> out;
    out.reserve(list.size());
    for (const json& s : list) {
        if (!s.is_array() || s.size() != 8)
            return R::failure("a recorded ray segment has eight numbers");
        RaySegment r;
        r.from = Vec3(s[0].get<double>(), s[1].get<double>(), s[2].get<double>());
        r.to = Vec3(s[3].get<double>(), s[4].get<double>(), s[5].get<double>());
        r.wavelength = s[6].get<double>() * 1e-9;
        r.power = s[7].get<double>();
        out.push_back(r);
    }
    return out;
}

std::vector<std::string> describeSimulation(const json& run)
{
    std::vector<std::string> lines;
    const json summary = run.value("summary", json::object());
    const json ledger = summary.value("ledger", json::object());
    const double incident = ledger.value("incident", 0.0);
    if (!(incident > 0))
        return lines;
    double onScreen = 0;
    const json onTarget = ledger.value("onTarget", json::object());
    for (const auto& [k, v] : onTarget.items())
        onScreen += v.get<double>();
    double absorbed = 0;
    for (const char* key : {"absorbedInMedium", "absorbedAtSurface"}) {
        const json part = ledger.value(key, json::object());
        for (const auto& [k, v] : part.items())
            absorbed += v.get<double>();
    }
    const double back = ledger.value("escapedBackward", 0.0), forward = ledger.value("escapedForward", 0.0);
    const double truncated = ledger.value("truncated", 0.0) + ledger.value("lost", 0.0);
    lines.push_back(percent(onScreen / incident) + " of the light (" + number(onScreen, "W") + " of " + number(incident, "W") +
                    ") reaches the projection surface.");
    std::string rest = percent(back / incident) + " is reflected back towards the light";
    if (absorbed > 0)
        rest += ", " + percent(absorbed / incident) + " is absorbed";
    if (forward > 0)
        rest += ", " + percent(forward / incident) + " passes beside the surface";
    if (truncated > 0)
        rest += ", " + percent(truncated / incident) + " is left in rays too weak to follow";
    lines.push_back(rest + ".");
    const json targets = summary.value("targets", json::array());
    if (!targets.empty()) {
        const json& t = targets.front();
        lines.push_back("Brightest point " + number(t.value("peakIrradiance", 0.0), "W/m²") + "; the brightest tenth of the image is uncertain by about " +
                        percent(t.value("relativeErrorBrightestTenth", 0.0)) + " (" + std::to_string(run.value("rays", 0)) + " rays).");
    }
    return lines;
}

}  // namespace lumaforge
