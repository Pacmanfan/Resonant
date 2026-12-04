#include "visualization/ColorMap.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace resonant::visualization {

using nlohmann::json;

namespace {

constexpr double kTau = 6.28318530717958647692;

double toLinear(double s) { return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); }
double toGamma(double x) { return x <= 0.0031308 ? 12.92 * x : 1.055 * std::pow(x, 1.0 / 2.4) - 0.055; }

Rgb lch(double l, double c, double hueDegrees)
{
    const double h = hueDegrees * kTau / 360.0;
    return fromOklab({l, c * std::cos(h), c * std::sin(h)});
}

ColorMap make(std::string id, std::string name, ColorMapKind kind, std::vector<ColorStop> stops, std::string description)
{
    ColorMap m;
    m.id = std::move(id);
    m.name = std::move(name);
    m.kind = kind;
    m.stops = std::move(stops);
    m.description = std::move(description);
    m.builtIn = true;
    return m;
}

std::vector<ColorMap> buildMaps()
{
    std::vector<ColorMap> maps;
    // viridis, sampled every tenth: the values the render layers have always used.
    const double viridis[11][3] = {{0.267, 0.005, 0.329}, {0.283, 0.141, 0.458}, {0.254, 0.265, 0.530}, {0.207, 0.372, 0.553},
                                   {0.164, 0.471, 0.558}, {0.128, 0.567, 0.551}, {0.135, 0.659, 0.518}, {0.267, 0.749, 0.441},
                                   {0.478, 0.821, 0.318}, {0.741, 0.873, 0.150}, {0.993, 0.906, 0.144}};
    std::vector<ColorStop> v;
    for (int i = 0; i < 11; ++i)
        v.push_back({i / 10.0, {viridis[i][0], viridis[i][1], viridis[i][2]}});
    maps.push_back(make("viridis", "Viridis", ColorMapKind::Sequential, v,
                        "perceptually uniform sequential map, readable in grey and with the common colour-vision deficiencies (van der Walt "
                        "and Smith, matplotlib, 2015); 11 samples, linear between them"));
    std::vector<ColorStop> gray;
    for (int i = 0; i <= 10; ++i)
        gray.push_back({i / 10.0, fromOklab({0.15 + 0.08 * i, 0.0, 0.0})});
    maps.push_back(make("gray", "Grey", ColorMapKind::Sequential, gray, "OKLab lightness 0.15 to 0.95 at zero chroma: lightness only"));
    maps.push_back(make("blue-white-red", "Blue - white - red", ColorMapKind::Diverging,
                        {{0.0, {0.230, 0.299, 0.754}}, {0.5, {0.865, 0.865, 0.865}}, {1.0, {0.706, 0.016, 0.150}}},
                        "diverging map with the cool-warm endpoints of the render layers (Moreland 2009), linear in sRGB between them"));
    std::vector<ColorStop> blueOrange;
    for (int i = 0; i <= 20; ++i) {
        const double t = i / 20.0, s = std::abs(t - 0.5) * 2.0;  // 1 at the ends, 0 at the centre
        blueOrange.push_back({t, lch(0.97 - 0.52 * s, 0.13 * s, t < 0.5 ? 255.0 : 65.0)});
    }
    maps.push_back(make("blue-orange", "Blue - orange", ColorMapKind::Diverging, blueOrange,
                        "diverging map in OKLab: blue (hue 255 deg) and orange (hue 65 deg) arms of equal lightness rising to a white "
                        "centre; blue and orange stay apart in the red-green colour-vision deficiencies"));
    std::vector<ColorStop> circle;
    for (int i = 0; i <= 36; ++i)
        circle.push_back({i / 36.0, lch(0.72, 0.11, 10.0 * (i % 36) + 30.0)});
    maps.push_back(make("phase-circle", "Phase circle", ColorMapKind::Cyclic, circle,
                        "cyclic map for phases: an isoluminant circle in OKLab (lightness 0.72, chroma 0.11) - equal steps of phase are "
                        "equal steps of hue and no phase looks brighter than another"));
    std::vector<ColorStop> wheel;
    for (int i = 0; i <= 36; ++i) {
        const double t = i / 36.0;
        const auto channel = [&](double k) { return std::clamp(std::abs(std::fmod(t + k, 1.0) * 6.0 - 3.0) - 1.0, 0.0, 1.0) * 0.85 + 0.1; };
        wheel.push_back({t, {channel(0.0), channel(2.0 / 3.0), channel(1.0 / 3.0)}});
    }
    maps.push_back(make("hue-wheel", "Hue wheel", ColorMapKind::Cyclic, wheel,
                        "the render layers' HSV hue wheel for phases (cyclic but not perceptually uniform: yellow and cyan look brighter)"));
    std::vector<ColorStop> categories;
    for (int i = 0; i < 10; ++i)
        categories.push_back({i / 9.0, lch(i % 2 == 0 ? 0.62 : 0.80, 0.12, 36.0 * i + 20.0)});
    maps.push_back(make("categories", "Categories", ColorMapKind::Qualitative, categories,
                        "10 OKLab hues 36 deg apart with alternating lightness, for category indices (materials, regions, species)"));
    return maps;
}

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

}  // namespace

