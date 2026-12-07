#include "fabrication/DeviceProfile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;

ProfileValue stated(double value, const std::string& source)
{
    return ProfileValue{value, "nominal", source};
}

json parameterJson(const DeviceParameter& p)
{
    json j = {{"id", p.id},
              {"label", p.label},
              {"unit", p.unit},
              {"min", profileValueJson(p.min)},
              {"max", profileValueJson(p.max)},
              {"value", profileValueJson(p.value)}};
    if (!p.text.empty())
        j["text"] = p.text;
    return j;
}

Result<DeviceParameter> parameterFromJson(const json& j)
{
    using R = Result<DeviceParameter>;
    if (!j.is_object())
        return R::failure("a device parameter is {id, label, unit, min, max, value}");
    DeviceParameter p;
    p.id = j.value("id", std::string());
    if (p.id.empty())
        return R::failure("a device parameter needs an id");
    p.label = j.value("label", p.id);
    p.unit = j.value("unit", std::string());
    p.text = j.value("text", std::string());
    for (auto [key, target] : {std::pair<const char*, ProfileValue*>{"min", &p.min}, {"max", &p.max}, {"value", &p.value}}) {
        auto v = profileValueFromJson(j.value(key, json()));
        if (!v)
            return R::failure(p.id + "." + key + ": " + v.message());
        *target = v.value();
    }
    return p;
}

DeviceParameter parameter(const char* id, const char* label, const char* unit)
{
    DeviceParameter p;
    p.id = id;
    p.label = label;
    p.unit = unit;
    return p;
}

std::vector<DeviceParameter> laserParameters()
{
    return {parameter("wavelength", "Wavelength", "m"),
            parameter("averagePower", "Average power", "W"),
            parameter("pulseDuration", "Pulse duration", "s"),
            parameter("repetitionRate", "Pulse repetition frequency", "Hz"),
            parameter("pulseEnergy", "Pulse energy", "J"),
            parameter("spotSize", "Spot diameter at focus", "m"),
            parameter("scanSpeed", "Scan speed", "m/s"),
            parameter("hatchSpacing", "Hatch spacing", "m"),
            parameter("focus", "Focus offset", "m"),
            parameter("passes", "Passes", "count")};
}

const std::vector<std::string>& kinds()
{
    static const std::vector<std::string> k = {"laser", "lithography", "additive", "machining", "replication", "other"};
    return k;
}

std::string fmt(double v, const std::string& unit)
{
    char b[64];
    if (unit == "m")
        std::snprintf(b, sizeof b, "%.3g µm", v * 1e6);
    else
        std::snprintf(b, sizeof b, "%.4g %s", v, unit.c_str());
    return b;
}

}  // namespace

const std::vector<std::string>& laserParameterIds()
{
    static const std::vector<std::string> ids = [] {
        std::vector<std::string> l;
        for (const DeviceParameter& p : laserParameters())
            l.push_back(p.id);
        return l;
    }();
    return ids;
}

json DeviceProfile::toJson() const
{
    json params = json::array();
    for (const DeviceParameter& p : parameters)
        params.push_back(parameterJson(p));
    return {{"id", id},
            {"name", name},
            {"version", version},
            {"kind", kind},
            {"process", process},
            {"manufacturer", manufacturer},
            {"model", model},
            {"serial", serial},
            {"description", description},
            {"coordinates",
             {{"origin", coordinates.origin}, {"x", coordinates.x}, {"y", coordinates.y}, {"z", coordinates.z}, {"units", coordinates.units}}},
            {"workingX", profileValueJson(workingX)},
            {"workingY", profileValueJson(workingY)},
            {"workingZ", profileValueJson(workingZ)},
            {"positioning", profileValueJson(positioning)},
            {"motion", motion},
            {"commands", commands},
            {"parameters", params},
            {"strategies", strategies},
            {"outputFormats", outputFormats},
            {"validatedFormat", validatedFormat},
            {"calibration", calibration},
            {"calibrationRevision", calibrationRevision},
            {"materials", materials},
            {"safety", safety},
            {"limitations", limitations},
            {"changed", changed},
            {"changedOn", changedOn},
            {"history", history}};
}

