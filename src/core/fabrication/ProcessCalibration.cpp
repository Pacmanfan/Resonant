#include "fabrication/ProcessCalibration.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <numeric>

namespace resonant::fabrication {

namespace {

using json = nlohmann::json;
constexpr double kPi = 3.141592653589793238462643383280;

double usable(const ProcessLimit& l)
{
    return l.demonstrated.known() ? l.demonstrated.value : l.nominal.known() ? l.nominal.value : 0.0;
}

std::string micro(double metres)
{
    char b[48];
    std::snprintf(b, sizeof b, "%.3g µm", metres * 1e6);
    return b;
}

// A one-dimensional profile, extruded along y: segments of (width, height) laid out along x.
struct Profile1D {
    std::vector<std::pair<double, double>> segments;
    void add(double width, double height) { segments.push_back({width, height}); }
    double length() const
    {
        double s = 0.0;
        for (const auto& [w, h] : segments)
            s += w;
        return s;
    }
};

MicroRelief extrude(const Profile1D& p, double pitch, double lineLength, std::vector<double> levels, const std::string& name)
{
    MicroRelief r;
    r.name = name;
    r.dx = r.dy = pitch;
    r.nx = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(p.length() / pitch - 1e-9)), 2, 4096);
    r.ny = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(lineLength / pitch)), 8, 256);
    std::vector<double> row(r.nx, 0.0);
    double start = 0.0;
    for (const auto& [w, h] : p.segments) {
        const std::size_t a = static_cast<std::size_t>(std::llround(start / pitch));
        const std::size_t b = std::min(r.nx, static_cast<std::size_t>(std::llround((start + w) / pitch)));
        for (std::size_t i = a; i < b; ++i)
            row[i] = h;
        start += w;
    }
    r.height.resize(r.nx * r.ny);
    for (std::size_t j = 0; j < r.ny; ++j)
        std::copy(row.begin(), row.end(), r.height.begin() + static_cast<long>(r.nx * j));
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
    r.levels = levels;
    return r;
}

json reliefJson(const MicroRelief& r)
{
    return {{"nx", r.nx}, {"ny", r.ny}, {"dx", r.dx}, {"dy", r.dy}, {"levels", r.levels}, {"height", r.height}};
}

enum class Combine { Largest, Smallest, Mean };

const std::map<std::string, Combine>& combination()
{
    static const std::map<std::string, Combine> m = {
        {"minFeature", Combine::Largest}, {"minGap", Combine::Largest},     {"minDepth", Combine::Largest},
        {"depthStep", Combine::Largest},  {"positioning", Combine::Largest}, {"depthRepeatability", Combine::Largest},
        {"roughness", Combine::Largest},  {"heatAffected", Combine::Largest}, {"maxDepth", Combine::Smallest},
        {"maxSlope", Combine::Smallest},  {"depthPerPass", Combine::Mean},  {"spotSize", Combine::Mean}};
    return m;
}

}  // namespace

const std::vector<std::string>& measuredQuantities()
{
    static const std::vector<std::string> q = {"minFeature", "minGap",    "minDepth",     "depthStep", "positioning", "depthRepeatability",
                                               "roughness",  "heatAffected", "maxDepth", "maxSlope",  "depthPerPass", "spotSize"};
    return q;
}

json CalibrationArtifact::toJson(bool withRelief) const
{
    json j = {{"id", id},
              {"label", label},
              {"measures", measures},
              {"description", description},
              {"steps", steps},
              {"stepUnit", stepUnit},
              {"inspection", inspectRelief(relief).toJson()}};
    if (withRelief)
        j["relief"] = reliefJson(relief);
    return j;
}

