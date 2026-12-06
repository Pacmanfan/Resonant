#include "TargetProcessing.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace lumaforge {

using nlohmann::json;

namespace {

constexpr std::size_t kMaxPixels = std::size_t(16) * 1024 * 1024;

struct Param {
    const char* name;
    double lo, hi;
    bool required;
};

struct OpSpec {
    std::vector<Param> numbers;
    std::map<std::string, std::set<std::string>> words;  // a word parameter and its values
};

const std::map<std::string, OpSpec>& specs()
{
    static const std::map<std::string, OpSpec> s = {
        {"grayscale", {{}, {{"channel", {"luminance", "average", "red", "green", "blue"}}}}},
        {"crop", {{{"left", 0, 1, true}, {"bottom", 0, 1, true}, {"right", 0, 1, true}, {"top", 0, 1, true}}, {}}},
        {"rotate", {{{"degrees", -360, 360, true}}, {}}},
        {"flip", {{}, {{"axis", {"horizontal", "vertical"}}}}},
        {"resize", {{{"nx", 1, 4096, true}, {"ny", 1, 4096, true}}, {}}},
        {"aspect", {{{"ratio", 0.05, 20, true}}, {{"fit", {"crop", "pad"}}}}},
        {"invert", {{}, {}}},
        {"brightness", {{{"amount", -1, 1, true}}, {}}},
        {"contrast", {{{"amount", 0, 4, true}}, {}}},
        {"gamma", {{{"gamma", 0.1, 10, true}}, {}}},
        {"threshold", {{{"level", 0, 1, true}}, {}}},
    };
    return s;
}

std::string number(double v)
{
    char b[32];
    std::snprintf(b, sizeof b, "%g", v);
    return b;
}

void clamp01(GrayRaster& r)
{
    for (double& x : r.v)
        x = std::clamp(x, 0.0, 1.0);
}

double sampleBilinear(const GrayRaster& r, double x, double y)
{
    // x, y in pixel units, pixel (i, j) centred at (i + 0.5, j + 0.5); outside the picture: 0.
    const double fx = x - 0.5, fy = y - 0.5;
    const int i0 = int(std::floor(fx)), j0 = int(std::floor(fy));
    const double tx = fx - i0, ty = fy - j0;
    double s = 0;
    for (int dj = 0; dj < 2; ++dj)
        for (int di = 0; di < 2; ++di) {
            const int i = i0 + di, j = j0 + dj;
            if (i < 0 || j < 0 || i >= r.nx || j >= r.ny)
                continue;
            s += (di ? tx : 1 - tx) * (dj ? ty : 1 - ty) * r.at(i, j);
        }
    return s;
}

GrayRaster padded(const GrayRaster& r, int nx, int ny)
{
    GrayRaster out(nx, ny, 0.0);
    const int ox = (nx - r.nx) / 2, oy = (ny - r.ny) / 2;
    for (int j = 0; j < r.ny; ++j)
        for (int i = 0; i < r.nx; ++i)
            out.at(i + ox, j + oy) = r.at(i, j);
    return out;
}

Result<GrayRaster> applySteps(GrayRaster r, const json& processing, const std::string& mode)
{
    if (Status s = validateProcessing(processing); !s)
        return Result<GrayRaster>::failure(s.message());
    bool thresholded = false;
    for (const json& step : processing) {
        const std::string op = step["op"].get<std::string>();
        if (op == "grayscale")
            continue;  // applied when the picture was converted to grey
        if (op == "crop") {
            r = cropped(r, step["left"].get<double>(), step["bottom"].get<double>(), step["right"].get<double>(), step["top"].get<double>());
        } else if (op == "rotate") {
            r = rotated(r, step["degrees"].get<double>());
        } else if (op == "flip") {
            GrayRaster out(r.nx, r.ny);
            const bool horizontal = step.value("axis", std::string("horizontal")) == "horizontal";
            for (int j = 0; j < r.ny; ++j)
                for (int i = 0; i < r.nx; ++i)
                    out.at(i, j) = horizontal ? r.at(r.nx - 1 - i, j) : r.at(i, r.ny - 1 - j);
            r = std::move(out);
        } else if (op == "resize") {
            r = resampledArea(r, step["nx"].get<int>(), step["ny"].get<int>());
        } else if (op == "aspect") {
            const double ratio = step["ratio"].get<double>();
            const bool pad = step.value("fit", std::string("crop")) == "pad";
            const double a = r.aspect();
            if (std::abs(a - ratio) > 1e-9) {
                if (pad) {
                    if (a > ratio)
                        r = padded(r, r.nx, std::max(r.ny, int(std::lround(r.nx / ratio))));
                    else
                        r = padded(r, std::max(r.nx, int(std::lround(r.ny * ratio))), r.ny);
                } else {
                    if (a > ratio) {
                        const double keep = ratio / a;
                        r = cropped(r, 0.5 - 0.5 * keep, 0.0, 0.5 + 0.5 * keep, 1.0);
                    } else {
                        const double keep = a / ratio;
                        r = cropped(r, 0.0, 0.5 - 0.5 * keep, 1.0, 0.5 + 0.5 * keep);
                    }
                }
            }
        } else if (op == "invert") {
            for (double& x : r.v)
                x = 1.0 - x;
        } else if (op == "brightness") {
            const double a = step["amount"].get<double>();
            for (double& x : r.v)
                x += a;
        } else if (op == "contrast") {
            const double a = step["amount"].get<double>();
            for (double& x : r.v)
                x = (x - 0.5) * a + 0.5;
        } else if (op == "gamma") {
            const double g = step["gamma"].get<double>();
            for (double& x : r.v)
                x = std::pow(std::max(x, 0.0), g);
        } else if (op == "threshold") {
            const double level = step["level"].get<double>();
            for (double& x : r.v)
                x = x >= level ? 1.0 : 0.0;
            thresholded = true;
        }
        clamp01(r);
        if (r.nx < 1 || r.ny < 1)
            return Result<GrayRaster>::failure(describeStep(step) + ": nothing of the picture is left");
        if (r.v.size() > kMaxPixels)
            return Result<GrayRaster>::failure(describeStep(step) + ": the picture would be larger than 16 million pixels");
    }
    if (mode == "binary" && !thresholded)
        for (double& x : r.v)
            x = x >= 0.5 ? 1.0 : 0.0;
    return r;
}

}  // namespace

