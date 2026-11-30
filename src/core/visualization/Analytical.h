#pragma once

// Analytical visualization (REQ-CHAT-20261128-022, RES-VIS-052..056, ADR-000265).
//
// - Phase-space trajectories from two (or three) series on one time axis - position against
//   velocity, current against voltage - with direction marks, several initial conditions as
//   separate trajectories, Poincare sections (the crossings of a plane, interpolated linearly
//   between samples) and the return times between them (a periodic orbit returns at a constant
//   time). Rest points are only estimated from a trajectory (where its phase-space speed falls
//   below a fraction of its largest) and are named estimates.
// - Spectrograms: the short-time Fourier transform of a uniformly sampled series with a stated
//   window (dsp::windowCoefficients), length and overlap, as a one-sided amplitude spectral
//   density on a time-frequency grid (frame "time-frequency": x is time in s, y frequency in Hz),
//   with the resolution it has (bin width, frame step) stated.
// - Scalograms: the continuous wavelet transform with the Morlet wavelet (omega0 = 6) at
//   log-spaced scales, magnitude on a time-scale grid labelled by the equivalent frequency; the
//   edge region (outside the cone of influence, e-folding time sqrt(2) s) is masked.
// - Modal assurance criterion: MAC(i, j) = |phi_i^H psi_j|^2 / ((phi_i^H phi_i)(psi_j^H psi_j))
//   between two mode sets (simulation against measurement, before against after).

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/FieldDataset.h"

#include <Eigen/Core>

#include <array>
#include <string>
#include <vector>

namespace resonant::visualization {

struct PhaseTrajectory {
    std::vector<Vec3> points;  // (x, y, z) in the axes' units (z = 0 for two series)
    std::vector<double> time;
    std::vector<std::size_t> directionMarks;  // indices where an arrow shows the sense of motion
};

struct PhasePortrait {
    std::vector<PhaseTrajectory> trajectories;
    std::array<std::string, 3> axisNames, axisUnits;
    std::vector<std::string> notes;
};

// One trajectory per set of series; each set is two or three datasets on the same sampled time axis.
Result<PhasePortrait> phasePortrait(const std::vector<std::vector<const FieldDataset*>>& sets, int marks = 8);

struct PoincareSection {
    std::vector<Vec3> crossings;   // where the trajectory crosses the plane in the stated direction
    std::vector<double> times;
    std::vector<double> returnTimes;  // between consecutive crossings
    bool periodic = false;            // return times equal to `tolerance` and crossings coincident
};
// Crossings of the plane n . x = d in the direction of n.
PoincareSection poincareSection(const PhaseTrajectory& trajectory, const Vec3& normal, double offset, double tolerance = 1e-3);
// Rest-point estimates: points where the phase-space speed is below `fraction` of its largest.
std::vector<Vec3> restPointEstimates(const PhaseTrajectory& trajectory, double fraction = 0.01);

struct SpectrogramOptions {
    std::string window = "hann";
    std::size_t length = 256;  // samples per frame
    double overlap = 0.5;      // fraction of a frame shared with the next
};
Result<FieldDataset> spectrogram(const FieldDataset& series, const SpectrogramOptions& options = {});

struct ScalogramOptions {
    double lowestHz = 0.0, highestHz = 0.0;  // 0: from the record (4 cycles in the record to a quarter of the sample rate)
    int scales = 48;
};
Result<FieldDataset> scalogram(const FieldDataset& series, const ScalogramOptions& options = {});

// The MAC matrix of two mode sets (columns: modes, rows: degrees of freedom), complex or real.
Result<Eigen::MatrixXd> modalAssurance(const Eigen::MatrixXcd& a, const Eigen::MatrixXcd& b);
// A MAC matrix as a dataset to draw: one cell per pair of modes, x the mode number of the first
// set, y that of the second (frame "modes: x is mode of <first>, y mode of <second>"), values
// 0..1, cell-constant.
Result<FieldDataset> modalAssuranceDataset(const Eigen::MatrixXd& mac, const std::string& first, const std::string& second);

}  // namespace resonant::visualization
