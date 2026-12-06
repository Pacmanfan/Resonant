#include "TargetPipeline.h"

#include "optics/ImageFile.h"
#include "optics/SvgShapes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lumaforge {

using json = nlohmann::json;
using resonant::optics::makeTargetDistribution;

namespace {

template <typename T>
Result<T> fail(const std::string& message)
{
    return Result<T>::failure(message);
}

// The engine draws `spec` over a width x height rectangle on an nx x ny grid; the values (peak 1).
Result<GrayRaster> engineDraw(const json& spec, int nx, int ny, double width, double height, std::string* description)
{
    auto d = makeTargetDistribution(spec, nx, ny, width, height);
    if (!d)
        return fail<GrayRaster>(d.message());
    if (description)
        *description = d.value().description;
    GrayRaster r(nx, ny);
    r.v = d.value().values;
    return r;
}

// A decoded picture, relative to its peak when it is brighter than 1 (HDR), reduced by
// whole-pixel averaging so that neither side exceeds `maxSide`.
ColorPicture reducedPicture(const resonant::optics::ColorImage& image, int maxSide)
{
    float peak = 0.0f;
    for (float v : image.rgb)
        peak = std::max(peak, v);
    const float scale = peak > 1.0f ? 1.0f / peak : 1.0f;
    const int k = std::max(1, int(std::ceil(double(std::max(image.width, image.height)) / std::max(1, maxSide))));
    ColorPicture out;
    out.nx = std::max(1, image.width / k);
    out.ny = std::max(1, image.height / k);
    out.rgb.assign(std::size_t(out.nx) * std::size_t(out.ny) * 3, 0.0f);
    for (int j = 0; j < out.ny; ++j)
        for (int i = 0; i < out.nx; ++i)
            for (int c = 0; c < 3; ++c) {
                double sum = 0.0;
                int n = 0;
                for (int b = j * k; b < std::min(image.height, (j + 1) * k); ++b)
                    for (int a = i * k; a < std::min(image.width, (i + 1) * k); ++a) {
                        sum += image.rgb[(std::size_t(b) * std::size_t(image.width) + std::size_t(a)) * 3 + std::size_t(c)];
                        ++n;
                    }
                out.rgb[(std::size_t(j) * std::size_t(out.nx) + std::size_t(i)) * 3 + std::size_t(c)] =
                    std::clamp(float(n > 0 ? sum / n : 0.0) * scale, 0.0f, 1.0f);
            }
    return out;
}

// The picture placed on the target grid: centred keeping its shape (padded dark), or stretched.
GrayRaster fitted(const GrayRaster& picture, int nx, int ny, double width, double height, bool stretch)
{
    if (stretch || (picture.nx == nx && picture.ny == ny))
        return picture.nx == nx && picture.ny == ny ? picture : resampledArea(picture, nx, ny);
    const double a = picture.aspect();
    double pw = width, ph = width / a;
    if (ph > height) {
        ph = height;
        pw = height * a;
    }
    const int cw = std::clamp(int(std::lround(pw / width * nx)), 1, nx);
    const int ch = std::clamp(int(std::lround(ph / height * ny)), 1, ny);
    const GrayRaster small = resampledArea(picture, cw, ch);
    GrayRaster out(nx, ny, 0.0);
    const int x0 = (nx - cw) / 2, y0 = (ny - ch) / 2;
    for (int j = 0; j < ch; ++j)
        for (int i = 0; i < cw; ++i)
            out.at(x0 + i, y0 + j) = small.at(i, j);
    return out;
}

std::string extensionOf(const std::string& path)
{
    const auto dot = path.rfind('.');
    std::string e = dot == std::string::npos ? std::string() : path.substr(dot);
    for (char& c : e)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return e == ".jpeg" ? ".jpg" : e;
}

std::vector<std::uint8_t> bytesOf(const std::string& data)
{
    return std::vector<std::uint8_t>(data.begin(), data.end());
}

}  // namespace

