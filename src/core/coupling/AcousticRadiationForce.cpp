#include "coupling/AcousticRadiationForce.h"

#include "foundation/Units.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

namespace resonant::coupling {
namespace {

constexpr double kPi = units::pi;

std::string number(double x, int precision = 3)
{
    std::ostringstream s;
    s.precision(precision);
    s << x;
    return s.str();
}

bool positive(double x)
{
    return std::isfinite(x) && x > 0.0;
}

bool sameValue(double a, double b)
{
    return std::abs(a - b) <= 1e-9 * std::max(std::abs(a), std::abs(b));
}

}  // namespace

double CarrierFluid::compressibility() const
{
    return fluidCompressibility(medium.density, medium.soundSpeed);
}

CarrierFluid airCarrier(double temperatureK)
{
    CarrierFluid fluid;
    fluid.medium = acoustics::airAtTemperature(temperatureK);
    const double tRef = 273.15, s = 110.4;
    fluid.dynamicViscosity = 1.716e-5 * std::pow(temperatureK / tRef, 1.5) * (tRef + s) / (temperatureK + s);
    fluid.viscosityBasis = "Sutherland's law for air, mu = 1.716e-5 Pa s (T / 273.15 K)^1.5 (383.55 K) / (T + 110.4 K)";
    return fluid;
}

CarrierFluid waterCarrier()
{
    CarrierFluid fluid;
    fluid.medium = acoustics::waterNominal();
    fluid.dynamicViscosity = 1.002e-3;
    fluid.viscosityBasis = "fresh water at 20 degC, nominal 1.002e-3 Pa s (temperature dependence not modelled)";
    return fluid;
}

double fluidCompressibility(double density, double soundSpeed)
{
    return 1.0 / (density * soundSpeed * soundSpeed);
}

double solidCompressibility(double youngsModulus, double poissonRatio)
{
    return 3.0 * (1.0 - 2.0 * poissonRatio) / youngsModulus;
}

double SmallParticle::volume() const
{
    return 4.0 / 3.0 * kPi * radius * radius * radius;
}

double SmallParticle::mass() const
{
    return density * volume();
}

SmallParticle expandedPolystyreneBead(double radius)
{
    SmallParticle p;
    p.name = "Expanded polystyrene bead";
    p.radius = radius;
    p.density = 25.0;
    p.compressibility = solidCompressibility(5e6, 0.1);
    p.basis = "nominal closed-cell foam of 25 kg/m^3, E = 5 MPa, nu = 0.1 (illustrative)";
    return p;
}

SmallParticle polystyreneParticle(double radius)
{
    SmallParticle p;
    p.name = "Polystyrene particle";
    p.radius = radius;
    p.density = 1050.0;
    // 1 / K = 3 (1 - nu) / ((1 + nu) rho c_l^2) with c_l = 2350 m/s, nu = 0.35: 2.49e-10 1/Pa.
    p.compressibility = 3.0 * (1.0 - 0.35) / ((1.0 + 0.35) * 1050.0 * 2350.0 * 2350.0);
    p.basis = "polystyrene, rho = 1050 kg/m^3, c_l = 2350 m/s, nu = 0.35 (nominal)";
    return p;
}

SmallParticle silicaParticle(double radius)
{
    SmallParticle p;
    p.name = "Silica particle";
    p.radius = radius;
    p.density = 2200.0;
    p.compressibility = solidCompressibility(73e9, 0.17);
    p.basis = "fused silica, rho = 2200 kg/m^3, E = 73 GPa, nu = 0.17 (nominal)";
    return p;
}

ContrastFactors contrastFactors(const SmallParticle& particle, const CarrierFluid& fluid)
{
    ContrastFactors c;
    const double rho0 = fluid.medium.density;
    c.f1 = 1.0 - particle.compressibility / fluid.compressibility();
    c.f2 = 2.0 * (particle.density - rho0) / (2.0 * particle.density + rho0);
    c.phi = c.f1 / 3.0 + c.f2 / 2.0;
    return c;
}

Result<RadiationForceModel> RadiationForceModel::create(SmallParticle particle, CarrierFluid fluid, double frequencyHz,
                                                        RadiationForceLimits limits)
{
    using R = Result<RadiationForceModel>;
    if (!positive(frequencyHz))
        return R::failure("the frequency must be greater than zero");
    if (!positive(particle.radius))
        return R::failure("the particle radius must be greater than zero");
    if (!positive(particle.density))
        return R::failure("the particle density must be greater than zero");
    if (!(std::isfinite(particle.compressibility) && particle.compressibility >= 0.0))
        return R::failure("the particle compressibility must not be negative");
    if (!(std::isfinite(particle.aspectRatio) && particle.aspectRatio >= 1.0))
        return R::failure("the aspect ratio is the longest over the shortest axis and must be at least 1");
    if (!positive(fluid.medium.density) || !positive(fluid.medium.soundSpeed))
        return R::failure("the carrier fluid's density and sound speed must be greater than zero");
    if (!positive(fluid.dynamicViscosity))
        return R::failure("the carrier fluid's viscosity must be greater than zero");

    RadiationForceModel m;
    m.particle_ = std::move(particle);
    m.fluid_ = std::move(fluid);
    m.frequencyHz_ = frequencyHz;
    m.limits_ = limits;
    m.omega_ = 2.0 * kPi * frequencyHz;
    m.k_ = m.fluid_.medium.wavenumber(frequencyHz);
    const double a = m.particle_.radius;

    RadiationValidity& v = m.validity_;
    v.ka = m.k_ * a;
    v.boundaryLayer = std::sqrt(2.0 * m.fluid_.kinematicViscosity() / m.omega_);
    v.boundaryLayerRatio = v.boundaryLayer / a;
    v.aspectDeviation = m.particle_.aspectRatio - 1.0;
    v.checks = {
        "k a = " + number(v.ka) + " (limit " + number(limits.maxKa) + ": small against the wavelength)",
        "viscous boundary layer delta = " + number(v.boundaryLayer) + " m, delta / a = " + number(v.boundaryLayerRatio) +
            " (limit " + number(limits.maxBoundaryLayerRatio) + "; the viscous correction is not implemented)",
        "aspect ratio " + number(m.particle_.aspectRatio, 4) + " (a sphere within " + number(limits.maxAspectDeviation) + ")",
    };
    std::vector<std::string> refused;
    if (v.ka > limits.maxKa)
        refused.push_back("the particle is not small against the wavelength: k a = " + number(v.ka) + " exceeds " +
                          number(limits.maxKa) + " (Gor'kov's potential is the small-particle limit)");
    if (v.boundaryLayerRatio > limits.maxBoundaryLayerRatio)
        refused.push_back("the viscous boundary layer is not thin against the radius: delta / a = " + number(v.boundaryLayerRatio) +
                          " exceeds " + number(limits.maxBoundaryLayerRatio) +
                          " (the viscous correction would be required and is not implemented)");
    if (v.aspectDeviation > limits.maxAspectDeviation)
        refused.push_back("the particle is not a sphere: aspect ratio " + number(m.particle_.aspectRatio, 4) + " (the model holds for spheres only)");
    if (!refused.empty()) {
        std::string message = "refused: ";
        for (size_t i = 0; i < refused.size(); ++i)
            message += (i ? "; " : "") + refused[i];
        return R::failure(message);
    }

    m.contrast_ = contrastFactors(m.particle_, m.fluid_);
    const double vp = m.particle_.volume();
    // U = V_p (f1 kappa_0 |P|^2 / 4 - 3 f2 rho_0 |V|^2 / 8) with peak phasors.
    m.coefficientP_ = vp * m.contrast_.f1 * m.fluid_.compressibility() / 4.0;
    m.coefficientV_ = vp * 3.0 * m.contrast_.f2 * m.fluid_.medium.density / 8.0;
    const double f1 = m.contrast_.f1, f2 = m.contrast_.f2;
    m.scatteringY_ = 4.0 / 9.0 * std::pow(v.ka, 4) * (f1 * f1 + f1 * f2 + 0.75 * f2 * f2);
    return m;
}

Status RadiationForceModel::accepts(const acoustics::FieldEvaluator& field) const
{
    if (!field.providesSecondDerivatives())
        return Status::failure("refused: the field (" + field.solverId() +
                               ") gives no second derivatives, which the radiation force needs");
    if (!sameValue(field.frequencyHz(), frequencyHz_))
        return Status::failure("refused: the field is at " + number(field.frequencyHz(), 6) + " Hz and the particle model at " +
                               number(frequencyHz_, 6) + " Hz");
    if (field.excludedSourceCount() > 0)
        return Status::failure("refused: " + std::to_string(field.excludedSourceCount()) +
                               " source(s) at other frequencies are left out of the field, so their force would be missing");
    const acoustics::Medium& m = field.medium();
    if (!sameValue(m.density, fluid_.medium.density) || !sameValue(m.soundSpeed, fluid_.medium.soundSpeed))
        return Status::failure("refused: the field's medium (" + m.name + ") is not the particles' carrier fluid (" +
                               fluid_.medium.name + ")");
    if (!field.velocityIsExact())
        return Status::failure("refused: the field has directional sources; its second derivatives are exact only for "
                               "omnidirectional sources (the directivity's angular derivatives are not implemented)");
    return Status::success();
}

TravellingWaveCheck RadiationForceModel::travellingWave(const acoustics::FieldEvaluator& field, const std::vector<Vec3>& region) const
{
    TravellingWaveCheck check;
    for (const Vec3& point : region) {
        const RadiationSample s = sample(field, point);
        check.largestGradientForce = std::max(check.largestGradientForce, s.force.norm());
        check.largestScatteringEstimate = std::max(check.largestScatteringEstimate, s.scatteringEstimate.norm());
    }
    if (check.largestScatteringEstimate == 0.0)
        check.ratio = 0.0;
    else if (check.largestGradientForce == 0.0)
        check.ratio = std::numeric_limits<double>::infinity();
    else
        check.ratio = check.largestScatteringEstimate / check.largestGradientForce;
    check.ok = check.ratio <= limits_.maxTravellingRatio;
    return check;
}

Status RadiationForceModel::checkRegion(const acoustics::FieldEvaluator& field, const std::vector<Vec3>& region) const
{
    if (Status s = accepts(field); !s.ok())
        return s;
    if (region.empty())
        return Status::failure("refused: the region has no points");
    for (const Vec3& point : region) {
        const acoustics::FieldDerivatives d = field.derivatives(point);
        if (d.nearSource)
            return Status::failure("refused: the region reaches inside a source's near-source limit, where the point-source "
                                   "model is not valid");
        if (!d.exact)
            return Status::failure("refused: the field's second derivatives are not exact in the region");
    }
    const TravellingWaveCheck t = travellingWave(field, region);
    if (!t.ok)
        return Status::failure("refused: the field is dominated by a travelling wave in the region: the neglected scattering "
                               "force (estimate " + number(t.largestScatteringEstimate) + " N) is " +
                               (std::isinf(t.ratio) ? std::string("not small against a zero") : number(t.ratio) + " times the largest") +
                               " gradient force (limit " + number(limits_.maxTravellingRatio) + ")");
    return Status::success();
}

RadiationSample RadiationForceModel::sample(const acoustics::FieldDerivatives& d, const Vec3& point) const
{
    RadiationSample s;
    s.point = point;
    s.nearSource = d.nearSource;
    s.exact = d.exact;
    const double rho0 = fluid_.medium.density, c0 = fluid_.medium.soundSpeed;
    const Eigen::Vector3cd velocity = acoustics::velocityFromGradient(d.gradient, frequencyHz_, fluid_.medium);
    const double p2 = std::norm(d.pressure);
    const double v2 = velocity.squaredNorm();
    s.meanSquarePressure = 0.5 * p2;
    s.meanSquareVelocity = 0.5 * v2;
    // grad |P|^2 = 2 Re(conj(P) grad P); grad |V|^2 = 2 Re(H conj(grad P)) / (omega rho_0)^2 (H symmetric).
    const Vec3 gradP2 = 2.0 * (std::conj(d.pressure) * d.gradient).real();
    const Vec3 gradV2 = 2.0 * (d.hessian * d.gradient.conjugate()).real() / (omega_ * omega_ * rho0 * rho0);
    s.potential = coefficientP_ * p2 - coefficientV_ * v2;
    s.force = -(coefficientP_ * gradP2 - coefficientV_ * gradV2);
    s.activeIntensity = 0.5 * (d.pressure * velocity.conjugate()).real();
    const double a = particle_.radius;
    s.scatteringEstimate = kPi * a * a * scatteringY_ * s.activeIntensity / c0;
    return s;
}

RadiationSample RadiationForceModel::sample(const acoustics::FieldEvaluator& field, const Vec3& point) const
{
    return sample(field.derivatives(point), point);
}

double RadiationForceModel::stiffnessStep() const
{
    return 2.0 * kPi / k_ / 2000.0;
}

Eigen::Matrix3d RadiationForceModel::stiffness(const acoustics::FieldEvaluator& field, const Vec3& point, double step) const
{
    const double h = step > 0.0 ? step : stiffnessStep();
    Eigen::Matrix3d K;
    for (int j = 0; j < 3; ++j) {
        const Vec3 e = h * Vec3::Unit(j);
        // K_ij = d^2 U / dx_i dx_j = -dF_i / dx_j
        K.col(j) = -(force(field, point + e) - force(field, point - e)) / (2.0 * h);
    }
    return 0.5 * (K + K.transpose());
}

std::string RadiationForceModel::fidelity() const
{
    return "Level 2 reduced-order: Gor'kov radiation potential of a small sphere; neglected: viscous and thermal boundary-layer "
           "corrections, the travelling-wave scattering force (estimated and reported), acoustic streaming, multiple scattering "
           "between particles, nonlinear acoustics";
}

std::vector<std::string> RadiationForceModel::assumptions() const
{
    return {
        "A sphere small against the wavelength (k a <= " + number(limits_.maxKa) +
            ") in an ideal fluid: Gor'kov's potential of the incident field, which the particle does not change (no multiple "
            "scattering).",
        "The viscous boundary layer is thin against the radius (delta / a <= " + number(limits_.maxBoundaryLayerRatio) +
            "); viscous and thermal corrections to f2 and to the force are not included.",
        "The travelling-wave scattering force pi a^2 Y I / c (order (k a)^6 against the gradient force's (k a)^3) is "
        "neglected; its estimate along the local active intensity is reported (exact for a plane travelling wave).",
        "Linear acoustics at one frequency; acoustic streaming is not modelled.",
        "The stiffness is the Hessian of U by central differences of the exact force, step lambda / 2000.",
        "Particle: " + particle_.basis + ". Fluid: " + fluid_.medium.name + ", " + fluid_.viscosityBasis + ".",
    };
}

}  // namespace resonant::coupling
