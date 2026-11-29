#pragma once

// Measurements of a transient full-wave run, for judging what a structure
// did to a wave: where the field was largest, how large it was in a target
// region, how tightly it was concentrated, and what became of the energy.
//
// Everything here is read from the run's own records (RunOutput): the
// per-cell field statistics (the largest |p| and the integral of p^2 dt of
// every cell, at the simulation's resolution), and the energy trace. Nothing
// is fitted and no position is assumed: the peak is searched, the target is
// only where the measurement is taken.
//
// Vocabulary (kept apart on purpose):
//   peak pressure   the largest |p| a cell saw during the run, Pa. For a
//                   narrow-band burst this is the peak of its envelope.
//   exposure        the integral of p^2 dt of a cell, Pa^2 s.
//   fluence         exposure / (rho c), J/m^2: the energy that crossed a unit
//                   area ONLY where the wave is a progressive plane wave. It
//                   is reported as an estimate and named as one.
#include "fdtd/FdtdSetup.h"

namespace resonant::fdtd {

struct MetricsRequest {
    Vec3 target = Vec3::Zero();   // centre of the target region, world coordinates
    double targetRadius = 0.0;    // m; the region is a sphere
    // Cells closer than this to a source are not ranked: a monopole's own
    // field grows without bound towards it and says nothing about the structure.
    std::vector<Vec3> sources;
    double sourceExclusion = 0.0; // m
    // When the last source falls silent, s (its delay plus the length of the
    // signal); 0 = the length of the run's signal. The energy can only be
    // expected not to grow after that.
    double sourceEnd = 0.0;
    double sourceDelay = 0.0;     // s, the longest delay of a source (added to the signal's length when sourceEnd is 0)
    // When set, only cells with (x - observationOrigin) . observationNormal >= 0
    // are ranked: the observation region is that half-space (for example, the
    // side of a structure that faces away from the source).
    bool observationHalfSpace = false;
    Vec3 observationOrigin = Vec3::Zero();
    Vec3 observationNormal = Vec3::UnitX();
};

struct TransientMetrics {
    bool valid = false;
    std::string problem;             // why not, when not valid

    // The largest peak pressure among the ranked cells, and where.
    double peak = 0.0;               // Pa
    Vec3 peakPoint = Vec3::Zero();
    double peakToTarget = 0.0;       // m, distance of that point from the target centre

    // The target region.
    size_t targetCells = 0;
    double targetPeak = 0.0;         // Pa, largest peak pressure in the region
    double targetMeanPeak = 0.0;     // Pa, mean of the cells' peak pressures
    double targetMeanExposure = 0.0; // Pa^2 s
    double targetFluence = 0.0;      // J/m^2, plane-wave estimate at the region's mean exposure

    // Full width at half the peak pressure through the peak point, along the
    // grid's three axes; 0 when the half level is not reached on both sides
    // inside the region (the spot is not bounded there).
    std::array<double, 3> focalWidth{0.0, 0.0, 0.0};  // m

    // In the grid plane through the target centre that is normal to the grid
    // axis nearest to the source-target line:
    int planeAxis = 0;               // 0, 1 or 2
    double planeExposure = 0.0;      // Pa^2 s m^2, exposure integrated over the plane
    double planeEnergy = 0.0;        // J, plane-wave estimate of the energy through the plane
    double concentration = 0.0;      // share of the plane's exposure inside the target disc
    double targetAreaShare = 0.0;    // the disc's share of the plane's area (the concentration of a uniform field)
    // Around the peak, in the parallel plane through the peak point: the
    // highest secondary maximum of the ring-averaged peak pressure relative
    // to the main one, dB; `hasSidelobe` is false when the profile has no
    // minimum inside the region.
    bool hasSidelobe = false;
    double sidelobeLevel = 0.0;      // dB (negative)
    double sidelobeRadius = 0.0;     // m

    // Energy of the whole grid (RunOutput::energy), J.
    double energyPeak = 0.0;
    double energyFinal = 0.0;
    double energyFinalFraction = 0.0;
    // The largest rise of the energy after the sources have stopped, relative
    // to the maximum: zero for a passive system; anything else is numerical.
    // (While a source runs, the energy near it rises and falls with every cycle.)
    // Not evaluated (false) for a signal that never ends.
    bool energyGrowthEvaluated = false;
    double energyGrowth = 0.0;
    double sourceEnd = 0.0;          // s, from when it was evaluated
};

// Needs a three- or two-dimensional run recorded with field statistics.
TransientMetrics transientMetrics(const FdtdResult& result, const MetricsRequest& request);

// Each number with its unit in the key ("peakPa", "focalWidthM", ...).
nlohmann::json toJson(const TransientMetrics& metrics);

// The engineered configuration against the reference: both sets of numbers
// and their ratios (engineered / reference), with no judgement.
nlohmann::json compareMetrics(const TransientMetrics& reference, const TransientMetrics& engineered);

// Whether two runs may be compared: the same grid, time step, duration,
// signal, boundaries and sources. Empty when they may; otherwise what differs.
std::string comparability(const FdtdResult& a, const FdtdResult& b);

}  // namespace resonant::fdtd
