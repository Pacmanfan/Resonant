#pragma once

// Chladni patterns: grains organized by a vibrating plate (REQ-CHAT-20261129-004 stage 2,
// RES-VMF; ADR-000293; docs/architecture/MATTER_FABRICATOR_ARCHITECTURE.md section 4.2).
//
// The chain, every stage computed:
// 1. the plate: a thin Kirchhoff plate of any outline (mechanics/PlateOutline: triangular
//    elements; edge conditions, point supports), Level 1 once validated;
// 2. its steady response to a harmonic point force at the drive frequency (the direct
//    harmonic analysis with the material's or a stated loss factor): the complex deflection
//    W(x), sampled from the elements' own interpolation onto a grid;
// 3. the grains (Level 2, reduced-order, time-averaged): where the plate's peak acceleration
//    Gamma = omega^2 |W| / g stays at or below one, a grain keeps contact and does not move;
//    where it exceeds one, the grain leaves the plate with the take-off speed
//    v_t = omega |W| sqrt(1 - 1/Gamma^2), flies for t_f = 2 v_t / g and lands a hop of length
//    l = 2 e v_t^2 / g away in a uniformly random direction (e: the stated ratio of horizontal
//    to vertical take-off speed); one hop lasts max(t_f, 1/f). In the continuum limit this is
//    Ito diffusion with D = l^2 / (4 tau): grains drift out of strongly vibrating regions and
//    collect around the nodal lines. Because the hop vanishes as Gamma falls to one (l grows as
//    Gamma^2 - 1), D falls to zero at the edge of the quiet band (Gamma <= 1): grains gather
//    along its edges and enter it only by an overshooting hop, so a line is the quiet band's
//    edges, merged into one line when the drive is strong and the band narrow. The pattern is
//    measured in the nodal band, where |W| is at most a stated fraction (10 %) of the plate's
//    largest deflection; the grains at rest (Gamma <= 1) are counted apart. A grain that hops
//    over a free edge is lost; a rim returns it to its take-off point. Nothing places a grain
//    on a nodal line: the pattern is where the computed deflection lets grains stop.
// 4. energy: the force's input power equals the plate's damping dissipation (both computed);
//    each hop takes 1/2 m v_t^2 (1 + e^2) from the plate, dissipated on landing. The grains'
//    load is not fed back (one-way): their power against the input is the coupling error,
//    reported, and the result is flagged above the stated bound.
//
// Neglected, and stated with every result: grain-grain collisions and the layer's thickness,
// rolling and sliding below one g (which in reality also carry grains into the quiet band),
// the drift from the local plate slope, air drag and the air
// streaming that carries light powders to antinodes, and the grains' load on the plate. Above
// Gamma = sqrt(1 + pi^2) a flight spans more than one period and take-offs follow the plate's
// phase chaotically: the hop then stands for a mean hop of the take-off speed's scale; where
// grains collect does not depend on e or on this, the time the pattern takes does.

#include "foundation/Result.h"
#include "mechanics/HarmonicPower.h"
#include "mechanics/PlateOutline.h"
#include "multiphysics/Ledger.h"
#include "visualization/ParticleDataset.h"

#include <complex>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace resonant::coupling {

// A reproducible generator (xoshiro256**, seeded through SplitMix64): the same seed gives
// the same grains on every platform.
class GrainRandom {
public:
    explicit GrainRandom(std::uint64_t seed);
    std::uint64_t next();
    double uniform();  // [0, 1)

private:
    std::uint64_t s_[4];
};

// The complex deflection sampled on a regular grid of the plate's plane (bilinear between
// samples; the signed phasor is interpolated, so a nodal line's zero is kept). Points outside
// the plate carry the value at the nearest edge point.
struct PlateDeflectionGrid {
    Eigen::Vector2d lower = Eigen::Vector2d::Zero();
    double spacing = 0.0;  // m
    int nx = 0, ny = 0;
    std::vector<std::complex<double>> w;  // m, peak, x fastest
    std::vector<std::uint8_t> inside;     // 1 where the grid point is on the plate
    std::complex<double> at(const Eigen::Vector2d& point) const;
};