Result<DeviceProfile> deviceProfileFromJson(const json& j)
{
    using R = Result<DeviceProfile>;
    if (!j.is_object())
        return R::failure("a device profile is a JSON object");
    DeviceProfile d;
    try {
        d.id = j.value("id", std::string());
        d.name = j.value("name", d.id);
        d.version = j.contains("version") && j["version"].is_number_integer() ? std::to_string(j["version"].get<int>())
                                                                              : j.value("version", std::string("1"));
        d.kind = j.value("kind", std::string("laser"));
        d.process = j.value("process", std::string());
        d.manufacturer = j.value("manufacturer", std::string());
        d.model = j.value("model", std::string());
        d.serial = j.value("serial", std::string());
        d.description = j.value("description", std::string());
        if (j.contains("coordinates")) {
            const json& c = j["coordinates"];
            d.coordinates.origin = c.value("origin", d.coordinates.origin);
            d.coordinates.x = c.value("x", d.coordinates.x);
            d.coordinates.y = c.value("y", d.coordinates.y);
            d.coordinates.z = c.value("z", d.coordinates.z);
            d.coordinates.units = c.value("units", d.coordinates.units);
        }
        for (auto [key, target] : {std::pair<const char*, ProfileValue*>{"workingX", &d.workingX},
                                   {"workingY", &d.workingY},
                                   {"workingZ", &d.workingZ},
                                   {"positioning", &d.positioning}}) {
            auto v = profileValueFromJson(j.value(key, json()));
            if (!v)
                return R::failure(std::string(key) + ": " + v.message());
            *target = v.value();
        }
        d.motion = j.value("motion", std::string());
        d.commands = j.value("commands", std::vector<std::string>());
        if (j.contains("parameters")) {
            if (!j["parameters"].is_array())
                return R::failure("parameters is a list");
            for (const json& p : j["parameters"]) {
                auto parsed = parameterFromJson(p);
                if (!parsed)
                    return R::failure(parsed.message());
                d.parameters.push_back(parsed.value());
            }
        }
        d.strategies = j.value("strategies", std::vector<std::string>());
        d.outputFormats = j.value("outputFormats", std::vector<std::string>());
        d.validatedFormat = j.value("validatedFormat", std::string());
        d.calibration = j.value("calibration", std::string());
        d.calibrationRevision = j.value("calibrationRevision", 0);
        d.materials = j.value("materials", std::vector<std::string>());
        d.safety = j.value("safety", std::vector<std::string>());
        d.limitations = j.value("limitations", std::vector<std::string>());
        d.changed = j.value("changed", std::string());
        d.changedOn = j.value("changedOn", std::string());
        d.history = j.value("history", json::array());
    } catch (const json::exception& e) {
        return R::failure(std::string("a device profile field has the wrong type: ") + e.what());
    }
    if (Status v = validateDeviceProfile(d); !v)
        return R::failure(v.message());
    return d;
}

Status validateDeviceProfile(const DeviceProfile& d)
{
    if (d.id.empty())
        return Status::failure("a device profile needs an id");
    if (std::find(kinds().begin(), kinds().end(), d.kind) == kinds().end())
        return Status::failure("a device's kind is laser, lithography, additive, machining, replication or other");
    if (!d.history.is_array())
        return Status::failure("a device's history is a list of its earlier versions");
    if (d.calibrationRevision < 0)
        return Status::failure("a calibration revision is 0 (none) or more");
    if (!d.validatedFormat.empty() && std::find(d.outputFormats.begin(), d.outputFormats.end(), d.validatedFormat) == d.outputFormats.end())
        return Status::failure("the validated format must be one of the device's output formats");
    std::vector<std::string> seen;
    for (const DeviceParameter& p : d.parameters) {
        if (std::find(seen.begin(), seen.end(), p.id) != seen.end())
            return Status::failure("the parameter '" + p.id + "' is given twice");
        seen.push_back(p.id);
        if (p.min.known() && p.max.known() && p.min.value > p.max.value)
            return Status::failure("'" + p.id + "': its minimum exceeds its maximum");
        if (p.value.known() && ((p.min.known() && p.value.value < p.min.value * (1.0 - 1e-12)) ||
                                (p.max.known() && p.value.value > p.max.value * (1.0 + 1e-12))))
            return Status::failure("'" + p.id + "': its setting lies outside the range the machine accepts");
    }
    return Status::success();
}

