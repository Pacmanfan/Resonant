// Programmable structures in the visualization engine (REQ-CHAT-20261128-140, RES-PGM-038, -039):
// the configurations, their connectivity, the modelled transitions and the computed responses
// as datasets of the Milestone 28 data model, grouped by domain - no separate rendering
// architecture, and nothing shown that was not computed.
//
//   geometry      the components' occupied shapes at their poses in a state (a triangle mesh,
//                 one region per component; the stowed ones flagged)
//   connectivity  the joints and connections as lines between their attachment points, each
//                 with its engagement in the state (categories)
//   transition    the motion of every component through a simulated transition: the start
//                 geometry with a displacement field per sampled instant of the modelled
//                 trajectory (a series on simulated time) - never an interpolation between the
//                 end states; an idealized change has no transition dataset
//   wave          the pressure amplitude along every channel's axis of a configuration's
//                 waveguide at one frequency (harmonic, peak, e^{+j omega t})
//   mechanical    the frame model of a configuration under a load case: node displacements
//                 (vectors) and member stresses (cells)
//   actuation     every drive's position, force and power through a transition (series)
//   energy        the transition's cumulative actuator work and electrical input (series)
#pragma once

#include "coupling/ProgrammableMechanics.h"
#include "coupling/ProgrammableTransitions.h"
#include "coupling/ProgrammableWaves.h"
#include "visualization/FieldDataset.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

Result<visualization::FieldDataset> configurationGeometry(const programmable::Structure& structure,
                                                          const programmable::ConfigurationState& state, const std::string& label);
Result<visualization::FieldDataset> connectivityDataset(const programmable::Structure& structure,
                                                        const programmable::ConfigurationState& state, const std::string& label);
Result<visualization::FieldDataset> transitionMotion(const programmable::Structure& structure, const TransitionResult& transition,
                                                     int frames = 40);
Result<visualization::FieldDataset> waveField(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                                              const WaveSettings& settings, double frequencyHz, int samplesPerChannel = 32);
Result<std::vector<visualization::FieldDataset>> structuralDatasets(const programmable::Structure& structure,
                                                                    const programmable::ConfigurationState& state,
                                                                    const MaterialLibrary& materials, const LoadCase& load,
                                                                    const FrameSettings& frame = {});
std::vector<visualization::FieldDataset> transitionSeries(const TransitionResult& transition);

struct ProgrammableSceneItem {
    std::string domain;        // geometry, connectivity, transition, wave, mechanical, actuation, energy
    std::string id, title;
    std::string presentation;  // "surface", "lines", "deformed geometry", "line plot along the channels", "plot"
    visualization::FieldDataset dataset;
};

struct ProgrammableSceneOptions {
    std::vector<std::string> configurations;      // the configurations shown (empty: all)
    std::optional<std::pair<std::string, std::string>> transition;  // from, to: simulated and played back
    std::optional<WaveSettings> wave;
    double frequencyHz = 0.0;                     // the wave field's frequency
    const MaterialLibrary* materials = nullptr;   // the structural datasets need the library
    std::optional<LoadCase> load;
    FrameSettings frame;
};

struct ProgrammableScene {
    std::vector<ProgrammableSceneItem> items;
    std::vector<std::string> notes;
    const ProgrammableSceneItem* find(const std::string& id) const;
    nlohmann::json toJson(bool values = false) const;  // the catalogue (and, with values, the datasets)
};

Result<ProgrammableScene> programmableScene(const programmable::Structure& structure, const ProgrammableSceneOptions& options);

}  // namespace resonant::coupling
