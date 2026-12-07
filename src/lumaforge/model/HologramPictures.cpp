#include "HologramPictures.h"

#include "optics/ImageFile.h"
#include "optics/TargetDistribution.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace lumaforge {

using json = nlohmann::json;
using resonant::Result;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kMargin = 0.06;  // the engine's own margin around text, images and drawings

double clamp01(double v) { return std::clamp(v, 0.0, 1.0); }
// 1 where d < 0 (inside), 0 where d > 0, a soft edge `edge` wide between.
double soft(double d, double edge) { return clamp01(0.5 - d / edge); }
double mix(double a, double b, double t) { return a + (b - a) * t; }
// About 0 on an ellipse's outline, negative inside (in units of its smaller radius).
double ellipse(double x, double y, double cx, double cy, double a, double b)
{
    return (std::hypot((x - cx) / a, (y - cy) / b) - 1.0) * std::min(a, b);
}

// A portrait: a head and shoulders lit from the upper left, in grey levels (u to the right, v up,
// both from -1 to 1). Drawn from fixed numbers: a head shaded as a lit ellipsoid, hair, eyes with
// their irises and highlights, brows, a nose by its shadow, lips, a neck and a garment.
double portraitAt(double su, double sv)
{
    // The head fills the frame: the drawing's own coordinates are 0.8 of the frame's.
    const double u = 0.8 * su, v = 0.8 * sv;
    const double lx = -0.45, ly = 0.40, lz = 0.80, ln = std::sqrt(lx * lx + ly * ly + lz * lz);
    auto lambert = [&](double nx, double ny) {
        const double nz = std::sqrt(std::max(0.0, 1.0 - nx * nx - ny * ny));
        return std::max(0.0, (nx * lx + ny * ly + nz * lz) / ln);
    };
    const double edge = 0.012;
    double g = 0.04 + 0.03 * (sv + 1.0);  // the background, lighter towards the top
    // The garment over the shoulders.
    {
        const double a = 0.9, b = 0.6, cy = -1.25;
        const double in = soft(ellipse(u, v, 0.0, cy, a, b), edge);
        g = mix(g, 0.16 + 0.40 * lambert(std::clamp(0.9 * u / a, -0.95, 0.95), std::clamp(0.9 * (v - cy) / b, -0.95, 0.95)), in);
        // The neckline.
        g = mix(g, 0.10, in * soft(ellipse(u, v, 0.0, -0.66, 0.2, 0.09), 0.02));
    }
    // The hair behind the head, falling to the shoulders.
    auto hair = [&](double x, double y) {
        const double strands = 0.012 * std::sin(40.0 * std::atan2(y - 0.55, x)) + 0.008 * std::sin(23.0 * std::atan2(y - 0.6, x + 0.2));
        return 0.08 + 0.22 * lambert(std::clamp(0.95 * x / 0.47, -0.95, 0.95), std::clamp(0.95 * (y - 0.04) / 0.64, -0.95, 0.95)) +
               strands;
    };
    {
        const double in = soft(ellipse(u, v, 0.0, 0.04, 0.47, 0.64), edge) * soft(-0.58 - v, 0.05);
        g = mix(g, hair(u, v), in);
    }
    // The neck, in the head's shadow under the chin.
    {
        const double half = 0.12 + 0.12 * std::max(0.0, -0.52 - v);  // wider towards the shoulders
        const double in = soft(std::abs(u) - half, edge) * soft(v + 0.1, edge) * soft(-0.8 - v, edge);
        const double shade = lambert(std::clamp(0.9 * u / half, -0.9, 0.9), 0.0);
        const double chin = 1.0 - 0.45 * soft(std::abs(v + 0.47) - 0.05, 0.06);
        g = mix(g, (0.2 + 0.45 * shade) * chin, in);
    }
    // The face: an egg-shaped head, narrower towards the chin.
    const double cy = 0.02, b = 0.46;
    const double below = std::max(0.0, (cy - v) / b);
    const double a = 0.34 * (1.0 - 0.2 * below * below);
    const double face = soft(ellipse(u, v, 0.0, cy, a, b), edge);
    if (face > 0.0) {
        double s = 0.28 + 0.62 * lambert(std::clamp(0.92 * u / a, -0.95, 0.95), std::clamp(0.92 * (v - cy) / b, -0.95, 0.95));
        for (const double side : {-1.0, 1.0}) {
            const double ex = side * 0.13, ey = 0.07;
            s *= 1.0 - 0.18 * soft(ellipse(u, v, ex, ey + 0.015, 0.11, 0.06), 0.05);  // the eye socket
            const double eye = soft(ellipse(u, v, ex, ey, 0.068, 0.028), 0.008);
            s = mix(s, 0.74, eye);
            s = mix(s, 0.22, eye * soft(std::hypot(u - ex + 0.004, v - ey) - 0.026, 0.006));  // the iris
            s = mix(s, 0.04, eye * soft(std::hypot(u - ex + 0.004, v - ey) - 0.011, 0.005));  // the pupil
            s = mix(s, 0.98, soft(std::hypot(u - ex + 0.014, v - ey - 0.009) - 0.007, 0.005));  // the highlight
            const double lid = std::abs(ellipse(u, v, ex, ey, 0.068, 0.028));
            s = mix(s, 0.12, soft(lid - 0.004, 0.004) * (v > ey ? 1.0 : 0.3));
            const double bx = u - side * 0.14;
            const double brow = 0.168 + 0.026 * (1.0 - (bx / 0.1) * (bx / 0.1));
            s = mix(s, 0.13, 0.9 * soft(std::abs(v - brow) - 0.0095, 0.006) * soft(std::abs(bx) - 0.1, 0.012));
            s = mix(s, 0.14, soft(ellipse(u, v, side * 0.033, -0.142, 0.017, 0.008), 0.006));  // a nostril
        }
        s *= 1.0 - 0.16 * soft(std::abs(u - 0.03) - 0.01, 0.03) * soft(std::abs(v + 0.03) - 0.08, 0.05);  // the nose's shadow
        s = mix(s, std::min(1.0, s + 0.14), soft(std::hypot(u + 0.01, v + 0.105) - 0.022, 0.016));       // its tip
        s *= 1.0 - 0.16 * soft(ellipse(u, v, 0.0, -0.168, 0.06, 0.012), 0.012);                          // the shadow below it
        const double lips = soft(ellipse(u, v, 0.0, -0.257, 0.105, 0.036), 0.008);
        s = mix(s, 0.72 * s, lips);
        const double line = -0.256 + 0.012 * (u / 0.1) * (u / 0.1);
        s = mix(s, 0.1, soft(std::abs(v - line) - 0.004, 0.004) * soft(std::abs(u) - 0.1, 0.01));
        s = mix(s, std::min(1.0, s + 0.12), soft(ellipse(u, v, -0.012, -0.279, 0.04, 0.01), 0.01));  // the lower lip's light
        // The fringe over the forehead.
        const double fringe = soft(0.27 - 1.1 * u * u - v, 0.02);
        s = mix(s, hair(u, v), fringe);
        g = mix(g, s, face);
    }
    return clamp01(g);
}

