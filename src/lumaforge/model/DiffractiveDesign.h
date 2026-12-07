// LumaForge's diffractive designer (REQ-CHAT-20261206-023; RES-LUMA-026 steps 1 to 8,
// RES-LUMA-027, RES-LUMA-031 in part, RES-OFAB-004; ADR-000338; the vortex and the beam shaper
// REQ-CHAT-20261206-024, RES-LUMA-034, RES-WOPT-009, RES-WOPT-011; the picture and the hologram
// REQ-CHAT-20261206-025, RES-LUMA-038, RES-WOPT-010; two pictures under two conditions and colour
// from structure REQ-CHAT-20261206-026, RES-WOPT-011, RES-WOPT-013): a diffractive design is a goal,
// a light source, the optical conditions and a structure of the shared engine
// (optics/DiffractiveStructure). This module
//   - recommends the structure a goal calls for, and says why (step 4);
//   - simulates it with the engine's wave optics (step 5): the orders of a periodic structure from
//     the Fourier coefficients of its sampled transmission, the focus of a lens-like one by
//     propagating its field, a vortex in a lens's focal plane (its winding, dark core and ring
//     against the Hankel transform), the far field of any other from its angular spectrum;
//   - for a beam shaper, computes the phase by inverse design (optics/WaveDesign) and judges it
//     by an independent forward propagation, never by the optimizer's own estimate;
//   - for a picture (image) or a computer-generated hologram, designs the hologram with the
//     engine's CGH subsystem (optics/Hologram: Gerchberg-Saxton and the others; phase, complex or
//     amplitude) and reconstructs it by an independent propagation, with its sensitivity to the
//     wavelength, the observation distance and the relief's depth;
//   - turns it into a relief (fabrication/MicroRelief) at the design wavelength (step 8);
//   - assesses that relief against a process (fabrication/ProcessFeasibility, step 7), the optical
//     side computed: the relief as the process would make it is simulated with the same model and
//     its figure of merit compared with the ideal relief's (never a rule of thumb).
// Every number shown comes from these calculations; each result states its model, its validity
// and its limitations.
#pragma once

#include "DemoStudio.h"
#include "fabrication/MicroRelief.h"
#include "fabrication/ProcessFeasibility.h"
#include "foundation/Result.h"
#include "optics/DiffractiveStructure.h"

#include "optics/Hologram.h"
#include "optics/WaveDesign.h"
#include "optics/WaveField.h"
#include "optics/WavePropagation.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace resonant::compute {
class ThreadPool;
}

