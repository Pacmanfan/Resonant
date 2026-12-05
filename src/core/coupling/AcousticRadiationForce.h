#pragma once

// The acoustic radiation force on small spheres (REQ-CHAT-20261130-013, Prompt 40 stage 4a;
// RES-VMF-030..033; ADR-000293; docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 4.4;
// docs/physics/ACOUSTIC_RADIATION_FORCE.md). Level 2, reduced-order.
//
// For a sphere of radius a, density rho_p and compressibility kappa_p in a fluid of density rho_0,
// sound speed c_0 and compressibility kappa_0 = 1 / (rho_0 c_0^2), Gor'kov's time-averaged potential
// of the incident field is
//
//   U = V_p ( f1 kappa_0 <p^2> / 2 - 3 f2 rho_0 <|v|^2> / 4 ),   F = -grad U,
//   f1 = 1 - kappa_p / kappa_0,   f2 = 2 (rho_p - rho_0) / (2 rho_p + rho_0),   Phi = f1 / 3 + f2 / 2,
//
// with peak phasors <p^2> = |P|^2 / 2 and <|v|^2> = |V|^2 / 2, V = -grad P / (j omega rho_0). The
// gradients of |P|^2 and |V|^2 need the field's second derivatives (acoustics::FieldDerivatives):
//   grad |P|^2 = 2 Re(conj(P) grad P),   grad |V|^2 = 2 Re(H conj(grad P)) / (omega rho_0)^2.
// Where a particle collects follows from U: in a standing wave, Phi > 0 goes to the pressure nodes and
// Phi < 0 to the antinodes; nothing assumes either.
//
// Validity, evaluated for every configuration and refused outside it with the reason (RES-VMF-032):
// k a <= 0.4; the viscous boundary layer delta = sqrt(2 nu / omega) <= 0.1 a (outside it the viscous
// correction is required and is not implemented); a sphere (aspect ratio within 5 %); a field with exact
// second derivatives (omnidirectional sources or plane waves) at the model's frequency in the model's
// medium; and, over a region, the neglected travelling-wave scattering force at most 10 % of the largest
// gradient force. The scattering force of a small sphere in a plane travelling wave of intensity I is
// pi a^2 Y I / c_0, Y = (4/9) (k a)^4 (f1^2 + f1 f2 + 3/4 f2^2) (King 1934 for a rigid sphere); it is
// reported as an estimate along the local active intensity, never added to the force.

#include "acoustics/FieldEvaluator.h"
#include "foundation/Result.h"

#include <string>
#include <vector>

