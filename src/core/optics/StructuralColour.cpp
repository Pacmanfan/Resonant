#include "optics/StructuralColour.h"

#include "optics/OpticalMaterialData.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace resonant::optics {

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kFrom = 380e-9, kTo = 780e-9, kStep = 5e-9;

std::vector<double> integrationWavelengths() {
    std::vector<double> w;
    for (int k = 0; kFrom + k * kStep <= kTo + 1e-15; ++k) w.push_back(kFrom + k * kStep);
    return w;
}

// The illuminant's power in each 5 nm band (from its inverse cumulative distribution), summing to 1.
std::vector<double> binned(const Spectrum& spectrum, const std::vector<double>& centres) {
    std::vector<double> w(centres.size(), 0.0);
    const int samples = 20000;
    for (int k = 0; k < samples; ++k) {
        const double lambda = spectrum.sample((k + 0.5) / samples);
        const long b = std::lround((lambda - kFrom) / kStep);
        if (b >= 0 && b < static_cast<long>(centres.size())) w[static_cast<std::size_t>(b)] += 1.0;
    }
    double sum = 0.0;
    for (double v : w) sum += v;
    if (sum > 0.0)
        for (double& v : w) v /= sum;
    return w;
}

// The area common to two discs of radii r1 and r2 whose centres are d apart.
double discOverlap(double d, double r1, double r2) {
    if (d >= r1 + r2) return 0.0;
    if (d <= std::abs(r1 - r2)) return kPi * std::pow(std::min(r1, r2), 2.0);
    const double a1 = std::acos(std::clamp((d * d + r1 * r1 - r2 * r2) / (2.0 * d * r1), -1.0, 1.0));
    const double a2 = std::acos(std::clamp((d * d + r2 * r2 - r1 * r1) / (2.0 * d * r2), -1.0, 1.0));
    const double k = (-d + r1 + r2) * (d + r1 - r2) * (d - r1 + r2) * (d + r1 + r2);
    return r1 * r1 * a1 + r2 * r2 * a2 - 0.5 * std::sqrt(std::max(0.0, k));
}

Xyz colourOf(const std::vector<double>& wavelengths, const std::vector<double>& s, const std::vector<double>& r) {
    Xyz xyz{0.0, 0.0, 0.0};
    double y = 0.0;
    for (std::size_t k = 0; k < wavelengths.size(); ++k) {
        const Xyz c = colourMatching(wavelengths[k]);
        for (int i = 0; i < 3; ++i) xyz[i] += s[k] * r[k] * c[i];
        y += s[k] * c[1];
    }
    if (y > 0.0)
        for (double& v : xyz) v /= y;
    return xyz;
}

double centroid(const std::vector<double>& wavelengths, const std::vector<double>& s, const std::vector<double>& r) {
    double a = 0.0, b = 0.0;
    for (std::size_t k = 0; k < wavelengths.size(); ++k) {
        a += wavelengths[k] * s[k] * r[k];
        b += s[k] * r[k];
    }
    return b > 0.0 ? a / b : 0.0;
}

}  // namespace

double fresnelReflectance(std::complex<double> index, double incidence, double n0) {
    const std::complex<double> n = index / n0;
    const double c = std::cos(incidence), s = std::sin(incidence);
    std::complex<double> root = std::sqrt(n * n - s * s);
    if (root.imag() < 0.0) root = -root;
    const std::complex<double> rs = (c - root) / (c + root);
    const std::complex<double> rp = (n * n * c - root) / (n * n * c + root);
    return 0.5 * (std::norm(rs) + std::norm(rp));
}

Xyz illuminantWhite(const Spectrum& illuminant) {
    const std::vector<double> w = integrationWavelengths();
    return colourOf(w, binned(illuminant, w), std::vector<double>(w.size(), 1.0));
}