namespace lumaforge {

// The first step's goals. The ones of later phases are listed with the phase that delivers them.
struct DiffractiveGoal {
    std::string id, label, explanation;
    int phase = 2;
    bool available = false;
};
const std::vector<DiffractiveGoal>& diffractiveGoals();
const DiffractiveGoal* findDiffractiveGoal(const std::string& id);

// image and hologram: the picture to reconstruct and how the hologram makes it. The picture's
// rectangle and centre are shares of the reconstruction window's side (hologramWindow), so that
// they follow the window when the light, the lens or the cells change; the picture is drawn into
// the rectangle keeping its shape.
struct DiffractiveHologram {
    nlohmann::json picture = {{"kind", "builtin"}, {"name", "portrait"}};  // HologramPictures.h
    double width = 0.45, height = 0.45;
    double centreX = 0.0, centreY = 0.0;
    std::string encoding = "phase";     // phase | complex | amplitude (the image goal: phase)
    std::string plane = "lens";         // lens: a lens's focal plane (a Fourier hologram) | fresnel: at `distance`, no lens
    double distance = 1.0;              // fresnel: the reconstruction plane's distance from the element [m]
    std::string initial = "quadratic";  // the phase's start: quadratic (smooth) | random (diffuse)
    int seed = 1;                       // the random start, or a complex hologram's random phase
};

// two-images (REQ-CHAT-20261206-026, RES-WOPT-011, prompt §15 and Demo G): one phase element that
// shows one picture under one condition and another under a second (ConditionDesign.h). The first
// picture, its size and place, the plane, the start and the seed are the hologram's; the second
// picture takes the same size and place. The conditions differ by
//   angle       the light's angle: lit at −angle/2, then at +angle/2, in the x-z plane;
//   wavelength  the light's colour: the design's wavelength, then `wavelength` (a relief several
//               waves deep tells them apart);
//   distance    the plane: the hologram's Fresnel distance, then `distance`.
struct DiffractiveTwoImages {
    std::string condition = "angle";  // angle | wavelength | distance
    nlohmann::json picture = {{"kind", "builtin"}, {"name", "star"}};
    double angle = 0.0209439510239320;  // the angle between the two illuminations [rad] (1.2°)
    double wavelength = 532e-9;         // the second condition's vacuum wavelength [m]
    double distance = 2.0;              // the second condition's plane [m]
    double depth = 0.0;                 // the relief's phase depth in waves at the design wavelength (0: 1, or 4 for two wavelengths)
};

// structural-colour (REQ-CHAT-20261206-026, RES-WOPT-013, Demo I): the colour of a patch of grating
// (or of a free-standing thin film) under broadband light, seen from given angles (ColourDesign.h).
// The light is on the −x side at `lightAngle`; the viewer at `viewAngle`, on the +x side when
// positive. Reflection or transmission is the design's mode; a transmissive grating's material is
// the design's material.
struct DiffractiveColour {
    std::string kind = "grating";             // grating | thin-film
    double period = 1.2e-6;                   // grating [m]
    double orientation = 0.0;                 // the grating vector's direction on the surface [rad]
    std::string profile = "sinusoidal";       // sinusoidal | binary | blazed
    double depth = 120e-9;                    // the grating's relief depth, or the film's thickness [m]
    std::string coating = "aluminium";        // a reflective grating's coating; a thin film's material
    std::string illuminant = "sunlight";      // sunlight | white-led | halogen-lamp | laser-532
    double lightAngle = 0.5235987755982988;   // [rad] (30°)
    double viewAngle = 0.0;                   // [rad]
    double sourceSize = 0.0872664625997165;   // the source's angular radius [rad] (5°)
};

struct DiffractiveDesign {
    std::string goal = "grating";  // grating | focus | split | custom | vortex | beam-shape | image | hologram | two-images | structural-colour
    // 2. The light source.
    double wavelength = 633e-9;    // vacuum [m]
    std::string beam = "plane";    // plane | gaussian
    double beamWaist = 0.4e-3;     // gaussian: the 1/e² irradiance radius [m]
    double incidence = 0.0;        // [rad], in the x-z plane
    // 3. The optical conditions.
    std::string mode = "transmission";  // transmission | reflection
    std::string material = "pmma";      // transmission: a reference material of the engine
    double environmentIndex = 1.0;
    double aperture = 1e-3;             // the element's side (or diameter) [m]
    // The goal's numbers.
    double deflection = 0.1745329251994330;  // grating: the first order's angle [rad] (10°)
    double focalLength = 0.05;               // focus [m]
    int beams = 2;                           // split: 2 or 3 equal beams
    double separation = 0.0872664625997165;  // split: the angle between neighbouring beams [rad] (5°)
    // 4. The structure: L levels (0: continuous), and the user's own structure when `custom`.
    int levels = 8;
    bool customStructure = false;
    resonant::optics::DiffractiveStructure structure;
    // 6. The fabrication process (a profile id of the library; empty: none chosen yet).
    std::string process;
    // vortex: a spiral phase plate of topological charge `charge` (the phase winds `charge` times
    // around the axis; negative: the other way), seen in the focal plane of a lens of focalLength.
    int charge = 2;
    // beam-shape: the profile to make in the focal plane of a lens of focalLength (its sizes in that
    // plane), computed by `algorithm` on samples × samples cells over the aperture. designKey: the
    // problem the structure's phase map was designed for (beamShapeKey); another problem needs a new
    // design.
    resonant::optics::BeamShape shape;
    std::string algorithm = "auto";
    int samples = 128;
    // The iterations of each inverse-design algorithm (REQ-CHAT-20261206-029, the Advanced
    // Workspace's optimization controls): 0 keeps each design's own default; otherwise 5..2000 (a
    // preview takes at most 40).
    int iterations = 0;
    std::string designKey;
    // image and hologram (the algorithm, the cells, the levels and designKey as for a beam shaper;
    // the image goal is a phase-only Fourier hologram).
    DiffractiveHologram hologram;
    // two-images and structural-colour (REQ-CHAT-20261206-026).
    DiffractiveTwoImages twoImages;
    DiffractiveColour colour;

