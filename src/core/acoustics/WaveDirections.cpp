#include "acoustics/WaveDirections.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace resonant::acoustics {

namespace {
constexpr double kPi = std::numbers::pi;
constexpr double kDegree = kPi / 180.0;

double wrapAngle(double a)
{
    while (a > kPi)
        a -= 2.0 * kPi;
    while (a <= -kPi)
        a += 2.0 * kPi;
    return a;
}

double planeAngle(const Vec3& v)
{
    return std::atan2(v.y(), v.x());
}
}  // namespace

double AngularSpectrum::worldAngle(double angle) const
{
    return planeAngle(direction(angle));
}

nlohmann::json AngularSpectrum::toJson(bool withSpectrum) const
{
    nlohmann::json j{{"frequencyHz", frequencyHz},
                     {"wavenumber", wavenumber},
                     {"length", length},
                     {"normal", {normal.x(), normal.y(), normal.z()}},
                     {"tangent", {tangent.x(), tangent.y(), tangent.z()}},
                     {"power", power},
                     {"evanescentShare", evanescentShare},
                     {"dominantAngleDeg", dominantAngle / kDegree},
                     {"dominantDirectionDeg", worldAngle(dominantAngle) / kDegree},
                     {"meanAngleDeg", meanAngle / kDegree},
                     {"spreadDeg", spread / kDegree},
                     {"resolutionDeg", resolution / kDegree},
                     {"definition", "angles from the line's normal toward its tangent; power through the line per radian, W/m/rad, "
                                    "assuming every wave crosses the line toward the normal"}};
    if (withSpectrum) {
        nlohmann::json a = nlohmann::json::array(), p = nlohmann::json::array();
        for (size_t n = 0; n < angles.size(); ++n) {
            a.push_back(angles[n] / kDegree);
            p.push_back(powerPerRadian[n]);
        }
        j["anglesDeg"] = std::move(a);
        j["powerPerRadian"] = std::move(p);
    }
    return j;
}

