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

// A relief over width x height [m] sampled at `pitch` (coarsened to at most 2048 samples a side),
// its height at each cell centre (from the lower left corner) given by `h`.
template <typename F>
MicroRelief reliefOver(double width, double height, double pitch, F h, std::vector<double> levels, const std::string& name)
{
    pitch = std::max({pitch, width / 2048.0, height / 2048.0});
    MicroRelief r;
    r.name = name;
    r.dx = r.dy = pitch;
    r.nx = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(width / pitch - 1e-9)), 2, 2048);
    r.ny = std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(height / pitch - 1e-9)), 2, 2048);
    r.height.resize(r.nx * r.ny);
    for (std::size_t j = 0; j < r.ny; ++j)
        for (std::size_t i = 0; i < r.nx; ++i)
            r.height[i + r.nx * j] = h((static_cast<double>(i) + 0.5) * pitch, (static_cast<double>(j) + 0.5) * pitch);
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
    r.levels = levels;
    return r;
}

std::string degrees(double rad)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.0f°", rad * 180.0 / kPi);
    return b;
}

// What to measure on each step of the phase-6 artifacts.
void describeSteps(CalibrationArtifact& a)
{
    a.stepLabels.clear();
    for (std::size_t k = 0; k < a.steps.size(); ++k) {
        const double v = a.steps[k];
        if (a.id == "depth-ladder")
            a.stepLabels.push_back(std::to_string(static_cast<int>(std::lround(v))) + (v == 1.0 ? " pass" : " passes"));
        else if (a.id == "slope-wedge")
            a.stepLabels.push_back(degrees(v) + " wedge");
        else if (a.id == "level-staircase")
            a.stepLabels.push_back("level " + std::to_string(k) + " (" + micro(v) + ")");
        else
            a.stepLabels.push_back(micro(v));
    }
    if (a.id == "line-ladder") {
        a.measure = "For each width: whether all three lines stood complete, and their measured width [m].";
    } else if (a.id == "gap-ladder") {
        a.measure = "For each width: whether all three grooves stayed open to the bottom, and their measured width [m].";
    } else if (a.id == "depth-ladder") {
        a.measure = "For each pad: its measured depth below the surface [m].";
        a.measuredUnit = "m";
    } else if (a.id == "level-staircase") {
        a.measure = "For each tread: its measured height above the lowest [m].";
    } else if (a.id == "period-ladder") {
        a.measure = "For each grating: whether it came out, and its measured period [m] (from its diffraction orders, or a microscope).";
    } else if (a.id == "slope-wedge") {
        a.measure = "For each wedge: whether it kept its shape, and its measured wall angle [rad].";
        a.measuredUnit = "rad";
    }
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
              {"stepLabels", stepLabels},
              {"measure", measure},
              {"measuredUnit", measuredUnit},
              {"inspection", inspectRelief(relief).toJson()}};
    if (withRelief)
        j["relief"] = reliefJson(relief);
    return j;
}

