#pragma once

// The response of a stack loaded through its thickness, layers and interfaces
// in series (REQ-CHAT-20261128-099, RES-MECH-023): a uniform normal stress and a
// uniform shear stress carried from layer to layer through each interface.
//
// An interface is one of
//   perfect            no displacement jump (an explicit idealization)
//   finite stiffness   a spring layer: jumps sigma / k_n and tau / k_s
//   sliding            no shear traction: the stack carries no shear
//   frictional         Coulomb contact: no tension; shear up to mu p (p the
//                      contact pressure), sticking below it, slipping above
// with, optionally, a loss factor (interfacial damping: hysteretic, a complex
// stiffness k (1 + i eta)) and strengths (the quadratic traction criterion of
// damage initiation; no damage evolution).
//
// Results: the series stiffness with the interfaces as they are and with every
// interface taken as perfect (so that the difference is visible), the
// displacement jump, the stored energy and the energy dissipated per cycle at
// each interface and in each layer, the loss factor from the complex compliance
// (and its first-order form, the strain-energy method), contact states and
// failure indices. One-dimensional: stresses are uniform over the area; edge
// effects, bending and a non-uniform contact pressure need the
// three-dimensional solid (mechanics/LayeredSolid).

#include "foundation/Result.h"

#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace resonant::mechanics {

struct SeriesLayer {
    std::string id;
    double thickness = 0.0;     // m
    double normalModulus = 0.0; // Pa: Young's modulus (free sides) or the constrained modulus, as the caller states
    double shearModulus = 0.0;  // Pa
    double lossFactor = 0.0;
};

struct SeriesInterface {
    enum class Kind { Perfect, FiniteStiffness, Sliding, Frictional };
    std::string id;
    Kind kind = Kind::Perfect;
    double normalStiffness = std::numeric_limits<double>::infinity();  // N/m^3
    double shearStiffness = std::numeric_limits<double>::infinity();   // N/m^3 (frictional: the sticking stiffness)
    double friction = 0.0;                                             // frictional: Coulomb coefficient
    double lossFactor = 0.0;                                           // interfacial damping
    std::optional<double> normalStrength, shearStrength;               // Pa
    std::optional<double> adhesionEnergy;                              // J/m^2
};

struct SeriesLoad {
    double normalStress = 0.0;  // Pa, tension positive
    double shearStress = 0.0;   // Pa (amplitude)
};

struct InterfaceResponse {
    std::string id, state;      // bonded, open, sticking, slipping, sliding
    double normalJump = 0.0;    // m
    double shearJump = 0.0;     // m
    double storedEnergy = 0.0;  // J/m^2, at the stated stresses
    double dissipatedPerCycle = 0.0;  // J/m^2, the stresses as amplitudes of a fully reversed cycle
    double energyShare = 0.0;   // of the stack's stored energy
    std::optional<double> failureIndex;   // (max(sigma, 0) / N)^2 + (tau / S)^2
    std::optional<double> energyOverAdhesion;  // stored energy / adhesion energy
};

struct LayerResponse {
    std::string id;
    double storedEnergy = 0.0, dissipatedPerCycle = 0.0, energyShare = 0.0;
};

struct SeriesResponse {
    // N/m^3: stress per unit of relative displacement of the stack's faces. Zero when an
    // interface cannot carry the load (open in tension, sliding or slipping in shear).
    double normalStiffness = 0.0, shearStiffness = 0.0;
    double normalStiffnessPerfect = 0.0, shearStiffnessPerfect = 0.0;  // every interface perfect
    double normalLossFactor = 0.0, shearLossFactor = 0.0;              // Im / Re of the complex series stiffness
    double normalLossFactorEnergy = 0.0;                               // sum eta_j U_j / sum U_j (first order in eta)
    double storedEnergy = 0.0, dissipatedPerCycle = 0.0;               // J/m^2
    bool carriesNormal = true, carriesShear = true;
    std::vector<InterfaceResponse> interfaces;
    std::vector<LayerResponse> layers;
    std::vector<std::string> notes;
};

// `interfaces[i]` lies between `layers[i]` and `layers[i + 1]`.
Result<SeriesResponse> seriesResponse(const std::vector<SeriesLayer>& layers, const std::vector<SeriesInterface>& interfaces, const SeriesLoad& load);

// The energy dissipated per cycle (J/m^2) by a spring of stiffness k (N/m^3) in
// series with a Coulomb slider of strength tau_c (Pa) - a Jenkins element - under
// a cyclic relative displacement of amplitude X (m): 0 while k X <= tau_c (it
// sticks), else 4 tau_c (X - tau_c / k).
double jenkinsDissipation(double stiffness, double slipTraction, double amplitude);

}  // namespace resonant::mechanics
