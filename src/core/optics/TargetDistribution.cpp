#include "optics/TargetDistribution.h"

#include "optics/ImageFile.h"
#include "optics/StrokeFont.h"
#include "optics/SvgShapes.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace resonant::optics {

using nlohmann::json;
using V2 = Eigen::Vector2d;

namespace {
constexpr double kPi = 3.14159265358979323846;

struct Frame {
    int nx, ny;
    double width, height;
    // metres in the target frame -> continuous grid coordinates
    V2 grid(const V2& m) const { return V2((m.x() + 0.5 * width) / width * nx, (m.y() + 0.5 * height) / height * ny); }
    V2 metres(double gi, double gj) const { return V2(-0.5 * width + gi * width / nx, -0.5 * height + gj * height / ny); }
};

Result<V2> vec2(const json& j, const char* key, const V2& fallback)
{
    if (!j.contains(key))
        return fallback;
    const json& v = j.at(key);
    if (!v.is_array() || v.size() != 2 || !v[0].is_number() || !v[1].is_number())
        return Result<V2>::failure(std::string("'") + key + "' is a pair of numbers");
    return V2(v[0].get<double>(), v[1].get<double>());
}

std::string resolve(const std::string& path, const std::string& base)
{
    namespace fs = std::filesystem;
    if (path.empty() || base.empty() || fs::path(path).is_absolute())
        return path;
    return (fs::path(base) / path).string();
}

// Place a picture (y up, isotropic pixels) into the region of the target, by 3 x 3 subsamples per cell.
void place(Raster& out, const Frame& f, const Raster& pic, const V2& center, const V2& size, double margin, bool stretch)
{
    double w = size.x() * (1 - 2 * margin), h = size.y() * (1 - 2 * margin);
    if (!stretch) {
        const double aspect = double(pic.nx) / pic.ny;
        if (w / h > aspect)
            w = h * aspect;
        else
            h = w / aspect;
    }
    const double x0 = center.x() - 0.5 * w, y0 = center.y() - 0.5 * h;
    for (int j = 0; j < f.ny; ++j)
        for (int i = 0; i < f.nx; ++i) {
            double acc = 0;
            for (int b = 0; b < 3; ++b)
                for (int a = 0; a < 3; ++a) {
                    const V2 m = f.metres(i + (a + 0.5) / 3, j + (b + 0.5) / 3);
                    const double u = (m.x() - x0) / w, v = (m.y() - y0) / h;
                    if (u >= 0 && u <= 1 && v >= 0 && v <= 1)
                        acc += sampleBilinear(pic, u * pic.nx, v * pic.ny);
                }
            out.at(i, j) = std::max(out.at(i, j), acc / 9);  // the target is dark before: the picture, wherever it lands
        }
}

Result<Raster> textPicture(const json& spec, const std::string& base, double& aspectOut)
{
    using R = Result<Raster>;
    const std::string text = spec.value("text", std::string());
    if (text.empty())
        return R::failure("a text target needs its text");
    const std::string font = spec.value("font", std::string("builtin"));
    if (font != "builtin") {
        auto r = renderTrueType(resolve(font, base), text, 96.0, spec.value("lineSpacing", 1.6));
        if (r)
            aspectOut = double(r.value().nx) / r.value().ny;
        return r;
    }
    TextStyle style;
    style.weight = spec.value("weight", style.weight);
    if (penWidth(style.weight) <= 0)
        return R::failure("a text's weight is light, regular, bold or black");
    style.letterSpacing = spec.value("letterSpacing", style.letterSpacing);
    style.lineSpacing = spec.value("lineSpacing", style.lineSpacing);
    const TextLayout layout = layoutText(text, style);
    if (layout.strokes.empty())
        return R::failure("the text has nothing to draw");
    const double ppc = 64;  // picture pixels per cap height
    const double w = layout.right - layout.left, h = layout.top - layout.bottom;
    Raster pic(int(std::ceil(w * ppc)), int(std::ceil(h * ppc)), 0.0);
    std::vector<Polyline> strokes = layout.strokes;
    for (Polyline& p : strokes)
        for (V2& q : p)
            q = V2((q.x() - layout.left) * ppc, (q.y() - layout.bottom) * ppc);
    strokePolylines(pic, strokes, layout.pen * ppc);
    aspectOut = w / h;
    return pic;
}

Result<Raster> svgPicture(const json& spec, const std::string& base, int resolution)
{
    Result<SvgDrawing> d = spec.contains("svg") ? parseSvg(spec.value("svg", std::string())) : readSvgFile(resolve(spec.value("path", std::string()), base));
    if (!d)
        return Result<Raster>::failure(d.message());
    const SvgDrawing& g = d.value();
    const double scale = resolution / std::max(g.width, g.height);
    Raster pic(std::max(1, int(std::ceil(g.width * scale))), std::max(1, int(std::ceil(g.height * scale))), 0.0);
    for (const SvgShape& s : g.shapes) {
        std::vector<Polyline> rings = s.rings;
        for (Polyline& r : rings)
            for (V2& p : r)
                p = V2((p.x() - g.minX) * scale, (g.minY + g.height - p.y()) * scale);  // y down -> up
        if (s.filled)
            fillPolygons(pic, rings, s.opacity, s.evenOdd);
        else
            strokePolylines(pic, rings, std::max(s.strokeWidth * scale, 0.5), s.opacity);
    }
    return pic;
}

Status drawShapes(Raster& out, const Frame& f, const json& shapes)
{
    if (!shapes.is_array() || shapes.empty())
        return Status::failure("a shapes target needs a list of shapes");
    const double cell = std::min(f.width / f.nx, f.height / f.ny);
    for (const json& s : shapes) {
        if (!s.is_object())
            return Status::failure("a shape is an object");
        const std::string type = s.value("type", std::string());
        const double value = s.value("value", 1.0);
        auto c = vec2(s, "center", V2(0, 0));
        if (!c)
            return Status::failure(c.message());
        const V2 center = c.value();
        if (type == "rectangle" || type == "disc" || type == "ring" || type == "polygon") {
            std::vector<Polyline> rings;
            if (type == "rectangle") {
                auto sz = vec2(s, "size", V2(0.1, 0.1));
                if (!sz || !(sz.value().x() > 0 && sz.value().y() > 0))
                    return Status::failure("a rectangle needs a positive size [w, h]");
                const double rot = s.value("rotation", 0.0) * kPi / 180, cs = std::cos(rot), sn = std::sin(rot);
                Polyline p;
                for (const V2& corner : {V2(-0.5, -0.5), V2(0.5, -0.5), V2(0.5, 0.5), V2(-0.5, 0.5)}) {
                    const V2 q(corner.x() * sz.value().x(), corner.y() * sz.value().y());
                    p.push_back(center + V2(cs * q.x() - sn * q.y(), sn * q.x() + cs * q.y()));
                }
                rings.push_back(p);
            } else if (type == "disc" || type == "ring") {
                const double r = s.value("radius", 0.05);
                const double inner = type == "ring" ? r - s.value("width", 0.2 * r) : 0.0;
                if (!(r > 0) || inner < 0 || (type == "ring" && !(inner < r)))
                    return Status::failure("a disc needs a positive radius; a ring a width below its radius");
                for (double radius : {r, inner}) {
                    if (radius <= 0)
                        continue;
                    Polyline p;
                    for (int k = 0; k < 180; ++k)
                        p.push_back(center + radius * V2(std::cos(2 * kPi * k / 180), std::sin(2 * kPi * k / 180)));
                    rings.push_back(p);
                }
            } else {
                const json& pts = s.value("points", json::array());
                Polyline p;
                for (const json& q : pts)
                    if (q.is_array() && q.size() == 2)
                        p.push_back(V2(q[0].get<double>(), q[1].get<double>()));
                if (p.size() < 3)
                    return Status::failure("a polygon needs at least three points [x, y]");
                rings.push_back(p);
            }
            for (Polyline& r : rings)
                for (V2& q : r)
                    q = f.grid(q);
            fillPolygons(out, rings, value, true);
        } else if (type == "line") {
            const json& pts = s.value("points", json::array());
            Polyline p;
            for (const json& q : pts)
                if (q.is_array() && q.size() == 2)
                    p.push_back(f.grid(V2(q[0].get<double>(), q[1].get<double>())));
            const double w = s.value("width", 0.005);
            if (p.size() < 2 || !(w > 0))
                return Status::failure("a line needs two points and a positive width");
            strokePolylines(out, {p}, w / cell, value);
        } else if (type == "gaussian") {
            const double sigma = s.value("sigma", 0.02);
            if (!(sigma > 0))
                return Status::failure("a gaussian needs a positive sigma");
            for (int j = 0; j < f.ny; ++j)
                for (int i = 0; i < f.nx; ++i) {
                    const double d2 = (f.metres(i + 0.5, j + 0.5) - center).squaredNorm();
                    out.at(i, j) = std::max(out.at(i, j), value * std::exp(-0.5 * d2 / (sigma * sigma)));
                }
        } else if (type == "linear-gradient" || type == "radial-gradient") {
            auto a = vec2(s, "from", V2(-0.5 * f.width, 0)), b = vec2(s, "to", V2(0.5 * f.width, 0));
            if (!a || !b)
                return Status::failure("a gradient needs 'from' and 'to' points");
            const double v0 = s.value("fromValue", 0.0), v1 = s.value("toValue", value);
            const V2 d = b.value() - a.value();
            const double radius = s.value("radius", 0.5 * std::min(f.width, f.height));
            for (int j = 0; j < f.ny; ++j)
                for (int i = 0; i < f.nx; ++i) {
                    const V2 m = f.metres(i + 0.5, j + 0.5);
                    const double t = type == "linear-gradient" ? std::clamp((m - a.value()).dot(d) / d.squaredNorm(), 0.0, 1.0)
                                                               : std::clamp((m - center).norm() / radius, 0.0, 1.0);
                    out.at(i, j) = v0 + t * (v1 - v0);  // a gradient covers the whole target
                }
        } else if (type == "checker") {
            const int n = std::max(1, s.value("cells", 8));
            for (int j = 0; j < f.ny; ++j)
                for (int i = 0; i < f.nx; ++i)
                    if (((i * n / f.nx) + (j * n / f.ny)) % 2 == 0)
                        out.at(i, j) = value;
        } else {
            return Status::failure("unknown shape '" + type + "' (rectangle, disc, ring, polygon, line, gaussian, linear-gradient, radial-gradient, checker)");
        }
    }
    return Status::success();
}
}  // namespace

