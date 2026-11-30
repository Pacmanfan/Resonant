#pragma once

// Quantities derived from a dataset (REQ-CHAT-20261128-012, RES-VIS-008, ADR-000248).
//
// Every derived dataset is a new dataset: its quantity is named for what it is ("magnitude of
// acoustic pressure", "von Mises equivalent of stress"), its provenance is `derived`, and the
// operation is appended to its derivation, after the provenance and name of its source - so a
// level shown in a viewport can always be traced back to the solver's phasors. A tensor is
// never reduced to a scalar except by one of these named derivations.
//
// Uncertainty is not propagated through a derivation: the derived dataset declares it unknown
// and says which uncertainties its source stated.
//
// The derived values are stored in the precision of the source (single stays single).

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"

#include <string>
#include <vector>

namespace resonant::visualization {

inline constexpr double kPi = 3.14159265358979323846;

// The angle in (-pi, pi]: -pi itself becomes +pi, so a phase has one representation.
double wrapPhase(double radians);
// Phase along a path (consecutive samples): removes every jump larger than pi by a multiple of
// 2 pi. The first sample is kept as it is. Meaningful only when the true phase changes by less
// than pi between neighbouring samples - a path sampled finer than half a wavelength.
std::vector<double> unwrapPhase(const std::vector<double>& wrapped);

enum class LevelKind {
    RootPower,  // a field quantity (pressure, voltage, field strength): 20 log10(|x| / reference)
    Power       // a power quantity (power, intensity, energy density): 10 log10(x / reference)
};

// |x| of a scalar; the Euclidean norm of a vector. For complex vectors this is the phasor norm
// sqrt(sum |x_i|^2), not the largest instantaneous magnitude (the derivation says so).
Result<FieldDataset> magnitude(const FieldDataset& source);
Result<FieldDataset> realPart(const FieldDataset& source);
Result<FieldDataset> imaginaryPart(const FieldDataset& source);
// arg x of a complex scalar, wrapped to (-pi, pi], in rad; refused for a real dataset (a real
// value has a sign, not a phase).
Result<FieldDataset> phase(const FieldDataset& source);
// Re{X e^{j phi}} of a harmonic dataset under its convention e^{+j omega t} (phi = omega t);
// the rank is kept. Refused for other conventions and for datasets that are not harmonic.
Result<FieldDataset> instantaneous(const FieldDataset& source, double phaseRadians);
// One stored component by its label ("x", "xy"), as stored (an engineering shear stays one).
Result<FieldDataset> component(const FieldDataset& source, const std::string& label);
// sqrt(((s1 - s2)^2 + (s2 - s3)^2 + (s3 - s1)^2) / 2 + 3 (s12^2 + s23^2 + s31^2)) of a real,
// symmetric stress tensor (its unit must be a pressure).
Result<FieldDataset> vonMises(const FieldDataset& source);
// The k-th principal value (k = 0 the largest, 2 the smallest) of a real symmetric tensor.
Result<FieldDataset> principalValue(const FieldDataset& source, int k);
// The unit direction of the k-th principal value. Its sign is arbitrary (an axis, not an
// arrow); where that principal value is repeated the direction is not unique and is masked.
Result<FieldDataset> principalDirection(const FieldDataset& source, int k);
// t_xx + t_yy + t_zz of a second-order tensor (the tensor strain's trace for engineering storage).
Result<FieldDataset> trace(const FieldDataset& source);
// The invariants of a second-order tensor (REQ-CHAT-20261128-019): I1 = tr T, I2 = (I1^2 - tr T^2) / 2
// (the sum of the principal 2 x 2 minors), I3 = det T, in the quantity's unit to the k-th power;
// invariant under any rotation of the frame.
Result<FieldDataset> invariant(const FieldDataset& source, int k);
// |dev T| = sqrt(dev T : dev T), dev T = T - (tr T / 3) I, of a real symmetric tensor.
Result<FieldDataset> deviatorNorm(const FieldDataset& source);
// The level of a real or complex dataset in dB re `reference` (in the quantity's unit, > 0).
// Zero (and, for a power, negative) values have no level and are masked, never clamped.
Result<FieldDataset> decibels(const FieldDataset& source, double reference, LevelKind kind);

}  // namespace resonant::visualization
