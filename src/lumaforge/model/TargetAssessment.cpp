#include "TargetAssessment.h"

#include "LumaScene.h"
#include "SourcePresets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
namespace optics = resonant::optics;

namespace {

std::string mm(double metres)
{
    char b[32];
    if (metres < 0.01)
        std::snprintf(b, sizeof b, "%.2f mm", metres * 1000.0);
    else
        std::snprintf(b, sizeof b, "%.0f mm", metres * 1000.0);
    return b;
}

std::string times(double v)
{
    char b[32];
    std::snprintf(b, sizeof b, v < 10 ? "%.1f" : "%.0f", v);
    return b;
}

// The lengths (cells) of the runs of lit and of dark cells along the rows and the columns that do
// not touch the picture's edge: the widths of its strokes and of the gaps between them.
std::vector<int> interiorRuns(const GrayRaster& r, double level)
{
    std::vector<int> runs;
    auto scan = [&](int count, int length, auto value) {
        for (int line = 0; line < count; ++line) {
            int start = 0;
            for (int k = 1; k <= length; ++k) {
                if (k < length && (value(line, k) >= level) == (value(line, start) >= level))
                    continue;
                if (start > 0 && k < length)
                    runs.push_back(k - start);
                start = k;
            }
        }
    };
    scan(r.ny, r.nx, [&](int j, int i) { return r.at(i, j); });
    scan(r.nx, r.ny, [&](int i, int j) { return r.at(i, j); });
    return runs;
}

}  // namespace

json TargetAssessment::toJson() const
{
    json adj = json::array();
    for (const TargetAdjustment& a : adjustments)
        adj.push_back({{"id", a.id}, {"label", a.label}, {"why", a.why}, {"change", a.change}});
    return {{"verdict", verdict},
            {"litFraction", litFraction},
            {"meanToPeak", meanToPeak},
            {"pixelSize", pixelSize},
            {"finestFeature", finestFeature},
            {"blur", blur},
            {"angularSize", angularSize},
            {"concentration", concentration},
            {"lostDetail", lostDetail},
            {"findings", findings},
            {"adjustments", adj}};
}

Result<double> lightAngularSize(const LumaProject& project)
{
    const OpticGeometry g = opticGeometry(project);
    ApertureFrame aperture;
    aperture.width = g.width;
    aperture.height = g.height;
    aperture.front = -0.5 * g.thickness;
    auto source = buildSource(project.light, aperture);
    if (!source)
        return Result<double>::failure(source.message());
    const optics::OpticalSource& s = source.value();
    switch (s.kind) {
    case optics::SourceKind::Sun:
        return 2.0 * s.angularRadius;
    case optics::SourceKind::Directional:
        return 0.0;
    case optics::SourceKind::Laser: {
        if (s.divergence > 0)
            return 2.0 * s.divergence;
        const double lambda = s.spectrum.meanWavelength();
        return 2.0 * s.m2 * lambda / (M_PI * std::max(s.waist, 1e-9));
    }
    case optics::SourceKind::Extended: {
        // Light from every direction of a cos^m distribution: its full width at half intensity.
        return 2.0 * std::acos(std::pow(0.5, 1.0 / std::max(s.exponent, 1e-6)));
    }
    case optics::SourceKind::Point:
    case optics::SourceKind::Spotlight:
    case optics::SourceKind::Led: {
        // The emitter seen from the optic.
        const double distance = std::abs(s.position.z() - aperture.front);
        const double size = s.kind == optics::SourceKind::Point ? 0.0 : s.apertureWidth;
        return distance > 0 ? 2.0 * std::atan(0.5 * size / distance) : M_PI;
    }
    }
    return Result<double>::failure("the light's angular size is not known");
}

