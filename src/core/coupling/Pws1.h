// PWS-1, the Programmable Acoustic Wave Structure (REQ-CHAT-20261128-141, RES-PGM-041..043): the
// reference application of programmable structures and its reproducible reconfiguration study.
//
// The design (illustrative dimensions, stated): a square 40 mm waveguide of aluminium on a
// frame on rubber mounts - an inlet, a junction, a through branch with a sliding steel gate and
// three side Helmholtz resonators under solenoid covers, and a side branch with a sliding steel
// gate. The gates are driven by linear actuators along guides with friction; the covers are
// bistable solenoids. Three configurations, as engineering objectives (the study computes what
// each one does):
//   A "direct"    the through gate open, the side gate closed, the resonators sealed
//   B "attenuate" as A with the resonators' covers open
//   C "redirect"  the through gate closed, the side gate open, the resonators sealed
//
// The study computes, for each configuration: geometry, connectivity, materials, boundary
// conditions (the ports and the closed ends), the resonators' lumped resonance and the cell's
// stop band, the transmission to each port, the reflection and the absorption over the band and
// at the resonance, the energy distribution of an operating interval, the structural response of
// the closed gate's plate to the acoustic pressure across it (deflection, stress, its first
// bending frequency, from the frame model), the configuration's holding cost and its limitations
// with the fidelity of every model; and for the transitions A -> B -> C -> A: whether they are
// reachable, their duration, actuator work, electrical and switching energy, the mounted frame's
// transient and the wave-field change. A manifest records every input and content key, so the
// study is reproducible.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

namespace resonant {
class MaterialLibrary;
class Project;
}

namespace resonant::coupling {

inline constexpr const char* kPws1Id = "pws-1";

// The PWS-1 structure (materials named by the example library's ids: mat-aluminum, mat-steel).
programmable::Structure pws1Structure();

struct Pws1Settings {
    double sourceAmplitude = 20.0;         // Pa, peak, of the incident wave (about 117 dB SPL rms)
    double bandLowHz = 400.0, bandHighHz = 1200.0;
    int frequencies = 81;
    double operatingSeconds = 60.0;        // the operating interval of the energy distribution
};

// The reproducible reconfiguration study of PWS-1 (refused when a configuration of the
// structure is missing or a step fails). The materials come from the library.
Result<nlohmann::json> pws1Study(const programmable::Structure& structure, const MaterialLibrary& materials, const Pws1Settings& settings = {});

// A project holding PWS-1 in configuration A, its scene objects and the example materials.
std::unique_ptr<Project> pws1Project();

}  // namespace resonant::coupling
