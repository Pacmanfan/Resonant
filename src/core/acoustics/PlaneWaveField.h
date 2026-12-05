// A superposition of plane waves at one frequency (RES-VMF-030): the field of
// an idealized resonant channel or levitator, and the one-dimensional standing
// wave that the acoustic radiation force is validated against.
//
//   P(x) = sum_n A_n exp(-gamma d_n . x),   gamma = alpha + j k,
//
// with A_n the complex peak amplitude of wave n at the origin and d_n its unit
// direction of propagation (time convention exp(+j omega t), Conventions.h).
// Two counter-propagating waves of amplitude P0 / 2 along z give the standing
// wave P0 cos(k z). Every derivative is exact:
//   grad P = -gamma sum_n A_n d_n e_n,   d2P/dx_i dx_j = gamma^2 sum_n A_n d_ni d_nj e_n.
// Plane waves fill all space: no source, boundary or aperture is represented.
#pragma once

#include "acoustics/FieldEvaluator.h"

namespace resonant::acoustics {

struct PlaneWave {
    Complex amplitude = Complex(1.0, 0.0);  // Pa, peak, at the origin
    Vec3 direction = Vec3::UnitZ();         // of propagation (normalized on use)
};

class PlaneWaveEvaluator final : public FieldEvaluator {
public:
    // `includeAttenuation`: each wave decays as exp(-alpha d . x) with the
    // medium's attenuation (it then grows without bound against its direction).
    PlaneWaveEvaluator(std::vector<PlaneWave> waves, double frequencyHz, Medium medium, bool includeAttenuation = false);

    const std::vector<PlaneWave>& waves() const { return waves_; }

    FieldSample sample(const Vec3& point) const override;
    bool providesVelocity() const override { return true; }
    Eigen::Vector3cd particleVelocity(const Vec3& point) const override;
    bool providesSecondDerivatives() const override { return true; }
    FieldDerivatives derivatives(const Vec3& point) const override;
    std::vector<std::string> assumptions() const override;
    std::string solverId() const override { return "acoustic.planewave.analytical"; }
    std::string solverVersion() const override { return "1"; }

private:
    std::vector<PlaneWave> waves_;
    Complex gamma_;
};

// The one-dimensional standing wave P0 cos(k s) along `axis`, s = axis . (x - origin):
// two counter-propagating plane waves of amplitude P0 / 2. Pressure antinodes at
// k s = 0, pi, ...; nodes at k s = pi / 2, 3 pi / 2, ...
PlaneWaveEvaluator standingPlaneWave(double peakPressure, double frequencyHz, Medium medium, const Vec3& axis = Vec3::UnitZ(),
                                     const Vec3& origin = Vec3::Zero());

}  // namespace resonant::acoustics
