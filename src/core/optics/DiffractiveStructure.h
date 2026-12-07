#pragma once
// Diffractive structures (REQ-CHAT-20261206-023, RES-WOPT-006, RES-WOPT-007, ADR-000338 decision 3):
// a thin optical element described as a tree of parameterized primitives, evaluated as a complex
// transmission t(x, y) = a(x, y) e^{iφ(x, y)} at any point of its plane.
//
// The primitives (docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md section 5):
//   linear-grating, radial-grating, concentric-grating       carriers with a profile (1-3); a radial
//                                                             grating of l spokes blazed to 2π is a
//                                                             spiral phase plate of charge l (φ = l θ;
//                                                             l < 0 turns the other way)
//   crossed-grating, periodic-2d                              two grating vectors (4-5)
//   variable-period-grating, variable-orientation-grating     a chirped or curved carrier (6-7)
//   blazed-grating                                            a sawtooth of a given order (8)
//   binary-relief, multilevel-relief, continuous-relief       a child's phase quantized to 2 or L
//                                                             levels of 2π/L, or wrapped (9-11)
//   zone-plate                                                a Fresnel zone plate (ZonePlate.h) (12-13)
//   phase-map                                                 a sampled phase, nearest sample (14)
//   composite                                                 children multiplied, or by regions (15)
// A computer-generated hologram (16) arrives as a phase-map from the holography phase.
//
// A carrier has a fringe coordinate u(x, y) in periods; the profile turns the fraction of u into a
// phase (binary of duty cycle D, sinusoidal, blazed, an L-step staircase) or, for an amplitude
// structure, into a transmission. Its local period is 1/|∇u| and its orientation the direction
// of ∇u; both are reported, exactly, at every point (for feasibility, hybrid coupling and the
// validity of the thin-element model).
//
// Phases are given at the design wavelength. At another wavelength a relief's phase scales by
// reliefPhaseScale (the optical path difference over the wavelength, with the material's
// dispersion); evaluateStructure takes that factor. The model is the scalar thin element: the
// structure acts in one plane (no shadowing, no multiple scattering inside it); its validity is
// stated by structureValidity.
#include "foundation/Result.h"
#include "optics/GratingOptics.h"
#include "optics/WaveField.h"
#include "optics/WaveSources.h"
#include "optics/ZonePlate.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <string>
#include <vector>

