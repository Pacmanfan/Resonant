#include "acoustics/SourceExcitation.h"

#include <cmath>
#include <limits>
#include <numbers>

namespace resonant::acoustics {

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

bool finite(const Vec3& v)
{
    return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
}

// The complex wavenumber q = k - j alpha.
Complex wavenumber(const Medium& medium, double frequencyHz)
{
    return Complex(2.0 * kPi * frequencyHz / medium.soundSpeed, -medium.attenuation);
}

// The phase of the waveform at a time the source is on.
double phaseAt(const Excitation& e, double t)
{
    if (e.waveform == Excitation::Waveform::Sweep)
        return e.phase + 2.0 * kPi * (e.frequency * t + (e.endFrequency - e.frequency) * t * t / (2.0 * e.duration));
    return e.phase + 2.0 * kPi * e.frequency * t;
}

}  // namespace

std::string_view toString(Excitation::Model model)
{
    switch (model) {
    case Excitation::Model::Monopole: return "monopole";
    case Excitation::Model::Dipole: return "dipole";
    case Excitation::Model::PlaneWave: return "plane-wave";
    }
    return "monopole";
}

std::string_view toString(Excitation::Waveform waveform)
{
    switch (waveform) {
    case Excitation::Waveform::Harmonic: return "harmonic";
    case Excitation::Waveform::ToneBurst: return "tone-burst";
    case Excitation::Waveform::Sweep: return "sweep";
    }
    return "harmonic";
}

Status Excitation::validate() const
{
    if (!(frequency > 0.0) || !std::isfinite(frequency))
        return Status::failure("the excitation needs a positive frequency");
    if (!(amplitude >= 0.0) || !std::isfinite(amplitude))
        return Status::failure("the excitation's amplitude is a pressure amplitude, zero or more");
    if (!std::isfinite(phase))
        return Status::failure("the excitation's phase is not finite");
    if (waveform == Waveform::Harmonic) {
        if (duration != 0.0)
            return Status::failure("a harmonic excitation is steady: it has no duration");
    } else if (!(duration > 0.0) || !std::isfinite(duration)) {
        return Status::failure("a tone burst or sweep needs a positive duration");
    }
    if (waveform == Waveform::Sweep) {
        if (!(endFrequency > 0.0) || !std::isfinite(endFrequency) || endFrequency == frequency)
            return Status::failure("a sweep needs an end frequency that is positive and differs from its start");
    } else if (endFrequency != 0.0) {
        return Status::failure("an end frequency belongs to a sweep only");
    }
    if (!finite(position) || !finite(direction))
        return Status::failure("the excitation's position or direction is not finite");
    if (model != Model::Monopole && !(direction.norm() > 0.0))
        return Status::failure("a dipole or plane wave needs a direction");
    return Status::success();
}

Complex excitationPressure(const Excitation& e, const Medium& medium, double frequencyHz, const Vec3& point)
{
    const Complex q = wavenumber(medium, frequencyHz);
    const Complex a = std::polar(e.amplitude, e.phase);
    if (e.model == Excitation::Model::PlaneWave) {
        const double d = (point - e.position).dot(e.direction.normalized());
        return a * std::exp(-kJ * q * d);
    }
    const Vec3 x = point - e.position;
    const double r = x.norm();
    if (!(r > 0.0))
        return Complex(std::numeric_limits<double>::infinity(), 0.0);
    const Complex spherical = a * std::exp(-kJ * q * r) / r;
    if (e.model == Excitation::Model::Monopole)
        return spherical;
    const double cosTheta = x.dot(e.direction.normalized()) / r;
    return spherical * cosTheta * (1.0 + 1.0 / (kJ * q * r));
}

Eigen::Vector3cd excitationVelocity(const Excitation& e, const Medium& medium, double frequencyHz, const Vec3& point)
{
    const double omega = 2.0 * kPi * frequencyHz;
    const Complex q = wavenumber(medium, frequencyHz);
    const Complex a = std::polar(e.amplitude, e.phase);
    Eigen::Vector3cd gradient = Eigen::Vector3cd::Zero();
    if (e.model == Excitation::Model::PlaneWave) {
        const Vec3 n = e.direction.normalized();
        const Complex p = a * std::exp(-kJ * q * (point - e.position).dot(n));
        gradient = (-kJ * q * p) * n.cast<Complex>();
    } else {
        const Vec3 x = point - e.position;
        const double r = x.norm();
        const Vec3 rHat = x / r;
        const Complex wave = std::exp(-kJ * q * r);
        if (e.model == Excitation::Model::Monopole) {
            // d/dr of e^{-j q r} / r.
            gradient = (a * wave * (-kJ * q / r - 1.0 / (r * r))) * rHat.cast<Complex>();
        } else {
            // P = a (d . x) f(r), f = (1 / r^2 + 1 / (j q r^3)) e^{-j q r}.
            const Vec3 d = e.direction.normalized();
            const Complex f = (1.0 / (r * r) + 1.0 / (kJ * q * r * r * r)) * wave;
            const Complex df = (-2.0 / (r * r * r) - 3.0 / (kJ * q * r * r * r * r)) * wave - kJ * q * f;
            gradient = a * (f * d.cast<Complex>() + (d.dot(x) * df) * rHat.cast<Complex>());
        }
    }
    return -gradient / (kJ * omega * medium.density);
}

