// Evaluates acoustic field quantities at arbitrary world points for a set
// of sources at ONE frequency, with a propagation model and a medium.
//
// Quantities and their units:
//   pressure            complex peak amplitude P, Pa
//   magnitude           |P|, Pa (peak)
//   phase               arg P, rad, in (-pi, pi]
//   rms                 |P| / sqrt(2), Pa
//   SPL                 20 log10(rms / p_ref), dB re p_ref
//   particle velocity   V = -grad P / (j omega rho), m/s (complex peak)
//   active intensity    I = 1/2 Re{P conj(V)}, W/m^2 (time-averaged vector)
//   plane-wave intensity |P|^2 / (2 rho c), W/m^2 - an APPROXIMATION valid
//                       for a single progressive wave far from sources; it
//                       is wrong in standing-wave and reactive near fields.
#pragma once

#include "acoustics/Propagation.h"

namespace resonant::acoustics {

struct FieldSample {
    Complex pressure = Complex(0.0, 0.0);
    bool nearSource = false;  // within the near-source limit of at least one source
};

// The pressure with its first and second spatial derivatives at a point
// (RES-VMF-030): P (Pa, peak), grad P (Pa/m), d2P/dx_i dx_j (Pa/m^2).
struct FieldDerivatives {
    Complex pressure = Complex(0.0, 0.0);
    Eigen::Vector3cd gradient = Eigen::Vector3cd::Zero();
    Eigen::Matrix3cd hessian = Eigen::Matrix3cd::Zero();
    bool nearSource = false;  // within a source's near-source limit: not valid there
    bool exact = true;        // every contribution is exact (omnidirectional sources, no near-source point)
};

class FieldEvaluator {
public:
    // Uses the sources whose frequency equals `frequencyHz` (within one part
    // in 10^9). Sources at other frequencies cannot be superposed in one
    // frequency-domain solution; they are left out and counted.
    FieldEvaluator(const std::vector<PointSource>& sources, double frequencyHz, Medium medium,
                   std::shared_ptr<const PropagationModel> model);
    virtual ~FieldEvaluator() = default;

    double frequencyHz() const { return frequencyHz_; }
    const Medium& medium() const { return medium_; }
    const PropagationModel& model() const { return *model_; }
    const std::vector<PointSource>& sources() const { return sources_; }
    size_t excludedSourceCount() const { return excluded_; }
    // True when every source is omnidirectional, so the velocity and
    // intensity formulas are exact for this model.
    bool velocityIsExact() const { return velocityExact_; }

    // A derived evaluator may add to the field (for example what reflectors
    // scatter); everything that samples a field goes through these.
    virtual FieldSample sample(const Vec3& point) const;
    Complex pressure(const Vec3& point) const { return sample(point).pressure; }
    // False when the evaluator has no particle velocity (and therefore no
    // intensity) to offer; the two functions below then return zero.
    virtual bool providesVelocity() const { return true; }
    virtual Eigen::Vector3cd particleVelocity(const Vec3& point) const;
    Vec3 activeIntensity(const Vec3& point) const;
    // Second derivatives (RES-VMF-030): offered when the evaluator has a
    // particle velocity and its model gives second derivatives; otherwise
    // derivatives() returns the pressure only with `exact` false.
    virtual bool providesSecondDerivatives() const { return providesVelocity() && model_->providesSecondDerivatives(); }
    virtual FieldDerivatives derivatives(const Vec3& point) const;
    // What the evaluator assumes, for the user and for result metadata.
    virtual std::vector<std::string> assumptions() const { return model_->assumptions(); }
    // Identification of the calculation as a whole.
    virtual std::string solverId() const { return model_->id(); }
    virtual std::string solverVersion() const { return model_->version(); }

protected:
    std::vector<PointSource> sources_;
    double frequencyHz_;
    Medium medium_;
    std::shared_ptr<const PropagationModel> model_;
    size_t excluded_ = 0;
    bool velocityExact_ = true;
};

double rmsPressure(const Complex& pressure);
double soundPressureLevel(const Complex& pressure, double referencePressure);
double planeWaveIntensity(const Complex& pressure, const Medium& medium);
// Re{P exp(j * phase)}: the pressure at the instant when omega t = phase.
double instantaneousPressure(const Complex& pressure, double phase);
// The particle velocity of a pressure gradient, V = -grad P / (j omega rho), m/s (peak).
Eigen::Vector3cd velocityFromGradient(const Eigen::Vector3cd& gradient, double frequencyHz, const Medium& medium);

}  // namespace resonant::acoustics