// The full moon of the example "A Picture Made of Light" (examples/lumaforge/sources/make_moon.py,
// the same numbers): a limb-darkened disc with seas and craters (u to the right, v up, -1 to 1).
double moonAt(double u, double v)
{
    const double x = u / 0.86, y = -v / 0.86;  // in moon radii, y down as in the image
    const double r = std::hypot(x, y);
    if (r >= 1.05)
        return 0.0;
    const double mu = std::sqrt(clamp01(1.0 - r * r));
    double m = 0.55 + 0.45 * mu;
    const double seas[5][4] = {{-0.30, -0.25, 0.38, 0.38}, {0.10, -0.42, 0.26, 0.33}, {0.28, 0.05, 0.30, 0.30},
                               {-0.42, 0.25, 0.22, 0.28},  {0.05, 0.30, 0.18, 0.22}};
    for (const auto& s : seas)
        m *= 1.0 - s[3] * soft(std::hypot(x - s[0], y - s[1]) - s[2], 0.12);
    const double craters[5][3] = {{0.35, 0.55, 0.10}, {-0.15, 0.62, 0.07}, {0.55, -0.30, 0.08}, {-0.60, -0.10, 0.06}, {0.00, 0.00, 0.05}};
    for (const auto& c : craters) {
        const double d = std::hypot(x - c[0], y - c[1]) - c[2];
        m *= 1.0 - 0.35 * soft(d, 0.03);
        m += 0.25 * std::exp(-((d - 0.015) / 0.012) * ((d - 0.015) / 0.012)) * mu;
    }
    return (r < 1.0 ? clamp01(m) : 0.0) * soft(r - 1.0, 0.0465);
}