namespace resonant::optics {

struct DiffractiveStructure {
    std::string primitive = "linear-grating";
    // The carrier: period d [m] and the direction θ of its grating vector from +x [rad].
    double period = 10e-6;
    double orientation = 0.0;
    // The second grating vector (crossed-grating, periodic-2d).
    double period2 = 10e-6;
    double orientation2 = 1.5707963267948966;
    // variable-period-grating: the spatial frequency 1/d + chirp·s along the grating vector
    // [1/m²]; variable-orientation-grating: fringes bent with curvature `bend` [1/m]
    // (u = (s + bend t²/2)/d, t across the grating vector).
    double chirp = 0.0;
    double bend = 0.0;
    int spokes = 0;  // radial-grating: the number of periods around the centre (negative: the other way)
    // The profile within one period.
    std::string profile = "binary";    // binary | sinusoidal | blazed | multilevel
    std::string modulation = "phase";  // phase | amplitude
    double dutyCycle = 0.5;            // binary: the raised (or open) fraction of a period
    double phaseDepth = 3.141592653589793;  // peak-to-valley phase at the design wavelength [rad]
    int levels = 4;                    // multilevel profile and multilevel-relief: L ≥ 2
    double designWavelength = 633e-9;  // the vacuum wavelength the phases are given at [m]
    // Placement: the centre of the primitive and the region it occupies.
    double centreX = 0.0, centreY = 0.0;
    std::string region = "all";        // all | disc (diameter regionWidth) | rectangle
    double regionWidth = 0.0, regionHeight = 0.0;
    // zone-plate.
    ZonePlateDesign zonePlate;
    // phase-map: mapNx × mapNy phases [rad], x fastest, pitch mapDx × mapDy, centred on the centre;
    // amplitudeMap, when given, the modulus of each cell's transmission in [0, 1] (a complex or an
    // amplitude hologram: a modulator or a mask, not a relief); empty: 1 everywhere.
    std::size_t mapNx = 0, mapNy = 0;
    double mapDx = 0.0, mapDy = 0.0;
    std::vector<double> phaseMap;
    std::vector<double> amplitudeMap;
    // composite: product (the transmissions multiply: phases add) or regions (the first child
    // whose region holds the point acts; elsewhere the light passes); the relief primitives
    // quantize their one child.
    std::string combine = "product";
    std::vector<DiffractiveStructure> children;
};

// The primitives' ids, in the order of the table above.
const std::vector<std::string>& structurePrimitives();
// A sentence for each primitive: what it is and its parameters (for the interfaces).
std::string structurePrimitiveSummary(const std::string& primitive);

// Every parameter in its range, the primitive known, children where needed, at most 8 levels deep.
Status validateStructure(const DiffractiveStructure& structure);

struct StructurePoint {
    std::complex<double> transmission{1.0, 0.0};
    double phase = 0.0;             // the design phase [rad] (0 for an amplitude structure)
    double amplitude = 1.0;         // |t|
    double localPeriod = 0.0;       // [m]; 0 where the structure has none here
    double localOrientation = 0.0;  // the direction of the local grating vector [rad]
    bool inside = true;             // false outside the structure's region (t = 1 there)
};

// The structure at (x, y) [m], its phases multiplied by phaseScale (1 at the design wavelength).
StructurePoint evaluateStructure(const DiffractiveStructure& structure, double x, double y, double phaseScale = 1.0);

// The factor a relief's phase takes at wavelength λ when it was designed at λ_d:
//   (λ_d / λ) (n(λ) − n_env) / (n(λ_d) − n_env)        transmission
//   λ_d / λ                                             reflection (the path difference is 2h cos θ)
double reliefPhaseScale(double designWavelength, double wavelength, GratingMode mode, double nStructureDesign,
                        double nStructureAt, double nEnvironment);

struct SampledStructure {
    WaveField transmission;          // t on the grid (wavelength and index of the grid)
    double minPeriod = 0.0;          // the smallest local period on the grid [m] (0: none)
    double maxPeriod = 0.0;
    double undersampledFraction = 0.0;  // the share of the samples whose local period is below two pitches
    std::string statement;           // how it was sampled
};
// The transmission on a grid, each sample the mean of oversample × oversample points over its
// area. Refused when more than 1 % of the samples see a local period shorter than two pitches
// (the grid cannot carry the structure; the message gives the pitch that can).
Result<SampledStructure> sampleStructure(const DiffractiveStructure& structure, const WaveGrid& grid, double phaseScale = 1.0,
                                         int oversample = 4);
// The incident field multiplied by the structure's transmission (the grid is the field's).
Result<WaveField> applyStructure(const WaveField& incident, const DiffractiveStructure& structure, double phaseScale = 1.0,
                                 int oversample = 4);

// The local periods over a rectangle (halfWidth × halfHeight about the structure's centre),
// on samples × samples points; and the thin-element validity at λ for the smallest one.
struct StructurePeriods {
    double minPeriod = 0.0, maxPeriod = 0.0;
    bool periodic = false;  // false: the structure has no local period anywhere (a phase map)
};
StructurePeriods structurePeriods(const DiffractiveStructure& structure, double halfWidth, double halfHeight, int samples = 129);
ScalarValidity structureValidity(const DiffractiveStructure& structure, double halfWidth, double halfHeight, double wavelength);

// A phase in [0, 2π) quantized to L levels of 2π/L, and the first-order efficiency of an L-level
// staircase approximating a linear phase, sinc²(1/L) (1 for a continuous phase, L = 0).
double quantizePhase(double phase, int levels);
double quantizationEfficiency(int levels);

// The structure as a relief: the height [m] at each sample of the grid (thin element, the
// inverse of reliefPhase), the design phases wrapped to [0, 2π) first when `wrap` is set.
// Refused for an amplitude structure (it is a mask, not a relief).
struct ReliefConversion {
    GratingMode mode = GratingMode::Transmission;
    double nStructure = 1.49;
    double nEnvironment = 1.0;
    double incidence = 0.0;
    bool wrap = true;
};
Result<std::vector<double>> structureHeights(const DiffractiveStructure& structure, const WaveGrid& grid,
                                             const ReliefConversion& conversion);

nlohmann::json toJson(const DiffractiveStructure& structure);
Result<DiffractiveStructure> structureFromJson(const nlohmann::json& j);

}  // namespace resonant::optics
