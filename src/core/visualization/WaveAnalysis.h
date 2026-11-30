#pragma once

// Wave and phase visualization (REQ-CHAT-20261128-020, RES-VIS-042..046, ADR-000263), on harmonic
// (complex phasor) datasets under their stated convention:
//
// - Wavefronts: the zero crossings of the instantaneous field Re{P e^{j phi}} at omega t = phi
//   (contour lines on a plane, isosurfaces in a volume): every phase front of that instant.
// - The local wave vector, the direction the phase fronts travel: k = -grad(arg P) =
//   -Im(grad P / P) under e^{+j omega t} (+ under e^{-i omega t}), computed without unwrapping,
//   and the local phase speed omega / |k|. A group velocity is never inferred from it: it needs the
//   field at a second frequency, and is then d omega / d|k| by the difference of the two.
// - Interference of several fields at one frequency: the sum, and the interference factor
//   |sum P_i|^2 / sum |P_i|^2 (1: no interference, above: constructive, below: destructive).
// - A standing-wave profile along a path: |P| with its nodes (local minima) and antinodes
//   (local maxima) and the standing-wave ratio.
// - Animation: the instantaneous field over one period as a time series, and several frequency
//   components superposed in time - each from its own phasors, nothing interpolated in frequency.
// - The legend of the phase-and-magnitude view (render::ScalarFieldLayer's complex mode): hue the
//   phase, brightness the magnitude, optionally opacity the magnitude.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "visualization/ColorMap.h"
#include "visualization/FieldDataset.h"

#include <string>
#include <vector>

namespace resonant::visualization {

// The local wavenumber vector (1/m) of a harmonic scalar on a grid; masked where |P| is zero or
// a neighbour is masked.
Result<FieldDataset> localWavenumber(const FieldDataset& phasors);
// omega / |k| (m/s) from the local wavenumber: the speed of the phase fronts.
Result<FieldDataset> localPhaseSpeed(const FieldDataset& phasors);
// (omega_b - omega_a) / (|k_b| - |k_a|) (m/s) from the same field at two frequencies on the same grid.
Result<FieldDataset> groupSpeedBetween(const FieldDataset& phasorsA, const FieldDataset& phasorsB);

Result<FieldDataset> interferenceFactor(const std::vector<const FieldDataset*>& fields);
Result<FieldDataset> superpose(const std::vector<const FieldDataset*>& fields);

struct StandingWaveProfile {
    std::vector<Vec3> points;
    std::vector<double> distance;   // m along the path
    std::vector<double> magnitude;  // |P|, the quantity's unit
    std::vector<double> nodes, antinodes;  // m along the path
    double ratio = 0.0;             // max |P| / min |P| (infinite where a node is exactly zero)
    std::string unit;
};
// |P| along a polyline sampled every `step` metres (by the data's interpolation).
Result<StandingWaveProfile> standingWave(const FieldDataset& phasors, const std::vector<Vec3>& path, double step);

// The instantaneous field at `count` phases over one period (t = k T / count): a series.
Result<FieldDataset> harmonicAnimation(const FieldDataset& phasors, int count);
// Sum over components of Re{P_i e^{j omega_i t}} at the times given: a series (each component its own frequency).
Result<FieldDataset> superposeInTime(const std::vector<const FieldDataset*>& components, const std::vector<double>& times);

// The phase bar (rad, -pi to pi, through the cyclic map, the offset applied) with notes that
// state the brightness (the magnitude's range and unit, linear or logarithmic), the opacity, the
// phase reference and the convention and amplitude of the phasors.
Result<Legend> phaseMagnitudeLegend(const FieldDataset& phasors, const ColorScale& magnitude, const ColorMap& cyclic, double phaseOffset = 0.0,
                                    bool opacityFromAmplitude = false);

}  // namespace resonant::visualization