double GrayRaster::mean() const
{
    if (v.empty())
        return 0.0;
    double s = 0;
    for (double x : v)
        s += x;
    return s / double(v.size());
}

const std::vector<std::string>& processingOperations()
{
    static const std::vector<std::string> ops = {"grayscale", "crop",     "rotate", "flip",  "resize",   "aspect",
                                                 "invert",    "brightness", "contrast", "gamma", "threshold"};
    return ops;
}

Status validateProcessing(const json& processing)
{
    if (!processing.is_array())
        return Status::failure("processing: a list of steps");
    for (std::size_t k = 0; k < processing.size(); ++k) {
        const json& step = processing[k];
        const std::string where = "processing step " + std::to_string(k + 1);
        if (!step.is_object() || !step.contains("op") || !step["op"].is_string())
            return Status::failure(where + ": an object with an \"op\"");
        const std::string op = step["op"].get<std::string>();
        const auto spec = specs().find(op);
        if (spec == specs().end())
            return Status::failure(where + ": unknown operation '" + op + "'");
        if (op == "grayscale" && k != 0)
            return Status::failure(where + ": the grayscale conversion comes first");
        std::set<std::string> known = {"op"};
        for (const Param& p : spec->second.numbers) {
            known.insert(p.name);
            if (!step.contains(p.name)) {
                if (p.required)
                    return Status::failure(where + " (" + op + "): '" + p.name + "' is required");
                continue;
            }
            if (!step[p.name].is_number())
                return Status::failure(where + " (" + op + "): '" + p.name + "' must be a number");
            const double v = step[p.name].get<double>();
            if (!std::isfinite(v) || v < p.lo || v > p.hi)
                return Status::failure(where + " (" + op + "): '" + p.name + "' must be from " + number(p.lo) + " to " + number(p.hi));
            if ((op == "resize") && !step[p.name].is_number_integer())
                return Status::failure(where + " (" + op + "): '" + p.name + "' must be a whole number");
        }
        for (const auto& [name, values] : spec->second.words) {
            known.insert(name);
            if (!step.contains(name))
                continue;
            if (!step[name].is_string() || !values.count(step[name].get<std::string>()))
                return Status::failure(where + " (" + op + "): '" + name + "' has an unknown value");
        }
        for (const auto& [key, value] : step.items()) {
            (void)value;
            if (!known.count(key))
                return Status::failure(where + " (" + op + "): unknown parameter '" + key + "'");
        }
        if (op == "crop" && (step["right"].get<double>() <= step["left"].get<double>() || step["top"].get<double>() <= step["bottom"].get<double>()))
            return Status::failure(where + " (crop): the right edge must be right of the left one, and the top above the bottom");
    }
    return Status::success();
}

