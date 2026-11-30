#pragma once

// Where waves go (RES-META-024, Prompt 31 section 5.4), measured on a
// computed field and never assumed: the angular distribution of a field
// along a line, the local energy flow of a region, and, inside a periodic
// structure, the direction of the wavefronts next to the direction of the
// energy.
//
// Angular spectrum. Along a straight line (positions s from its start,
// tangent t, normal n) the harmonic pressure p(s) e^{jwt} of a uniform fluid
// with wavenumber k is a sum of plane waves exp(-j k_t s),
//
//     A(k_t) = sum_s w(s) p(s) exp(+j k_t s) ds ,
//
// w a Hann window scaled to a mean square of one (it lowers the side lobes of
// the finite line; it does not change the power of a plane wave). A component
// with |k_t| < k travels at the angle theta = asin(k_t / k) from the normal
// toward the tangent; one with |k_t| > k is evanescent and carries no power
// away from the line. When every wave crosses the line toward +n (the caller
// states the side: an outgoing field), the power through the line per radian
// is (per metre along the invariant direction)
//
//     dP/dtheta = |A(k sin theta)|^2 k^2 cos^2(theta) / (4 pi w rho) ,
//
// so that a plane wave of amplitude P at the angle theta0 gives
// |P|^2 L cos(theta0) / (2 rho c) through a line of length L. A line of
// length L resolves directions about lambda / L apart (reported); a single
// dominant wave is located far more precisely than that.
//
// Energy flow and wavefronts. In a fluid the time-averaged intensity is
// I = Im(p grad conj(p)) / (2 w rho) = -|p|^2 grad(phase of p) / (2 w rho)
// (e^{jwt}: the phase falls along the direction of travel): at every point
// of a fluid the energy flows along the normal of the wavefront. The two
// directions part only where the medium is anisotropic - inside a periodic
// structure, whose Bloch waves carry energy at the group velocity, which need
// not be parallel to the Bloch wavevector (blochDirection).
//
// Fidelity: post-processing of a computed field (the field's own fidelity
// applies); the Bloch direction is modal (the plane-wave expansion).
#include "acoustics/BlochAcoustics.h"
#include "acoustics/FocusMetrics.h"

namespace resonant::acoustics {

struct AngularSpectrum {
    double frequencyHz = 0.0;
    double wavenumber = 0.0;              // k of the fluid on the line, 1/m
    double length = 0.0;                  // m, from the first to the last sample plus one spacing
    Vec3 normal = Vec3::UnitX(), tangent = Vec3::UnitY();
    std::vector<double> angles;           // rad from the normal toward the tangent, -pi/2 .. pi/2
    std::vector<double> powerPerRadian;   // W/m per rad (two dimensions: per metre of the invariant direction)
    double power = 0.0;                   // W/m through the line, carried by the propagating components
    double evanescentShare = 0.0;         // share of the line's sum of |w p|^2 in components with |k_t| > k
    double dominantAngle = 0.0;           // rad, of the strongest propagating component: the peak of |A(k_t)|^2, refined by a parabola
    double meanAngle = 0.0;               // rad, power-weighted
    double spread = 0.0;                  // rad, power-weighted rms about the mean
    double resolution = 0.0;              // rad, lambda / L
    // The direction of a component at `angle` in the plane: cos(angle) n + sin(angle) t; its angle from +x.
    Vec3 direction(double angle) const { return std::cos(angle) * normal + std::sin(angle) * tangent; }
    double worldAngle(double angle) const;
    nlohmann::json toJson(bool withSpectrum = true) const;
};

// The spectrum of `samples` (complex pressure, Pa, spacing `spacing` m) on a line of the fluid (density,
// sound speed). `normal` and `tangent` are unit vectors in the x-y plane; `angleStep` the sampling of the
// result, rad. Fails for fewer than 8 samples, a spacing coarser than half a wavelength (the line would
// alias directions), or a field without power.
Result<AngularSpectrum> angularSpectrum(const std::vector<Complex>& samples, double spacing, double frequencyHz, double density,
                                        double soundSpeed, const Vec3& normal = Vec3::UnitX(), const Vec3& tangent = Vec3::UnitY(),
                                        double angleStep = 0.25 * 3.14159265358979323846 / 180.0);

// Energy flow over a region of an intensity map: the mean intensity vector, its direction, and how parallel
// the flow is (coherence = |mean I| / mean |I|: 1 when it flows the same way everywhere, near 0 in a
// standing or circulating field).
struct EnergyFlow {
    Vec3 meanIntensity = Vec3::Zero();    // W/m^2
    double angle = 0.0;                   // rad from +x, of the mean intensity
    double coherence = 0.0;
    size_t cells = 0;
    nlohmann::json toJson() const;
};
Result<EnergyFlow> energyFlow(const IntensityMap& map, const MeasureRegion& region);

// A Bloch wave of a two-dimensional periodic structure at a frequency, whose wavevector points along
// `wavefrontAngle` (rad from +x): its wavevector on band `band`, its phase speed, the group velocity
// (2 pi grad_k f by centred differences of the band) and the direction of the energy it carries. The
// energy velocity (the cell's mean intensity over its mean energy density, from the mode's field: another
// formulation of the same quantity) is given next to it; for a lossless cell the two agree.
struct BlochDirection {
    int band = 0;
    double frequencyHz = 0.0;
    double wavefrontAngle = 0.0;          // rad, direction of the wavevector (the normal of the wavefronts)
    Vec3 wavevector = Vec3::Zero();       // 1/m
    double phaseSpeed = 0.0;              // m/s, w / |k|
    Vec3 groupVelocity = Vec3::Zero();    // m/s
    double energyFlowAngle = 0.0;         // rad, direction of the group velocity
    double deviation = 0.0;               // energyFlowAngle - wavefrontAngle, in (-pi, pi]
    Vec3 energyVelocity = Vec3::Zero();   // m/s, from the mode's field
    double velocityMismatch = 0.0;        // |v_group - v_energy| / |v_group|
    bool degenerate = false;              // another band within 1e-4 of the frequency: the group velocity is not unique
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};
Result<BlochDirection> blochDirection(const metastructure::UnitCell& cell, const StructureMaterials& materials, double frequencyHz,
                                      double wavefrontAngle, int band = 0, const BlochOptions& options = {}, int samplesPerAxis = 96);

}  // namespace resonant::acoustics
