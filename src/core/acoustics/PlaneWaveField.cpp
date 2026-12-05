#include "acoustics/PlaneWaveField.h"

#include <cmath>

namespace resonant::acoustics {

PlaneWaveEvaluator::PlaneWaveEvaluator(std::vector<PlaneWave> waves, double frequencyHz, Medium medium, bool includeAttenuation)
    : FieldEvaluator({}, frequencyHz, medium, std::make_shared<FreeFieldModel>()), waves_(std::move(waves))
{
    for (PlaneWave& wave : waves_)
        wave.direction = wave.direction.norm() > 0.0 ? Vec3(wave.direction.normalized()) : Vec3(Vec3::UnitZ());
    gamma_ = Complex(includeAttenuation ? medium_.attenuation : 0.0, medium_.wavenumber(frequencyHz));
}

FieldSample PlaneWaveEvaluator::sample(const Vec3& point) const
{
    FieldSample result;
    for (const PlaneWave& wave : waves_)
        result.pressure += wave.amplitude * std::exp(-gamma_ * wave.direction.dot(point));
    return result;
}

Eigen::Vector3cd PlaneWaveEvaluator::particleVelocity(const Vec3& point) const
{
    return velocityFromGradient(derivatives(point).gradient, frequencyHz_, medium_);
}

FieldDerivatives PlaneWaveEvaluator::derivatives(const Vec3& point) const
{
    FieldDerivatives result;
    for (const PlaneWave& wave : waves_) {
        const Complex e = wave.amplitude * std::exp(-gamma_ * wave.direction.dot(point));
        const Eigen::Vector3cd d = wave.direction.cast<Complex>();
        result.pressure += e;
        result.gradient += (-gamma_ * e) * d;
        result.hessian += (gamma_ * gamma_ * e) * (d * d.transpose());
    }
    return result;
}

std::vector<std::string> PlaneWaveEvaluator::assumptions() const
{
    return {
        "A superposition of plane waves P = sum A_n exp(-(alpha + j k) d_n . x) filling all space: no source, boundary, "
        "aperture or scattering is represented.",
        "Harmonic steady state at one frequency; time convention exp(+j omega t). Amplitudes are peak values at the origin.",
        "Every derivative is exact (closed form).",
    };
}

PlaneWaveEvaluator standingPlaneWave(double peakPressure, double frequencyHz, Medium medium, const Vec3& axis, const Vec3& origin)
{
    const Vec3 d = axis.normalized();
    const double k = medium.wavenumber(frequencyHz);
    // A / 2 exp(-j k d.(x - o)) + A / 2 exp(+j k d.(x - o)) = A cos(k d.(x - o)); the origin shift is a phase of each wave.
    const double s0 = d.dot(origin);
    std::vector<PlaneWave> waves = {{0.5 * peakPressure * std::polar(1.0, k * s0), d},
                                    {0.5 * peakPressure * std::polar(1.0, -k * s0), -d}};
    return PlaneWaveEvaluator(std::move(waves), frequencyHz, std::move(medium));
}

}  // namespace resonant::acoustics
