#include "optics/SpectralColour.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
// The piecewise Gaussian of Wyman et al.: sigma1 below the mean, sigma2 above (nm).
double lobe(double nm, double mu, double s1, double s2)
{
    const double t = (nm - mu) / (nm < mu ? s1 : s2);
    return std::exp(-0.5 * t * t);
}

// White balance: each primary divided by the white's, so that the white is shown (1, 1, 1). A
// white outside the gamut (a single line) is not balanced.
Rgb balanced(const Xyz& xyz, const Rgb& whiteRgb)
{
    Rgb c = linearSrgb(xyz);
    if (!(whiteRgb[0] > 0 && whiteRgb[1] > 0 && whiteRgb[2] > 0))
        return c;
    for (int k = 0; k < 3; ++k)
        c[k] /= whiteRgb[k];
    return c;
}

// Into the gamut, scaled so that the largest component anywhere is 1, as a picture.
ColorImage finish(int nx, int ny, std::vector<Rgb> cells)
{
    double peak = 0;
    for (Rgb& c : cells) {
        c = intoGamut(c);
        peak = std::max({peak, c[0], c[1], c[2]});
    }
    ColorImage p;
    p.width = nx;
    p.height = ny;
    p.rgb.resize(cells.size() * 3);
    for (std::size_t k = 0; k < cells.size(); ++k)
        for (int c = 0; c < 3; ++c)
            p.rgb[3 * k + std::size_t(c)] = float(peak > 0 ? cells[k][std::size_t(c)] / peak : 0.0);
    return p;
}
}  // namespace

Xyz colourMatching(double wavelength)
{
    const double nm = wavelength * 1e9;
    return {1.056 * lobe(nm, 599.8, 37.9, 31.0) + 0.362 * lobe(nm, 442.0, 16.0, 26.7) - 0.065 * lobe(nm, 501.1, 20.4, 26.2),
            0.821 * lobe(nm, 568.8, 46.9, 40.5) + 0.286 * lobe(nm, 530.9, 16.3, 31.1),
            1.217 * lobe(nm, 437.0, 11.8, 36.0) + 0.681 * lobe(nm, 459.0, 26.0, 13.8)};
}

Xyz colourMatchingBand(double from, double to)
{
    if (!(to > from))
        return colourMatching(from);
    constexpr int n = 64;  // midpoints, 1 nm or finer for visible bands
    Xyz s{0, 0, 0};
    for (int i = 0; i < n; ++i) {
        const Xyz c = colourMatching(from + (to - from) * (i + 0.5) / n);
        for (int k = 0; k < 3; ++k)
            s[k] += c[k] / n;
    }
    return s;
}

Xyz spectrumXyz(const Spectrum& spectrum)
{
    Xyz s{0, 0, 0};
    if (spectrum.isDiscrete()) {
        for (const auto& [lambda, fraction] : spectrum.discreteLines()) {
            const Xyz c = colourMatching(lambda);
            for (int k = 0; k < 3; ++k)
                s[k] += fraction * c[k];
        }
        return s;
    }
    constexpr int n = 4096;  // the inverse cumulative distribution at evenly spaced quantiles
    for (int i = 0; i < n; ++i) {
        const Xyz c = colourMatching(spectrum.sample((i + 0.5) / n));
        for (int k = 0; k < 3; ++k)
            s[k] += c[k] / n;
    }
    return s;
}

Rgb linearSrgb(const Xyz& c)
{
    return {3.2406 * c[0] - 1.5372 * c[1] - 0.4986 * c[2], -0.9689 * c[0] + 1.8758 * c[1] + 0.0415 * c[2],
            0.0557 * c[0] - 0.2040 * c[1] + 1.0570 * c[2]};
}

Rgb intoGamut(const Rgb& c)
{
    const double low = std::min({c[0], c[1], c[2]});
    if (low >= 0)
        return c;
    return {c[0] - low, c[1] - low, c[2] - low};
}

ColorImage colourPicture(const IrradianceMap& map, const Xyz& white)
{
    std::vector<Rgb> cells(map.cells(), Rgb{0, 0, 0});
    const Rgb w = linearSrgb(white);
    for (std::size_t b = 0; b < map.bands.size() && b < map.bandPower.size(); ++b) {
        const Rgb c = balanced(colourMatchingBand(map.bands[b].first, map.bands[b].second), w);
        for (std::size_t cell = 0; cell < map.cells() && cell < map.bandPower[b].size(); ++cell)
            for (std::size_t k = 0; k < 3; ++k)
                cells[cell][k] += map.bandPower[b][cell] * c[k];
    }
    return finish(map.nx, map.ny, std::move(cells));
}

ColorImage colourPicture(const std::vector<Raster>& rasters, const std::vector<double>& wavelengths, const Xyz& white)
{
    if (rasters.empty())
        return {};
    std::vector<Rgb> cells(rasters[0].v.size(), Rgb{0, 0, 0});
    const Rgb w = linearSrgb(white);
    for (std::size_t r = 0; r < rasters.size() && r < wavelengths.size(); ++r) {
        const Rgb c = balanced(colourMatching(wavelengths[r]), w);
        for (std::size_t cell = 0; cell < cells.size() && cell < rasters[r].v.size(); ++cell)
            for (std::size_t k = 0; k < 3; ++k)
                cells[cell][k] += rasters[r].v[cell] * c[k];
    }
    return finish(rasters[0].nx, rasters[0].ny, std::move(cells));
}

}  // namespace resonant::optics