Result<AngularSpectrum> angularSpectrum(const std::vector<Complex>& samples, double spacing, double frequencyHz, double density,
                                        double soundSpeed, const Vec3& normal, const Vec3& tangent, double angleStep)
{
    using R = Result<AngularSpectrum>;
    const size_t m = samples.size();
    if (m < 8)
        return R::failure("the angular spectrum needs at least 8 samples along the line");
    if (!(spacing > 0.0) || !(frequencyHz > 0.0) || !(density > 0.0) || !(soundSpeed > 0.0))
        return R::failure("the angular spectrum needs a positive spacing, frequency, density and sound speed");
    if (!(angleStep > 0.0) || angleStep > 5.0 * kDegree)
        return R::failure("the angle step must lie in (0, 5] degrees");
    if (std::abs(normal.norm() - 1.0) > 1e-9 || std::abs(tangent.norm() - 1.0) > 1e-9 || std::abs(normal.dot(tangent)) > 1e-9 ||
        std::abs(normal.z()) > 1e-12 || std::abs(tangent.z()) > 1e-12)
        return R::failure("the normal and the tangent must be perpendicular unit vectors in the x-y plane");
    const double w = 2.0 * kPi * frequencyHz;
    const double k = w / soundSpeed;
    const double wavelength = soundSpeed / frequencyHz;
    if (spacing > 0.5 * wavelength)
        return R::failure("the samples are " + std::to_string(spacing) + " m apart, more than half a wavelength (" + std::to_string(0.5 * wavelength) +
                          " m): the line cannot tell directions apart");
    AngularSpectrum out;
    out.frequencyHz = frequencyHz;
    out.wavenumber = k;
    out.length = static_cast<double>(m) * spacing;
    out.normal = normal;
    out.tangent = tangent;
    out.resolution = wavelength / out.length;
    // Hann window of unit mean square (8/3 is the mean square of the unscaled window).
    std::vector<Complex> weighted(m);
    double total = 0.0;  // sum |w p|^2 ds
    for (size_t n = 0; n < m; ++n) {
        const double hann = 0.5 - 0.5 * std::cos(2.0 * kPi * (static_cast<double>(n) + 0.5) / static_cast<double>(m));
        weighted[n] = samples[n] * (hann * std::sqrt(8.0 / 3.0));
        total += std::norm(weighted[n]) * spacing;
    }
    if (!(total > 0.0))
        return R::failure("the field on the line is zero");
    const auto amplitude = [&](double kt) {
        Complex a(0.0, 0.0);
        for (size_t n = 0; n < m; ++n)
            a += weighted[n] * std::polar(1.0, kt * static_cast<double>(n) * spacing);
        return a * spacing;
    };
    // Power per radian on the angle grid.
    const int steps = static_cast<int>(std::ceil(kPi / angleStep));
    double weightSum = 0.0, weightedAngle = 0.0;
    for (int n = 0; n <= steps; ++n) {
        const double theta = -0.5 * kPi + kPi * static_cast<double>(n) / steps;
        const double c = std::cos(theta);
        const double p = std::norm(amplitude(k * std::sin(theta))) * k * k * c * c / (4.0 * kPi * w * density);
        out.angles.push_back(theta);
        out.powerPerRadian.push_back(p);
    }
    const double dTheta = kPi / steps;
    for (size_t n = 0; n < out.angles.size(); ++n) {
        const double weight = (n == 0 || n + 1 == out.angles.size()) ? 0.5 : 1.0;
        out.power += weight * out.powerPerRadian[n] * dTheta;
        weightSum += weight * out.powerPerRadian[n];
        weightedAngle += weight * out.powerPerRadian[n] * out.angles[n];
    }
    if (!(weightSum > 0.0))
        return R::failure("the field on the line carries no propagating component");
    out.meanAngle = weightedAngle / weightSum;
    double variance = 0.0;
    for (size_t n = 0; n < out.angles.size(); ++n) {
        const double weight = (n == 0 || n + 1 == out.angles.size()) ? 0.5 : 1.0;
        variance += weight * out.powerPerRadian[n] * (out.angles[n] - out.meanAngle) * (out.angles[n] - out.meanAngle);
    }
    out.spread = std::sqrt(variance / weightSum);
    // The propagating share of the line's sum of |w p|^2: the integral of |A|^2 over |k_t| < k, by Parseval.
    // The dominant direction is that of the strongest plane-wave component, the peak of |A(k_t)|^2 (a
    // window's main lobe is symmetric in k_t; the power per radian carries the factor cos^2(theta), which
    // would pull the peak of a single wave toward the normal).
    const int kSteps = 4 * steps;
    std::vector<double> spectrum(static_cast<size_t>(kSteps) + 1);
    double propagating = 0.0;
    for (int n = 0; n <= kSteps; ++n) {
        const double kt = -k + 2.0 * k * static_cast<double>(n) / kSteps;
        const double weight = (n == 0 || n == kSteps) ? 0.5 : 1.0;
        spectrum[static_cast<size_t>(n)] = std::norm(amplitude(kt));
        propagating += weight * spectrum[static_cast<size_t>(n)];
    }
    propagating *= (2.0 * k / kSteps) / (2.0 * kPi);
    const size_t peak = static_cast<size_t>(std::max_element(spectrum.begin(), spectrum.end()) - spectrum.begin());
    double ktPeak = -k + 2.0 * k * static_cast<double>(peak) / kSteps;
    if (peak > 0 && peak + 1 < spectrum.size()) {
        const double a = spectrum[peak - 1], b = spectrum[peak], c = spectrum[peak + 1];
        const double d = a - 2.0 * b + c;
        if (d < 0.0)
            ktPeak += 0.5 * (2.0 * k / kSteps) * (a - c) / d;
    }
    out.dominantAngle = std::asin(std::clamp(ktPeak / k, -1.0, 1.0));
    out.evanescentShare = std::clamp(1.0 - propagating / total, 0.0, 1.0);
    return out;
}

nlohmann::json EnergyFlow::toJson() const
{
    return {{"meanIntensity", {meanIntensity.x(), meanIntensity.y(), meanIntensity.z()}},
            {"angleDeg", angle / kDegree},
            {"coherence", coherence},
            {"cells", cells},
            {"definition", "mean of the time-averaged intensity over the region's fluid cells; coherence = |mean I| / mean |I|"}};
}