std::vector<CalibrationArtifact> calibrationArtifacts(const ProcessProfile& process, const DeviceProfile* device, double pitch,
                                                      double referenceWavelength)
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
    for (CalibrationArtifact& a : out)
        describeSteps(a);
    // Phase 7 (REQ-CHAT-20261206-028): the 2D artifacts of prompt §17.
    const double feat = widths[2];  // around the process's feature
    {
        // Square posts on a square lattice: two periods, along x and y.
        const double period = std::max(4.0 * smallest, 2.0 * feat);
        const int cells = 12;
        CalibrationArtifact a;
        a.id = "crossed-grating";
        a.label = "Crossed grating";
        a.measures = "period";
        a.description = "Square posts of a " + micro(period) + " lattice, " + micro(depth) + " high, " + std::to_string(cells) + " by " +
                        std::to_string(cells) + " periods: its two-dimensional orders give the period along x and y, and their "
                        "difference the machine's scale anisotropy.";
        a.steps = {period, period};
        a.stepLabels = {"period along x", "period along y"};
        a.measure = "The measured period along x and along y [m] (from the orders' directions, or a microscope over many periods).";
        const double side = cells * period;
        a.relief = reliefOver(side, side, pitch, [&](double x, double y) {
            const double fx = std::fmod(x, period), fy = std::fmod(y, period);
            return fx < 0.5 * period && fy < 0.5 * period ? depth : 0.0;
        }, {0.0, depth}, "crossed-grating");
        out.push_back(a);
    }
    {
        // Crosses on a 5 x 5 grid: their measured centres against the drawn ones.
        const double spacing = std::max(5.0 * largest, 100e-6);
        const double line = feat;
        const double arm = 0.6 * spacing;
        const double margin = spacing;
        CalibrationArtifact a;
        a.id = "position-grid";
        a.label = "Position grid";
        a.measures = "positioning";
        a.description = "Crosses on a " + micro(spacing) + " grid, 5 by 5, lines " + micro(line) + " wide and " + micro(depth) +
                        " high: the measured centres of the crosses along the bottom row and the left column, from the corner "
                        "cross, give the placement error.";
        for (int k = 1; k <= 4; ++k) {
            a.steps.push_back(k * spacing);
            a.stepLabels.push_back("x " + std::to_string(k));
        }
        for (int k = 1; k <= 4; ++k) {
            a.steps.push_back(k * spacing);
            a.stepLabels.push_back("y " + std::to_string(k));
        }
        a.measure = "For each cross of the bottom row (x 1..4) and the left column (y 1..4): its measured distance from the corner "
                    "cross's centre [m].";
        const double side = 4.0 * spacing + 2.0 * margin;
        a.relief = reliefOver(side, side, std::max(pitch, line / 4.0), [&](double x, double y) {
            for (int i = 0; i < 5; ++i)
                for (int j = 0; j < 5; ++j) {
                    const double cx = margin + i * spacing, cy = margin + j * spacing;
                    const bool horizontal = std::abs(y - cy) <= 0.5 * line && std::abs(x - cx) <= 0.5 * arm;
                    const bool vertical = std::abs(x - cx) <= 0.5 * line && std::abs(y - cy) <= 0.5 * arm;
                    if (horizontal || vertical)
                        return depth;
                }
            return 0.0;
        }, {0.0, depth}, "position-grid");
        out.push_back(a);
    }
    {
        // 5 x 5 identical posts: the spread of their heights is the repeatability.
        const double side = std::max(widths[3], 2.0 * smallest);
        const double period = 3.0 * side;
        CalibrationArtifact a;
        a.id = "repeated-posts";
        a.label = "Repeated posts";
        a.measures = "depthRepeatability";
        a.description = "25 identical square posts " + micro(side) + " wide and " + micro(depth) +
                        " high: the spread of their measured heights is the depth repeatability.";
        for (int k = 0; k < 25; ++k) {
            a.steps.push_back(depth);
            a.stepLabels.push_back("post " + std::to_string(k / 5 + 1) + "," + std::to_string(k % 5 + 1));
        }
        a.measure = "For each post (row, column from the lower left): its measured height [m].";
        const double field = 5.0 * period;
        a.relief = reliefOver(field, field, pitch, [&](double x, double y) {
            const double fx = std::fmod(x, period), fy = std::fmod(y, period);
            return fx >= side && fx < 2.0 * side && fy >= side && fy < 2.0 * side ? depth : 0.0;
        }, {0.0, depth}, "repeated-posts");
        out.push_back(a);
    }
    {
        // Wide flat pads at three levels: their roughness.
        const double pad = std::max(10.0 * largest, 200e-6);
        CalibrationArtifact a;
        a.id = "roughness-pads";
        a.label = "Roughness pads";
        a.measures = "roughness";
        a.description = "Three flat pads " + micro(pad) + " square, at the surface, half and the full depth (" + micro(depth) +
                        "): the roughness measured on each (Ra) is the process's surface quality at that depth.";
        a.steps = {0.0, 0.5 * depth, depth};
        a.stepLabels = {"pad at the surface", "pad at half depth", "pad at full depth"};
        a.measure = "For each pad: its measured roughness Ra [m] (a profilometer or an interferometer, over the middle of the pad).";
        const double gap = 0.5 * pad;
        a.relief = reliefOver(3.0 * pad + 4.0 * gap, pad + 2.0 * gap, std::max(pitch, pad / 64.0), [&](double x, double y) {
            if (y < gap || y >= gap + pad)
                return depth;
            for (int k = 0; k < 3; ++k) {
                const double x0 = gap + k * (pad + gap);
                if (x >= x0 && x < x0 + pad)
                    return depth - a.steps[std::size_t(k)];
            }
            return depth;
        }, {0.0, 0.5 * depth, depth}, "roughness-pads");
        out.push_back(a);
    }
    {
        // A binary Fresnel zone plate: radii r_n = sqrt(n λ f + (n λ / 2)²), the outermost zone
        // about twice the process's feature wide.
        const double lambda = referenceWavelength > 0.0 ? referenceWavelength : 633e-9;
        const int zones = 8;  // transparent and raised pairs
        const double outer = 2.0 * std::max(feat, smallest);
        // The outermost zone's width ≈ λ f / (2 r_N), r_N = sqrt(2 N λ f): f = (2 Δr)² 2N / λ.
        const double focal = 4.0 * outer * outer * 2.0 * zones / lambda;
        std::vector<double> radii;
        for (int n = 1; n <= 2 * zones; ++n)
            radii.push_back(std::sqrt(n * lambda * focal + std::pow(0.5 * n * lambda, 2)));
        const double rMax = radii.back();
        CalibrationArtifact a;
        a.id = "zone-plate";
        a.label = "Reference zone plate";
        a.measures = "focalLength";
        char f[64];
        std::snprintf(f, sizeof f, "%.1f mm", focal * 1e3);
        char w[32];
        std::snprintf(w, sizeof w, "%.0f nm", lambda * 1e9);
        a.description = std::string("A binary Fresnel zone plate of ") + std::to_string(zones) + " raised zones focusing " + w + " light at " + f +
                        " (outermost zone " + micro(radii.back() - radii[radii.size() - 2]) + "), " + micro(depth) +
                        " high: a known optical reference. Its measured focal length tests the radii (f grows as r²); its "
                        "efficiency depends on the depth, which is the process's, not the phase-optimal one.";
        a.steps = {focal};
        a.stepLabels = {"focal length at " + std::string(w)};
        a.measure = std::string("The measured focal length [m] under collimated ") + w + " light (the plane of the smallest spot).";
        const double side = 2.0 * rMax * 1.05;
        a.relief = reliefOver(side, side, std::max(pitch, outer / 5.0), [&](double x, double y) {
            const double r = std::hypot(x - 0.5 * side, y - 0.5 * side);
            const auto k = std::lower_bound(radii.begin(), radii.end(), r) - radii.begin();
            return k < static_cast<long>(radii.size()) && (k % 2) == 1 ? depth : 0.0;
        }, {0.0, depth}, "zone-plate");
        out.push_back(a);
    }
    return out;
}

