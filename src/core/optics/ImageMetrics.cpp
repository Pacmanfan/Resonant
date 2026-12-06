#include "optics/ImageMetrics.h"

#include <algorithm>
#include <cmath>

namespace resonant::optics {

namespace {
double total(const Raster& r)
{
    double s = 0;
    for (double v : r.v)
        s += v;
    return s;
}

Raster scaledTo(const Raster& r, double sum)
{
    Raster out = r;
    const double t = total(r);
    const double k = t > 0 ? sum / t : 0.0;
    for (double& v : out.v)
        v *= k;
    return out;
}

Raster product(const Raster& a, const Raster& b)
{
    Raster out = a;
    for (std::size_t k = 0; k < out.v.size(); ++k)
        out.v[k] *= b.v[k];
    return out;
}
}  // namespace

nlohmann::json ImageComparison::toJson() const
{
    return {{"ncc", ncc}, {"rmse", rmse}, {"psnr", psnr}, {"ssim", ssim}, {"maskPower", maskPower}, {"targetMaskPower", targetMaskPower},
            {"contrast", contrast}, {"targetContrast", targetContrast}};
}

Raster differenceMap(const Raster& result, const Raster& target)
{
    Raster d = scaledTo(result, total(target));
    for (std::size_t k = 0; k < d.v.size(); ++k)
        d.v[k] -= target.v[k];
    return d;
}

ImageComparison compareImages(const Raster& result, const Raster& target, const std::vector<unsigned char>& mask)
{
    ImageComparison c;
    const std::size_t n = target.v.size();
    if (n == 0 || result.v.size() != n)
        return c;
    const Raster R = scaledTo(result, total(target));
    const Raster& T = target;
    const double peak = *std::max_element(T.v.begin(), T.v.end());
    double mr = 0, mt = 0;
    for (std::size_t k = 0; k < n; ++k) {
        mr += R.v[k];
        mt += T.v[k];
    }
    mr /= double(n);
    mt /= double(n);
    double srr = 0, stt = 0, srt = 0, se = 0;
    for (std::size_t k = 0; k < n; ++k) {
        const double a = R.v[k] - mr, b = T.v[k] - mt;
        srr += a * a;
        stt += b * b;
        srt += a * b;
        se += (R.v[k] - T.v[k]) * (R.v[k] - T.v[k]);
    }
    c.ncc = (srr > 0 && stt > 0) ? srt / std::sqrt(srr * stt) : 0.0;
    const double rms = std::sqrt(se / double(n));
    c.rmse = peak > 0 ? rms / peak : 0.0;
    c.psnr = rms > 0 ? 20 * std::log10(peak / rms) : 99.0;
    // SSIM with a Gaussian window.
    const double sigma = 1.5, c1 = std::pow(0.01 * peak, 2), c2 = std::pow(0.03 * peak, 2);
    const Raster muR = blurred(R, sigma), muT = blurred(T, sigma);
    const Raster rr = blurred(product(R, R), sigma), tt = blurred(product(T, T), sigma), rt = blurred(product(R, T), sigma);
    double ssim = 0;
    for (std::size_t k = 0; k < n; ++k) {
        const double a = muR.v[k], b = muT.v[k];
        const double vr = std::max(0.0, rr.v[k] - a * a), vt = std::max(0.0, tt.v[k] - b * b), cov = rt.v[k] - a * b;
        ssim += ((2 * a * b + c1) * (2 * cov + c2)) / ((a * a + b * b + c1) * (vr + vt + c2));
    }
    c.ssim = ssim / double(n);
    if (mask.size() == n) {
        double rIn = 0, rOut = 0, tIn = 0, tOut = 0;
        std::size_t nIn = 0;
        for (std::size_t k = 0; k < n; ++k) {
            if (mask[k]) {
                rIn += R.v[k];
                tIn += T.v[k];
                ++nIn;
            } else {
                rOut += R.v[k];
                tOut += T.v[k];
            }
        }
        const std::size_t nOut = n - nIn;
        c.maskPower = (rIn + rOut) > 0 ? rIn / (rIn + rOut) : 0.0;
        c.targetMaskPower = (tIn + tOut) > 0 ? tIn / (tIn + tOut) : 0.0;
        auto ratio = [&](double in, double out) {
            if (nIn == 0 || nOut == 0)
                return 0.0;
            const double meanOut = out / double(nOut);
            return meanOut > 0 ? (in / double(nIn)) / meanOut : 1e9;
        };
        c.contrast = ratio(rIn, rOut);
        c.targetContrast = ratio(tIn, tOut);
    }
    return c;
}

}  // namespace resonant::optics