TargetAssessment assessTarget(const GrayRaster& r, const LumaProject& project)
{
    TargetAssessment a;
    if (r.nx < 1 || r.ny < 1) {
        a.verdict = "unrealistic";
        a.findings.push_back("There is no target yet.");
        return a;
    }
    double peak = 0, low = 1;
    for (double v : r.v) {
        peak = std::max(peak, v);
        low = std::min(low, v);
    }
    const double mean = r.mean();
    const ProjectionSettings& proj = project.projection;
    const double aspect = project.target.width > 0 ? project.target.height / project.target.width : 1.0;
    const double imageWidth = proj.size, imageHeight = proj.size * aspect;
    a.pixelSize = std::max(imageWidth / r.nx, imageHeight / r.ny);

    if (peak <= 0.0) {
        a.verdict = "unrealistic";
        a.findings.push_back("The target is entirely dark. A clear optic cannot remove light: everything it lets through lands "
                             "somewhere, so an image needs bright parts.");
        json processing = project.target.processing.is_array() ? project.target.processing : json::array();
        processing.push_back({{"op", "invert"}});
        a.adjustments.push_back({"invert", "Invert the target", "Make the dark parts bright: the light then draws them.",
                                 {{"stage", 1}, {"settings", {{"processing", processing}}}}});
        return a;
    }
    a.meanToPeak = mean / peak;
    std::size_t lit = 0;
    for (double v : r.v)
        lit += v >= 0.5 * peak;
    a.litFraction = double(lit) / double(r.v.size());

    // Energy: the light through the aperture spread over the image, concentrated where it is bright.
    const OpticGeometry g = opticGeometry(project);
    const double opticArea = g.width * g.height, imageArea = imageWidth * imageHeight;
    a.concentration = imageArea > 0 ? (opticArea / imageArea) / std::max(a.meanToPeak, 1e-9) : 0.0;

    // Blur from the light's angular size.
    auto angular = lightAngularSize(project);
    if (angular) {
        a.angularSize = angular.value();
        a.blur = proj.distance * std::tan(std::min(a.angularSize, 3.0) / 2.0) * 2.0;
    }
    std::vector<int> runs = interiorRuns(r, 0.5 * peak);
    if (!runs.empty()) {
        std::sort(runs.begin(), runs.end());
        a.finestFeature = runs[runs.size() / 10] * a.pixelSize;
        std::size_t narrow = 0;
        for (int run : runs)
            narrow += run * a.pixelSize < a.blur;
        a.lostDetail = double(narrow) / double(runs.size());
    } else {
        a.finestFeature = std::max(imageWidth, imageHeight);
    }

    bool unrealistic = false, limited = false;
    if (peak - low < 0.02) {
        limited = true;
        a.findings.push_back("The target is almost uniform: the optic would only spread the light evenly over it. That is possible, "
                             "but it is not an image.");
    }
    if (angular && a.blur > 0.25 * std::min(imageWidth, imageHeight)) {
        unrealistic = true;
        a.findings.push_back("This light arrives from too wide a range of directions (about " + times(a.angularSize * 180.0 / M_PI) +
                             "°): at " + mm(proj.distance) + " every point of the image is spread over about " + mm(a.blur) +
                             ", a large part of the image itself. A clear optic cannot form a sharp image from it.");
        a.adjustments.push_back({"use-sunlight", "Use sunlight or a laser", "Light from a small source (the sun's disc, a laser) is "
                                                                             "nearly parallel and keeps the image sharp.",
                                 {{"stage", 2}, {"settings", {{"preset", "sunlight"}}}}});
    } else if (angular && a.lostDetail > 0.05) {
        limited = true;
        a.findings.push_back("The light's own blur at this distance is about " + mm(a.blur) + " (its angular size times the " +
                             mm(proj.distance) + " distance). " + std::to_string(int(std::lround(100 * a.lostDetail))) +
                             "% of the target's strokes and gaps are narrower than that (the finest are about " + mm(a.finestFeature) +
                             ") and will blur together.");
        const double factor = std::min(4.0, std::max(1.25, a.blur / std::max(a.finestFeature, 1e-9)));
        a.adjustments.push_back({"larger-image", "Make the image " + times(factor) + " times larger",
                                 "Details grow with the image; the blur does not.",
                                 {{"stage", 3}, {"settings", {{"size", proj.size * factor}}}}});
        a.adjustments.push_back({"closer", "Bring the projection closer",
                                 "The blur grows with the distance: at half the distance it is half as wide.",
                                 {{"stage", 3}, {"settings", {{"distance", proj.distance * 0.5}}}}});
    }
    if (a.concentration < 1.0) {
        limited = true;
        a.findings.push_back("The image is larger than the optic: even its brightest part receives only about " +
                             times(100.0 * a.concentration) +
                             "% of the irradiance arriving at the optic (energy is conserved), so in bright surroundings it may be "
                             "hard to see.");
        a.adjustments.push_back({"smaller-image", "Make the image smaller", "The same light on a smaller area is brighter.",
                                 {{"stage", 3}, {"settings", {{"size", proj.size * 0.5}}}}});
    }
    if (project.target.mode == "grayscale") {
        a.findings.push_back("A grey target is a relative irradiance: a passive optic redistributes the light it receives, so the "
                             "levels are reproduced relative to one another, not as absolute brightness" +
                             std::string(angular && a.blur > a.pixelSize ? ", and levels closer together than the blur mix" : "") +
                             ".");
    }
    if (a.litFraction < 0.01 && peak - low >= 0.02) {
        limited = true;
        a.findings.push_back("Less than 1% of the image is bright: all the light is gathered into small areas, which needs steep "
                             "surfaces; very bright, small spots are possible but sensitive to the light's direction.");
    }
    a.verdict = unrealistic ? "unrealistic" : (limited ? "limited" : "achievable");
    if (a.verdict == "achievable")
        a.findings.push_back("Nothing in this target is beyond what a passive optic can do with this light and distance; the design "
                             "calculation measures how closely it is reached.");
    return a;
}

}  // namespace lumaforge