json polygon(const std::vector<std::pair<double, double>>& points)
{
    json p = json::array();
    for (const auto& [x, y] : points)
        p.push_back({x, y});
    return {{"type", "polygon"}, {"points", p}};
}

json line(double x0, double y0, double x1, double y1, double width)
{
    return {{"type", "line"}, {"points", {{x0, y0}, {x1, y1}}}, {"width", width}};
}

// The symbols as the engine's shapes, within ±0.46 of a unit square about the centre.
json symbolShapes(const std::string& name)
{
    json shapes = json::array();
    if (name == "star") {
        std::vector<std::pair<double, double>> p;
        for (int k = 0; k < 10; ++k) {
            const double r = k % 2 ? 0.19 : 0.46, a = 0.5 * kPi + k * kPi / 5.0;
            p.emplace_back(r * std::cos(a), r * std::sin(a) - 0.03);
        }
        shapes.push_back(polygon(p));
    } else if (name == "heart") {
        std::vector<std::pair<double, double>> p;
        for (int k = 0; k < 96; ++k) {
            const double t = 2.0 * kPi * k / 96.0, s = std::sin(t);
            p.emplace_back(0.46 / 17.0 * 16.0 * s * s * s,
                           0.46 / 17.0 * (13.0 * std::cos(t) - 5.0 * std::cos(2 * t) - 2.0 * std::cos(3 * t) - std::cos(4 * t)) + 0.04);
        }
        shapes.push_back(polygon(p));
    } else if (name == "arrow") {
        shapes.push_back(polygon({{-0.46, -0.1}, {0.08, -0.1}, {0.08, -0.3}, {0.46, 0.0}, {0.08, 0.3}, {0.08, 0.1}, {-0.46, 0.1}}));
    } else if (name == "logo") {
        // A focal-lens mark: three parallel rays, a lens, the rays meeting at a bright focus.
        for (double y : {-0.2, 0.0, 0.2})
            shapes.push_back(line(-0.46, y, -0.17, y, 0.045));
        std::vector<std::pair<double, double>> lens;
        const double x0 = -0.1, h = 0.34, t = 0.08;
        for (int k = 0; k <= 24; ++k) {
            const double y = h * std::cos(kPi * k / 24.0);
            lens.emplace_back(x0 + t * std::sqrt(clamp01(1.0 - (y / h) * (y / h))), y);
        }
        for (int k = 24; k >= 0; --k) {
            const double y = h * std::cos(kPi * k / 24.0);
            lens.emplace_back(x0 - t * std::sqrt(clamp01(1.0 - (y / h) * (y / h))), -y);
        }
        shapes.push_back(polygon(lens));
        for (double y : {-0.2, 0.0, 0.2})
            shapes.push_back(line(x0 + 0.04, y, 0.3, 0.0, 0.035));
        std::vector<std::pair<double, double>> spark;
        for (int k = 0; k < 8; ++k) {
            const double r = k % 2 ? 0.035 : 0.13, a = k * kPi / 4.0;
            spark.emplace_back(0.3 + r * std::cos(a), r * std::sin(a));
        }
        shapes.push_back(polygon(spark));
    }
    return shapes;
}