Oklab toOklab(const Rgb& c)
{
    const double r = toLinear(c.r), g = toLinear(c.g), b = toLinear(c.b);
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
    const double m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
    const double s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

Rgb fromOklab(const Oklab& c)
{
    const double l = std::pow(c.l + 0.3963377774 * c.a + 0.2158037573 * c.b, 3);
    const double m = std::pow(c.l - 0.1055613458 * c.a - 0.0638541728 * c.b, 3);
    const double s = std::pow(c.l - 0.0894841775 * c.a - 1.2914855480 * c.b, 3);
    const double r = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
    const double g = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
    const double b = -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s;
    return {toGamma(std::clamp(r, 0.0, 1.0)), toGamma(std::clamp(g, 0.0, 1.0)), toGamma(std::clamp(b, 0.0, 1.0))};
}

std::string_view toString(ColorMapKind kind)
{
    switch (kind) {
    case ColorMapKind::Sequential: return "sequential";
    case ColorMapKind::Diverging: return "diverging";
    case ColorMapKind::Cyclic: return "cyclic";
    case ColorMapKind::Qualitative: return "qualitative";
    }
    return "sequential";
}

std::optional<ColorMapKind> colorMapKindFromString(std::string_view text)
{
    for (ColorMapKind k : {ColorMapKind::Sequential, ColorMapKind::Diverging, ColorMapKind::Cyclic, ColorMapKind::Qualitative})
        if (toString(k) == text)
            return k;
    return std::nullopt;
}

Rgb ColorMap::at(double t) const
{
    if (stops.empty())
        return {};
    if (!std::isfinite(t))
        t = 0.0;
    t = kind == ColorMapKind::Cyclic ? t - std::floor(t) : std::clamp(t, 0.0, 1.0);
    if (kind == ColorMapKind::Qualitative) {
        const auto i = static_cast<std::size_t>(std::min(std::floor(t * static_cast<double>(stops.size())), static_cast<double>(stops.size() - 1)));
        return stops[i].color;
    }
    auto upper = std::upper_bound(stops.begin(), stops.end(), t, [](double x, const ColorStop& s) { return x < s.position; });
    if (upper == stops.begin())
        return stops.front().color;
    if (upper == stops.end())
        return stops.back().color;
    const ColorStop& a = *(upper - 1);
    const ColorStop& b = *upper;
    const double f = b.position > a.position ? (t - a.position) / (b.position - a.position) : 0.0;
    return {a.color.r + f * (b.color.r - a.color.r), a.color.g + f * (b.color.g - a.color.g), a.color.b + f * (b.color.b - a.color.b)};
}

Status ColorMap::validate() const
{
    if (id.empty())
        return Status::failure("a colour map needs an id");
    if (stops.size() < 2)
        return Status::failure("the colour map '" + id + "' needs at least two stops");
    if (stops.front().position != 0.0 || stops.back().position != 1.0)
        return Status::failure("the colour map '" + id + "' must start at 0 and end at 1");
    for (std::size_t i = 0; i < stops.size(); ++i) {
        const Rgb& c = stops[i].color;
        for (double x : {c.r, c.g, c.b})
            if (!(x >= 0.0 && x <= 1.0))
                return Status::failure("the colour map '" + id + "' has a colour component outside 0..1");
        if (i > 0 && !(stops[i].position > stops[i - 1].position))
            return Status::failure("the stops of '" + id + "' must increase strictly");
    }
    if (kind == ColorMapKind::Cyclic) {
        const Rgb& a = stops.front().color;
        const Rgb& b = stops.back().color;
        if (std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) > 1e-6)
            return Status::failure("the cyclic map '" + id + "' must end in the colour it starts with");
    }
    return Status::success();
}