std::vector<CalibrationArtifact> calibrationArtifacts(const ProcessProfile& process, const DeviceProfile* device, double pitch)
{
    double feature = usable(process.minFeature);
    if (device) {
        const DeviceParameter* spot = findDeviceParameter(*device, "spotSize");
        if (spot && spot->value.known())
            feature = feature > 0.0 ? std::max(feature, spot->value.value) : spot->value.value;
    }
    const bool unknown = feature <= 0.0;
    std::vector<double> widths;
    if (unknown)
        widths = {5e-6, 10e-6, 20e-6, 40e-6, 80e-6, 160e-6};
    else
        for (double f : {0.5, 0.7, 1.0, 1.4, 2.0, 2.8, 4.0})
            widths.push_back(f * feature);
    const double smallest = widths.front(), largest = widths.back();
    const double deepest = usable(process.maxDepth), shallowest = usable(process.minDepth), step = usable(process.depthStep);
    double depth = unknown ? 10e-6 : 0.5 * feature;
    if (deepest > 0.0)
        depth = std::min(depth, 0.5 * deepest);
    if (shallowest > 0.0)
        depth = std::max(depth, 4.0 * shallowest);
    if (pitch <= 0.0)
        pitch = smallest / 5.0;
    const double lineLength = 10.0 * largest;
    auto fit = [&](const Profile1D& p) { return std::max(pitch, p.length() / 4096.0); };
    const std::string scale = unknown ? std::string("the process's feature is unknown: a wide ladder from 5 to 160 µm")
                                      : "around the process's " + micro(feature) + " feature";

    std::vector<CalibrationArtifact> out;
    {
        Profile1D p;
        const double margin = 2.0 * largest;
        p.add(margin, 0.0);
        for (double w : widths) {
            for (int k = 0; k < 3; ++k) {
                p.add(w, depth);
                p.add(k < 2 ? 2.0 * w : margin, 0.0);
            }
        }
        CalibrationArtifact a;
        a.id = "line-ladder";
        a.label = "Line-width ladder";
        a.measures = "minFeature";
        a.description = "Three raised lines of each width (" + scale + "), " + micro(depth) +
                        " high: the narrowest set that stands complete is the smallest feature.";
        a.steps = widths;
        a.relief = extrude(p, fit(p), lineLength, {0.0, depth}, "line-ladder");
        out.push_back(a);
    }
    {
        Profile1D p;
        const double margin = 2.0 * largest;
        p.add(margin, depth);
        for (double w : widths)
            for (int k = 0; k < 3; ++k) {
                p.add(w, 0.0);
                p.add(k < 2 ? 2.0 * w : margin, depth);
            }
        CalibrationArtifact a;
        a.id = "gap-ladder";
        a.label = "Gap ladder";
        a.measures = "minGap";
        a.description = "Three grooves of each width in a raised field: the narrowest set that stays open is the smallest gap.";
        a.steps = widths;
        a.relief = extrude(p, fit(p), lineLength, {0.0, depth}, "gap-ladder");
        out.push_back(a);
    }
    {
        // Pads cut with 1, 2, 4, 8 and 16 passes; the relief draws them at a nominal unit depth.
        const double pad = std::max(4.0 * largest, 100e-6);
        const double unit = shallowest > 0.0 ? shallowest : step > 0.0 ? step : 1e-6;
        Profile1D p;
        p.add(pad, 16.0 * unit);
        std::vector<double> levels = {16.0 * unit};
        for (int n : {1, 2, 4, 8, 16}) {
            p.add(pad, (16.0 - n) * unit);
            p.add(pad * 0.5, 16.0 * unit);
            levels.push_back((16.0 - n) * unit);
        }
        CalibrationArtifact a;
        a.id = "depth-ladder";
        a.label = "Depth-per-pass ladder";
        a.measures = "depthPerPass";
        a.description = "Pads made with 1, 2, 4, 8 and 16 passes (drawn at a nominal " + micro(unit) +
                        " per pass): the measured depths over the passes give the depth per pass, their scatter the repeatability.";
        a.steps = {1, 2, 4, 8, 16};
        a.stepUnit = "passes";
        a.relief = extrude(p, std::max(fit(p), pad / 20.0), pad, levels, "depth-ladder");
        out.push_back(a);
    }
    {
        const double rise = step > 0.0 ? std::max(step, depth / 8.0) : depth / 8.0;
        const double tread = std::max(2.0 * largest, 20e-6);
        Profile1D p;
        std::vector<double> levels;
        for (int k = 0; k < 8; ++k) {
            p.add(tread, k * rise);
            levels.push_back(k * rise);
        }
        CalibrationArtifact a;
        a.id = "level-staircase";
        a.label = "Level staircase";
        a.measures = "depthStep";
        a.description = "Eight levels " + micro(rise) + " apart: the measured treads give the depth step and its repeatability.";
        for (int k = 0; k < 8; ++k)
            a.steps.push_back(k * rise);
        a.relief = extrude(p, std::max(fit(p), tread / 20.0), tread, levels, "level-staircase");
        out.push_back(a);
    }
    {
        Profile1D p;
        std::vector<double> periods;
        for (double f : {2.0, 3.0, 4.0, 6.0, 8.0})
            periods.push_back(f * smallest * (unknown ? 1.0 : 1.0));
        const double margin = 2.0 * periods.back();
        p.add(margin, 0.0);
        for (double period : periods) {
            for (int k = 0; k < 8; ++k) {
                p.add(0.5 * period, depth);
                p.add(0.5 * period, 0.0);
            }
            p.add(margin, 0.0);
        }
        CalibrationArtifact a;
        a.id = "period-ladder";
        a.label = "Grating period ladder";
        a.measures = "minFeature";
        a.description = "Eight periods of each binary grating: their diffraction orders, measured in the experimental phase, test "
                        "the period and depth together.";
        a.steps = periods;
        a.relief = extrude(p, fit(p), lineLength, {0.0, depth}, "period-ladder");
        out.push_back(a);
    }
    {
        Profile1D p;
        std::vector<double> angles = {30.0, 45.0, 60.0, 75.0, 85.0};
        const double wedge = depth;
        const double flat = std::max(2.0 * largest, 20e-6);
        CalibrationArtifact a;
        a.id = "slope-wedge";
        a.label = "Slope wedges";
        a.measures = "maxSlope";
        a.description = "Ramps of 30° to 85° up to " + micro(wedge) + ": the steepest wall that keeps its angle is the maximum slope.";
        // A ramp is drawn as a staircase of the relief's sampling (continuous: no levels).
        double run = flat;
        std::vector<std::pair<double, double>> ramps;  // (start, run) of each ramp
        for (double deg : angles) {
            const double horizontal = wedge / std::tan(deg * kPi / 180.0);
            ramps.push_back({run, horizontal});
            run += horizontal + flat;
            a.steps.push_back(deg * kPi / 180.0);
        }
        a.stepUnit = "rad";
        const double total = run, pitchHere = std::max(std::min(pitch, ramps.back().second / 4.0), total / 4096.0);
        MicroRelief r;
        r.name = "slope-wedge";
        r.dx = r.dy = pitchHere;
        r.nx = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(total / pitchHere - 1e-9)), 2, 4096);
        r.ny = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(flat / pitchHere)), 8, 256);
        std::vector<double> row(r.nx, 0.0);
        for (std::size_t i = 0; i < r.nx; ++i) {
            const double x = (static_cast<double>(i) + 0.5) * pitchHere;
            for (const auto& [s, h] : ramps)
                if (x >= s && x < s + h)
                    row[i] = wedge * (x - s) / h;
        }
        r.height.resize(r.nx * r.ny);
        for (std::size_t j = 0; j < r.ny; ++j)
            std::copy(row.begin(), row.end(), r.height.begin() + static_cast<long>(r.nx * j));
        a.relief = r;
        out.push_back(a);
    }
    return out;
}

