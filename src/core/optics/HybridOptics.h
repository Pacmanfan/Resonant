#pragma once
// The hybrid coordinator (REQ-CHAT-20261206-026, RES-WOPT-012, prompt §9.1; docs/optics/WAVE_OPTICS.md
// "Hybrid optics", docs/architecture/LUMAFORGE_OPTICAL_ENGINEERING.md §4.7): the only place where
// the engine's ray tracer and its wave optics meet. Each coupling states what it transfers, the
// approximation it makes and when it is invalid; neither invents phase or coherence.
//
// 1. A grating met by rays (incoherent; power and direction). Collimated light (a directional or
//    sun source) meets a diffractive face; at each of its wavelengths each propagating order of
//    the face's grating leaves as a new collimated beam: its direction from the vector grating
//    equation (k_t' = k_t + m K, optics/GratingOptics), its power from the order's scalar
//    efficiency (times the coating's Fresnel reflectance for a reflective face). Those beams are
//    the engine's own sources (OpticalSource), traced through the rest of the scene by the engine's
//    tracer (traceBeyondFace). Valid for many periods across the beam and periods ≳ 2λ (scalar
//    efficiencies); no coherence between rays is assumed or kept. The beam's cross-section is kept:
//    the anamorphic factor cos θ_m / cos θ_i of each order is reported, not applied. Light that is
//    not collimated (a point, an LED) needs the tracer to start from given rays at the face, which
//    the engine does not offer yet: refused, with the reason.
// 2. A coherent beam on a diffractive element (a complex field). A Gaussian laser beam is carried
//    through paraxial optics before the element (free space and thin lenses, the ABCD law of the q
//    parameter, Siegman ch. 20), so that it arrives as a Gaussian of known width and curvature; it
//    is multiplied by the element's sampled transmission (optics/DiffractiveStructure) and
//    propagated by the wave engine to an observation plane (its recommended method, with its
//    checks), through ideal thin lenses on the way if any (their paraxial phase and aperture). The result is returned as a field, and on request as rays drawn from the field's
//    local spatial frequencies (the local plane-wave decomposition: direction ∝ ∇ arg U, power |U|²
//    dA), which holds where the field varies slowly over a wavelength-scale neighbourhood and not
//    across speckle or a phase singularity (such samples are left out and counted).
#include "foundation/Result.h"
#include "foundation/Types.h"
#include "optics/DiffractiveStructure.h"
#include "optics/GratingOptics.h"
#include "optics/OpticalScene.h"
#include "optics/OpticalSource.h"
#include "optics/Tracer.h"
#include "optics/WaveField.h"
#include "optics/WavePropagation.h"

#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace resonant::optics {

// A diffractive layer on a flat face of an assembly.
struct DiffractiveFace {
    Vec3 position = Vec3::Zero();
    Vec3 normal = Vec3::UnitZ();   // the face's normal (either side may be lit)
    Vec3 axis = Vec3::UnitX();     // the grating vector's direction in the face (made perpendicular to the normal)
    LinearGrating grating;         // period, profile, depth, duty, levels, transmission or reflection
    std::string material = "pmma"; // transmission: the relief's material; reflection: the coating (engine catalogue)
    double environmentIndex = 1.0;
    int maxOrder = 3;
};

struct DiffractedBeam {
    int order = 0;
    double wavelength = 0.0;   // [m]
    double efficiency = 0.0;   // the order's scalar efficiency (before the coating)
    double power = 0.0;        // [W]
    Vec3 direction = Vec3::UnitZ();
    double anamorphic = 1.0;   // cos θ_m / cos θ_i: the beam's width in the plane of diffraction over the incident's
};

struct HybridLedger {
    double incident = 0.0;     // [W]
    double diffracted = 0.0;   // into propagating orders (the new sources)
    double evanescent = 0.0;   // the scalar theory's share in orders that cannot propagate, and beyond the orders considered
    double absorbed = 0.0;     // by a reflective face's coating
};

struct RayCoupling {
    std::vector<OpticalSource> sources;  // one per wavelength and propagating order: the engine's own sources
    std::vector<DiffractedBeam> beams;   // the same, described
    HybridLedger ledger;
    std::vector<std::string> statements; // what was transferred, the approximation, the validity
};

// Coupling 1. `wavelengths`: the spectrum's quantiles (a line spectrum: its lines). Refused for a
// source that is not directional or the sun, a beam that does not meet the face, or a grazing one.
Result<RayCoupling> diffractCollimatedSource(const OpticalSource& incident, const DiffractiveFace& face, std::size_t wavelengths = 16);
// The rest of the assembly (`downstream`: its elements and targets; its own sources are replaced
// by the coupling's) traced by the engine's tracer.
Result<TraceResult> traceBeyondFace(const OpticalScene& downstream, const RayCoupling& coupling);

// Coupling 2.
struct ParaxialStep {
    std::string kind = "space";  // "space" (free space of `length`) | "lens" (a thin lens of `focalLength`)
    double length = 0.0;         // [m]
    double focalLength = 0.0;    // [m]
    double diameter = 0.0;       // a lens's clear aperture after the element [m] (0: unlimited)
};
struct CoherentBeamInput {
    double power = 1e-3;         // [W]
    double wavelength = 633e-9;  // vacuum [m]
    double waist = 0.5e-3;       // w₀ [m], the beam starting at its waist
    std::vector<ParaxialStep> before;  // from the waist to the element, in order
    DiffractiveStructure element;      // its phases at its own design wavelength
    std::string material = "pmma";     // the relief's material (transmission), for its dispersion
    double environmentIndex = 1.0;
    std::size_t samples = 512;   // the element's grid: samples × samples of `pitch`
    double pitch = 4e-6;         // [m]
    // After the element: spaces and ideal thin lenses (the paraxial phase e^{−ik r²/2f} times the
    // lens's clear aperture), each space propagated by the wave engine; then `observation` further
    // (it may be 0 when `after` is not empty). A lens whose phase the grid cannot sample is refused.
    std::vector<ParaxialStep> after;
    double observation = 0.1;    // the observation plane's distance behind the element (or the last step) [m]
    bool rays = false;           // also return rays from the observed field
    std::size_t rayStride = 8;   // every stride-th sample in x and y
};
struct FieldRay {
    Vec3 origin = Vec3::Zero();     // in the observation plane (z = the element's distance + observation)
    Vec3 direction = Vec3::UnitZ(); // from the local spatial frequency
    double power = 0.0;             // |U|² dA over the stride's cell [W]
};
struct CoherentCoupling {
    double waistAtElement = 0.0;     // the Gaussian's 1/e² radius at the element [m]
    double curvatureAtElement = 0.0; // its wavefront's radius of curvature there [m] (0: flat)
    WaveField incident, transmitted, observed;
    PropagationResult propagation;   // the last propagation
    std::vector<std::string> methods; // every propagation's method, in order
    std::vector<FieldRay> rays;
    std::size_t raysLeftOut = 0;     // samples where the field varies too fast for a local plane wave
    double incidentPower = 0.0, transmittedPower = 0.0, observedPower = 0.0;  // [W]
    std::vector<std::string> statements;
};
Result<CoherentCoupling> coherentBeamThroughElement(const CoherentBeamInput& input, compute::ThreadPool* pool = nullptr);

// The q parameter after the steps, from a waist of w₀ at λ (in the medium): q = z + i z_R.
std::complex<double> gaussianQ(double waist, double wavelengthInMedium, const std::vector<ParaxialStep>& steps);

}  // namespace resonant::optics