    nlohmann::json toJson() const;
};
// Fields not given keep `base`'s; a wrong type or value is refused, naming the field.
resonant::Result<DiffractiveDesign> diffractiveDesignFromJson(const nlohmann::json& j, const DiffractiveDesign& base = {});
resonant::Status validateDiffractiveDesign(const DiffractiveDesign& design);
// The material's index at the wavelength (transmission), from the engine's reference catalogue.
double diffractiveMaterialIndex(const DiffractiveDesign& design, double wavelength);

// beam-shape: the fingerprint of the problem a phase is designed for (the light, the element, the
// lens, the shape, the levels, the cells and the algorithm), and whether the design's structure is
// the phase map designed for its present problem.
std::string beamShapeKey(const DiffractiveDesign& design);
bool beamShapeDesigned(const DiffractiveDesign& design);
// The side of the lens's focal plane a beam shaper's output is computed on: samples · λf/D, λ in
// the surrounding medium [m]; a shape of the kind sized to it (a ring of radius 0.22 of it and
// width 0.04, a top hat of radius 0.2, a 0.4 × 0.25 rectangle, a line 0.6 long, spots 0.2 apart;
// two significant figures), at the design's own centre and spot count.
double beamShapeWindow(const DiffractiveDesign& design);
resonant::optics::BeamShape fittedBeamShape(const DiffractiveDesign& design, const std::string& kind);
// The beam shaper's problem for the engine's inverse design: the incident light on cells × cells
// cells over the aperture, the lens's focal plane, the shape as the target.
resonant::Result<resonant::optics::WaveDesignProblem> beamShapeProblem(const DiffractiveDesign& design, std::size_t cells);
// The inverse design of a beam shaper: the problem, the result with its independent validations,
// and the design with the phase map as its structure (designKey set; on a preview's coarser cells
// it stays empty: a preview's phase is never kept).
struct BeamShapeDesign {
    resonant::optics::WaveDesignProblem problem;
    resonant::optics::WaveDesignResult result;
    DiffractiveDesign design;
};
resonant::Result<BeamShapeDesign> designBeamShaper(const DiffractiveDesign& design, bool preview = false,
                                                   resonant::compute::ThreadPool* pool = nullptr,
                                                   const resonant::optics::WaveDesignProgress* progress = nullptr);

// image and hologram (REQ-CHAT-20261206-025).
bool isHologramGoal(const std::string& goal);
// A new hologram project's design: the built-in portrait projected by a phase hologram of 128 ×
// 128 cells (8 levels, Gerchberg-Saxton) over 6 mm, lit at 633 nm, in the focal plane of a 200 mm
// lens; its phase is computed when it is calculated.
DiffractiveDesign defaultHologramDesign();
// The side of the reconstruction window: samples · λf/D in the lens's focal plane, samples · λz/D
// at the Fresnel distance (λ in the surrounding medium) [m].
double hologramWindow(const DiffractiveDesign& design);
// A Fresnel hologram's nearest picture distance [m]: the cells must carry the light's spatial
// frequencies from the lit element's edge to the picture's far side (optics/WaveDesign's bound,
// from the picture's rectangle): 2 dx ξ / (λ (1 − 2s)), and at least N dx²/λ. Infinite when the
// picture reaches the window's edge.
double hologramNearestDistance(const DiffractiveDesign& design);
// The fingerprint of a hologram's problem (as beamShapeKey) and whether the design's structure is
// the hologram designed for it.
std::string hologramKey(const DiffractiveDesign& design);
bool hologramDesigned(const DiffractiveDesign& design);
// The engine's hologram problem: the incident light on cells × cells cells over the aperture, the
// reconstruction plane, the picture placed on it as the target.
resonant::Result<resonant::optics::WaveDesignProblem> hologramProblem(const DiffractiveDesign& design, std::size_t cells);
resonant::optics::HologramSettings hologramSettings(const DiffractiveDesign& design, bool preview = false);
// The phase a relief designed at the design's wavelength gives at another (its material's
// dispersion in transmission, λ_d/λ in reflection), over its design phase.
double hologramPhaseScale(const DiffractiveDesign& design, double wavelength);
// The hologram designed: the problem, the engine's result with its independent reconstruction, and
// the design with the hologram as its structure (a phase map, with amplitudes for a complex or an
// amplitude hologram; designKey set unless a preview).
struct HologramElementDesign {
    resonant::optics::WaveDesignProblem problem;
    resonant::optics::HologramResult result;
    DiffractiveDesign design;
};
resonant::Result<HologramElementDesign> designHologramElement(const DiffractiveDesign& design, bool preview = false,
                                                              resonant::compute::ThreadPool* pool = nullptr,
                                                              const resonant::optics::WaveDesignProgress* progress = nullptr);

// Values on an N × N output plane of the given pitch (a beam shaper's or a hologram's) as a view,
// relative to `top` ("intensity", or "difference" about 0).
DemoView outputPlaneView(const std::string& id, const std::string& title, const std::string& kind, const std::string& method,
                         const std::vector<double>& values, std::size_t n, double pitch, double top, const std::string& normalization);

// 4. The structure the goal calls for (or the user's own) and why.
struct StructureRecommendation {
    resonant::optics::DiffractiveStructure structure;
    std::string title;                // "Blazed grating, 8 levels"
    std::string reason;               // why this structure, with its numbers
    double expectedEfficiency = 0.0;  // scalar theory's share of the light in the goal's orders
    std::vector<std::string> notes;   // validity and what to watch
    bool pending = false;             // beam-shape, image, hologram: the structure is computed when the design is calculated
    nlohmann::json toJson() const;
};
resonant::Result<StructureRecommendation> recommendStructure(const DiffractiveDesign& design);
// The design with its structure set to the recommendation (unless the structure is the user's own).
// A beam shaper whose phase map is not the one designed for its problem is designed here.
resonant::Result<DiffractiveDesign> withRecommendedStructure(const DiffractiveDesign& design,
                                                             resonant::compute::ThreadPool* pool = nullptr);

// 5. Calculate and simulate.
struct DiffractiveOrder {
    int mx = 0, my = 0;
    bool propagating = true;
    double angleX = 0.0, angleY = 0.0;  // [rad] in the exit medium
    double efficiency = 0.0;            // the fraction of the incident power, computed
    double reference = -1.0;            // scalar theory's closed form (< 0: none for this structure)
};

struct DiffractiveSimulation {
    std::string goal, layout;            // layout: "periodic" (orders) | "aperture" (propagated)
    bool preview = false;
    std::size_t nx = 0, ny = 0;
    double pitch = 0.0;                  // [m]
    std::vector<DiffractiveOrder> orders;
    double figure = 0.0;                 // the goal's figure of merit (see figureName)
    double figureReference = -1.0;       // its scalar-theory reference (< 0: none)
    std::string figureName;              // "first-order efficiency", "share in the two beams", ...
    double uniformity = -1.0;            // split: the weakest target beam over the strongest
    double focalLength = 0.0, spotRadius = 0.0, airyRadius = 0.0;  // focus [m]
    double transmittance = 1.0;          // the transmitted share of the incident power
    std::vector<DemoView> views;
    std::vector<std::string> statements;  // the models used and their validity
    std::vector<std::string> limitations;
    std::string summary;
    nlohmann::json metrics = nlohmann::json::object();  // vortex, beam-shape, image, hologram: the computed numbers
    std::vector<std::string> results;                   // those numbers in words
    std::optional<DiffractiveDesign> designed;          // beam-shape, image, hologram (not a preview): the design with its phase map
    double seconds = 0.0;
    nlohmann::json toJson(bool withValues = false) const;
};
// preview: a coarser grid (a quarter of the samples) for interactive use; the full result follows.
// A beam shaper is designed first (with `progress`), then validated independently.
resonant::Result<DiffractiveSimulation> simulateDiffractive(const DiffractiveDesign& design, bool preview = false,
                                                            resonant::compute::ThreadPool* pool = nullptr,
                                                            const resonant::optics::WaveDesignProgress* progress = nullptr);

// 8. The relief: heights for the design phase at the design wavelength on the simulation's grid
// (a tile of a periodic structure: whole periods; otherwise the whole aperture), with its levels
// when it has at most 64 distinct heights.
resonant::Result<resonant::fabrication::MicroRelief> diffractiveRelief(const DiffractiveDesign& design, bool preview = false);
// The relief as a picture (heights in nm).
DemoView reliefView(const resonant::fabrication::MicroRelief& relief, const std::string& id, const std::string& title);

// The element itself (REQ-CHAT-20261206-029, the Advanced Workspace): the light arriving on the
// simulation's grid, the element's complex transmission and the light leaving it, sampled as the
// designer's simulation samples them (a tile of whole periods for a periodic structure; the
// aperture otherwise; a designed phase map's flat cells). A beam shaper's, a hologram's and a
// two-image element's phase comes from their inverse design: they are refused until designed. A
// structural-colour design has no single element field (its colour is computed over the
// spectrum) and is refused.
struct DiffractiveElement {
    DiffractiveDesign design;                  // with its structure (the recommended one, or the designed phase map)
    std::string layout;                        // "periodic" | "aperture"
    resonant::optics::WaveField incident;      // the light arriving
    resonant::optics::WaveField transmission;  // t(x, y) at the design's wavelength
    resonant::optics::WaveField field;         // the light leaving: incident × t
    double phaseScale = 1.0;                   // the relief's phase at this wavelength over its design phase
    bool mask = false;                         // an amplitude (or complex) modulator, not a relief
    std::vector<std::string> statements;
};
resonant::Result<DiffractiveElement> diffractiveElement(const DiffractiveDesign& design, bool preview = false,
                                                        resonant::compute::ThreadPool* pool = nullptr);
// The far field of a direction spectrum as a view over the propagating directions (sin θx, sin θy),
// relative to its brightest direction, logarithmic over four decades.
DemoView directionSpectrumView(const resonant::optics::DirectionSpectrum& spectrum, const std::string& title);


// How the part is made (REQ-CHAT-20261206-027): by default the relief as the process would make
// it (asMadeRelief); a replication chain (FabricationEngineering.h) makes a master and a copy of it
// instead. `needs` adds the material and the roughness to the assessment.
struct FabricationRoute {
    resonant::fabrication::AssessmentNeeds needs;
    std::function<resonant::fabrication::AsMade(const resonant::fabrication::MicroRelief& ideal,
                                                const resonant::fabrication::ProcessProfile& process)>
        make;                // empty: asMadeRelief
    std::string madeTitle;   // the made relief's view title ("" : "The relief as <process> would make it")
};

// 7. The feasibility: the relief inspected and assessed against the process, with the ideal and
// the as-made figure of merit computed by the same model.
struct FabricationAssessment {
    resonant::fabrication::ReliefInspection inspection;
    resonant::fabrication::ProcessAssessment assessment;
    std::string figureName;
    double ideal = 0.0, made = 0.0;    // the figure of merit of the ideal and the as-made relief
    std::vector<std::string> changes;  // what the process changes
    std::string tile;                  // how the inspected relief relates to the element
    DemoView idealRelief, madeRelief;
    // The feasibility overlay (REQ-CHAT-20261206-029, RES-LUMA-038): where the process changes the
    // relief, as made − as designed (nm; empty when the two lie on different grids).
    DemoView madeChange;
    nlohmann::json toJson(bool withValues = false) const;
};
// The relief back from its view (reliefView): heights in metres above the lowest, on the view's
// grid in its axes' unit (µm or mm); empty when the view is not a relief (REQ-CHAT-20261206-029:
// the Optical Playground draws its relief in 3D from the view it shows).
resonant::fabrication::MicroRelief reliefFromView(const DemoView& view);
// The as-made relief minus the designed one on their common grid, as a signed map in nm (kind
// "difference"); a view without values when the grids differ.
DemoView reliefChangeView(const resonant::fabrication::MicroRelief& ideal, const resonant::fabrication::MicroRelief& made);
resonant::Result<FabricationAssessment> assessFabrication(const DiffractiveDesign& design,
                                                          const resonant::fabrication::ProcessProfile& process,
                                                          const std::vector<resonant::fabrication::ProcessProfile>& library,
                                                          bool preview = false, resonant::compute::ThreadPool* pool = nullptr,
                                                          const FabricationRoute& route = {});
// The same against several processes, in their order: the ideal relief is simulated once, and an
// as-made relief equal to one already simulated is not simulated again.
resonant::Result<std::vector<FabricationAssessment>> assessFabrications(
    const DiffractiveDesign& design, const std::vector<resonant::fabrication::ProcessProfile>& processes,
    const std::vector<resonant::fabrication::ProcessProfile>& library, bool preview = false,
    resonant::compute::ThreadPool* pool = nullptr, const FabricationRoute& route = {});

}  // namespace lumaforge