Result<EnergyFlow> energyFlow(const IntensityMap& map, const MeasureRegion& region)
{
    using R = Result<EnergyFlow>;
    if (Status s = region.validate(); !s.ok())
        return R::failure(s.message());
    if (map.nx <= 0 || map.ny <= 0 || map.x.size() != static_cast<size_t>(map.nx) * static_cast<size_t>(map.ny) || map.y.size() != map.x.size())
        return R::failure("the intensity map is not consistent");
    EnergyFlow out;
    double magnitude = 0.0;
    for (int j = 0; j < map.ny; ++j)
        for (int i = 0; i < map.nx; ++i) {
            const Vec3 centre = map.origin + Vec3((i + 0.5) * map.dx, (j + 0.5) * map.dx, 0.0);
            if (!region.contains(centre))
                continue;
            const size_t c = static_cast<size_t>(i) + static_cast<size_t>(map.nx) * static_cast<size_t>(j);
            out.meanIntensity += Vec3(map.x[c], map.y[c], 0.0);
            magnitude += std::hypot(map.x[c], map.y[c]);
            ++out.cells;
        }
    if (out.cells == 0)
        return R::failure("the region '" + region.label + "' holds no cell of the map");
    out.meanIntensity /= static_cast<double>(out.cells);
    magnitude /= static_cast<double>(out.cells);
    if (!(magnitude > 0.0))
        return R::failure("no energy flows in the region '" + region.label + "'");
    out.angle = planeAngle(out.meanIntensity);
    out.coherence = out.meanIntensity.norm() / magnitude;
    return out;
}

nlohmann::json BlochDirection::toJson() const
{
    return {{"band", band},
            {"frequencyHz", frequencyHz},
            {"wavefrontAngleDeg", wavefrontAngle / kDegree},
            {"wavevector", {wavevector.x(), wavevector.y()}},
            {"phaseSpeed", phaseSpeed},
            {"groupVelocity", {groupVelocity.x(), groupVelocity.y()}},
            {"energyFlowAngleDeg", energyFlowAngle / kDegree},
            {"deviationDeg", deviation / kDegree},
            {"energyVelocity", {energyVelocity.x(), energyVelocity.y()}},
            {"velocityMismatch", velocityMismatch},
            {"degenerate", degenerate},
            {"notes", notes}};
}