Raster TargetDistribution::raster() const
{
    Raster r(nx, ny);
    r.v = values;
    return r;
}

double TargetDistribution::sum() const
{
    double s = 0;
    for (double v : values)
        s += v;
    return s;
}

double TargetDistribution::litFraction() const
{
    if (mask.empty())
        return 0;
    return double(std::count(mask.begin(), mask.end(), 1)) / double(mask.size());
}

TargetDistribution TargetDistribution::resampled(int mx, int my) const
{
    TargetDistribution out = *this;
    out.nx = mx;
    out.ny = my;
    out.values = optics::resampled(raster(), mx, my).v;
    Raster m(nx, ny);
    for (std::size_t k = 0; k < mask.size(); ++k)
        m.v[k] = mask[k];
    const Raster mr = optics::resampled(m, mx, my);
    out.mask.assign(mr.v.size(), 0);
    for (std::size_t k = 0; k < mr.v.size(); ++k)
        out.mask[k] = mr.v[k] >= 0.5 ? 1 : 0;
    return out;
}

Result<TargetDistribution> makeTargetDistribution(const json& spec, int nx, int ny, double width, double height, const std::string& base)
{
    using R = Result<TargetDistribution>;
    if (!spec.is_object())
        return R::failure("a target distribution is a JSON object");
    if (spec.value("kind", std::string()) == "grid") {
        // A grid of focal spots (RES-COPT-025): rows x columns points, made as a points target.
        const int rows = spec.value("rows", 3), columns = spec.value("columns", 3);
        if (rows < 1 || columns < 1 || rows * columns > 4096)
            return R::failure("a grid has 1 to 4096 points (rows x columns)");
        auto gc = vec2(spec, "center", V2(0, 0));
        auto gp = vec2(spec, "pitch", V2(width / (columns + 1), height / (rows + 1)));
        if (!gc || !gp || !(gp.value().x() > 0 && gp.value().y() > 0))
            return R::failure("a grid's center is [x, y] and its pitch [px, py], positive");
        json points = json::array();
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < columns; ++c) {
                json p = {{"position", json::array({gc.value().x() + (c - 0.5 * (columns - 1)) * gp.value().x(),
                                                    gc.value().y() + (r - 0.5 * (rows - 1)) * gp.value().y()})},
                          {"power", spec.value("power", 1.0)}};
                if (spec.contains("radius"))
                    p["radius"] = spec.at("radius");
                points.push_back(p);
            }
        json asPoints = spec;
        asPoints["kind"] = "points";
        asPoints["points"] = points;
        for (const char* k : {"rows", "columns", "pitch", "center", "radius", "power"})
            asPoints.erase(k);
        auto out = makeTargetDistribution(asPoints, nx, ny, width, height, base);
        if (!out)
            return out;
        TargetDistribution d = out.take();
        d.description = "grid of " + std::to_string(rows) + " x " + std::to_string(columns) + " points";
        d.spec = spec;
        return d;
    }
    if (nx < 2 || ny < 2 || nx > 4096 || ny > 4096 || !(width > 0 && height > 0))
        return R::failure("a target distribution needs 2 to 4096 cells per side over a positive rectangle");
    const Frame f{nx, ny, width, height};
    const std::string kind = spec.value("kind", std::string());
    const json processing = spec.value("processing", json::object());
    const bool invert = processing.value("invert", false);
    auto region = spec.value("region", json::object());
    auto rc = vec2(region, "center", V2(0, 0));
    auto rs = vec2(region, "size", V2(width, height));
    if (!rc || !rs || !(rs.value().x() > 0 && rs.value().y() > 0))
        return R::failure("a target's region is {\"center\": [x, y], \"size\": [w, h]} with a positive size");
    const double margin = std::clamp(spec.value("margin", 0.06), 0.0, 0.45);
    const bool stretch = spec.value("fit", std::string("contain")) == "stretch";
    Raster r(nx, ny, 0.0);
    std::string description;
    auto invertPicture = [&](Raster& pic) {
        if (invert)
            for (double& v : pic.v)
                v = 1.0 - std::clamp(v, 0.0, 1.0);
    };
    if (kind == "text") {
        double aspect = 1;
        auto pic = textPicture(spec, base, aspect);
        if (!pic)
            return R::failure(pic.message());
        Raster p = pic.take();
        invertPicture(p);
        V2 size = rs.value();
        double m = margin;
        if (spec.contains("capHeight")) {
            // An exact cap height: the region is the text's own box (the picture has half a cap
            // height of margin in a TrueType rendering, none in the built-in font's).
            const double cap = spec.value("capHeight", 0.0);
            if (!(cap > 0))
                return R::failure("a text's capHeight is positive (m)");
            const double pictureCaps = spec.value("font", std::string("builtin")) == "builtin" ? double(p.ny) / 64.0 : double(p.ny) / 96.0;
            size = V2(cap * pictureCaps * aspect, cap * pictureCaps);
            m = 0;
        }
        place(r, f, p, rc.value(), size, m, false);
        description = "text \"" + spec.value("text", std::string()) + "\" (" + spec.value("font", std::string("builtin")) + ", " +
                      spec.value("weight", std::string("bold")) + ")";
    } else if (kind == "image") {
        const std::string path = resolve(spec.value("path", std::string()), base);
        auto img = readImage(path, spec.value("linear", true));
        if (!img)
            return R::failure(img.message());
        const ColorImage& c = img.value();
        const std::string channel = spec.value("channel", std::string("luminance"));
        const int ch = channel == "red" ? 0 : channel == "green" ? 1 : channel == "blue" ? 2 : channel == "luminance" ? -1 : -2;
        if (ch == -2)
            return R::failure("an image's channel is luminance, red, green or blue");
        Raster pic(c.width, c.height);
        double peak = 0;
        for (int j = 0; j < c.height; ++j)
            for (int i = 0; i < c.width; ++i) {
                pic.at(i, j) = ch < 0 ? c.luminance(i, j) : c.channel(i, j, ch);
                peak = std::max(peak, pic.at(i, j));
            }
        if (peak > 1)  // HDR: relative to its peak
            for (double& v : pic.v)
                v /= peak;
        invertPicture(pic);
        place(r, f, pic, rc.value(), rs.value(), margin, stretch);
        description = "image " + std::filesystem::path(path).filename().string() + " (" + channel + ", " + std::to_string(c.width) + " x " +
                      std::to_string(c.height) + ")";
    } else if (kind == "svg") {
        auto pic = svgPicture(spec, base, std::max(512, 4 * std::max(nx, ny)));
        if (!pic)
            return R::failure(pic.message());
        Raster p = pic.take();
        invertPicture(p);
        place(r, f, p, rc.value(), rs.value(), margin, stretch);
        description = spec.contains("path") ? "drawing " + std::filesystem::path(spec.value("path", std::string())).filename().string() : "drawing";
    } else if (kind == "shapes") {
        if (Status s = drawShapes(r, f, spec.value("shapes", json())); !s)
            return R::failure(s.message());
        if (invert)
            for (double& v : r.v)
                v = 1.0 - std::clamp(v, 0.0, 1.0);
        description = std::to_string(spec.value("shapes", json::array()).size()) + " shapes";
    } else if (kind == "points") {
        const json& pts = spec.value("points", json::array());
        if (!pts.is_array() || pts.empty())
            return R::failure("a points target needs a list of points");
        const double cell = std::max(width / nx, height / ny);
        for (const json& p : pts) {
            auto pos = vec2(p, "position", V2(0, 0));
            if (!pos)
                return R::failure(pos.message());
            const double power = p.value("power", 1.0), radius = p.value("radius", cell);
            if (!(power >= 0) || !(radius > 0))
                return R::failure("a point needs a power >= 0 and a positive radius");
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    const double d2 = (f.metres(i + 0.5, j + 0.5) - pos.value()).squaredNorm();
                    // A spot of `power` (relative) spread as a Gaussian of 1/e^2 radius `radius`.
                    r.at(i, j) += power * std::exp(-2 * d2 / (radius * radius)) / (radius * radius);
                }
        }
        description = std::to_string(pts.size()) + " points";
    } else if (kind == "values") {
        const int vx = spec.value("nx", 0), vy = spec.value("ny", 0);
        const std::vector<double> v = spec.value("values", std::vector<double>());
        if (vx < 1 || vy < 1 || v.size() != std::size_t(vx) * vy)
            return R::failure("a values target needs nx, ny and nx * ny values");
        Raster src(vx, vy);
        src.v = v;
        for (double x : v)
            if (!(x >= 0) || !std::isfinite(x))
                return R::failure("a values target's values are finite and not negative");
        r = (vx == nx && vy == ny) ? src : resampled(src, nx, ny);
        if (invert) {
            const double peak = *std::max_element(r.v.begin(), r.v.end());
            for (double& x : r.v)
                x = peak - x;
        }
        description = "values " + std::to_string(vx) + " x " + std::to_string(vy);
    } else {
        return R::failure("unknown target kind '" + kind + "' (text, image, svg, shapes, points, grid, values)");
    }

    const double gamma = processing.value("gamma", 1.0);
    if (!(gamma > 0))
        return R::failure("a target's gamma is positive");
    for (double& v : r.v)
        v = std::max(0.0, v);
    if (gamma != 1.0)
        for (double& v : r.v)
            v = std::pow(v, gamma);
    if (processing.contains("threshold") && !processing.at("threshold").is_null()) {
        const double peak = *std::max_element(r.v.begin(), r.v.end());
        const double t = processing.value("threshold", 0.5) * peak;
        for (double& v : r.v)
            v = v >= t ? 1.0 : 0.0;
    }
    const double blur = processing.value("blur", 0.0);
    if (blur < 0)
        return R::failure("a target's blur is not negative");
    if (blur > 0)
        r = blurred(r, blur);
    const double peak = *std::max_element(r.v.begin(), r.v.end());
    if (!(peak > 0))
        return R::failure("the target distribution is dark everywhere");
    TargetDistribution out;
    out.nx = nx;
    out.ny = ny;
    out.width = width;
    out.height = height;
    out.values = r.v;
    out.mask.assign(r.v.size(), 0);
    for (std::size_t k = 0; k < r.v.size(); ++k) {
        out.values[k] /= peak;
        out.mask[k] = out.values[k] >= 0.5 ? 1 : 0;
    }
    if (spec.contains("mask")) {
        // A spatial mask given by shapes (RES-COPT-025): the cells meant to be lit, whatever their level.
        Raster m(nx, ny, 0.0);
        if (Status st = drawShapes(m, f, spec.at("mask").value("shapes", json())); !st)
            return R::failure("the target's mask: " + st.message());
        for (std::size_t k = 0; k < m.v.size(); ++k)
            out.mask[k] = m.v[k] > 0 ? 1 : 0;
    }
    const double floor = processing.value("floor", 0.0), background = processing.value("background", 0.0);
    if (floor < 0 || floor > 1 || background < 0)
        return R::failure("a target's floor is in [0, 1] and its background not negative");
    for (double& v : out.values)
        v = std::max(v, floor) + background;
    const double top = *std::max_element(out.values.begin(), out.values.end());
    for (double& v : out.values)
        v /= top;
    out.description = description;
    out.spec = spec;
    return out;
}

}  // namespace resonant::optics