json ProcessedTarget::summary() const
{
    json s = {{"description", description},
              {"source", {{"width", sourceWidth}, {"height", sourceHeight}}},
              {"picture", {{"nx", picture.nx}, {"ny", picture.ny}}},
              {"grid", {{"nx", fitted.nx}, {"ny", fitted.ny}}},
              {"width", width},
              {"height", height},
              {"steps", steps},
              {"mean", fitted.nx > 0 ? fitted.mean() : 0.0},
              {"available", hasDistribution}};
    if (hasDistribution)
        s["litFraction"] = distribution.litFraction();
    else
        s["problem"] = problem;
    return s;
}

std::pair<double, double> targetRectangle(const LumaProject& project)
{
    const double aspect = project.target.width > 0 ? project.target.height / project.target.width : 1.0;
    return {project.projection.size, project.projection.size * aspect};
}

std::pair<int, int> targetGrid(double width, double height, int longestSide)
{
    const int n = std::clamp(longestSide, 8, 4096);
    if (!(width > 0 && height > 0))
        return {n, n};
    if (width >= height)
        return {n, std::clamp(int(std::lround(n * height / width)), 8, 4096)};
    return {std::clamp(int(std::lround(n * width / height)), 8, 4096), n};
}

json patternSpec(const std::string& pattern, double width, double height)
{
    const double m = std::min(width, height);
    auto shapes = [](json list) { return json{{"kind", "shapes"}, {"shapes", std::move(list)}}; };
    if (pattern == "spot")
        return shapes({{{"type", "disc"}, {"center", {0.0, 0.0}}, {"radius", 0.35 * m}}});
    if (pattern == "ring")
        return shapes({{{"type", "ring"}, {"center", {0.0, 0.0}}, {"radius", 0.40 * m}, {"width", 0.08 * m}}});
    if (pattern == "rectangle")
        return shapes({{{"type", "rectangle"}, {"center", {0.0, 0.0}}, {"size", {0.7 * width, 0.7 * height}}}});
    if (pattern == "line")
        return shapes({{{"type", "line"}, {"points", {{-0.4 * width, 0.0}, {0.4 * width, 0.0}}}, {"width", 0.06 * m}}});
    if (pattern == "two-spots") {
        const double r = std::min(0.18 * m, 0.2 * width);
        return shapes({{{"type", "disc"}, {"center", {-0.25 * width, 0.0}}, {"radius", r}},
                       {{"type", "disc"}, {"center", {0.25 * width, 0.0}}, {"radius", r}}});
    }
    if (pattern == "soft-spot")
        return shapes({{{"type", "gaussian"}, {"center", {0.0, 0.0}}, {"sigma", 0.2 * m}}});
    if (pattern == "gradient")
        return shapes({{{"type", "linear-gradient"},
                        {"from", {-0.5 * width, 0.0}},
                        {"to", {0.5 * width, 0.0}},
                        {"fromValue", 0.1},
                        {"toValue", 1.0}}});
    if (pattern == "dot-grid") {
        const double pitch = m / 4.0;
        const int cx = std::max(1, int(std::floor(width / pitch))), cy = std::max(1, int(std::floor(height / pitch)));
        json points = json::array();
        for (int j = 0; j < cy; ++j)
            for (int i = 0; i < cx; ++i)
                points.push_back({{"position", {(i - 0.5 * (cx - 1)) * pitch, (j - 0.5 * (cy - 1)) * pitch}},
                                  {"power", 1.0},
                                  {"radius", 0.16 * pitch}});
        return {{"kind", "points"}, {"points", points}};
    }
    return json();
}

Result<std::pair<double, double>> pictureSize(const std::string& extension, const std::string& bytes)
{
    using R = Result<std::pair<double, double>>;
    if (extension == ".svg") {
        auto d = resonant::optics::parseSvg(bytes);
        if (!d)
            return R::failure(d.message());
        if (!(d.value().width > 0 && d.value().height > 0))
            return R::failure("the drawing has no size (its view box is empty)");
        return std::make_pair(d.value().width, d.value().height);
    }
    auto img = resonant::optics::decodeImage(bytesOf(bytes));
    if (!img)
        return R::failure(img.message());
    return std::make_pair(double(img.value().width), double(img.value().height));
}

