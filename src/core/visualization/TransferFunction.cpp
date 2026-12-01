#include "visualization/TransferFunction.h"

#include <algorithm>
#include <cmath>

namespace resonant::visualization {

using nlohmann::json;

namespace {

struct Preset {
    const char* name;
    const char* map;
    std::vector<OpacityPoint> opacity;
    double gamma, density, brightness, threshold, contrast, gradient;
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p = {
        // Soft clouds: a slow rise, low density, gentle emission.
        {"soft-cloud", "gray", {{0.0, 0.0}, {0.15, 0.02}, {0.6, 0.35}, {1.0, 0.6}}, 1.6, 30.0, 0.9, 0.05, 1.0, 0.0},
        // Dense smoke: opacity rises early and saturates, little emission.
        {"dense-smoke", "gray", {{0.0, 0.0}, {0.1, 0.4}, {0.4, 0.9}, {1.0, 1.0}}, 1.0, 120.0, 0.45, 0.02, 1.0, 0.0},
        // Fine mist: thin everywhere, so the inside stays visible.
        {"fine-mist", "viridis", {{0.0, 0.0}, {1.0, 0.25}}, 1.0, 12.0, 1.0, 0.02, 1.0, 0.0},
        // Luminous energy: dark where little, bright emission where much.
        {"luminous-energy", "viridis", {{0.0, 0.0}, {0.3, 0.05}, {1.0, 1.0}}, 2.0, 40.0, 1.8, 0.05, 1.0, 0.0},
        // Transparent density: opacity proportional to the value, nothing else.
        {"transparent-density", "viridis", {{0.0, 0.0}, {1.0, 1.0}}, 1.0, 25.0, 1.0, 0.0, 1.0, 0.0},
        // High-contrast scientific: steep curve, boundaries emphasized by the gradient.
        {"high-contrast", "viridis", {{0.0, 0.0}, {0.45, 0.0}, {0.55, 0.9}, {1.0, 1.0}}, 1.0, 80.0, 1.2, 0.0, 1.5, 0.6},
        // Multilayer: three opaque shells at a quarter, a half and three quarters of the range.
        {"multilayer",
         "viridis",
         {{0.0, 0.0}, {0.2, 0.0}, {0.25, 0.8}, {0.3, 0.0}, {0.45, 0.0}, {0.5, 0.8}, {0.55, 0.0}, {0.7, 0.0}, {0.75, 0.8}, {0.8, 0.0}, {1.0, 0.0}},
         1.0, 150.0, 1.0, 0.0, 1.0, 0.0},
    };
    return p;
}

}  // namespace

Status TransferFunction::validate() const
{
    if (Status s = scale.validate(); !s)
        return s;
    if (opacity.size() < 2 || opacity.front().position != 0.0 || opacity.back().position != 1.0)
        return Status::failure("the opacity curve runs from 0 to 1 with at least two points");
    for (std::size_t i = 0; i < opacity.size(); ++i) {
        if (!(opacity[i].opacity >= 0.0 && opacity[i].opacity <= 1.0))
            return Status::failure("curve opacities are between 0 and 1");
        if (i > 0 && !(opacity[i].position > opacity[i - 1].position))
            return Status::failure("the opacity curve's positions must increase strictly");
    }
    if (!(opacityGamma > 0.0) || !(density >= 0.0) || !(brightness >= 0.0) || !(threshold >= 0.0 && threshold < 1.0) || !(contrast > 0.0) ||
        !(gradientResponse >= 0.0 && gradientResponse <= 1.0))
        return Status::failure("a transfer function needs a positive gamma and contrast, a non-negative density and brightness, a threshold in "
                               "[0, 1) and a gradient response in [0, 1]");
    return Status::success();
}

double TransferFunction::opacityAt(double t) const
{
    t = std::clamp(t, 0.0, 1.0);
    if (t < threshold)
        return 0.0;
    t = std::pow(t, 1.0 / contrast);
    auto upper = std::upper_bound(opacity.begin(), opacity.end(), t, [](double x, const OpacityPoint& p) { return x < p.position; });
    double o = 0.0;
    if (upper == opacity.begin())
        o = opacity.front().opacity;
    else if (upper == opacity.end())
        o = opacity.back().opacity;
    else {
        const OpacityPoint& a = *(upper - 1);
        const OpacityPoint& b = *upper;
        o = a.opacity + (t - a.position) / (b.position - a.position) * (b.opacity - a.opacity);
    }
    return std::pow(std::clamp(o, 0.0, 1.0), opacityGamma);
}

std::vector<std::array<float, 4>> TransferFunction::table(const ColorMap& map) const
{
    std::vector<std::array<float, 4>> t(256);
    for (int j = 0; j < 256; ++j) {
        const double x = j / 255.0;
        const Rgb c = map.at(std::pow(x, 1.0 / contrast));
        // A signed quantity on a symmetric scale: the colour from the value, the opacity from its
        // magnitude (|2x - 1|), so zero is transparent and both signs show.
        const double o = signedMagnitude ? opacityAt(std::abs(2.0 * x - 1.0)) : opacityAt(x);
        t[static_cast<std::size_t>(j)] = {static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b), static_cast<float>(o)};
    }
    return t;
}