Result<BlochDirection> blochDirection(const metastructure::UnitCell& cell, const StructureMaterials& materials, double frequencyHz,
                                      double wavefrontAngle, int band, const BlochOptions& options, int samplesPerAxis)
{
    using R = Result<BlochDirection>;
    if (cell.lattice.dimensions != 2)
        return R::failure("the directions of a Bloch wave need a two-dimensional lattice (a chain carries waves along its axis only)");
    if (!(frequencyHz > 0.0))
        return R::failure("the frequency must be positive");
    if (band < 0 || band >= options.bands)
        return R::failure("the band must lie in [0, " + std::to_string(options.bands) + ")");
    if (samplesPerAxis < 16 || samplesPerAxis > 512)
        return R::failure("samplesPerAxis must lie in [16, 512]");
    auto prepared = BlochCell::create(cell, materials, options);
    if (!prepared)
        return R::failure(prepared.message());
    const BlochCell& bloch = prepared.value();
    const Vec3 u(std::cos(wavefrontAngle), std::sin(wavefrontAngle), 0.0);
    // The edge of the first Brillouin zone along u: the nearest of the planes k.G = |G|^2 / 2.
    const auto b = cell.lattice.reciprocal();
    double edge = std::numeric_limits<double>::infinity();
    for (int m1 = -2; m1 <= 2; ++m1)
        for (int m2 = -2; m2 <= 2; ++m2) {
            const Vec3 g = m1 * b[0] + m2 * b[1];
            const double along = g.dot(u);
            if ((m1 != 0 || m2 != 0) && along > 1e-12)
                edge = std::min(edge, 0.5 * g.squaredNorm() / along);
        }
    const int bands = band + 2;
    const auto bandAt = [&](double s) { return bloch.frequencies(s * u, bands)[static_cast<size_t>(band)]; };
    // The first crossing of the band with the frequency, by a scan and bisection.
    const int scan = 32;
    double lo = 1e-6 * edge, flo = bandAt(lo) - frequencyHz;
    double hi = -1.0;
    for (int n = 1; n <= scan; ++n) {
        const double s = edge * static_cast<double>(n) / scan;
        const double fs = bandAt(s) - frequencyHz;
        if ((flo <= 0.0) != (fs <= 0.0)) {
            hi = s;
            break;
        }
        lo = s;
        flo = fs;
    }
    if (hi < 0.0)
        return R::failure("band " + std::to_string(band) + " has no state at " + std::to_string(frequencyHz) + " Hz along " +
                          std::to_string(wavefrontAngle / kDegree) + " degrees: the frequency lies in a gap of this direction or outside the band");
    for (int n = 0; n < 60 && hi - lo > 1e-10 * edge; ++n) {
        const double mid = 0.5 * (lo + hi);
        const double fm = bandAt(mid) - frequencyHz;
        if ((flo <= 0.0) == (fm <= 0.0)) {
            lo = mid;
            flo = fm;
        } else {
            hi = mid;
        }
    }
    BlochDirection out;
    out.band = band;
    out.frequencyHz = frequencyHz;
    out.wavefrontAngle = wavefrontAngle;
    const double s = 0.5 * (lo + hi);
    out.wavevector = s * u;
    out.phaseSpeed = 2.0 * kPi * frequencyHz / s;
    const double h = 1e-4 * edge;
    const auto f = [&](const Vec3& k) { return bloch.frequencies(k, bands)[static_cast<size_t>(band)]; };
    out.groupVelocity = 2.0 * kPi *
                        Vec3((f(out.wavevector + h * Vec3::UnitX()) - f(out.wavevector - h * Vec3::UnitX())) / (2.0 * h),
                             (f(out.wavevector + h * Vec3::UnitY()) - f(out.wavevector - h * Vec3::UnitY())) / (2.0 * h), 0.0);
    out.energyFlowAngle = planeAngle(out.groupVelocity);
    out.deviation = wrapAngle(out.energyFlowAngle - out.wavefrontAngle);
    const std::vector<double> all = bloch.frequencies(out.wavevector, bands);
    for (size_t n = 0; n < all.size(); ++n)
        if (static_cast<int>(n) != band && std::abs(all[n] - frequencyHz) <= 1e-4 * frequencyHz)
            out.degenerate = true;
    if (out.degenerate)
        out.notes.push_back("another band meets this one here: the group velocity is not unique");

    // The energy velocity from the mode's field, sampled on the cell: <I> / <w>, with
    //   I = Im(p grad conj(p)) / (2 w rho),  w = |p|^2 / (4 K) + |grad p|^2 / (4 w^2 rho).
    Eigen::MatrixXcd amplitudes;
    bloch.modes(out.wavevector, bands, amplitudes);
    const Eigen::VectorXcd a = amplitudes.col(band);
    const double w = 2.0 * kPi * frequencyHz;
    std::vector<Vec3> kg;
    for (const auto& m : bloch.basis())
        kg.push_back(out.wavevector + m[0] * b[0] + m[1] * b[1]);
    const StructureMaterial* matrix = materials.find(cell.matrixMaterialId);
    Vec3 intensity = Vec3::Zero();
    double energy = 0.0;
    const int n = samplesPerAxis;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const Vec3 x = cell.lattice.position(Vec3((i + 0.5) / n, (j + 0.5) / n, 0.0));
            const metastructure::CellRegion* r = cell.regionAt(x);
            const StructureMaterial* mat = r ? materials.find(r->materialId) : matrix;
            Complex p(0.0, 0.0), px(0.0, 0.0), py(0.0, 0.0);
            for (size_t g = 0; g < kg.size(); ++g) {
                // The plane waves of the expansion: exp(i (k + G).x) (the expansion's own sign).
                const Complex e = a[static_cast<Eigen::Index>(g)] * std::polar(1.0, kg[g].dot(x));
                p += e;
                px += Complex(0.0, kg[g].x()) * e;
                py += Complex(0.0, kg[g].y()) * e;
            }
            const double rho = mat->density, K = mat->bulkModulus();
            // The expansion uses exp(+i k.x) for a wave travelling along +k: the e^{-iwt} convention, in which
            // I = Im(conj(p) grad p) / (2 w rho).
            intensity += Vec3((std::conj(p) * px).imag(), (std::conj(p) * py).imag(), 0.0) / (2.0 * w * rho);
            energy += std::norm(p) / (4.0 * K) + (std::norm(px) + std::norm(py)) / (4.0 * w * w * rho);
        }
    if (energy > 0.0)
        out.energyVelocity = intensity / energy;
    const double g = out.groupVelocity.norm();
    out.velocityMismatch = g > 0.0 ? (out.groupVelocity - out.energyVelocity).norm() / g : 0.0;
    for (const std::string& note : bloch.notes())
        out.notes.push_back(note);
    out.notes.push_back("the frequencies are those of the plane-wave expansion with " + std::to_string(options.harmonics) +
                        " harmonics: upper bounds that converge as the truncation grows");
    return out;
}

}  // namespace resonant::acoustics
