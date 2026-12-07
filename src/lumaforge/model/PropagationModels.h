// How light is propagated, as an extension point (REQ-CHAT-20261206-019, RES-LUMA-022): the
// prompt's Phase 7 asks for extension points for future wave optics.
//
// Every simulation in this version is geometric optics: rays traced by the shared optical engine
// (refraction, reflection, absorption, dispersion; no diffraction or interference). A
// PropagationModel names a way of propagating light from the optic to the projection surface and
// says whether this build can run it. The registry lists the geometric model (available) and the
// wave models a later version may add (declared, unavailable, with the reason), so the API, the
// capability matrix and the GUI can show the choice honestly and a wave model can be added as a
// new entry, implemented in the shared engine (src/core/optics), without changing its callers.
//
// diffractionEstimate() states, from the project's numbers, when the geometric picture is a fair
// account of the light and when diffraction would visibly blur it: the diffraction blur of a
// feature of the picture is about lambda * L / a for a feature formed by a part of the optic of
// size a at distance L. It is an estimate of scale, labelled as one; nothing is simulated by it.
#pragma once

#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct PropagationModel {
    std::string id, name;
    bool available = false;
    std::string description;
    std::string unavailableReason;  // empty when available
};

const std::vector<PropagationModel>& propagationModels();
const PropagationModel* findPropagationModel(const std::string& id);
nlohmann::json propagationModelsJson();

struct DiffractionEstimate {
    double wavelength = 0;    // m: the light's mean
    double distance = 0;      // m: optic to projection surface
    double feature = 0;       // m: the finest feature of the target (a target cell)
    double patch = 0;         // m: the part of the optic that forms one feature (the optic over the target's cells)
    double blur = 0;          // m: lambda * L / patch, the diffraction blur of one feature
    double ratio = 0;         // blur / feature
    double coherence = 0;     // m: the transverse coherence width at the optic (lambda / angular size); 0: coherent laser
    std::string regime;       // geometric | marginal | wave
    std::string summary;      // plain words
    nlohmann::json toJson() const;
};
DiffractionEstimate diffractionEstimate(const LumaProject& project);

}  // namespace lumaforge