const DeviceParameter* findDeviceParameter(const DeviceProfile& device, const std::string& id)
{
    for (const DeviceParameter& p : device.parameters)
        if (p.id == id)
            return &p;
    return nullptr;
}

DeviceParameter* findDeviceParameter(DeviceProfile& device, const std::string& id)
{
    for (DeviceParameter& p : device.parameters)
        if (p.id == id)
            return &p;
    return nullptr;
}

const std::vector<DeviceProfile>& deviceTemplates()
{
    static const std::vector<DeviceProfile> list = [] {
        const std::vector<std::string> laserSafety = {
            "Run only inside the machine's interlocked enclosure, with the manufacturer's safety systems in place: never open-beam.",
            "Laser safety eyewear for the wavelength, and the site's laser safety rules, apply whenever the enclosure is open.",
            "LumaForge prepares, previews, checks and exports jobs; it never sends one to the machine."};
        std::vector<DeviceProfile> l;
        DeviceProfile fiber;
        fiber.id = "fiber-laser-20w-1064";
        fiber.name = "20 W 1064 nm fiber laser marker";
        fiber.kind = "laser";
        fiber.process = "fiber-laser";
        fiber.description = "The first available machine: a 20 W pulsed fiber laser at 1064 nm with a galvanometer scanner. Only its "
                            "wavelength and average power are stated; every other value is to be taken from its documentation or "
                            "measured.";
        fiber.motion = "galvanometer scanner";
        fiber.commands = {"mark", "hatch", "contour"};
        fiber.strategies = {"raster", "contour-then-raster"};
        fiber.outputFormats = {"lumaforge-job-json", "svg-hatch", "png-layers"};
        fiber.coordinates.origin = "unknown: the field's centre or a corner, as the machine's software defines it";
        fiber.parameters = laserParameters();
        const std::string owner = "the owner's description of the machine (20 W, 1064 nm), not a measurement";
        findDeviceParameter(fiber, "wavelength")->value = stated(1064e-9, owner);
        findDeviceParameter(fiber, "averagePower")->max = stated(20.0, owner);
        fiber.materials = {"stainless steel", "aluminium", "anodized aluminium", "brass"};
        fiber.safety = laserSafety;
        fiber.limitations = {
            "Its spot size, pulse duration, repetition rate, pulse energy, scan speed, working area, positioning accuracy and "
            "achievable resolution are unknown: no figure of another fiber laser is assumed.",
            "One device profile among others, not a definition of fiber-laser processing."};
        l.push_back(fiber);

        auto empty = [&](const char* id, const char* name, const char* kind, const char* process, std::vector<std::string> formats,
                         bool laser) {
            DeviceProfile d;
            d.id = id;
            d.name = name;
            d.kind = kind;
            d.process = process;
            d.description = "An empty profile of its kind: fill it from the machine's documentation and its characterization.";
            d.outputFormats = std::move(formats);
            if (laser) {
                d.parameters = laserParameters();
                d.safety = laserSafety;
                d.commands = {"mark", "hatch"};
                d.strategies = {"raster"};
            } else {
                d.safety = {"Follow the manufacturer's and the site's safety rules; LumaForge never runs the machine."};
            }
            d.limitations = {"Every value is unknown until stated or measured."};
            return d;
        };
        l.push_back(empty("uv-laser-generic", "UV laser micromachining station", "laser", "uv-laser",
                          {"lumaforge-job-json", "svg-hatch", "png-layers"}, true));
        l.push_back(empty("photolithography-generic", "Mask aligner and etch", "lithography", "photolithography", {"png-layers"}, false));
        l.push_back(empty("two-photon-generic", "Two-photon direct laser writer", "additive", "two-photon", {"stl", "png-height-map"}, false));
        return l;
    }();
    return list;
}

