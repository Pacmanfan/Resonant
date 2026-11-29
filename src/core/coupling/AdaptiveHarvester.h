#pragma once

// REH-1A, the adaptive resonant energy harvester (REQ-CHAT-20261128-129, RES-ADS-023..025,
// ADR-000244): the piezoelectric cantilever harvester of mechanics/PiezoelectricBeam.h in
// the time domain (AdaptivePlant.h), in five operating modes that are compared under one
// environment and one energy boundary.
//
//   fixed              the cantilever with its matched load; nothing changes
//   passive-nonlinear  the same with a cubic stiffness (a hardening resonance); no control
//   active             a tuning spring, a sensor, a tracker and an actuator retune it
//   multi-resonator    N narrower cantilevers of the same total material at staggered
//                      frequencies; no control
//   adaptive-multi     the same array with every resonator tunable and a supervisor that
//                      retunes the one that can reach the excitation
//
// "REH-1" is the harvester of Prompt 33 (REQ-CHAT-20261128-114), which is not part of the
// application. REH-1A's baseline is therefore the existing cantilever model with the
// parameters of referenceCantilever(): a steel strip with a PZT-5A layer and a tip mass.
// The acoustic field of the prompt's pathway is not modelled here: the base acceleration it
// would cause is the given environment.

#include "coupling/AdaptiveLoop.h"

namespace resonant::coupling {

struct ReferenceHarvester {
    ResonatorUnit unit;          // the lumped harvester with its matched load at the short-circuit frequency
    double shortCircuitHz = 0.0, openCircuitHz = 0.0, couplingSquared = 0.0, dampingRatio = 0.0;
    std::string description;     // the layers and sizes it was derived from
};
// Steel 0.5 mm under PZT-5A 0.2 mm (d31 = -171 pC/N, relative permittivity 1700), 40 mm x
// 10 mm, a 2 g tip mass, damping ratio 0.01: the cantilever of the harvester tests.
Result<ReferenceHarvester> referenceCantilever();

struct HarvesterModes {
    ResonatorUnit base;                 // the single harvester (untuned, linear)
    double cubic = 0.0;                 // passive-nonlinear: N/m^3
    double tuningFraction = 0.25;       // active modes: the tuning spring's range as a fraction of the (unit's) stiffness
    int arrayCount = 3;                 // multi-resonator modes
    double arrayLowHz = 0.0, arrayHighHz = 0.0;  // the array's resonances are spread evenly over this band
    double arrayCoupling = 0.0;         // N/m between neighbours (0: resonators on a common base, not coupled to each other)
    TuningLoop loop;                    // for the active modes (its actuator range is set from the tuning fraction)
};
// The plant and loop of one mode. The array's resonators each have 1/N of the single
// harvester's mass, stiffness, damping, coupling and capacitance and N times its load (N
// beams of 1/N the width): the same total material.
struct ModeCase {
    std::string mode, description, adaptation;  // adaptation: none, passive, active, computational+active
    AdaptivePlant plant;
    TuningLoop loop;
    bool mechanicallyCoupled = false;
};
Result<ModeCase> harvesterMode(const HarvesterModes& modes, const std::string& mode);
const std::vector<std::string>& harvesterModeNames();

}  // namespace resonant::coupling
