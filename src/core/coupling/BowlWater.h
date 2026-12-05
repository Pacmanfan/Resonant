#pragma once

// Water in the singing bowl (REQ-CHAT-20261130-012, Prompt 40 stage 3b, RES-VMF-025..029, ADR-000293).
//
// A Level 2 reduced-order model of the water in a singing bowl (coupling/SingingBowl), driven by the
// computed wall. Resonant has no fluid dynamics; this model is linear and labelled so.
//
// 1. Waves on the water: linear capillary-gravity waves, omega^2 = (g k + sigma k^3 / rho) tanh(k h)
//    (Lamb, Hydrodynamics, sections 228 and 267), damped by viscosity. The damping is the root of the
//    exact linearized Navier-Stokes dispersion relation of a deep free surface (Lamb section 349),
//    for a clean surface (no tangential stress) or an inextensible one (a fully contaminated surface
//    that cannot stretch); its classical limits are 2 nu k^2 and k sqrt(nu omega) / (2 sqrt 2).
// 2. The added mass of the water on a singing mode: the potential flow of the water in the bowl's
//    own section below the fill level, driven by the wall's computed normal motion (the n-th
//    harmonic around the axis), with the free surface held at zero potential (the singing frequency
//    is far above the sloshing ones). The kinetic energy gives the added modal mass and the wet
//    frequency f_dry / sqrt(1 + mu), one mode at a time (the mode shape is not changed by the water).
// 3. The direct waves at the singing frequency: the wall at the waterline, idealized as a vertical
//    piston, makes waves of amplitude T X (T: Havelock's piston factor, 2 in deep water); they cross
//    an idealized cylindrical container of the waterline's radius, J_n(k r) with the viscous decay.
//    The power they take, the viscous boundary layer on the wetted wall (the wall sliding past the
//    water) and the wall's own damping make the energy ledger of the singing mode.
// 4. The onset of nonlinear behaviour, by the model's own criteria: the direct waves' steepness k A
//    against a stated limit, and the parametric (Faraday) instability of subharmonic waves at half the
//    singing frequency forced at the waterline (Benjamin and Ursell's Mathieu equation with the
//    viscous damping: Gamma_F = 4 beta (1 + 1/Bo) / omega_F, Gamma = X omega^2 / g as in Terwagne and
//    Bush, Nonlinearity 24 (2011) R51). Which is reached first is computed. Droplet ejection, wave
//    breaking and surface fracture are Level 3: not calculated.

#include "coupling/SingingBowl.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <array>
#include <complex>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct WaterProperties {
    std::string name = "water at 20 degrees C";
    double density = 998.2;               // kg/m^3
    double surfaceTension = 0.0728;       // N/m
    double kinematicViscosity = 1.004e-6; // m^2/s
    double gravity = 9.81;                // m/s^2
    // "inextensible" (a fully contaminated surface, the default: it reproduces Terwagne and Bush's
    // measured Faraday onset in water-filled bowls) or "clean" (no tangential stress: the lower bound).
    std::string surface = "inextensible";

    Status validate() const;
};

// --- linear surface waves -------------------------------------------------------------------

// omega (rad/s) of a capillary-gravity wave of wavenumber k (1/m) on water of depth h (m; 0: deep).
double surfaceWaveFrequency(const WaterProperties& w, double k, double depth = 0.0);
// The wavenumber of a wave of angular frequency omega (Newton on the dispersion relation).
double surfaceWaveNumber(const WaterProperties& w, double omega, double depth = 0.0);
double surfaceWaveGroupVelocity(const WaterProperties& w, double k, double depth = 0.0);

struct ViscousSurfaceWave {
    std::complex<double> s;  // the time dependence e^{s t}: s = -beta + i omega
    double damping = 0.0;    // beta, 1/s (amplitude)
    double frequency = 0.0;  // omega, rad/s
};
// The deep-water viscous wave of wavenumber k for the water's surface condition: the root of
// (s + 2 nu k^2)^2 + omega0^2 = 4 nu^2 k^3 m (clean) or s^2 + omega0^2 (1 - k / m) = 0 (inextensible),
// m = sqrt(k^2 + s / nu), Re m > 0.
Result<ViscousSurfaceWave> viscousSurfaceWave(const WaterProperties& w, double k, const std::string& surface);

// Havelock's piston wavemaker: the progressive wave's amplitude per unit piston displacement in water
// of depth h, 2 (cosh 2kh - 1) / (sinh 2kh + 2kh): 2 in deep water, k h in shallow water.
double pistonWaveFactor(double k, double depth);

// J_n(z) for complex z (Miller's backward recurrence for |z| <= 25, Hankel's expansion beyond).
std::complex<double> besselJ(int n, std::complex<double> z);

// --- the potential flow of the water on its wall -------------------------------------------------

// The water's section: the wetted wall from its point on the axis (r = 0) to the waterline (R_w, h),
// listed in that order, r increasing; the free surface z = h closes it. `normal` is the wall's normal
// displacement (out of the water) at each wall point, the amplitude of its cos n theta harmonic.
struct WaterSection {
    std::vector<std::array<double, 2>> wall;  // (r, z), m
    std::vector<double> normal;
    int harmonic = 2;                          // n >= 1
};