json Measurement::toJson() const
{
    return {{"quantity", quantity}, {"value", value}, {"artifact", artifact}, {"method", method}, {"date", date}, {"by", by}, {"note", note}};
}

json CalibrationProfile::toJson() const
{
    json list = json::array();
    for (const Measurement& m : measurements)
        list.push_back(m.toJson());
    return {{"id", id},
            {"name", name},
            {"device", device},
            {"process", process},
            {"material", material},
            {"revision", revision},
            {"date", date},
            {"note", note},
            {"measurements", list},
            {"history", history}};
}

Status validateCalibration(const CalibrationProfile& c)
{
    if (c.id.empty())
        return Status::failure("a calibration needs an id");
    if (c.device.empty() || c.process.empty() || c.material.empty())
        return Status::failure("a calibration belongs to a device, a process and a material");
    if (c.revision < 0)
        return Status::failure("a calibration's revision is 0 or more");
    for (const Measurement& m : c.measurements) {
        if (std::find(measuredQuantities().begin(), measuredQuantities().end(), m.quantity) == measuredQuantities().end())
            return Status::failure("unknown measured quantity '" + m.quantity + "'");
        if (!std::isfinite(m.value) || m.value <= 0.0)
            return Status::failure("a measured " + m.quantity + " is finite and positive");
        if (m.quantity == "maxSlope" && m.value >= 0.5 * kPi)
            return Status::failure("a measured slope is below 90° (in radians)");
    }
    if (!c.history.is_array())
        return Status::failure("a calibration's history is a list");
    return Status::success();
}

