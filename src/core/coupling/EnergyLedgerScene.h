#pragma once

// The energy ledger in space (REQ-CHAT-20261128-052, RES-ACC-017, ADR-000301, Demonstration M).
//
// energyScene: a layered-slab physical system with a plane-wave electromagnetic domain
// (em.layered.transfer-matrix) and its coupled result, as datasets on the vertical plane through
// the slab (x across the width of the scene object the first region stands for, z through the
// depth, the half-spaces on both sides):
//   energy/em-density          the time-averaged electromagnetic energy density
//                              w = (eps0 eps' |E|^2 + mu0 mu' |H|^2) / 4 (J/m^3), from the exact layered solution
//   energy/converted-density   the power the wave loses to the material per volume,
//                              p = (omega eps0 eps'' + sigma) |E|^2 / 2 (W/m^3): the heat source
//   energy/temperature         the coupled run's temperature (K), inside the slab only
//   energy/poynting            the time-averaged Poynting vector (0, 0, S_z) (W/m^2)
//   energy/heat-flux           the conducted heat flux (0, 0, -k dT/dz) (W/m^2) of the coupled run's
//                              cell temperatures, inside the slab only
//   energy/velocity            the energy's transport velocity S / w (m/s)
// tracers moving along the Poynting vector at that velocity (a tracer population, one loop the
// slowest crossing), the powers, and the local checks of each junction that space resolves
// (RES-ACC-012: local, reported apart from the global ledger):
//   wave -> material   the Poynting vector's drop across the slab against the volume integral of p
//   wave -> heat       the volume integral of p against the coupled run's heat source
//   heat -> outside    at the steady state, the heat source against the convection at the faces
// Nothing is balanced away: each check states its difference, its tolerance and its status.
//
// accountingJunctions: every junction of an accounting result (RES-ACC-006, -017) - each internal
// transfer with what its source gave and its destination received, and for a coupled physical
// system each participant's own balance - read from the result itself, nothing recomputed.

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <nlohmann/json.hpp>

#include <map>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
class Project;
}  // namespace resonant

namespace resonant::coupling {

struct EnergySceneOptions {
    int lateralSamples = 21;              // across the slab's width
    double samplesPerWavelength = 40.0;   // along the depth, in the slab's own wavelength (at least 8 per region)
    double before = -1.0, after = -1.0;   // m of the half-spaces shown; negative: half and a quarter of the free-space wavelength
    int tracerLines = 9, tracersPerLine = 6, tracerFrames = 120;
    double tolerance = 1e-6;              // relative, for the local checks
};

struct EnergyScene {
    std::string system;
    std::vector<visualization::FieldDataset> fields;
    visualization::ParticleDataset tracers;
    double loopSeconds = 0.0;  // the tracers' loop: the slowest crossing at the energy velocity (s)
    nlohmann::json powers = nlohmann::json::object();  // W: incident, reflected, transmitted, converted, heat source, convected
    nlohmann::json checks = nlohmann::json::array();
    nlohmann::json placement = nlohmann::json::object();  // where the plane is (world): origin, width, faces
    nlohmann::json features = nlohmann::json::object();   // the standing wave's contrast, the heat flux towards each face, the fastest energy
    std::map<std::string, double> glyphScales;            // m per unit for each vector dataset's arrows (the largest one row long)
    std::vector<std::string> notes;
    bool closed() const;                   // every check within its tolerance
    nlohmann::json toJson() const;         // everything but the values
};

Result<EnergyScene> energyScene(const Project& project, const std::string& systemId, const EnergySceneOptions& options = {},
                                JobContext* context = nullptr);

nlohmann::json accountingJunctions(const nlohmann::json& result);

}  // namespace resonant::coupling