const std::vector<ColorMap>& builtInColorMaps()
{
    static const std::vector<ColorMap> maps = buildMaps();
    return maps;
}

const ColorMap* findColorMap(std::string_view id)
{
    for (const ColorMap& m : builtInColorMaps())
        if (m.id == id)
            return &m;
    return nullptr;
}

const ColorMap& defaultColorMap(const FieldDataset& d)
{
    if (!d.categories.empty())
        return *findColorMap("categories");
    if (d.metadata.quantity.unit == "rad" && d.metadata.quantity.id.find("phase") != std::string::npos)
        return *findColorMap("phase-circle");
    bool negative = false, positive = false;
    for (const FieldFrame& f : d.frames)
        if (!f.components.empty())
            for (std::size_t t = 0; t < f.components[0].size() && !(negative && positive); ++t) {
                if (!d.valid(t))
                    continue;
                const double v = f.components[0].real(t);
                negative = negative || v < 0.0;
                positive = positive || v > 0.0;
            }
    return *findColorMap(negative && positive ? "blue-white-red" : "viridis");
}

json toJson(const ColorMap& m)
{
    json stops = json::array();
    for (const ColorStop& s : m.stops)
        stops.push_back({s.position, s.color.r, s.color.g, s.color.b});
    return {{"id", m.id}, {"name", m.name}, {"kind", std::string(toString(m.kind))}, {"description", m.description}, {"stops", stops}};
}

Result<ColorMap> colorMapFromJson(const json& v)
{
    try {
        ColorMap m;
        m.id = v.at("id").get<std::string>();
        m.name = v.value("name", m.id);
        const std::string kind = v.at("kind").get<std::string>();
        const auto k = colorMapKindFromString(kind);
        if (!k)
            return Result<ColorMap>::failure("unknown colour-map kind '" + kind + "' (sequential, diverging, cyclic, qualitative)");
        m.kind = *k;
        m.description = v.value("description", std::string());
        for (const json& s : v.at("stops")) {
            if (!s.is_array() || s.size() != 4)
                return Result<ColorMap>::failure("a stop is [position, r, g, b]");
            m.stops.push_back({s[0].get<double>(), {s[1].get<double>(), s[2].get<double>(), s[3].get<double>()}});
        }
        if (Status st = m.validate(); !st)
            return Result<ColorMap>::failure(st.message());
        if (findColorMap(m.id))
            return Result<ColorMap>::failure("'" + m.id + "' is a built-in map: give the custom map its own id");
        return m;
    } catch (const std::exception& e) {
        return Result<ColorMap>::failure(std::string("not a colour map: ") + e.what());
    }
}

std::string_view toString(Scaling scaling)
{
    switch (scaling) {
    case Scaling::Linear: return "linear";
    case Scaling::Logarithmic: return "logarithmic";
    case Scaling::Symmetric: return "symmetric";
    }
    return "linear";
}

std::optional<Scaling> scalingFromString(std::string_view text)
{
    for (Scaling s : {Scaling::Linear, Scaling::Logarithmic, Scaling::Symmetric})
        if (toString(s) == text)
            return s;
    return std::nullopt;
}

Status ColorScale::validate() const
{
    if (colorMap.empty())
        return Status::failure("the scale names no colour map");
    if (!(opacity >= 0.0 && opacity <= 1.0))
        return Status::failure("the opacity is between 0 and 1");
    if (bands < 0 || bands == 1)
        return Status::failure("discrete bands are 2 or more (0: continuous)");
    if (!automaticRange) {
        if (!std::isfinite(minimum) || !std::isfinite(maximum) || !(maximum > minimum))
            return Status::failure("a fixed range needs a finite minimum below its maximum");
        if (scaling == Scaling::Logarithmic && !(minimum > 0.0))
            return Status::failure("a logarithmic scale starts above zero");
    }
    if (below && above && !(*above > *below))
        return Status::failure("the upper threshold must lie above the lower one");
    return Status::success();
}

