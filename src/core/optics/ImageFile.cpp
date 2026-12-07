// The one translation unit compiling stb (MIT; third_party/stb, docs in its LICENSE).
#include "optics/ImageFile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_FAILURE_USERMSG
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace resonant::optics {

namespace {
double srgbToLinear(double c)
{
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
std::uint8_t linearToSrgb8(double c)
{
    c = std::clamp(c, 0.0, 1.0);
    const double s = c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055;
    return std::uint8_t(std::lround(255 * s));
}

Result<std::vector<std::uint8_t>> readBytes(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return Result<std::vector<std::uint8_t>>::failure("cannot read '" + path + "'");
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

Status writeRgbPng(const std::string& path, int w, int h, const std::vector<std::uint8_t>& rgbTopDown)
{
    if (!stbi_write_png(path.c_str(), w, h, 3, rgbTopDown.data(), w * 3))
        return Status::failure("cannot write the picture '" + path + "'");
    return Status::success();
}
}  // namespace

double ColorImage::luminance(int i, int j) const
{
    return 0.2126 * channel(i, j, 0) + 0.7152 * channel(i, j, 1) + 0.0722 * channel(i, j, 2);
}

Result<ColorImage> decodeImage(const std::vector<std::uint8_t>& bytes, bool linear)
{
    using R = Result<ColorImage>;
    if (bytes.empty() || bytes.size() > std::size_t(1) << 30)
        return R::failure("the picture is empty or too large");
    int w = 0, h = 0, n = 0;
    const int len = int(bytes.size());
    ColorImage img;
    if (stbi_is_hdr_from_memory(bytes.data(), len)) {
        float* data = stbi_loadf_from_memory(bytes.data(), len, &w, &h, &n, 3);
        if (!data)
            return R::failure(std::string("cannot decode the picture: ") + stbi_failure_reason());
        img.width = w;
        img.height = h;
        img.rgb.resize(std::size_t(w) * h * 3);
        for (int j = 0; j < h; ++j)
            std::copy(data + std::size_t(h - 1 - j) * w * 3, data + std::size_t(h - j) * w * 3, img.rgb.begin() + std::ptrdiff_t(std::size_t(j) * w * 3));
        stbi_image_free(data);
        return img;
    }
    unsigned char* data = stbi_load_from_memory(bytes.data(), len, &w, &h, &n, 4);
    if (!data)
        return R::failure(std::string("cannot decode the picture: ") + stbi_failure_reason());
    if (std::size_t(w) * std::size_t(h) > std::size_t(64) << 20) {
        stbi_image_free(data);
        return R::failure("the picture has more than 64 megapixels");
    }
    img.width = w;
    img.height = h;
    img.rgb.resize(std::size_t(w) * h * 3);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const unsigned char* p = data + (std::size_t(h - 1 - j) * w + i) * 4;
            const double alpha = p[3] / 255.0;  // transparent counts as black: no light
            for (int c = 0; c < 3; ++c) {
                const double v = p[c] / 255.0;
                img.rgb[(std::size_t(j) * w + i) * 3 + c] = float((linear ? srgbToLinear(v) : v) * alpha);
            }
        }
    stbi_image_free(data);
    return img;
}

Result<ColorImage> readImage(const std::string& path, bool linear)
{
    auto bytes = readBytes(path);
    if (!bytes)
        return Result<ColorImage>::failure(bytes.message());
    auto img = decodeImage(bytes.value(), linear);
    if (!img)
        return Result<ColorImage>::failure("'" + path + "': " + img.message());
    return img;
}

Status writeGrayPng(const std::string& path, const Raster& values, double white)
{
    std::vector<std::uint8_t> rgb(std::size_t(values.nx) * values.ny * 3);
    const double s = white > 0 ? 1.0 / white : 0.0;
    for (int j = 0; j < values.ny; ++j)
        for (int i = 0; i < values.nx; ++i) {
            const std::uint8_t g = linearToSrgb8(values.at(i, j) * s);
            std::uint8_t* p = &rgb[(std::size_t(values.ny - 1 - j) * values.nx + i) * 3];
            p[0] = p[1] = p[2] = g;
        }
    return writeRgbPng(path, values.nx, values.ny, rgb);
}

Status writeHeatmapPng(const std::string& path, const Raster& values, double top)
{
    // Viridis at nine stops (sRGB), linearly interpolated: dark blue (0) through green to yellow (1).
    static const double stops[9][3] = {{68, 1, 84},    {71, 44, 122},  {59, 81, 139},  {44, 113, 142}, {33, 144, 141},
                                       {39, 173, 129}, {92, 200, 99},  {170, 220, 50}, {253, 231, 37}};
    std::vector<std::uint8_t> rgb(std::size_t(values.nx) * values.ny * 3);
    const double s = top > 0 ? 1.0 / top : 0.0;
    for (int j = 0; j < values.ny; ++j)
        for (int i = 0; i < values.nx; ++i) {
            const double t = std::clamp(values.at(i, j) * s, 0.0, 1.0) * 8.0;
            const int a = std::min(int(t), 7);
            const double f = t - a;
            std::uint8_t* p = &rgb[(std::size_t(values.ny - 1 - j) * values.nx + i) * 3];
            for (int c = 0; c < 3; ++c)
                p[c] = std::uint8_t(std::lround(stops[a][c] + f * (stops[a + 1][c] - stops[a][c])));
        }
    return writeRgbPng(path, values.nx, values.ny, rgb);
}

Status writeColorPng(const std::string& path, const ColorImage& image, double white)
{
    if (image.width <= 0 || image.height <= 0 || image.rgb.size() != std::size_t(image.width) * image.height * 3)
        return Status::failure("an empty or inconsistent colour picture");
    std::vector<std::uint8_t> rgb(image.rgb.size());
    const double s = white > 0 ? 1.0 / white : 0.0;
    for (int j = 0; j < image.height; ++j)
        for (int i = 0; i < image.width; ++i)
            for (int c = 0; c < 3; ++c)
                rgb[(std::size_t(image.height - 1 - j) * image.width + i) * 3 + c] = linearToSrgb8(image.channel(i, j, c) * s);
    return writeRgbPng(path, image.width, image.height, rgb);
}

Status writeDivergingPng(const std::string& path, const Raster& values, double range)
{
    std::vector<std::uint8_t> rgb(std::size_t(values.nx) * values.ny * 3);
    for (int j = 0; j < values.ny; ++j)
        for (int i = 0; i < values.nx; ++i) {
            const double t = range > 0 ? std::clamp(values.at(i, j) / range, -1.0, 1.0) : 0.0;
            // white at zero, towards (0.13, 0.4, 0.8) below and (0.8, 0.15, 0.1) above, in linear light
            const double r = t < 0 ? 1 + t * (1 - 0.13) : 1 - t * (1 - 0.8);
            const double g = t < 0 ? 1 + t * (1 - 0.4) : 1 - t * (1 - 0.15);
            const double b = t < 0 ? 1 + t * (1 - 0.8) : 1 - t * (1 - 0.1);
            std::uint8_t* p = &rgb[(std::size_t(values.ny - 1 - j) * values.nx + i) * 3];
            p[0] = linearToSrgb8(r * r);
            p[1] = linearToSrgb8(g * g);
            p[2] = linearToSrgb8(b * b);
        }
    return writeRgbPng(path, values.nx, values.ny, rgb);
}

Result<Raster> renderTrueType(const std::string& fontPath, const std::string& text, double pixels, double lineSpacing)
{
    using R = Result<Raster>;
    auto bytes = readBytes(fontPath);
    if (!bytes)
        return R::failure(bytes.message());
    const std::vector<std::uint8_t>& font = bytes.value();
    stbtt_fontinfo info;
    const int offset = stbtt_GetFontOffsetForIndex(font.data(), 0);
    if (offset < 0 || !stbtt_InitFont(&info, font.data(), offset))
        return R::failure("'" + fontPath + "' is not a TrueType or OpenType font stb_truetype reads");
    // The cap height from the glyph 'H' (else 70 % of the ascent).
    int ascent, descent, gap;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &gap);
    int x0, y0, x1, y1;
    double cap = 0.7 * ascent;
    if (stbtt_GetCodepointBox(&info, 'H', &x0, &y0, &x1, &y1) && y1 > 0)
        cap = y1;
    const float scale = float(pixels / cap);
    std::vector<std::string> lines(1);
    for (char c : text) {
        if (c == '\n')
            lines.emplace_back();
        else
            lines.back() += c;
    }
    // Decode UTF-8 per line and measure.
    auto decode = [](const std::string& s) {
        std::vector<int> cps;
        for (std::size_t i = 0; i < s.size();) {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            int cp = c, extra = 0;
            if (c >= 0xF0) {
                cp = c & 0x07;
                extra = 3;
            } else if (c >= 0xE0) {
                cp = c & 0x0F;
                extra = 2;
            } else if (c >= 0xC0) {
                cp = c & 0x1F;
                extra = 1;
            }
            ++i;
            for (int k = 0; k < extra && i < s.size(); ++k, ++i)
                cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
            cps.push_back(cp);
        }
        return cps;
    };
    std::vector<double> widths;
    double maxWidth = 0;
    for (const std::string& l : lines) {
        const std::vector<int> cps = decode(l);
        double w = 0;
        for (std::size_t k = 0; k < cps.size(); ++k) {
            int adv, lsb;
            stbtt_GetCodepointHMetrics(&info, cps[k], &adv, &lsb);
            w += adv * scale;
            if (k + 1 < cps.size())
                w += stbtt_GetCodepointKernAdvance(&info, cps[k], cps[k + 1]) * scale;
        }
        widths.push_back(w);
        maxWidth = std::max(maxWidth, w);
    }
    const double margin = 0.5 * pixels, step = lineSpacing * pixels;
    const int W = int(std::ceil(maxWidth + 2 * margin)), H = int(std::ceil(pixels * 1.3 + step * double(lines.size() - 1) + 2 * margin));
    if (W <= 0 || H <= 0 || std::size_t(W) * std::size_t(H) > std::size_t(64) << 20)
        return R::failure("the text is empty or its picture too large");
    Raster out(W, H, 0.0);
    for (std::size_t l = 0; l < lines.size(); ++l) {
        const std::vector<int> cps = decode(lines[l]);
        double x = margin + 0.5 * (maxWidth - widths[l]);
        // Baseline in picture rows counted from the top.
        const double baseline = margin + pixels * 1.0 + step * double(l);
        for (std::size_t k = 0; k < cps.size(); ++k) {
            int gw = 0, gh = 0, xoff = 0, yoff = 0;
            unsigned char* bmp = stbtt_GetCodepointBitmapSubpixel(&info, scale, scale, float(x - std::floor(x)), 0.0f, cps[k], &gw, &gh, &xoff, &yoff);
            for (int r = 0; r < gh; ++r)
                for (int c = 0; c < gw; ++c) {
                    const int px = int(std::floor(x)) + xoff + c, py = int(std::lround(baseline)) + yoff + r;
                    if (px >= 0 && px < W && py >= 0 && py < H)
                        out.at(px, H - 1 - py) = std::max(out.at(px, H - 1 - py), bmp[r * gw + c] / 255.0);
                }
            stbtt_FreeBitmap(bmp, nullptr);
            int adv, lsb;
            stbtt_GetCodepointHMetrics(&info, cps[k], &adv, &lsb);
            x += adv * scale;
            if (k + 1 < cps.size())
                x += stbtt_GetCodepointKernAdvance(&info, cps[k], cps[k + 1]) * scale;
        }
    }
    return out;
}

}  // namespace resonant::optics
