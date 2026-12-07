// LumaForge's diffractive designer (REQ-CHAT-20261206-023; RES-LUMA-026 steps 1 to 8,
// RES-LUMA-027, RES-LUMA-031 in part, RES-OFAB-004; ADR-000338): a diffractive design is a goal,
// a light source, the optical conditions and a structure of the shared engine
// (optics/DiffractiveStructure). This module
//   - recommends the structure a goal calls for, and says why (step 4);
//   - simulates it with the engine's wave optics (step 5): the orders of a periodic structure from
//     the Fourier coefficients of its sampled transmission, the focus of a lens-like one by
//     propagating its field, the far field of any other from its angular spectrum;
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

#include <nlohmann/json.hpp>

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

struct DiffractiveDesign {
    std::string goal = "grating";  // grating | focus | split | custom (available); the others arrive later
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

    nlohmann::json toJson() const;
};
// Fields not given keep `base`'s; a wrong type or value is refused, naming the field.
resonant::Result<DiffractiveDesign> diffractiveDesignFromJson(const nlohmann::json& j, const DiffractiveDesign& base = {});
resonant::Status validateDiffractiveDesign(const DiffractiveDesign& design);
// The material's index at the wavelength (transmission), from the engine's reference catalogue.
double diffractiveMaterialIndex(const DiffractiveDesign& design, double wavelength);

// 4. The structure the goal calls for (or the user's own) and why.
struct StructureRecommendation {
    resonant::optics::DiffractiveStructure structure;
    std::string title;                // "Blazed grating, 8 levels"
    std::string reason;               // why this structure, with its numbers
    double expectedEfficiency = 0.0;  // scalar theory's share of the light in the goal's orders
    std::vector<std::string> notes;   // validity and what to watch
    nlohmann::json toJson() const;
};
resonant::Result<StructureRecommendation> recommendStructure(const DiffractiveDesign& design);
// The design with its structure set to the recommendation (unless the structure is the user's own).
resonant::Result<DiffractiveDesign> withRecommendedStructure(const DiffractiveDesign& design);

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
    double seconds = 0.0;
    nlohmann::json toJson(bool withValues = false) const;
};
// preview: a coarser grid (a quarter of the samples) for interactive use; the full result follows.
resonant::Result<DiffractiveSimulation> simulateDiffractive(const DiffractiveDesign& design, bool preview = false,
                                                            resonant::compute::ThreadPool* pool = nullptr);

// 8. The relief: heights for the design phase at the design wavelength on the simulation's grid
// (a tile of a periodic structure: whole periods; otherwise the whole aperture), with its levels
// when it has at most 64 distinct heights.
resonant::Result<resonant::fabrication::MicroRelief> diffractiveRelief(const DiffractiveDesign& design, bool preview = false);
// The relief as a picture (heights in nm).
DemoView reliefView(const resonant::fabrication::MicroRelief& relief, const std::string& id, const std::string& title);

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
    nlohmann::json toJson(bool withValues = false) const;
};
resonant::Result<FabricationAssessment> assessFabrication(const DiffractiveDesign& design,
                                                          const resonant::fabrication::ProcessProfile& process,
                                                          const std::vector<resonant::fabrication::ProcessProfile>& library,
                                                          bool preview = false, resonant::compute::ThreadPool* pool = nullptr);
// The same against several processes, in their order: the ideal relief is simulated once, and an
// as-made relief equal to one already simulated is not simulated again.
resonant::Result<std::vector<FabricationAssessment>> assessFabrications(
    const DiffractiveDesign& design, const std::vector<resonant::fabrication::ProcessProfile>& processes,
    const std::vector<resonant::fabrication::ProcessProfile>& library, bool preview = false,
    resonant::compute::ThreadPool* pool = nullptr);

}  // namespace lumaforge