Result<ColorScale> resolve(const ColorScale& scale, const FieldDataset& d, std::optional<std::size_t> frame)
{
    if (Status s = scale.validate(); !s)
        return Result<ColorScale>::failure(s.message());
    if (d.layout.rank != 0 || d.complex)
        return Result<ColorScale>::failure("a colour scale maps a real scalar: derive one first (a magnitude, a component, a phase, a level)");
    if (frame && *frame >= d.frames.size())
        return Result<ColorScale>::failure("the dataset has no frame " + std::to_string(*frame));
    ColorScale r = scale;
    if (scale.automaticRange) {
        double lo = std::numeric_limits<double>::infinity(), hi = -lo;
        const std::size_t first = frame ? *frame : 0, last = frame ? *frame + 1 : d.frames.size();
        for (std::size_t f = first; f < last; ++f)
            for (std::size_t t = 0; t < d.tupleCount(); ++t) {
                if (!d.valid(t))
                    continue;
                const double v = d.real(f, t);
                if (!std::isfinite(v) || (scale.scaling == Scaling::Logarithmic && !(v > 0.0)))
                    continue;
                lo = std::min(lo, v);
                hi = std::max(hi, v);
            }
        if (!(lo <= hi))
            return Result<ColorScale>::failure(scale.scaling == Scaling::Logarithmic ? "the dataset has no positive value for a logarithmic scale"
                                                                                     : "the dataset has no valid value");
        r.minimum = lo;
        r.maximum = hi;
    }
    if (r.scaling == Scaling::Symmetric) {
        const double m = std::max(std::abs(r.minimum), std::abs(r.maximum));
        r.minimum = -m;
        r.maximum = m;
    }
    return r;
}

std::optional<double> normalized(const ColorScale& s, const ColorMap& map, double v)
{
    if (!std::isfinite(v))
        return std::nullopt;
    if ((s.below && v < *s.below) || (s.above && v > *s.above))
        return std::nullopt;
    double t = 0.5;
    if (s.maximum > s.minimum) {
        if (s.scaling == Scaling::Logarithmic) {
            if (!(v > 0.0))
                return std::nullopt;
            t = std::log(v / s.minimum) / std::log(s.maximum / s.minimum);
        } else {
            t = (v - s.minimum) / (s.maximum - s.minimum);
        }
    }
    if (map.kind != ColorMapKind::Cyclic)
        t = std::clamp(t, 0.0, 1.0);
    if (s.bands > 1) {
        const double wrapped = map.kind == ColorMapKind::Cyclic ? t - std::floor(t) : t;
        t = (std::min(std::floor(wrapped * s.bands), static_cast<double>(s.bands - 1)) + 0.5) / s.bands;
    }
    return t;
}

std::optional<std::array<double, 4>> colorOf(const ColorScale& s, const ColorMap& map, double v)
{
    const auto t = normalized(s, map, v);
    if (!t)
        return std::nullopt;
    const Rgb c = map.at(*t);
    return std::array<double, 4>{c.r, c.g, c.b, s.opacity};
}

std::vector<double> niceTicks(double lo, double hi, int target, Scaling scaling)
{
    std::vector<double> ticks;
    if (!std::isfinite(lo) || !std::isfinite(hi) || !(hi >= lo) || target < 1)
        return ticks;
    if (hi == lo)
        return {lo};
    if (scaling == Scaling::Logarithmic && lo > 0.0) {
        const int first = static_cast<int>(std::ceil(std::log10(lo) - 1e-12)), last = static_cast<int>(std::floor(std::log10(hi) + 1e-12));
        const bool fine = last - first < 2;
        for (int k = first - 1; k <= last; ++k)
            for (double m : fine ? std::vector<double>{1, 2, 5} : std::vector<double>{1}) {
                const double v = m * std::pow(10.0, k);
                if (v >= lo * (1 - 1e-12) && v <= hi * (1 + 1e-12))
                    ticks.push_back(v);
            }
        return ticks;
    }
    const double raw = (hi - lo) / target;
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    double step = magnitude;
    for (double m : {1.0, 2.0, 2.5, 5.0, 10.0})
        if (m * magnitude >= raw) {
            step = m * magnitude;
            break;
        }
    const double start = std::ceil(lo / step - 1e-9) * step;
    for (double v = start; v <= hi + 1e-9 * step; v += step)
        ticks.push_back(std::abs(v) < 1e-12 * step ? 0.0 : v);
    return ticks;
}