std::string describeStep(const json& step)
{
    const std::string op = step.value("op", std::string());
    auto num = [&](const char* k) { return number(step.value(k, 0.0)); };
    if (op == "grayscale")
        return "Grey from " + step.value("channel", std::string("luminance"));
    if (op == "crop")
        return "Crop to " + number(100 * step.value("left", 0.0)) + "-" + number(100 * step.value("right", 1.0)) + "% across, " +
               number(100 * step.value("bottom", 0.0)) + "-" + number(100 * step.value("top", 1.0)) + "% up";
    if (op == "rotate")
        return "Rotate " + num("degrees") + "°";
    if (op == "flip")
        return step.value("axis", std::string("horizontal")) == "horizontal" ? "Mirror left to right" : "Mirror top to bottom";
    if (op == "resize")
        return "Resize to " + std::to_string(step.value("nx", 0)) + " x " + std::to_string(step.value("ny", 0)) + " pixels";
    if (op == "aspect")
        return "Aspect ratio " + num("ratio") + (step.value("fit", std::string("crop")) == "pad" ? " (padded)" : " (cropped)");
    if (op == "invert")
        return "Invert";
    if (op == "brightness")
        return "Brightness " + num("amount");
    if (op == "contrast")
        return "Contrast x" + num("amount");
    if (op == "gamma")
        return "Gamma " + num("gamma");
    if (op == "threshold")
        return "Black and white at " + number(100 * step.value("level", 0.5)) + "%";
    return op;
}

GrayRaster toGray(const ColorPicture& p, const std::string& channel)
{
    GrayRaster r(p.nx, p.ny);
    for (std::size_t k = 0; k < r.v.size(); ++k) {
        const double R = p.rgb[3 * k], G = p.rgb[3 * k + 1], B = p.rgb[3 * k + 2];
        double v = 0.2126 * R + 0.7152 * G + 0.0722 * B;  // Rec. 709, linear light
        if (channel == "average")
            v = (R + G + B) / 3.0;
        else if (channel == "red")
            v = R;
        else if (channel == "green")
            v = G;
        else if (channel == "blue")
            v = B;
        r.v[k] = std::clamp(v, 0.0, 1.0);
    }
    return r;
}

GrayRaster cropped(const GrayRaster& r, double left, double bottom, double right, double top)
{
    const int i0 = std::clamp(int(std::lround(left * r.nx)), 0, r.nx), i1 = std::clamp(int(std::lround(right * r.nx)), 0, r.nx);
    const int j0 = std::clamp(int(std::lround(bottom * r.ny)), 0, r.ny), j1 = std::clamp(int(std::lround(top * r.ny)), 0, r.ny);
    const int w = std::max(i1 - i0, i1 > i0 ? 1 : 0), h = std::max(j1 - j0, j1 > j0 ? 1 : 0);
    GrayRaster out(w, h);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i)
            out.at(i, j) = r.at(i0 + i, j0 + j);
    return out;
}