namespace resonant::coupling {

// The fluid that carries the particles: the acoustic medium and its viscosity.
struct CarrierFluid {
    acoustics::Medium medium;
    double dynamicViscosity = 1.813e-5;  // Pa s
    std::string viscosityBasis;
    double kinematicViscosity() const { return dynamicViscosity / medium.density; }  // m^2/s
    double compressibility() const;  // 1/Pa, 1 / (rho c^2)
};

// Dry air at temperature T (acoustics::airAtTemperature) with Sutherland's viscosity
// mu = 1.716e-5 (T / 273.15)^1.5 (273.15 + 110.4) / (T + 110.4) Pa s.
CarrierFluid airCarrier(double temperatureK = 293.15);
// Fresh water (acoustics::waterNominal) with mu = 1.002e-3 Pa s (20 degC, nominal).
CarrierFluid waterCarrier();

// Isentropic compressibility of a fluid, 1 / (rho c^2), and of an isotropic elastic solid,
// 1 / K = 3 (1 - 2 nu) / E (equivalently 3 (1 - nu) / ((1 + nu) rho c_l^2)).
double fluidCompressibility(double density, double soundSpeed);
double solidCompressibility(double youngsModulus, double poissonRatio);

struct SmallParticle {
    std::string name;
    double radius = 0.0;           // m
    double density = 0.0;          // kg/m^3
    double compressibility = 0.0;  // 1/Pa (0: incompressible)
    double aspectRatio = 1.0;      // longest / shortest axis; 1 for a sphere
    std::string basis;             // where the values come from
    double volume() const;         // m^3, 4/3 pi a^3
    double mass() const;           // kg
};

// Nominal particle materials (stated, illustrative; not a measured batch):
// expanded polystyrene bead (25 kg/m^3, a closed-cell foam with E = 5 MPa, nu = 0.1);
// polystyrene (1050 kg/m^3, c_l = 2350 m/s, nu = 0.35); fused silica (2200 kg/m^3, E = 73 GPa, nu = 0.17).
SmallParticle expandedPolystyreneBead(double radius);
SmallParticle polystyreneParticle(double radius);
SmallParticle silicaParticle(double radius);

struct ContrastFactors {
    double f1 = 0.0;   // monopole (compressibility) coefficient
    double f2 = 0.0;   // dipole (density) coefficient
    double phi = 0.0;  // standing-wave contrast factor f1 / 3 + f2 / 2
};
ContrastFactors contrastFactors(const SmallParticle& particle, const CarrierFluid& fluid);

struct RadiationForceLimits {
    double maxKa = 0.4;                  // k a
    double maxBoundaryLayerRatio = 0.1;  // delta / a
    double maxAspectDeviation = 0.05;    // |aspect ratio - 1|
    double maxTravellingRatio = 0.1;     // largest scattering estimate / largest gradient force over a region
};

// The values of the checks for one particle in one fluid at one frequency.
struct RadiationValidity {
    double ka = 0.0;
    double boundaryLayer = 0.0;       // m, sqrt(2 nu / omega)
    double boundaryLayerRatio = 0.0;  // delta / a
    double aspectDeviation = 0.0;
    std::vector<std::string> checks;  // each check with its value and its limit, for the user
};

struct RadiationSample {
    Vec3 point = Vec3::Zero();
    double potential = 0.0;               // J, U
    Vec3 force = Vec3::Zero();            // N, -grad U
    Vec3 scatteringEstimate = Vec3::Zero();  // N, the neglected travelling-wave force (estimate)
    double meanSquarePressure = 0.0;      // Pa^2, <p^2>
    double meanSquareVelocity = 0.0;      // m^2/s^2, <|v|^2>
    Vec3 activeIntensity = Vec3::Zero();  // W/m^2
    bool nearSource = false;              // inside a source's near-source limit: not valid
    bool exact = true;                    // the field's derivatives were exact here
};

struct TravellingWaveCheck {
    double largestGradientForce = 0.0;      // N, over the region
    double largestScatteringEstimate = 0.0; // N, over the region
    double ratio = 0.0;                     // the second over the first (infinite when the first is zero)
    bool ok = true;
};

class RadiationForceModel {
public:
    // Refuses a particle, fluid or frequency outside the validity (k a, boundary layer, sphericity)
    // or with non-physical values, with the reason and the value.
    static Result<RadiationForceModel> create(SmallParticle particle, CarrierFluid fluid, double frequencyHz,
                                              RadiationForceLimits limits = {});

    const SmallParticle& particle() const { return particle_; }
    const CarrierFluid& fluid() const { return fluid_; }
    double frequencyHz() const { return frequencyHz_; }
    double wavenumber() const { return k_; }
    const ContrastFactors& contrast() const { return contrast_; }
    const RadiationValidity& validity() const { return validity_; }
    const RadiationForceLimits& limits() const { return limits_; }
    // Y of the scattering estimate, (4/9) (k a)^4 (f1^2 + f1 f2 + 3/4 f2^2).
    double scatteringCoefficient() const { return scatteringY_; }

    // A field the model can use: exact second derivatives (omnidirectional sources or plane waves),
    // every source at this frequency, the same medium. Otherwise the reason.
    Status accepts(const acoustics::FieldEvaluator& field) const;
    // accepts() and, over the points of a region, no near-source point, exact derivatives and the
    // travelling-wave check within its limit.
    Status checkRegion(const acoustics::FieldEvaluator& field, const std::vector<Vec3>& region) const;
    TravellingWaveCheck travellingWave(const acoustics::FieldEvaluator& field, const std::vector<Vec3>& region) const;

    RadiationSample sample(const acoustics::FieldDerivatives& derivatives, const Vec3& point = Vec3::Zero()) const;
    RadiationSample sample(const acoustics::FieldEvaluator& field, const Vec3& point) const;
    Vec3 force(const acoustics::FieldEvaluator& field, const Vec3& point) const { return sample(field, point).force; }
    double potential(const acoustics::FieldEvaluator& field, const Vec3& point) const { return sample(field, point).potential; }
    // The trap stiffness: the Hessian of U (N/m, symmetrized), by central differences of the exact force
    // with step h (default stiffnessStep(): one 2000th of the wavelength; relative error about (2 k h)^2 / 6).
    Eigen::Matrix3d stiffness(const acoustics::FieldEvaluator& field, const Vec3& point, double step = 0.0) const;
    double stiffnessStep() const;

    std::string fidelity() const;
    std::vector<std::string> assumptions() const;

private:
    SmallParticle particle_;
    CarrierFluid fluid_;
    double frequencyHz_ = 0.0, omega_ = 0.0, k_ = 0.0;
    ContrastFactors contrast_;
    RadiationValidity validity_;
    RadiationForceLimits limits_;
    double coefficientP_ = 0.0, coefficientV_ = 0.0;  // U = cP |P|^2 - cV |V|^2
    double scatteringY_ = 0.0;
};

}  // namespace resonant::coupling
