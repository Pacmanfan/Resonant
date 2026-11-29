#pragma once

// A prescribed acoustic excitation in a free field (REQ-CHAT-20261128-058,
// RES-BELL-004, ADR-000242): a monopole, a dipole or a plane wave, with a
// harmonic, tone-burst or swept waveform.
//
// The source is prescribed: its strength is given and nothing acts back on it.
// Conventions of the acoustic module (acoustics/Conventions.h): e^{+j omega t},
// peak amplitudes, the strength as the free-field pressure amplitude A at 1 m.
// With the complex wavenumber q = k - j alpha (alpha the medium's amplitude
// attenuation, Np/m):
//   monopole    P = A e^{-j q r} / r
//   dipole      P = A cos(theta) (1 + 1 / (j q r)) e^{-j q r} / r   (theta from its axis;
//               A is the on-axis far-field term at 1 m)
//   plane wave  P = A e^{-j q d},  d the distance travelled along its direction
//               from the reference point
// and the particle velocity V = -grad P / (j omega rho), exactly, for all three.
//
// In time the waveform is s(t) = cos(phase(t)) while the source is on:
//   harmonic    phase = omega t + phi, switched on at t = 0 and left on
//   tone burst  the same, switched off at t = duration
//   sweep       phase = phi + 2 pi (f0 t + (f1 - f0) t^2 / (2 T)), 0 <= t <= T
// and the pressure of a monopole or a plane wave is the waveform, delayed by the
// travel time and scaled like the harmonic amplitude. A dipole's pressure adds
// the near-field term (c / r) times the waveform's running integral. Transient
// fields are for lossless media: an attenuation that depends on frequency has
// no single delay, and a transient in an attenuating medium is refused.

#include "acoustics/Medium.h"
#include "foundation/Types.h"

#include <Eigen/Core>

#include <string>
#include <vector>

namespace resonant::acoustics {

struct Excitation {
    enum class Model { Monopole, Dipole, PlaneWave };
    enum class Waveform { Harmonic, ToneBurst, Sweep };
    Model model = Model::Monopole;
    Waveform waveform = Waveform::Harmonic;
    double frequency = 0.0;     // Hz (sweep: the start)
    double endFrequency = 0.0;  // Hz (sweep)
    double amplitude = 0.0;     // Pa, at 1 m (plane wave: everywhere on its reference plane)
    double phase = 0.0;         // rad
    double duration = 0.0;      // s (tone burst, sweep)
    Vec3 position = Vec3::Zero();
    Vec3 direction = Vec3(0, 0, 1);  // dipole axis; plane wave's direction of travel
    Status validate() const;
};

std::string_view toString(Excitation::Model model);
std::string_view toString(Excitation::Waveform waveform);

// --- frequency domain: complex peak amplitudes at one frequency -------------------
Complex excitationPressure(const Excitation& e, const Medium& medium, double frequencyHz, const Vec3& point);
Eigen::Vector3cd excitationVelocity(const Excitation& e, const Medium& medium, double frequencyHz, const Vec3& point);
// 1/2 Re{P conj(V)}, W/m^2.
Vec3 excitationIntensity(const Excitation& e, const Medium& medium, double frequencyHz, const Vec3& point);
// The power the source radiates into a lossless free field, W: 2 pi A^2 / (rho c) for
// the monopole, a third of that for the dipole. A plane wave has no finite power: 0.
double excitationPower(const Excitation& e, const Medium& medium);

// --- time domain -------------------------------------------------------------------
// The waveform s(t), dimensionless: 0 before t = 0 and after the source is switched off.
double waveformValue(const Excitation& e, double t);
// The instantaneous frequency while the source is on, Hz (0 otherwise).
double waveformFrequency(const Excitation& e, double t);
// When the source is switched off, s (infinity for a harmonic source).
double waveformEnd(const Excitation& e);

// The waveform and its running integral, tabulated once for transient fields.
class ExcitationSignal {
public:
    static Result<ExcitationSignal> create(const Excitation& e, const Medium& medium, int samplesPerPeriod = 64);
    // The sound pressure at a point and time, Pa.
    double pressure(const Vec3& point, double t) const;
    // The travel time from the source (or the plane wave's reference plane) to a point, s.
    double delay(const Vec3& point) const;
    const Excitation& excitation() const { return e_; }

private:
    double integral(double t) const;  // of the waveform from 0 to t, s
    Excitation e_;
    Medium medium_;
    double step_ = 0.0;
    std::vector<double> cumulative_;  // the dipole's near-field term only
};

}  // namespace resonant::acoustics