GrayRaster rotated(const GrayRaster& r, double degrees)
{
    double turns = std::fmod(degrees, 360.0);
    if (turns < 0)
        turns += 360.0;
    // Quarter turns are exact.
    if (std::abs(std::fmod(turns, 90.0)) < 1e-12) {
        const int q = int(std::lround(turns / 90.0)) % 4;
        if (q == 0)
            return r;
        GrayRaster out(q == 2 ? r.nx : r.ny, q == 2 ? r.ny : r.nx);
        for (int j = 0; j < r.ny; ++j)
            for (int i = 0; i < r.nx; ++i) {
                // Counter-clockwise in a y-up picture: (i, j) -> (ny-1-j, i) for a quarter turn.
                if (q == 1)
                    out.at(r.ny - 1 - j, i) = r.at(i, j);
                else if (q == 2)
                    out.at(r.nx - 1 - i, r.ny - 1 - j) = r.at(i, j);
                else
                    out.at(j, r.nx - 1 - i) = r.at(i, j);
            }
        return out;
    }
    const double a = turns * M_PI / 180.0, c = std::cos(a), s = std::sin(a);
    const int w = std::max(1, int(std::ceil(std::abs(r.nx * c) + std::abs(r.ny * s) - 1e-9)));
    const int h = std::max(1, int(std::ceil(std::abs(r.nx * s) + std::abs(r.ny * c) - 1e-9)));
    GrayRaster out(w, h);
    const double cx = 0.5 * r.nx, cy = 0.5 * r.ny, ox = 0.5 * w, oy = 0.5 * h;
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const double x = i + 0.5 - ox, y = j + 0.5 - oy;
            // The inverse rotation finds where the output pixel came from.
            out.at(i, j) = sampleBilinear(r, c * x + s * y + cx, -s * x + c * y + cy);
        }
    return out;
}

GrayRaster resampledArea(const GrayRaster& r, int nx, int ny)
{
    GrayRaster out(nx, ny);
    if (r.nx < 1 || r.ny < 1)
        return out;
    const double sx = double(r.nx) / nx, sy = double(r.ny) / ny;
    for (int j = 0; j < ny; ++j) {
        const double y0 = j * sy, y1 = (j + 1) * sy;
        for (int i = 0; i < nx; ++i) {
            const double x0 = i * sx, x1 = (i + 1) * sx;
            double sum = 0, area = 0;
            for (int b = int(std::floor(y0)); b < std::min(r.ny, int(std::ceil(y1))); ++b) {
                const double wy = std::min(y1, double(b + 1)) - std::max(y0, double(b));
                if (wy <= 0)
                    continue;
                for (int a = int(std::floor(x0)); a < std::min(r.nx, int(std::ceil(x1))); ++a) {
                    const double wx = std::min(x1, double(a + 1)) - std::max(x0, double(a));
                    if (wx <= 0)
                        continue;
                    sum += wx * wy * r.at(a, b);
                    area += wx * wy;
                }
            }
            out.at(i, j) = area > 0 ? sum / area : 0.0;
        }
    }
    return out;
}

double PictureAdjustments::aspectBeforeResize(int sourceWidth, int sourceHeight) const
{
    double w = std::max(1, sourceWidth) * std::max(1e-6, 1.0 - cutLeft - cutRight);
    double h = std::max(1, sourceHeight) * std::max(1e-6, 1.0 - cutTop - cutBottom);
    double turns = std::fmod(rotate, 360.0);
    if (turns < 0)
        turns += 360.0;
    const double a = turns * M_PI / 180.0, c = std::abs(std::cos(a)), s = std::abs(std::sin(a));
    const double rw = w * c + h * s, rh = w * s + h * c;
    return aspect > 0 ? aspect : rw / rh;
}