Result<ProcessedTarget> processTarget(const LumaProject& project, int longestSide, int maxPicture)
{
    const TargetSettings& t = project.target;
    if (!t.hasContent())
        return fail<ProcessedTarget>("the target is empty: type a word, choose a pattern or import an image");
    ProcessedTarget out;
    const auto [width, height] = targetRectangle(project);
    if (!(width > 0 && height > 0))
        return fail<ProcessedTarget>("the target needs a positive size");
    out.width = width;
    out.height = height;
    const auto [nx, ny] = targetGrid(width, height, longestSide);
    for (const json& step : t.processing)
        out.steps.push_back(describeStep(step));

    Result<GrayRaster> processed = fail<GrayRaster>("no picture");
    bool image = false;
    if (t.kind == "text" || t.kind == "pattern" || t.kind == "custom") {
        json spec;
        if (t.kind == "text")
            spec = {{"kind", "text"}, {"text", t.text}, {"font", "builtin"}, {"weight", t.weight}};
        else if (t.kind == "pattern")
            spec = patternSpec(t.pattern, width, height);
        else
            spec = t.definition;
        if (spec.is_null())
            return fail<ProcessedTarget>("unknown pattern '" + t.pattern + "'");
        auto drawn = engineDraw(spec, nx, ny, width, height, &out.description);
        if (!drawn)
            return fail<ProcessedTarget>(drawn.message());
        out.sourceWidth = nx;
        out.sourceHeight = ny;
        processed = applyProcessing(drawn.value(), t.processing, t.mode);
    } else if (t.kind == "image") {
        image = true;
        auto blob = project.blobs.find(t.image);
        if (blob == project.blobs.end())
            return fail<ProcessedTarget>("the project does not contain the imported image " + t.image);
        const std::string extension = extensionOf(t.image);
        if (extension == ".svg") {
            auto size = pictureSize(extension, blob->second);
            if (!size)
                return fail<ProcessedTarget>("cannot read " + t.imageName + ": " + size.message());
            const auto [w, h] = size.value();
            const int side = std::clamp(maxPicture, 64, 1024);
            const auto [px, py] = targetGrid(w, h, side);
            const json spec = {{"kind", "svg"}, {"svg", blob->second}, {"margin", 0.0}, {"fit", "stretch"}};
            std::string drawnAs;
            auto drawn = engineDraw(spec, px, py, w, h, &drawnAs);
            if (!drawn)
                return fail<ProcessedTarget>("cannot draw " + t.imageName + ": " + drawn.message());
            out.description = "drawing " + t.imageName;
            out.sourceWidth = px;
            out.sourceHeight = py;
            processed = applyProcessing(drawn.value(), t.processing, t.mode);
        } else {
            auto decoded = resonant::optics::decodeImage(bytesOf(blob->second));
            if (!decoded)
                return fail<ProcessedTarget>("cannot read " + t.imageName + ": " + decoded.message());
            out.sourceWidth = decoded.value().width;
            out.sourceHeight = decoded.value().height;
            const ColorPicture picture = reducedPicture(decoded.value(), std::max(16, maxPicture));
            out.description = "image " + t.imageName + " (" + std::to_string(out.sourceWidth) + " x " + std::to_string(out.sourceHeight) + " pixels" +
                              (picture.nx != out.sourceWidth ? ", read at " + std::to_string(picture.nx) + " x " + std::to_string(picture.ny) : std::string()) +
                              ")";
            processed = applyProcessing(picture, t.processing, t.mode);
        }
    } else {
        return fail<ProcessedTarget>("unknown target kind '" + t.kind + "'");
    }
    if (!processed)
        return fail<ProcessedTarget>(processed.message());
    out.picture = processed.take();
    out.fitted = fitted(out.picture, nx, ny, width, height, image && t.fit == "stretch");

    const json values = {{"kind", "values"}, {"nx", nx}, {"ny", ny}, {"values", out.fitted.v}};
    auto d = makeTargetDistribution(values, nx, ny, width, height);
    if (d) {
        out.distribution = d.take();
        out.distribution.description = out.description;
        out.hasDistribution = true;
    } else {
        out.problem = "The processed target is dark everywhere. A passive optic only redirects light, so the light has to land somewhere: "
                      "invert the target or lower its threshold.";
    }
    return out;
}

}  // namespace lumaforge