// A picture of nx × ny values placed in a width × height canvas keeping its aspect (centred, with
// the engine's margin), bilinear between the pixels' centres.
optics::HologramPicture contained(const std::vector<double>& values, std::size_t nx, std::size_t ny, std::size_t width, std::size_t height)
{
    optics::HologramPicture out;
    out.width = width;
    out.height = height;
    out.values.assign(width * height, 0.0);
    const double fit = std::min(width * (1.0 - 2.0 * kMargin) / nx, height * (1.0 - 2.0 * kMargin) / ny);
    const double w = nx * fit, h = ny * fit, x0 = 0.5 * (width - w), y0 = 0.5 * (height - h);
    for (std::size_t j = 0; j < height; ++j)
        for (std::size_t i = 0; i < width; ++i) {
            const double fx = (i + 0.5 - x0) / fit - 0.5, fy = (j + 0.5 - y0) / fit - 0.5;
            if (fx < -0.5 || fy < -0.5 || fx > nx - 0.5 || fy > ny - 0.5)
                continue;
            const double cx = std::clamp(fx, 0.0, static_cast<double>(nx - 1)), cy = std::clamp(fy, 0.0, static_cast<double>(ny - 1));
            const std::size_t i0 = static_cast<std::size_t>(cx), j0 = static_cast<std::size_t>(cy);
            const std::size_t i1 = std::min(i0 + 1, nx - 1), j1 = std::min(j0 + 1, ny - 1);
            const double tx = cx - i0, ty = cy - j0;
            out.values[i + width * j] = (1 - tx) * (1 - ty) * values[i0 + nx * j0] + tx * (1 - ty) * values[i1 + nx * j0] +
                                        (1 - tx) * ty * values[i0 + nx * j1] + tx * ty * values[i1 + nx * j1];
        }
    return out;
}

}  // namespace

const std::vector<BuiltInPicture>& builtInPictures()
{
    static const std::vector<BuiltInPicture> list = {
        {"portrait", "Portrait", "A head and shoulders in grey levels, lit from the upper left (drawn by LumaForge).", false},
        {"moon", "Full moon", "A full moon with its seas and craters, the picture of the example \"A Picture Made of Light\".", false},
        {"star", "Star", "A five-pointed star (a symbol).", true},
        {"heart", "Heart", "A heart (a symbol).", true},
        {"arrow", "Arrow", "An arrow pointing right (a symbol).", true},
        {"logo", "Lens logo", "A logo: three parallel rays through a lens to a bright focus.", true},
    };
    return list;
}

Result<optics::HologramPicture> hologramPicture(const json& spec, std::size_t width, std::size_t height, const std::string& baseDirectory)
{
    using R = Result<optics::HologramPicture>;
    if (!spec.is_object() || !spec.contains("kind") || !spec["kind"].is_string())
        return R::failure("a picture is an object with a kind (builtin, text, image, svg, shapes or values)");
    if (width < 2 || height < 2 || width > 1024 || height > 1024)
        return R::failure("a picture is drawn on 2 to 1024 pixels a side");
    const std::string kind = spec["kind"].get<std::string>();
    const double side = static_cast<double>(std::min(width, height));
    optics::HologramPicture out;
    out.width = width;
    out.height = height;
    if (kind == "builtin") {
        const std::string name = spec.value("name", std::string());
        if (name == "portrait" || name == "moon") {
            // Drawn in the centred square, the margin kept, 2 × 2 points a pixel.
            const double half = 0.5 * side * (1.0 - 2.0 * kMargin);
            out.values.assign(width * height, 0.0);
            for (std::size_t j = 0; j < height; ++j)
                for (std::size_t i = 0; i < width; ++i) {
                    double sum = 0.0;
                    for (double sy : {0.25, 0.75})
                        for (double sx : {0.25, 0.75}) {
                            const double u = (i + sx - 0.5 * width) / half, v = (j + sy - 0.5 * height) / half;
                            if (std::abs(u) <= 1.0 && std::abs(v) <= 1.0)
                                sum += name == "portrait" ? portraitAt(u, v) : moonAt(u, v);
                        }
                    out.values[i + width * j] = 0.25 * sum;
                }
        } else {
            const json shapes = symbolShapes(name);
            if (shapes.empty())
                return R::failure("unknown built-in picture '" + name + "' (portrait, moon, star, heart, arrow, logo)");
            auto t = optics::makeTargetDistribution({{"kind", "shapes"}, {"shapes", shapes}}, static_cast<int>(width), static_cast<int>(height),
                                                    width / side, height / side);
            if (!t)
                return R::failure(t.message());
            out.values = t.value().values;
        }
    } else if (kind == "values") {
        const int nx = spec.value("nx", 0), ny = spec.value("ny", 0);
        std::vector<double> v;
        if (spec.contains("values") && spec["values"].is_array())
            for (const json& x : spec["values"]) {
                if (!x.is_number() || !(x.get<double>() >= 0.0) || !std::isfinite(x.get<double>()))
                    return R::failure("a picture's values are numbers, not negative");
                v.push_back(x.get<double>());
            }
        if (nx < 2 || ny < 2 || v.size() != static_cast<std::size_t>(nx) * static_cast<std::size_t>(ny))
            return R::failure("a values picture needs nx and ny (2 or more) and nx × ny values");
        out = contained(v, static_cast<std::size_t>(nx), static_cast<std::size_t>(ny), width, height);
    } else if (kind == "text" || kind == "image" || kind == "svg" || kind == "shapes") {
        auto t = optics::makeTargetDistribution(spec, static_cast<int>(width), static_cast<int>(height), width / side, height / side,
                                                baseDirectory);
        if (!t)
            return R::failure(t.message());
        out.values = t.value().values;
    } else {
        return R::failure("unknown picture kind '" + kind + "' (builtin, text, image, svg, shapes or values)");
    }
    double peak = 0.0;
    for (double v : out.values)
        peak = std::max(peak, v);
    if (!(peak > 0.0))
        return R::failure("the picture is dark: nothing to reconstruct");
    for (double& v : out.values)
        v = clamp01(v / peak);
    return out;
}