Rgb balancedRgb(const Xyz& xyz, const Xyz& white) {
    const Xyz d65{0.95047, 1.0, 1.08883};
    Xyz balanced{0.0, 0.0, 0.0};
    for (int i = 0; i < 3; ++i) balanced[i] = white[i] > 0.0 ? xyz[i] * d65[i] / white[i] : 0.0;
    return intoGamut(linearSrgb(balanced));
}

double hueAngle(const Xyz& xyz, const Xyz& white) {
    const double sum = xyz[0] + xyz[1] + xyz[2], ws = white[0] + white[1] + white[2];
    if (!(sum > 0.0) || !(ws > 0.0)) return 0.0;
    return std::atan2(xyz[1] / sum - white[1] / ws, xyz[0] / sum - white[0] / ws);
}

double structuralColourAngleShift(const std::vector<Xyz>& colours, const Xyz& white) {
    const double ws = white[0] + white[1] + white[2];
    std::vector<double> hues;
    for (const Xyz& c : colours) {
        const double sum = c[0] + c[1] + c[2];
        if (!(sum > 0.0) || !(ws > 0.0)) continue;
        // Only colours away from white have a hue.
        if (std::hypot(c[0] / sum - white[0] / ws, c[1] / sum - white[1] / ws) < 0.02) continue;
        hues.push_back(hueAngle(c, white));
    }
    double most = 0.0;
    for (std::size_t a = 0; a < hues.size(); ++a)
        for (std::size_t b = a + 1; b < hues.size(); ++b) most = std::max(most, std::abs(std::remainder(hues[a] - hues[b], 2.0 * kPi)));
    return most;
}