Result<CalibrationProfile> calibrationFromJson(const json& j)
{
    using R = Result<CalibrationProfile>;
    if (!j.is_object())
        return R::failure("a calibration is a JSON object");
    CalibrationProfile c;
    try {
        c.id = j.value("id", std::string());
        c.name = j.value("name", c.id);
        c.device = j.value("device", std::string());
        c.process = j.value("process", std::string());
        c.material = j.value("material", std::string());
        c.revision = j.value("revision", 0);
        c.date = j.value("date", std::string());
        c.note = j.value("note", std::string());
        c.history = j.value("history", json::array());
        for (const json& m : j.value("measurements", json::array())) {
            Measurement x;
            x.quantity = m.value("quantity", std::string());
            x.value = m.value("value", 0.0);
            x.artifact = m.value("artifact", std::string());
            x.method = m.value("method", std::string("manual"));
            x.date = m.value("date", std::string());
            x.by = m.value("by", std::string());
            x.note = m.value("note", std::string());
            c.measurements.push_back(x);
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("a calibration field has the wrong type: ") + e.what());
    }
    if (Status v = validateCalibration(c); !v)
        return R::failure(v.message());
    return c;
}

Result<CalibrationProfile> addMeasurements(const CalibrationProfile& previous, const std::vector<Measurement>& added, const std::string& date,
                                           const std::string& note)
{
    using R = Result<CalibrationProfile>;
    if (added.empty())
        return R::failure("a revision adds at least one measurement");
    CalibrationProfile next = previous;
    for (Measurement m : added) {
        if (m.date.empty())
            m.date = date;
        next.measurements.push_back(m);
    }
    if (Status v = validateCalibration(next); !v)
        return R::failure(v.message());
    if (previous.revision > 0) {
        json old = previous.toJson();
        old.erase("history");
        next.history.push_back(old);
    }
    next.revision = previous.revision + 1;
    next.date = date;
    next.note = note;
    return next;
}