Result<json> pictureFromImageFile(const std::string& path, std::size_t side, bool binary)
{
    using R = Result<json>;
    if (side < 8 || side > 512)
        return R::failure("an image is read onto 8 to 512 pixels a side");
    auto image = optics::readImage(path, true);
    if (!image)
        return R::failure(image.message());
    const double w = image.value().width, h = image.value().height;
    const double scale = std::min(1.0, static_cast<double>(side) / std::max(w, h));
    const int nx = std::max(2, static_cast<int>(std::lround(w * scale))), ny = std::max(2, static_cast<int>(std::lround(h * scale)));
    json spec = {{"kind", "image"}, {"path", path}, {"fit", "stretch"}, {"margin", 0.0}};
    if (binary)
        spec["processing"] = {{"threshold", 0.5}};
    auto t = optics::makeTargetDistribution(spec, nx, ny, nx, ny);
    if (!t)
        return R::failure(t.message());
    std::vector<double> values = t.value().values;
    for (double& v : values)
        v = std::round(v * 1e4) / 1e4;  // four decimals: the design file stays small
    return json{{"kind", "values"}, {"nx", nx}, {"ny", ny}, {"values", values},
                {"name", std::filesystem::path(path).filename().string()}, {"binary", binary}};
}

std::string pictureDescription(const json& spec)
{
    const std::string kind = spec.is_object() ? spec.value("kind", std::string()) : std::string();
    if (kind == "builtin") {
        const std::string name = spec.value("name", std::string());
        for (const BuiltInPicture& p : builtInPictures())
            if (p.id == name)
                return "the built-in " + std::string(p.binary ? "symbol" : "picture") + " \"" + p.name + "\"";
        return "a built-in picture";
    }
    if (kind == "text")
        return "the text \"" + spec.value("text", std::string()) + "\"";
    if (kind == "image")
        return "the picture " + std::filesystem::path(spec.value("path", std::string())).filename().string();
    if (kind == "values")
        return spec.contains("name") ? "the picture " + spec.value("name", std::string())
                                     : "a picture of " + std::to_string(spec.value("nx", 0)) + " × " + std::to_string(spec.value("ny", 0)) +
                                           " values";
    if (kind == "svg" || kind == "shapes")
        return "a drawing";
    return "a picture";
}

}  // namespace lumaforge