struct GrainModel {
    double frequencyHz = 0.0;
    double gravity = 9.80665;          // m/s^2
    double horizontalRatio = 0.5;      // e: horizontal / vertical take-off speed (stated, not calibrated)
    double grainDiameter = 3e-4;       // m
    double grainDensity = 2650.0;      // kg/m^3 (quartz sand)
    bool rim = false;                  // true: a rim keeps grains on the plate; false: free edges lose them
    double grainMass() const;
};

enum class GrainState : std::uint8_t { Hopping = 0, AtRest = 1, Lost = 2 };

struct GrainPopulation {
    std::vector<Eigen::Vector2d> position;  // in the plate's plane, m
    std::vector<double> clock;              // s, each grain's own time
    std::vector<GrainState> state;
};

struct GrainStep {
    long hops = 0;
    double energy = 0.0;  // J taken from the plate by the hops of the step
    int lost = 0;
};

// Advances every grain to time `until` in an amplitude field |W|(x) (m) on a domain.
GrainStep advanceGrains(GrainPopulation& grains, double until, const GrainModel& model,
                        const std::function<double(const Eigen::Vector2d&)>& amplitude,
                        const std::function<bool(const Eigen::Vector2d&)>& inside, GrainRandom& random);

// The local hop of a grain where the peak acceleration ratio is gamma (> 1).
struct Hop {
    double takeOffSpeed = 0.0, flightTime = 0.0, duration = 0.0, length = 0.0, energy = 0.0;
};
Hop hopAt(double amplitude, const GrainModel& model);

struct ChladniSpec {
    mechanics::PlateSpec plate;
    Eigen::Vector2d drivePoint = Eigen::Vector2d::Zero();  // in the outline's plane, m
    double frequencyHz = 0.0;
    double driveForce = 1.0;              // N, peak; scaled when targetPeakAcceleration > 0
    double targetPeakAcceleration = 0.0;  // the largest Gamma on the plate, if > 0 (the force is then reported)
    double lossFactor = 0.01;             // where the material states none
    GrainModel grains;
    int grainCount = 4000;
    std::uint64_t seed = 1;
    double duration = 20.0;  // s
    int frames = 40;
    int gridPoints = 201;              // along the longer side
    double couplingBound = 0.01;       // the grains' power / the input power tolerated
    double nodalBand = 0.1;            // the nodal band: |W| at most this fraction of the largest |W|
};

struct ChladniFrame {
    double time = 0.0;
    std::vector<Vec3> position;   // world, on the plate's upper surface
    std::vector<std::uint8_t> state;
    std::vector<float> gamma;     // local peak acceleration / g at each grain
    double collected = 0.0;       // grains in the nodal band / grains on the plate
    double atRest = 0.0;          // grains where Gamma <= 1 / grains on the plate
    double grainPower = 0.0;      // W, during the interval ending at this frame
    long hops = 0;
};

struct ChladniResult {
    std::string fidelity;
    mechanics::PlateModel plate;
    Eigen::VectorXcd field;       // full dofs, m
    double frequencyHz = 0.0, driveForce = 0.0;
    mechanics::HarmonicPower power;
    PlateDeflectionGrid grid;
    double gammaMax = 0.0;
    double quietAreaFraction = 0.0;  // of the plate where Gamma <= 1
    double bandAreaFraction = 0.0;   // of the plate in the nodal band (a uniform layer's share)
    std::vector<ChladniFrame> frames;
    int lost = 0;
    double grainPowerMax = 0.0, couplingError = 0.0;
    multiphysics::Audit audit;
    bool withinValidity = true;
    std::vector<std::string> validity, assumptions, notes;
    std::vector<Eigen::Vector2d> finalPositions;  // plane, to continue with another field
};

Result<ChladniResult> runChladni(const ChladniSpec& spec, const std::vector<Eigen::Vector2d>* initialGrains = nullptr);

// The grains as a particle dataset: simulated, representation "grain", their state and local
// peak acceleration as attributes.
Result<visualization::ParticleDataset> chladniGrains(std::shared_ptr<const ChladniResult> result);

}  // namespace resonant::coupling
