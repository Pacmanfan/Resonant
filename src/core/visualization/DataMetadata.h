#pragma once

// What a visualization dataset is (REQ-CHAT-20261128-012, RES-VIS-003, ADR-000248).
//
// Every dataset - a field, a particle population - carries the facts a viewer needs to show
// it honestly: where it came from (solver and result), what it is (quantity, unit), in which
// frame its positions and components are, what time it describes (a static state, a series of
// instants, or a harmonic phasor with its frequency, phase convention and amplitude meaning),
// how finely it was sampled, how values between samples may be read, the precision it was
// computed in, whether it was computed, measured, synthesised, derived or imported, its
// uncertainty by source, its assumptions, and how it was derived.
//
// A fact that is not known is declared unknown with the reason; it is never invented. The
// facts that may be unknown are listed in `kDeclarableFacts`; validation refuses a dataset
// that leaves one of them empty without declaring it.

#include "foundation/Result.h"
#include "visualization/ValueBuffer.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

enum class Provenance {
    Computed,   // calculated by a solver or model of the application
    Measured,   // acquired from a real instrument
    Synthetic,  // generated (a test signal, a simulated device, a commanded output): neither computed physics nor measured
    Derived,    // calculated from other datasets by a recorded derivation
    Imported    // read from an external file; what it is rests on the file's own statement
};

enum class TimeKind {
    Static,   // one state: no time dependence (or a time-averaged / peak / integrated quantity)
    Series,   // frames at stated instants
    Harmonic  // complex phasors at one frequency: x(t) = Re{X e^{+j omega t}} (or the stated convention)
};

// How values between the samples may be read. Displays and probes honour it.
enum class Interpolation {
    None,           // only the samples are data; between them nothing is known (measurements at discrete points)
    Nearest,        // piecewise constant around each sample (the voxels of a cell-centred grid, a material map)
    Linear,         // linear between samples: trilinear on a grid, barycentric on lines, triangles and tetrahedra,
                    // bilinear / trilinear on quadrilaterals and hexahedra
    CellConstant,   // one value over each cell (element results at the element's centre): never smoothed
    ElementShape    // the cell's own shape functions (quadratic 20-node hexahedra)
};

// Kept apart: a measurement's uncertainty, a model's and a parameter's are different things.
enum class UncertaintyCategory {
    Measurement,  // instrument, calibration, noise, repeatability
    Model,        // the model's form (what it leaves out)
    Parameter,    // the model's inputs (material data, geometry)
    Numerical     // discretization, convergence, round-off
};

std::string_view toString(Provenance value);
std::string_view toString(TimeKind value);
std::string_view toString(Interpolation value);
std::string_view toString(UncertaintyCategory value);
std::optional<Provenance> provenanceFromString(std::string_view text);
std::optional<TimeKind> timeKindFromString(std::string_view text);
std::optional<Interpolation> interpolationFromString(std::string_view text);
std::optional<UncertaintyCategory> uncertaintyCategoryFromString(std::string_view text);

struct QuantityInfo {
    std::string id;    // "acoustic_pressure" (the coupled engine's registry id where one exists)
    std::string name;  // "acoustic pressure"
    std::string unit;  // SI expression that foundation/Dimensions parses ("Pa", "V/m", "1"), or "dB" / "FS" (see unitIsValid)
};

// Units a dataset may state: an expression foundation::parseUnit accepts, or one of the stated
// labels - "dB" (a level; its reference is in the derivation) and "FS" (a fraction of an
// instrument's full scale: an uncalibrated reading).
bool unitIsValid(std::string_view unit);

struct TimeInfo {
    TimeKind kind = TimeKind::Static;
    // Harmonic: the frequency (Hz, > 0), the convention ("e^{+j omega t}") and whether the
    // magnitude is the peak or the RMS amplitude ("peak", "rms").
    double frequencyHz = 0.0;
    std::string phaseConvention;
    std::string amplitude;
    // What the times of a series count from ("simulated time from the start of the run").
    std::string origin;
    // Static: what the state stands for when it is not an instantaneous state ("the largest
    // |p| of each cell over the run", "time-averaged").
    std::string meaning;
};

struct UncertaintyEntry {
    UncertaintyCategory category = UncertaintyCategory::Measurement;
    std::string description;  // what it is and how it was obtained
    double standard = 0.0;    // absolute standard uncertainty in the quantity's unit (0: not stated as absolute)
    double relative = 0.0;    // relative standard uncertainty, a fraction (0: not stated as relative)
    std::optional<ValueView> perSample;  // the standard uncertainty of every tuple, quantity's unit (real)
};

struct Unknown {
    std::string fact;    // one of kDeclarableFacts
    std::string reason;  // why it is not known
};

// The facts a dataset may declare unknown instead of stating.
inline constexpr std::string_view kDeclarableFacts[] = {"source-solver", "source-result", "uncertainty", "resolution", "computed-precision"};

struct Metadata {
    std::string sourceSolver;  // the solver or instrument that produced the values
    std::string sourceResult;  // the result (or record) they come from
    QuantityInfo quantity;
    // The coordinate frame of positions and of vector and tensor components. "world" is the
    // project's right-handed frame in metres (X horizontal, Y depth, Z up).
    std::string frame = "world";
    TimeInfo time;
    double spacing = 0.0;      // m (or the axis unit), the largest distance between neighbouring samples; 0 = not stated
    std::string resolution;    // in words: "121 x 121 x 1 samples, every 2nd cell"
    Interpolation interpolation = Interpolation::Linear;
    std::string computedPrecision;  // the arithmetic the values were computed in: "double", "single"
    Provenance provenance = Provenance::Computed;
    std::vector<UncertaintyEntry> uncertainty;
    std::vector<std::string> assumptions;  // what the values represent and leave out
    std::vector<std::string> derivation;   // the operations that produced a derived dataset, in order
    // Multiscale descriptions (REQ-CHAT-20261128-110): whether the values resolve the internal
    // architecture ("resolved": the geometry is in the model, to its stated resolution) or stand
    // for it ("homogenized": an effective description replaces it; nothing inside a cell), and the
    // scale they describe ("component", "representative", "cell", "local"). Empty when the dataset
    // is not part of a multiscale description; displays label the two apart.
    std::string representation;
    std::string scale;
    std::vector<Unknown> unknowns;

    bool declaredUnknown(std::string_view fact) const;
    void declareUnknown(std::string fact, std::string reason);
    // The declarable facts that are neither stated nor declared unknown.
    std::vector<std::string> undeclaredFacts() const;
    // The metadata on its own: a valid unit, frame and quantity, a consistent time description,
    // stated or declared facts, non-negative uncertainties with a description each.
    Status validate() const;
};

}  // namespace resonant::visualization