const CalibrationArtifact* findArtifact(const std::vector<CalibrationArtifact>& artifacts, const std::string& id)
{
    for (const CalibrationArtifact& a : artifacts)
        if (a.id == id)
            return &a;
    return nullptr;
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

// ---------------------------------------------------------------- calibration runs (phase 7)

json CalibrationRun::toJson() const
{
    json list = json::array();
    for (const RunStep& r : steps) {
        json e = {{"present", r.present}};
        e["measured"] = std::isfinite(r.measured) ? json(r.measured) : json(nullptr);
        if (!r.note.empty())
            e["note"] = r.note;
        list.push_back(e);
    }
    return {{"id", id},
            {"artifact", artifact},
            {"device", device},
            {"process", process},
            {"material", material},
            {"calibration", calibration},
            {"calibrationRevision", calibrationRevision},
            {"job", job},
            {"date", date},
            {"by", by},
            {"method", method},
            {"note", note},
            {"parameters", parameters},
            {"artifactSettings", artifactSettings},
            {"steps", list},
            {"files", files}};
}

Result<CalibrationRun> calibrationRunFromJson(const json& j)
{
    using R = Result<CalibrationRun>;
    if (!j.is_object())
        return R::failure("a calibration run is a JSON object");
    CalibrationRun r;
    try {
        r.id = j.value("id", std::string());
        r.artifact = j.value("artifact", std::string());
        r.device = j.value("device", std::string());
        r.process = j.value("process", std::string());
        r.material = j.value("material", std::string());
        r.calibration = j.value("calibration", std::string());
        r.calibrationRevision = j.value("calibrationRevision", 0);
        r.job = j.value("job", std::string());
        r.date = j.value("date", std::string());
        r.by = j.value("by", std::string());
        r.method = j.value("method", std::string());
        r.note = j.value("note", std::string());
        r.parameters = j.value("parameters", json::object());
        r.artifactSettings = j.value("artifactSettings", json::object());
        if (!r.parameters.is_object() || !r.artifactSettings.is_object())
            return R::failure("a run's parameters and artifact settings are objects");
        for (const json& e : j.value("steps", json::array())) {
            RunStep step;
            if (e.is_number()) {
                step.measured = e.get<double>();
            } else if (e.is_null()) {
                step.present = false;
            } else if (e.is_object()) {
                step.present = e.value("present", true);
                if (e.contains("measured") && !e["measured"].is_null())
                    step.measured = e["measured"].get<double>();
                step.note = e.value("note", std::string());
            } else {
                return R::failure("a run's step is a number, null (did not come out) or {present, measured, note}");
            }
            r.steps.push_back(step);
        }
        for (const json& f : j.value("files", json::array()))
            r.files.push_back(f.get<std::string>());
    } catch (const json::exception& e) {
        return R::failure(std::string("a calibration run's field has the wrong type: ") + e.what());
    }
    if (r.artifact.empty() || r.device.empty() || r.process.empty() || r.material.empty())
        return R::failure("a calibration run names its artifact, device, process and material");
    return r;
}

Status validateCalibrationRun(const CalibrationRun& run, const CalibrationArtifact& artifact)
{
    if (run.artifact != artifact.id)
        return Status::failure("the run is of the artifact '" + run.artifact + "', not '" + artifact.id + "'");
    if (run.steps.size() != artifact.steps.size())
        return Status::failure("the run has " + std::to_string(run.steps.size()) + " steps; the artifact '" + artifact.id + "' has " +
                               std::to_string(artifact.steps.size()));
    for (std::size_t k = 0; k < run.steps.size(); ++k) {
        const RunStep& s = run.steps[k];
        if (std::isnan(s.measured))
            continue;
        if (!std::isfinite(s.measured))
            return Status::failure("step " + std::to_string(k + 1) + "'s measured value is not finite");
        if (s.measured < 0.0 || (artifact.measuredUnit == "rad" && s.measured >= 0.5 * kPi))
            return Status::failure("step " + std::to_string(k + 1) + "'s measured value is negative or out of range");
        if (!s.present)
            return Status::failure("step " + std::to_string(k + 1) + " did not come out but has a measured value");
    }
    return Status::success();
}

json StepDeviation::toJson() const
{
    auto num = [](double v) { return std::isfinite(v) ? json(v) : json(nullptr); };
    return {{"label", label}, {"nominal", nominal}, {"present", present}, {"measured", num(measured)}, {"error", num(error)},
            {"relative", num(relative)}};
}

json DeviationAnalysis::toJson() const
{
    json st = json::array(), ms = json::array();
    for (const StepDeviation& d : steps)
        st.push_back(d.toJson());
    for (const Measurement& m : measurements)
        ms.push_back(m.toJson());
    return {{"run", run},
            {"artifact", artifact},
            {"quantity", quantity},
            {"unit", unit},
            {"steps", st},
            {"measuredSteps", measuredSteps},
            {"presentSteps", presentSteps},
            {"bias", bias},
            {"rms", rms},
            {"worst", worst},
            {"scale", scale},
            {"offset", offset},
            {"fitted", fitted},
            {"measurements", ms},
            {"statements", statements}};
}

Result<DeviationAnalysis> analyzeDeviations(const CalibrationArtifact& artifact, const CalibrationRun& run)
{
    using R = Result<DeviationAnalysis>;
    if (Status v = validateCalibrationRun(run, artifact); !v)
        return R::failure(v.message());
    DeviationAnalysis d;
    d.run = run.id;
    d.artifact = artifact.id;
    d.quantity = artifact.measures;
    d.unit = artifact.measuredUnit;
    const bool angles = artifact.measuredUnit == "rad";
    auto show = [&](double v) { return angles ? degrees(v) : micro(v); };
    // The depth ladder's nominal values are passes; their nominal depth is not known (the rate is measured).
    const bool passes = artifact.id == "depth-ladder";
    // The roughness pads' measured values are roughness, not the pads' level.
    const bool roughness = artifact.id == "roughness-pads";
    std::vector<double> nominal, measured;
    for (std::size_t k = 0; k < artifact.steps.size(); ++k) {
        StepDeviation s;
        s.label = k < artifact.stepLabels.size() ? artifact.stepLabels[k] : std::to_string(k + 1);
        s.nominal = artifact.steps[k];
        s.present = run.steps[k].present;
        s.measured = run.steps[k].measured;
        if (s.present)
            ++d.presentSteps;
        if (std::isfinite(s.measured)) {
            ++d.measuredSteps;
            if (!passes && !roughness) {
                s.error = s.measured - s.nominal;
                if (s.nominal != 0.0)
                    s.relative = s.error / s.nominal;
                nominal.push_back(s.nominal);
                measured.push_back(s.measured);
            }
        }
        d.steps.push_back(s);
    }
    if (!nominal.empty()) {
        double sum = 0.0, sq = 0.0;
        for (std::size_t k = 0; k < nominal.size(); ++k) {
            const double e = measured[k] - nominal[k];
            sum += e;
            sq += e * e;
            if (std::abs(e) > std::abs(d.worst))
                d.worst = e;
        }
        d.bias = sum / double(nominal.size());
        d.rms = std::sqrt(sq / double(nominal.size()));
        const double mx = std::accumulate(nominal.begin(), nominal.end(), 0.0) / double(nominal.size());
        const double my = std::accumulate(measured.begin(), measured.end(), 0.0) / double(measured.size());
        double sxx = 0.0, sxy = 0.0;
        for (std::size_t k = 0; k < nominal.size(); ++k) {
            sxx += (nominal[k] - mx) * (nominal[k] - mx);
            sxy += (nominal[k] - mx) * (measured[k] - my);
        }
        if (nominal.size() >= 2 && sxx > 0.0) {
            d.fitted = true;
            d.scale = sxy / sxx;
            d.offset = my - d.scale * mx;
        }
    }
    const std::string source = run.id.empty() ? std::string("a calibration run") : "calibration run " + run.id;
    auto add = [&](const std::string& quantity, double value, const std::string& rule) {
        Measurement m;
        m.quantity = quantity;
        m.value = value;
        m.artifact = artifact.id;
        m.method = run.method.empty() ? "calibration run" : run.method;
        m.date = run.date;
        m.by = run.by;
        m.note = rule + " (" + source + ")";
        d.measurements.push_back(m);
    };
    // The narrowest step from which every larger one came out.
    auto ladder = [&](const char* quantity, double factor, const char* what) {
        std::vector<std::size_t> order(artifact.steps.size());
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return artifact.steps[a] > artifact.steps[b]; });
        std::size_t found = order.size();
        for (std::size_t k = 0; k < order.size(); ++k) {
            if (!run.steps[order[k]].present)
                break;
            found = k;
        }
        if (found == order.size()) {
            d.statements.push_back(std::string("Not even the largest ") + what + " came out: the process needs more than " +
                                   micro(artifact.steps[order.front()] * factor) + " here.");
            return;
        }
        const std::size_t i = order[found];
        const double m = run.steps[i].measured;
        const double value = (std::isfinite(m) ? std::max(m, 0.0) : artifact.steps[i]) * factor;
        add(quantity, value, std::string("the narrowest ") + what + " from which every larger one came out" +
                                 (std::isfinite(m) ? ", its measured size" : ", its drawn size (not measured)"));
        d.statements.push_back(std::string(quantity) + ": " + micro(value) + " (" + what + " " + d.steps[i].label + ").");
    };
    if (artifact.id == "line-ladder") {
        ladder("minFeature", 1.0, "line");
    } else if (artifact.id == "gap-ladder") {
        ladder("minGap", 1.0, "groove");
    } else if (artifact.id == "period-ladder") {
        ladder("minFeature", 0.5, "grating");
    } else if (artifact.id == "depth-ladder") {
        std::vector<double> p, z;
        for (std::size_t k = 0; k < artifact.steps.size(); ++k)
            if (std::isfinite(run.steps[k].measured)) {
                p.push_back(artifact.steps[k]);
                z.push_back(run.steps[k].measured);
            }
        if (p.size() >= 2) {
            double spz = 0.0, spp = 0.0;
            for (std::size_t k = 0; k < p.size(); ++k) {
                spz += p[k] * z[k];
                spp += p[k] * p[k];
            }
            const double rate = spz / spp;
            if (rate > 0.0) {
                add("depthPerPass", rate, "the least-squares rate through zero of the pads' depths over their passes");
                d.statements.push_back("Depth per pass: " + micro(rate) + " over " + std::to_string(p.size()) + " pads.");
                for (std::size_t k = 0; k < d.steps.size(); ++k)
                    if (std::isfinite(d.steps[k].measured)) {
                        d.steps[k].error = d.steps[k].measured - rate * d.steps[k].nominal;
                        d.steps[k].relative = d.steps[k].error / (rate * d.steps[k].nominal);
                    }
                if (p.size() >= 3) {
                    double s = 0.0;
                    for (std::size_t k = 0; k < p.size(); ++k)
                        s += std::pow(z[k] - rate * p[k], 2);
                    const double sd = std::sqrt(s / double(p.size() - 1));
                    if (sd > 0.0) {
                        add("depthRepeatability", sd, "the standard deviation of the pads' depths about the fitted rate");
                        d.statements.push_back("Depth repeatability: " + micro(sd) + ".");
                    }
                }
            }
        } else {
            d.statements.push_back("The depth per pass needs at least two measured pads.");
        }
        for (std::size_t k = 0; k < artifact.steps.size(); ++k)
            if (artifact.steps[k] == 1.0 && std::isfinite(run.steps[k].measured) && run.steps[k].measured > 0.0)
                add("minDepth", run.steps[k].measured, "the one-pass pad's measured depth");
    } else if (artifact.id == "level-staircase" && d.fitted) {
        bool rising = true;
        double prev = -1.0, worstResidual = 0.0, s = 0.0;
        std::size_t n = 0;
        for (std::size_t k = 0; k < artifact.steps.size(); ++k) {
            const double m = run.steps[k].measured;
            if (!std::isfinite(m))
                continue;
            if (prev >= 0.0 && m <= prev)
                rising = false;
            prev = m;
            const double r = m - (d.scale * artifact.steps[k] + d.offset);
            worstResidual = std::max(worstResidual, std::abs(r));
            s += r * r;
            ++n;
        }
        const double rise = artifact.steps.size() > 1 ? artifact.steps[1] - artifact.steps[0] : 0.0;
        const double step = d.scale * rise;
        const double sd = n > 2 ? std::sqrt(s / double(n - 2)) : 0.0;
        if (rising && step > 0.0 && worstResidual < 0.5 * step) {
            add("depthStep", step, "the fitted step of the staircase, every level distinct");
            d.statements.push_back("Depth step: " + micro(step) + " (drawn " + micro(rise) + ").");
            if (sd > 0.0)
                add("depthRepeatability", sd, "the standard deviation of the treads about the fitted staircase");
        } else {
            d.statements.push_back("The levels are not all distinct (a tread no higher than the one before, or off the fitted "
                                   "staircase by half a step): no depth step is demonstrated at " + micro(rise) + ".");
        }
    } else if (artifact.id == "slope-wedge") {
        // The steepest wedge with every shallower one within 10 % of its angle.
        double best = -1.0;
        for (std::size_t k = 0; k < artifact.steps.size(); ++k) {
            const double m = run.steps[k].measured;
            const bool kept = run.steps[k].present && std::isfinite(m) && std::abs(m - artifact.steps[k]) <= 0.1 * artifact.steps[k];
            if (!kept)
                break;
            best = m;
        }
        if (best > 0.0) {
            add("maxSlope", best, "the steepest wedge, with every shallower one, within 10 % of its angle (its measured angle)");
            d.statements.push_back("Maximum slope: " + degrees(best) + ".");
        } else {
            d.statements.push_back("Not even the shallowest wedge kept its angle within 10 % (or it was not measured).");
        }
    } else if (artifact.id == "position-grid") {
        double worst = -1.0;
        for (const StepDeviation& s : d.steps)
            if (std::isfinite(s.error))
                worst = std::max(worst, std::abs(s.error));
        if (worst >= 0.0) {
            add("positioning", std::max(worst, 1e-9), "the largest placement error of the measured crosses");
            d.statements.push_back("Positioning: " + micro(worst) + " (the largest of " + std::to_string(d.measuredSteps) + " crosses).");
        }
    } else if (artifact.id == "repeated-posts") {
        std::vector<double> h;
        for (const RunStep& r : run.steps)
            if (std::isfinite(r.measured))
                h.push_back(r.measured);
        if (h.size() >= 3) {
            const double mean = std::accumulate(h.begin(), h.end(), 0.0) / double(h.size());
            double s = 0.0;
            for (double v : h)
                s += (v - mean) * (v - mean);
            const double sd = std::sqrt(s / double(h.size() - 1));
            if (sd > 0.0)
                add("depthRepeatability", sd, "the standard deviation of " + std::to_string(h.size()) + " identical posts' heights");
            d.statements.push_back("Post height " + micro(mean) + " ± " + micro(sd) + " (drawn " + micro(artifact.steps.front()) + ").");
        } else {
            d.statements.push_back("The repeatability needs at least three measured posts.");
        }
    } else if (artifact.id == "roughness-pads") {
        double worst = -1.0;
        for (const RunStep& r : run.steps)
            if (std::isfinite(r.measured))
                worst = std::max(worst, r.measured);
        if (worst > 0.0) {
            add("roughness", worst, "the largest roughness (Ra) measured on the pads");
            d.statements.push_back("Roughness: " + micro(worst) + " Ra (the largest pad).");
        }
    } else if (artifact.id == "crossed-grating") {
        if (std::isfinite(d.steps[0].relative) && std::isfinite(d.steps[1].relative)) {
            char b[160];
            std::snprintf(b, sizeof b, "Scale along x %+.2f %%, along y %+.2f %%: an anisotropy of %.2f %%.", 100.0 * d.steps[0].relative,
                          100.0 * d.steps[1].relative, 100.0 * std::abs(d.steps[0].relative - d.steps[1].relative));
            d.statements.push_back(b);
        }
    } else if (artifact.id == "zone-plate") {
        if (std::isfinite(d.steps[0].relative)) {
            char b[200];
            std::snprintf(b, sizeof b, "Focal length %+.2f %% from the design: the zones' radii are %+.2f %% off (f grows as r²).",
                          100.0 * d.steps[0].relative, 100.0 * (std::sqrt(1.0 + d.steps[0].relative) - 1.0));
            d.statements.push_back(b);
        }
    }
    if (d.measuredSteps > 0 && !passes && !roughness && artifact.id != "repeated-posts")
        d.statements.push_back("Measured minus drawn: bias " + show(d.bias) + ", RMS " + show(std::abs(d.rms)) + ", worst " + show(d.worst) +
                               (d.fitted ? ", scale " + std::to_string(d.scale).substr(0, 6) : std::string()) + ".");
    if (artifact.id == "line-ladder" && d.measuredSteps > 0 && std::abs(d.bias) > 0.0)
        d.statements.push_back(std::string("Lines come out ") + micro(std::abs(d.bias)) + (d.bias > 0.0 ? " wider" : " narrower") +
                               " than drawn: a design can compensate by that much.");
    if (d.measurements.empty())
        d.statements.push_back("The run supports no calibration value of its own.");
    return d;
}

}  // namespace resonant::fabrication