Result<ColourResponse> structuralColour(const ColourGrating& g, const ColourGeometry& geo, const Spectrum& illuminant) {
    using R = Result<ColourResponse>;
    if (!(g.period > 0.0)) return R::failure("the grating's period is positive");
    if (!(g.depth >= 0.0)) return R::failure("the relief's depth is not negative");
    const double grazing = 89.0 * kPi / 180.0;
    if (!(geo.lightPolar >= 0.0 && geo.lightPolar < grazing) || !(geo.viewPolar >= 0.0 && geo.viewPolar < grazing))
        return R::failure("the light and the viewer lie between the normal and 89° from it");
    if (!(geo.sourceRadius > 0.0 && geo.sourceRadius <= 0.5) || !(geo.viewRadius > 0.0 && geo.viewRadius <= 0.5))
        return R::failure("the source's angular radius and the viewer's acceptance lie in (0, 0.5] rad");
    if (g.maxOrder < 1 || g.maxOrder > 20) return R::failure("the orders considered run to 1..20");
    const ReferenceOpticalMaterial* material = findReferenceOpticalMaterial(g.material);
    if (!material) return R::failure("unknown material '" + g.material + "'");
    const bool reflective = g.mode == GratingMode::Reflection;

    ColourResponse out;
    out.wavelengths = integrationWavelengths();
    out.illuminant = binned(illuminant, out.wavelengths);
    out.response.assign(out.wavelengths.size(), 0.0);
    const double n0 = g.environmentIndex;
    const double ax = -n0 * std::sin(geo.lightPolar) * std::cos(geo.lightAzimuth);
    const double ay = -n0 * std::sin(geo.lightPolar) * std::sin(geo.lightAzimuth);
    const double vx = n0 * std::sin(geo.viewPolar) * std::cos(geo.viewAzimuth);
    const double vy = n0 * std::sin(geo.viewPolar) * std::sin(geo.viewAzimuth);
    const double kx = std::cos(g.orientation), ky = std::sin(g.orientation);
    const double rs = n0 * geo.sourceRadius * std::sqrt(std::cos(geo.lightPolar));
    const double rv = n0 * geo.viewRadius * std::sqrt(std::cos(geo.viewPolar));
    const double viewArea = kPi * rv * rv;
    LinearGrating lg;
    lg.period = g.period;
    lg.profile = g.profile;
    lg.depth = g.depth;
    lg.dutyCycle = g.dutyCycle;
    lg.levels = g.levels;
    lg.mode = g.mode;
    std::set<int> seen;
    for (std::size_t k = 0; k < out.wavelengths.size(); ++k) {
        const double lambda = out.wavelengths[k];
        const std::complex<double> index = material->model.index(lambda);
        GratingConditions c;
        c.wavelength = lambda;
        c.incidence = geo.lightPolar;
        c.nIncident = n0;
        c.nExit = n0;
        c.nStructure = index.real();
        const std::vector<GratingOrder> orders = gratingOrders(lg, c, g.maxOrder);
        const double coating = reflective ? fresnelReflectance(index, geo.lightPolar, n0) : 1.0;
        double r = 0.0;
        for (const GratingOrder& o : orders) {
            const double cx = ax + o.m * lambda / g.period * kx, cy = ay + o.m * lambda / g.period * ky;
            if (std::hypot(cx, cy) >= n0) continue;  // evanescent
            const double overlap = discOverlap(std::hypot(cx - vx, cy - vy), rs, rv);
            if (overlap <= 0.0) continue;
            r += coating * o.efficiency * overlap / viewArea;
            seen.insert(o.m);
        }
        out.response[k] = r;
    }
    out.orders.assign(seen.begin(), seen.end());
    out.xyz = colourOf(out.wavelengths, out.illuminant, out.response);
    out.luminance = out.xyz[1];
    out.rgb = balancedRgb(out.xyz, illuminantWhite(illuminant));
    out.whiteLuminance = geo.sourceRadius * geo.sourceRadius * std::cos(geo.lightPolar);  // Ω_s cos θ / π, Ω_s = π ρ²
    out.dominantWavelength = centroid(out.wavelengths, out.illuminant, out.response);
    // The first order's wavelength at the view's centre: (v − a)·K̂ Λ / m, m = ±1.
    for (int m : {1, -1}) {
        const double lambda = ((vx - ax) * kx + (vy - ay) * ky) * g.period / m;
        if (lambda >= kFrom && lambda <= kTo) {
            out.predictedWavelength = lambda;
            break;
        }
    }
    char text[512];
    std::snprintf(text, sizeof text,
                  "Scalar thin-element grating efficiencies (period %.2f µm, %.1f wavelengths at 550 nm%s), unpolarized light, the "
                  "source's (%.2f°) and the viewer's (%.2f°) cones projected onto the surface's direction cosines, integrated over "
                  "380–780 nm in 5 nm steps with the CIE 1931 functions; %s",
                  g.period * 1e6, g.period / 550e-9, g.period < 2.0 * 550e-9 ? ": below about 2λ the scalar efficiencies may err by tens of percent" : "",
                  geo.sourceRadius * 180.0 / kPi, geo.viewRadius * 180.0 / kPi,
                  reflective ? "the coating's Fresnel reflectance from its n + ik." : "the sheet's own Fresnel losses left out.");
    out.statement = text;
    return out;
}

ColourResponse pigmentColour(const std::function<double(double)>& reflectance, const ColourGeometry& geo, const Spectrum& illuminant) {
    ColourResponse out;
    out.wavelengths = integrationWavelengths();
    out.illuminant = binned(illuminant, out.wavelengths);
    out.whiteLuminance = geo.sourceRadius * geo.sourceRadius * std::cos(geo.lightPolar);
    out.response.resize(out.wavelengths.size());
    for (std::size_t k = 0; k < out.wavelengths.size(); ++k)
        out.response[k] = std::clamp(reflectance(out.wavelengths[k]), 0.0, 1.0) * out.whiteLuminance;
    out.xyz = colourOf(out.wavelengths, out.illuminant, out.response);
    out.luminance = out.xyz[1];
    out.rgb = balancedRgb(out.xyz, illuminantWhite(illuminant));
    out.dominantWavelength = centroid(out.wavelengths, out.illuminant, out.response);
    out.statement = "A diffuse (Lambertian) pigment: its reflectance spectrum times a white diffuser's radiance, the same from every "
                    "viewing angle.";
    return out;
}

}  // namespace resonant::optics