Result<CalibratedProcess> applyCalibration(const ProcessProfile& process, const DeviceProfile& device, const CalibrationProfile& c,
                                           const std::string& material)
{
    using R = Result<CalibratedProcess>;
    if (Status v = validateCalibration(c); !v)
        return R::failure(v.message());
    if (c.device != device.id)
        return R::failure("the calibration '" + c.id + "' was measured on '" + c.device + "', not on '" + device.id +
                          "': a characterization of one machine is never reused for another");
    if (c.process != process.id)
        return R::failure("the calibration '" + c.id + "' is of the process '" + c.process + "', not '" + process.id + "'");
    if (!material.empty() && c.material != material)
        return R::failure("the calibration '" + c.id + "' was measured on " + c.material + ", not on " + material +
                          ": a characterization of one material is never reused for another");
    CalibratedProcess out;
    out.profile = process;
    out.device = device;
    out.device.calibration = c.id;
    out.device.calibrationRevision = c.revision;
    ProcessProfile& p = out.profile;
    const std::string from = "calibration '" + c.id + "' revision " + std::to_string(c.revision) + (c.date.empty() ? "" : " (" + c.date + ")");
    std::map<std::string, std::vector<const Measurement*>> by;
    for (const Measurement& m : c.measurements)
        by[m.quantity].push_back(&m);
    const std::map<std::string, ProcessLimit*> limits = {
        {"minFeature", &p.minFeature}, {"minGap", &p.minGap},           {"minDepth", &p.minDepth},
        {"depthStep", &p.depthStep},   {"positioning", &p.positioning}, {"depthRepeatability", &p.depthRepeatability},
        {"roughness", &p.roughness},   {"heatAffected", &p.heatAffected}, {"maxDepth", &p.maxDepth},
        {"maxSlope", &p.maxSlope}};
    p.measuredPerformance = json::array();
    for (const auto& [quantity, list] : by) {
        std::vector<double> values;
        std::string artifacts;
        for (const Measurement* m : list) {
            values.push_back(m->value);
            if (!m->artifact.empty() && artifacts.find(m->artifact) == std::string::npos)
                artifacts += (artifacts.empty() ? "" : ", ") + m->artifact;
            p.measuredPerformance.push_back(m->toJson());
        }
        const Combine how = combination().at(quantity);
        const double mean = std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(values.size());
        const double value = how == Combine::Largest    ? *std::max_element(values.begin(), values.end())
                             : how == Combine::Smallest ? *std::min_element(values.begin(), values.end())
                                                        : mean;
        const std::string source = from + (artifacts.empty() ? "" : ", " + artifacts) + ", " + std::to_string(values.size()) + " measurement" +
                                   (values.size() == 1 ? "" : "s");
        const char* rule = how == Combine::Largest ? "the largest" : how == Combine::Smallest ? "the smallest" : "the mean";
        if (auto it = limits.find(quantity); it != limits.end()) {
            it->second->demonstrated = ProfileValue{value, "demonstrated", source};
            out.statements.push_back(quantity + ": demonstrated " + (quantity == "maxSlope" ? std::to_string(value * 180.0 / kPi).substr(0, 5) + "°"
                                                                                           : micro(value)) +
                                     " (" + rule + " of " + std::to_string(values.size()) + ", " + from + ")");
        } else if (quantity == "depthPerPass") {
            out.depthPerPass = value;
            double var = 0.0;
            for (double v : values)
                var += (v - mean) * (v - mean);
            out.depthPerPassSpread = values.size() > 1 ? std::sqrt(var / static_cast<double>(values.size() - 1)) : 0.0;
            out.statements.push_back("depth per pass: " + micro(value) + " (the mean of " + std::to_string(values.size()) +
                                     (values.size() > 1 ? ", spread " + micro(out.depthPerPassSpread) : std::string()) + ")");
        } else if (quantity == "spotSize") {
            DeviceParameter* spot = findDeviceParameter(out.device, "spotSize");
            if (spot) {
                spot->value = ProfileValue{value, "demonstrated", source};
                // The smallest feature and gap a laser makes follow its spot unless measured.
                for (ProcessLimit* l : {&p.minFeature, &p.minGap})
                    if (!by.count(l == &p.minFeature ? "minFeature" : "minGap")) {
                        l->nominal = ProfileValue{value, "nominal", "the demonstrated spot size (" + source + ")"};
                    }
            }
            out.statements.push_back("spot size: demonstrated " + micro(value) + " (the mean of " + std::to_string(values.size()) + ")");
        }
    }
    if (!c.measurements.empty()) {
        p.calibrationStatus = "characterized";
        p.calibration = c.id + " revision " + std::to_string(c.revision);
    }
    p.device = device.id;
    p.material = c.material;
    if (c.measurements.empty())
        out.statements.push_back("The calibration has no measurement yet: nothing is demonstrated.");
    return out;
}

}  // namespace resonant::fabrication