struct PotentialFlow {
    double addedMass = 0.0;  // rho * the integral of phi d(phi)/dn over the wall: 2 T per unit velocity^2
    // At the wall's nodes of the mesh: their arc position (m from the axis point), (r, z), the
    // potential (cos n theta amplitude per unit normal velocity) and its derivative along the wall.
    std::vector<double> arc;
    std::vector<std::array<double, 2>> point;
    std::vector<double> potential, tangentialDerivative;
    int nodes = 0;
};
// Bilinear elements in a fan from the free surface's centre (0, h) to the wall: `along` the wall,
// `radial` from the centre; zero potential on the free surface and on the axis.
Result<PotentialFlow> solveWaterPotential(const WaterSection& section, double density, int along = 80, int radial = 40);

// --- the water in the bowl ----------------------------------------------------------------------

struct BowlWaterSettings {
    double fillDepth = 0.0;  // m above the bottom's centre (on the inner surface)
    WaterProperties water;
    int harmonic = 2;        // the singing mode (n, 0) driven
    double rimAmplitude = 0.0;     // m: the rim's radial amplitude at the singing mode's antinode (0: thresholds only)
    double steepnessLimit = 0.3;   // the linear waves' stated limit on k A
    int potentialAlong = 80, potentialRadial = 40;

    Status validate() const;
};

struct WetSingingMode {
    int n = 0;
    double dryFrequency = 0.0, wetFrequency = 0.0;  // Hz
    double addedMass = 0.0;    // mu: the added modal mass over the dry modal mass
    double frenchRatio = 0.0;  // French (1983) as quoted by Terwagne and Bush: (f_dry / f_wet)^2 - 1
};

// A ring of the wall's inner surface in the driven singing mode (REQ-CHAT-20261130-019, RES-VMF-056): its place and
// the cos n theta amplitudes of the displacement there, per metre of radial amplitude at the waterline (the water's
// own reference, so the wall at the waterline moves as the water's edge).
struct BowlWallRing {
    double r = 0.0, z = 0.0;            // m, on the inner surface
    double radial = 0.0, normal = 0.0;  // per metre at the waterline
};

struct BowlWater {
    // The water.
    double fillDepth = 0.0, waterlineRadius = 0.0, waterlineSlope = 0.0;  // m, m, degrees of the wall from vertical
    double volume = 0.0, mass = 0.0;  // m^3, kg
    std::vector<WetSingingMode> modes;  // n = 2, 3, 4 where found
    WetSingingMode driven;
    double waterlineRatio = 0.0;  // the wall's radial amplitude at the waterline per unit rim amplitude
    std::vector<BowlWallRing> wall;  // the driven mode's inner surface, bottom to rim (the dry shape, as the model assumes)
    // The direct waves at the wet singing frequency, per unit waterline amplitude unless stated.
    double frequency = 0.0, wavenumber = 0.0, wavelength = 0.0, groupVelocity = 0.0, damping = 0.0, decayLength = 0.0;
    double depthNumber = 0.0;  // k h
    double pistonFactor = 0.0;
    std::vector<double> radius;
    std::vector<std::complex<double>> elevation;  // the cos n theta amplitude of the surface, per metre at the waterline
    double steepnessPerAmplitude = 0.0;  // max k |eta| per metre at the waterline
    double wavePowerPerAmplitude2 = 0.0, wallFluxPerAmplitude2 = 0.0;  // W/m^2: dissipated in the waves; the flux at the wall
    double boundaryLayerPerAmplitude2 = 0.0;  // W/m^2 of waterline amplitude
    double wallLossFactor = 0.0, waterLossFactor = 0.0;  // the singing mode's
    // The parametric (Faraday) waves at half the singing frequency.
    double faradayFrequency = 0.0, faradayWavenumber = 0.0, faradayWavelength = 0.0, faradayDamping = 0.0;
    double inverseBond = 0.0;   // sigma k^2 / (rho g)
    double faradayThreshold = 0.0;  // Gamma at the waterline, for the water's surface condition
    double faradayThresholdClean = 0.0, faradayThresholdInextensible = 0.0;
    double faradayMeasuredFit = 0.0;  // Terwagne and Bush (2011), water: 3.5e-4 f^(5/3), f in Hz
    // The onsets, as rim amplitudes (m).
    double faradayOnsetRim = 0.0, steepnessOnsetRim = 0.0;
    std::string firstOnset;  // "faraday" or "steepness"
    // At the drive (rimAmplitude > 0).
    double rimAmplitude = 0.0, waterlineAmplitude = 0.0, gamma = 0.0, steepness = 0.0;
    double powerWall = 0.0, powerWaves = 0.0, powerBoundaryLayer = 0.0, powerInput = 0.0;  // W
    std::string regime;
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;
};

// `dry`: the bowl's modes (singingBowlModes), reused across fills.
Result<BowlWater> bowlWater(const SingingBowl& bowl, const SingingBowlModes& dry, const BowlWaterSettings& settings,
                            JobContext* context = nullptr);
Result<BowlWater> bowlWater(const SingingBowl& bowl, const BowlWaterSettings& settings, JobContext* context = nullptr);

}  // namespace resonant::coupling