Vec3 excitationIntensity(const Excitation& e, const Medium& medium, double frequencyHz, const Vec3& point)
{
    const Complex p = excitationPressure(e, medium, frequencyHz, point);
    const Eigen::Vector3cd v = excitationVelocity(e, medium, frequencyHz, point);
    return Vec3(0.5 * std::real(p * std::conj(v.x())), 0.5 * std::real(p * std::conj(v.y())), 0.5 * std::real(p * std::conj(v.z())));
}

double excitationPower(const Excitation& e, const Medium& medium)
{
    const double monopole = 2.0 * kPi * e.amplitude * e.amplitude / medium.impedance();
    switch (e.model) {
    case Excitation::Model::Monopole: return monopole;
    case Excitation::Model::Dipole: return monopole / 3.0;
    case Excitation::Model::PlaneWave: return 0.0;
    }
    return 0.0;
}

double waveformEnd(const Excitation& e)
{
    return e.waveform == Excitation::Waveform::Harmonic ? std::numeric_limits<double>::infinity() : e.duration;
}

double waveformValue(const Excitation& e, double t)
{
    if (t < 0.0 || t > waveformEnd(e))
        return 0.0;
    return std::cos(phaseAt(e, t));
}

double waveformFrequency(const Excitation& e, double t)
{
    if (t < 0.0 || t > waveformEnd(e))
        return 0.0;
    if (e.waveform == Excitation::Waveform::Sweep)
        return e.frequency + (e.endFrequency - e.frequency) * t / e.duration;
    return e.frequency;
}

Result<ExcitationSignal> ExcitationSignal::create(const Excitation& e, const Medium& medium, int samplesPerPeriod)
{
    using R = Result<ExcitationSignal>;
    if (Status s = e.validate(); !s)
        return R::failure(s.message());
    if (Status s = medium.validate(); !s)
        return R::failure(s.message());
    if (medium.attenuation != 0.0)
        return R::failure("a transient field needs a lossless medium: an attenuation has no single delay for a waveform (use the harmonic field)");
    if (samplesPerPeriod < 8)
        return R::failure("at least 8 samples per period are needed to tabulate the waveform");
    ExcitationSignal s;
    s.e_ = e;
    s.medium_ = medium;
    if (e.model != Excitation::Model::Dipole)
        return s;
    // The running integral of the waveform by Simpson's rule on a fine grid (the
    // dipole's near-field term). A harmonic source is tabulated over one period:
    // its integral is periodic about a constant drift-free mean after that.
    const double highest = std::max(e.frequency, e.endFrequency);
    const double span = e.waveform == Excitation::Waveform::Harmonic ? 1.0 / e.frequency : e.duration;
    const size_t n = size_t(std::ceil(span * highest * samplesPerPeriod)) + 1;
    s.step_ = span / double(n);
    s.cumulative_.assign(n + 1, 0.0);
    for (size_t i = 0; i < n; ++i) {
        const double t0 = double(i) * s.step_, t1 = t0 + s.step_;
        const double simpson = s.step_ / 6.0 * (std::cos(phaseAt(e, t0)) + 4.0 * std::cos(phaseAt(e, 0.5 * (t0 + t1))) + std::cos(phaseAt(e, t1)));
        s.cumulative_[i + 1] = s.cumulative_[i] + simpson;
    }
    return s;
}

double ExcitationSignal::integral(double t) const
{
    if (t <= 0.0 || cumulative_.empty())
        return 0.0;
    const double span = step_ * double(cumulative_.size() - 1);
    double whole = 0.0;
    if (e_.waveform == Excitation::Waveform::Harmonic) {
        // Whole periods add the integral over one period (zero for a cosine).
        const double periods = std::floor(t / span);
        whole = periods * cumulative_.back();
        t -= periods * span;
    } else if (t >= span) {
        return cumulative_.back();
    }
    // Within a cell: the tabulated value plus Simpson's rule on the remainder.
    const size_t i = std::min(size_t(t / step_), cumulative_.size() - 2);
    const double t0 = double(i) * step_;
    const double h = t - t0;
    const double part = h / 6.0 * (std::cos(phaseAt(e_, t0)) + 4.0 * std::cos(phaseAt(e_, t0 + 0.5 * h)) + std::cos(phaseAt(e_, t)));
    return whole + cumulative_[i] + part;
}

double ExcitationSignal::delay(const Vec3& point) const
{
    if (e_.model == Excitation::Model::PlaneWave)
        return (point - e_.position).dot(e_.direction.normalized()) / medium_.soundSpeed;
    return (point - e_.position).norm() / medium_.soundSpeed;
}

double ExcitationSignal::pressure(const Vec3& point, double t) const
{
    const double tau = t - delay(point);
    if (e_.model == Excitation::Model::PlaneWave)
        return e_.amplitude * waveformValue(e_, tau);
    const Vec3 x = point - e_.position;
    const double r = x.norm();
    if (e_.model == Excitation::Model::Monopole)
        return e_.amplitude / r * waveformValue(e_, tau);
    const double cosTheta = x.dot(e_.direction.normalized()) / r;
    return e_.amplitude * cosTheta / r * (waveformValue(e_, tau) + medium_.soundSpeed / r * integral(tau));
}

}  // namespace resonant::acoustics