json PictureAdjustments::processing(int sourceWidth, int sourceHeight, bool binary) const
{
    json steps = json::array();
    if (channel != "luminance")
        steps.push_back({{"op", "grayscale"}, {"channel", channel}});
    if (cutLeft > 0 || cutRight > 0 || cutTop > 0 || cutBottom > 0)
        steps.push_back({{"op", "crop"}, {"left", cutLeft}, {"bottom", cutBottom}, {"right", 1.0 - cutRight}, {"top", 1.0 - cutTop}});
    if (std::fmod(rotate, 360.0) != 0.0)
        steps.push_back({{"op", "rotate"}, {"degrees", rotate}});
    if (mirrorLeftRight)
        steps.push_back({{"op", "flip"}, {"axis", "horizontal"}});
    if (mirrorTopBottom)
        steps.push_back({{"op", "flip"}, {"axis", "vertical"}});
    if (aspect > 0)
        steps.push_back({{"op", "aspect"}, {"ratio", aspect}, {"fit", aspectFit}});
    if (resizeWidth > 0) {
        const int ny = std::clamp(int(std::lround(resizeWidth / aspectBeforeResize(sourceWidth, sourceHeight))), 1, 4096);
        steps.push_back({{"op", "resize"}, {"nx", resizeWidth}, {"ny", ny}});
    }
    if (invert)
        steps.push_back({{"op", "invert"}});
    if (brightness != 0.0)
        steps.push_back({{"op", "brightness"}, {"amount", brightness}});
    if (contrast != 1.0)
        steps.push_back({{"op", "contrast"}, {"amount", contrast}});
    if (gamma != 1.0)
        steps.push_back({{"op", "gamma"}, {"gamma", gamma}});
    if (binary && threshold != 0.5)
        steps.push_back({{"op", "threshold"}, {"level", threshold}});
    return steps;
}

bool adjustmentsOf(const json& processing, PictureAdjustments& out)
{
    out = PictureAdjustments();
    if (!processing.is_array())
        return false;
    if (!validateProcessing(processing))
        return false;
    int last = -1;
    for (const json& step : processing) {
        const std::string op = step.value("op", std::string());
        int rank = -1;
        if (op == "grayscale") {
            rank = 0;
            out.channel = step.value("channel", std::string("luminance"));
        } else if (op == "crop") {
            rank = 1;
            out.cutLeft = step.value("left", 0.0);
            out.cutBottom = step.value("bottom", 0.0);
            out.cutRight = 1.0 - step.value("right", 1.0);
            out.cutTop = 1.0 - step.value("top", 1.0);
        } else if (op == "rotate") {
            rank = 2;
            out.rotate = step.value("degrees", 0.0);
        } else if (op == "flip") {
            const bool horizontal = step.value("axis", std::string()) == "horizontal";
            rank = horizontal ? 3 : 4;
            (horizontal ? out.mirrorLeftRight : out.mirrorTopBottom) = true;
        } else if (op == "aspect") {
            rank = 5;
            out.aspect = step.value("ratio", 0.0);
            out.aspectFit = step.value("fit", std::string("crop"));
        } else if (op == "resize") {
            rank = 6;
            out.resizeWidth = step.value("nx", 0);
        } else if (op == "invert") {
            rank = 7;
            out.invert = true;
        } else if (op == "brightness") {
            rank = 8;
            out.brightness = step.value("amount", 0.0);
        } else if (op == "contrast") {
            rank = 9;
            out.contrast = step.value("amount", 1.0);
        } else if (op == "gamma") {
            rank = 10;
            out.gamma = step.value("gamma", 1.0);
        } else if (op == "threshold") {
            rank = 11;
            out.threshold = step.value("level", 0.5);
        }
        if (rank <= last)
            return false;
        last = rank;
    }
    return true;
}

Result<GrayRaster> applyProcessing(const ColorPicture& picture, const json& processing, const std::string& mode)
{
    if (picture.nx < 1 || picture.ny < 1 || picture.rgb.size() != std::size_t(picture.nx) * std::size_t(picture.ny) * 3)
        return Result<GrayRaster>::failure("the picture is empty or malformed");
    if (Status s = validateProcessing(processing); !s)
        return Result<GrayRaster>::failure(s.message());
    std::string channel = "luminance";
    if (!processing.empty() && processing[0].value("op", std::string()) == "grayscale")
        channel = processing[0].value("channel", std::string("luminance"));
    return applySteps(toGray(picture, channel), processing, mode);
}

Result<GrayRaster> applyProcessing(const GrayRaster& raster, const json& processing, const std::string& mode)
{
    if (raster.nx < 1 || raster.ny < 1 || raster.v.size() != std::size_t(raster.nx) * std::size_t(raster.ny))
        return Result<GrayRaster>::failure("the raster is empty or malformed");
    GrayRaster r = raster;
    clamp01(r);
    return applySteps(std::move(r), processing, mode);
}

}  // namespace lumaforge