const DeviceProfile* findDevice(const std::vector<DeviceProfile>& library, const std::string& id)
{
    for (const DeviceProfile& d : library)
        if (d.id == id)
            return &d;
    return nullptr;
}

Result<DeviceProfile> reviseDevice(const DeviceProfile& previous, DeviceProfile updated, const std::string& change, const std::string& date)
{
    using R = Result<DeviceProfile>;
    if (updated.id != previous.id)
        return R::failure("a revision keeps the device's id ('" + previous.id + "'); a new device is a new profile");
    if (change.empty())
        return R::failure("a revision says what changed");
    json before = previous.toJson(), after = updated.toJson();
    for (json* j : {&before, &after})
        for (const char* k : {"version", "changed", "changedOn", "history"})
            j->erase(k);
    if (before == after)
        return R::failure("nothing changed: no new version");
    if (Status v = validateDeviceProfile(updated); !v)
        return R::failure(v.message());
    int number = 1;
    try {
        number = std::stoi(previous.version);
    } catch (...) {
        number = static_cast<int>(previous.history.size()) + 1;
    }
    json old = previous.toJson();
    old.erase("history");
    updated.history = previous.history;
    updated.history.push_back(old);
    updated.version = std::to_string(number + 1);
    updated.changed = change;
    updated.changedOn = date;
    return updated;
}

Result<EffectiveProcess> effectiveProcess(const ProcessProfile& process, const DeviceProfile& device)
{
    using R = Result<EffectiveProcess>;
    if (!device.process.empty() && device.process != process.id && device.process != process.device)
        return R::failure("the device '" + device.id + "' runs the process '" + device.process + "', not '" + process.id + "'");
    EffectiveProcess e;
    ProcessProfile& p = e.profile;
    p = process;
    p.name = process.name + " on " + device.name;
    p.device = device.id;
    const std::string from = "the device profile '" + device.id + "' version " + device.version;
    auto deviceLimit = [&](ProcessLimit& limit, const ProfileValue& value, const char* what) {
        const ProfileValue family = limit.nominal;
        limit.nominal = value.known() ? ProfileValue{value.value, "nominal", from} : ProfileValue{};
        if (value.basis == "demonstrated")
            limit.demonstrated = value;
        if (!value.known())
            e.statements.push_back(std::string(what) + ": unknown for this device" +
                                   (family.known() ? " (the family's order of magnitude, " + fmt(family.value, "m") + ", is not assumed)"
                                                   : std::string()));
        else
            e.statements.push_back(std::string(what) + ": " + fmt(value.value, "m") + " (" + value.basis + ", " + from + ")");
    };
    // The smallest feature and gap a laser makes are set by its spot; another device states them
    // through its calibration.
    if (device.kind == "laser") {
        const DeviceParameter* spot = findDeviceParameter(device, "spotSize");
        const ProfileValue s = spot ? spot->value : ProfileValue{};
        deviceLimit(p.minFeature, s, "Smallest feature (the spot diameter)");
        deviceLimit(p.minGap, s, "Smallest gap (the spot diameter)");
    }
    deviceLimit(p.positioning, device.positioning, "Positioning accuracy");
    ProfileValue area;
    if (device.workingX.known() && device.workingY.known())
        area = ProfileValue{std::min(device.workingX.value, device.workingY.value), device.workingX.basis, device.workingX.source};
    deviceLimit(p.workingArea, area, "Working area (the shorter side)");
    if (!device.calibration.empty()) {
        p.calibration = device.calibration + " revision " + std::to_string(device.calibrationRevision);
        e.statements.push_back("Calibration: " + p.calibration + " (its demonstrated values apply through the calibration).");
    } else {
        e.statements.push_back("No calibration: nothing is demonstrated on this device yet.");
    }
    p.limitations.push_back("Assessed on " + device.name + " (" + from + "): the limits the device sets are the device's, unknown where "
                            "it does not state them.");
    return e;
}

}  // namespace resonant::fabrication
