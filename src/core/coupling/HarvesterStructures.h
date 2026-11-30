#pragma once

// Acoustic structures between the incident wave and a harvester's collector (Prompt 33 stage 3,
// REQ-CHAT-20261128-116; RES-REH-017..019): a plane-wave channel that opens flush in the rigid wall and
// carries the sound to the collector at its end. Each element is a two-port of the existing acoustic
// models, [p, U]_in = T [p, U]_out with U the volume velocity towards the collector:
// - duct: a uniform rigid channel (acoustics/LayeredAcoustics, a layer of the medium);
// - horn: an axisymmetric horn from a wide mouth to a narrow throat, by the Webster equation
//   (manipulators/Horn hornTransferMatrix, the same integration as analyzeHorn);
// - resonator-duct: a channel loaded periodically by Helmholtz side branches, a locally resonant acoustic
//   metamaterial (manipulators/ResonatorDuct, RES-META-007), each cell's resonator its own (a graded
//   structure when they differ);
// - layered: a stack of fluid layers in the channel (acoustics/LayeredAcoustics, RES-META-018), repeated.
//
// The channel's mouth is the device's aperture: it meets the blocked pressure 2 p_i and radiates through
// the baffled piston's impedance (manipulators/Horn bafflePistonImpedance), so the available power is
// |p_b|^2 / (8 Re Z_piston) for any size of mouth whose channel carries a plane wave. At the channel's end
// the collector presents its input impedance: the Helmholtz neck's (its mouth in the channel's end wall)
// or the cantilever's face closing the channel.
//
// Energy: the power entering the structure, 1/2 Re(p U*) at its mouth, against what leaves it at its end
// and what it dissipates. A lossless element passes everything (its transfer matrix conserves the flux);
// the side branches dissipate 1/2 Re(1/Z_b) |p_b|^2 each, computed at each branch, so the structure's
// balance is a check.

#include "acoustics/LayeredAcoustics.h"
#include "coupling/EnergyHarvester.h"
#include "manipulators/Horn.h"
#include "manipulators/ResonatorDuct.h"

#include <array>
#include <string>
#include <vector>

namespace resonant::coupling {

using TwoPort = std::array<Complex, 4>;  // row-major: [p, U]_in = T [p, U]_out

struct StructureElement {
    std::string kind;            // duct, horn, resonator-cell, layer
    double inRadius = 0.0, outRadius = 0.0, length = 0.0;  // m
    manipulators::HornSpec horn;                // horn
    manipulators::ResonatorDuctSpec resonator;  // resonator-cell (one cell)
    acoustics::AcousticLayer layer;             // layer (and duct: a layer of the medium)
};

struct StructureNetwork {
    std::string kind;
    std::vector<StructureElement> elements;  // in the order the wave meets them
    double mouthRadius = 0.0, exitRadius = 0.0, length = 0.0;
    std::vector<std::string> assumptions;
};
// The structure stage of a device as a network of two-ports (kind "none": no elements). Refused when a
// parameter is missing or the channel cannot carry a plane wave at its mouth.
Result<StructureNetwork> structureNetwork(const HarvesterStructure& structure, const BellMedium& medium);

// The network's transfer matrix at a frequency, and the state at the input of every element for an output
// state: what the losses are computed from.
TwoPort structureTransfer(const StructureNetwork& network, double frequencyHz);

struct StructureFlow {
    double inflow = 0.0, outflow = 0.0;   // W: 1/2 Re(p U*) at the mouth and at the end
    double dissipated = 0.0;              // W: the side branches' and the layers' losses, each computed where it occurs
    std::vector<double> elementLoss;      // W per element
};
StructureFlow structureFlow(const StructureNetwork& network, double frequencyHz, Complex endPressure, Complex endVolumeVelocity);

}  // namespace resonant::coupling