const std::vector<std::string>& transferPresets()
{
    static const std::vector<std::string> names = [] {
        std::vector<std::string> n;
        for (const Preset& p : presets())
            n.emplace_back(p.name);
        return n;
    }();
    return names;
}

Result<TransferFunction> transferPreset(std::string_view name, const ColorScale& resolved)
{
    for (const Preset& p : presets())
        if (name == p.name) {
            TransferFunction tf;
            tf.preset = p.name;
            tf.scale = resolved;
            if (tf.scale.colorMap.empty() || tf.scale.colorMap == "viridis")
                tf.scale.colorMap = p.map;
            tf.opacity = p.opacity;
            tf.opacityGamma = p.gamma;
            tf.density = p.density;
            tf.brightness = p.brightness;
            tf.threshold = p.threshold;
            tf.contrast = p.contrast;
            tf.gradientResponse = p.gradient;
            tf.signedMagnitude = resolved.scaling == Scaling::Symmetric;
            if (Status s = tf.validate(); !s)
                return Result<TransferFunction>::failure(s.message());
            return tf;
        }
    return Result<TransferFunction>::failure("unknown appearance '" + std::string(name) + "'");
}

json toJson(const TransferFunction& tf)
{
    json points = json::array();
    for (const OpacityPoint& p : tf.opacity)
        points.push_back({p.position, p.opacity});
    json scale = {{"colorMap", tf.scale.colorMap},
                  {"scaling", std::string(toString(tf.scale.scaling))},
                  {"automaticRange", tf.scale.automaticRange},
                  {"minimum", tf.scale.minimum},
                  {"maximum", tf.scale.maximum},
                  {"bands", tf.scale.bands},
                  {"opacity", tf.scale.opacity}};
    if (tf.scale.below)
        scale["below"] = *tf.scale.below;
    if (tf.scale.above)
        scale["above"] = *tf.scale.above;
    return {{"preset", tf.preset},       {"scale", scale},           {"opacity", points},         {"opacityGamma", tf.opacityGamma},
            {"density", tf.density},     {"brightness", tf.brightness}, {"threshold", tf.threshold}, {"contrast", tf.contrast},
            {"gradientResponse", tf.gradientResponse}, {"signedMagnitude", tf.signedMagnitude}};
}

Result<TransferFunction> transferFunctionFromJson(const json& v)
{
    try {
        TransferFunction tf;
        tf.preset = v.value("preset", std::string("custom"));
        const json& s = v.at("scale");
        tf.scale.colorMap = s.at("colorMap").get<std::string>();
        const auto scaling = scalingFromString(s.at("scaling").get<std::string>());
        if (!scaling)
            return Result<TransferFunction>::failure("unknown scaling");
        tf.scale.scaling = *scaling;
        tf.scale.automaticRange = s.value("automaticRange", true);
        tf.scale.minimum = s.value("minimum", 0.0);
        tf.scale.maximum = s.value("maximum", 1.0);
        tf.scale.bands = s.value("bands", 0);
        tf.scale.opacity = s.value("opacity", 1.0);
        if (s.contains("below"))
            tf.scale.below = s.at("below").get<double>();
        if (s.contains("above"))
            tf.scale.above = s.at("above").get<double>();
        tf.opacity.clear();
        for (const json& p : v.at("opacity")) {
            if (!p.is_array() || p.size() != 2)
                return Result<TransferFunction>::failure("an opacity point is [position, opacity]");
            tf.opacity.push_back({p[0].get<double>(), p[1].get<double>()});
        }
        tf.opacityGamma = v.value("opacityGamma", 1.0);
        tf.density = v.value("density", 50.0);
        tf.brightness = v.value("brightness", 1.0);
        tf.threshold = v.value("threshold", 0.0);
        tf.contrast = v.value("contrast", 1.0);
        tf.gradientResponse = v.value("gradientResponse", 0.0);
        tf.signedMagnitude = v.value("signedMagnitude", false);
        if (Status st = tf.validate(); !st)
            return Result<TransferFunction>::failure(st.message());
        return tf;
    } catch (const std::exception& e) {
        return Result<TransferFunction>::failure(std::string("not a transfer function: ") + e.what());
    }
}

double sampleOpacity(double extinctionPerMetre, double step)
{
    return 1.0 - std::exp(-std::max(0.0, extinctionPerMetre) * std::max(0.0, step));
}

}  // namespace resonant::visualization