std::string formatTick(double value, double step)
{
    char buffer[48];
    const double a = std::abs(value);
    if (value != 0.0 && (a >= 1e5 || a < 1e-3)) {
        std::snprintf(buffer, sizeof buffer, "%.3g", value);
        return buffer;
    }
    int decimals = 0;
    if (step > 0.0 && std::isfinite(step)) {
        decimals = std::max(0, static_cast<int>(-std::floor(std::log10(step) + 1e-9)));
        const double scaled = step * std::pow(10.0, decimals);
        if (std::abs(scaled - std::round(scaled)) > 1e-6)
            ++decimals;  // 2.5, 0.25
    }
    std::snprintf(buffer, sizeof buffer, "%.*f", std::min(decimals, 12), value);
    return buffer;
}

Legend makeLegend(const ColorScale& s, const ColorMap& map, const FieldDataset& d)
{
    Legend l;
    l.title = d.metadata.quantity.name;
    l.unit = d.metadata.quantity.unit;
    l.colorMap = map.id;
    l.kind = map.kind;
    l.scaling = s.scaling;
    l.minimum = s.minimum;
    l.maximum = s.maximum;
    l.bands = s.bands;
    const std::string unit = l.unit == "1" ? std::string() : " " + l.unit;
    if (!d.categories.empty()) {
        for (std::size_t i = 0; i < d.categories.size(); ++i) {
            l.categories.push_back(d.categories[i]);
            l.colors.push_back(map.kind == ColorMapKind::Qualitative ? map.stops[i % map.stops.size()].color
                                                                     : map.at(d.categories.size() > 1 ? static_cast<double>(i) / (d.categories.size() - 1) : 0.5));
        }
    } else {
        const int samples = s.bands > 1 ? s.bands : 64;
        for (int i = 0; i < samples; ++i)
            l.colors.push_back(map.at(s.bands > 1 ? (i + 0.5) / samples : static_cast<double>(i) / (samples - 1)));
        const auto ticks = niceTicks(s.minimum, s.maximum, 5, s.scaling);
        const double step = ticks.size() > 1 ? ticks[1] - ticks[0] : std::abs(s.maximum - s.minimum);
        ColorScale plain = s;
        plain.below.reset();
        plain.above.reset();
        plain.bands = 0;
        for (double v : ticks)
            if (const auto t = normalized(plain, map, v))
                l.ticks.push_back({v, *t, formatTick(v, s.scaling == Scaling::Logarithmic ? v : step)});
    }
    if (s.maximum == s.minimum)
        l.notes.push_back("the field is constant: " + number(s.minimum) + unit);
    if (s.scaling == Scaling::Logarithmic)
        l.notes.push_back("logarithmic scale: zero and negative values are not drawn");
    if (s.scaling == Scaling::Symmetric)
        l.notes.push_back("symmetric about zero");
    if (map.kind == ColorMapKind::Cyclic)
        l.notes.push_back("cyclic colours: values " + number(s.maximum - s.minimum) + unit + " apart have the same colour");
    if (s.bands > 1)
        l.notes.push_back(std::to_string(s.bands) + " discrete bands");
    if (!s.automaticRange && map.kind != ColorMapKind::Cyclic)
        l.notes.push_back("fixed range: values outside " + number(s.minimum) + " .. " + number(s.maximum) + unit + " take the end colours");
    if (s.below)
        l.notes.push_back("values below " + number(*s.below) + unit + " are not drawn");
    if (s.above)
        l.notes.push_back("values above " + number(*s.above) + unit + " are not drawn");
    if (d.mask)
        l.notes.push_back("not drawn where " + d.mask->reason);
    if (s.opacity < 1.0)
        l.notes.push_back("drawn at " + number(s.opacity * 100.0) + " % opacity");
    if (d.metadata.provenance != Provenance::Computed)
        l.notes.push_back(std::string(toString(d.metadata.provenance)) + " data");
    if (d.metadata.representation == "homogenized")
        l.notes.push_back("homogenized" + (d.metadata.scale.empty() ? std::string() : " at the " + d.metadata.scale + " scale") +
                          ": an effective description, not the field inside the architecture");
    else if (d.metadata.representation == "resolved")
        l.notes.push_back("resolved" + (d.metadata.scale.empty() ? std::string() : " at the " + d.metadata.scale + " scale") +
                          ": the internal architecture to the stated resolution");
    if (!d.metadata.derivation.empty())
        l.notes.push_back("derived: " + d.metadata.derivation.back());
    return l;
}

}  // namespace resonant::visualization
