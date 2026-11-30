#pragma once

// Architected layers of a harvester's resonator (Prompt 33 stage 3, REQ-CHAT-20261128-116; RES-REH-020, -021):
// what a resonator layer is made of, turned into the layers the cantilever's models solve.
//
// - homogeneous: the layer's constants as given.
// - graded: two constituents whose volume fraction varies through the layer's thickness as a power law,
//   V_1(s) = s^n from the layer's lower face (s = 0) to its upper face (s = 1). The layer is resolved as
//   N sublayers, each with the constituents mixed at its mid-depth by a named method of matter/Mixing
//   (Voigt, Reuss, Hill or the Hashin-Shtrikman-Walpole bounds' mean); the density is the exact volume
//   average. Through the thickness this is an explicit discretization, not a homogenization: it converges
//   as N grows (the section's bending stiffness by the laminate integrals).
// - lattice: a cellular or lattice layer of a matter family (matter/Families) at a stated relative density,
//   homogenized: its Young's modulus by the family's stiffness scaling law, its density the solid's times the
//   relative density. Valid while the cells are small against the layer's thickness and the beam's length
//   (scale separation, stated with every result); a family without a stiffness law is refused.
//
// The loss factor of an architected layer has no estimator (matter/Mixing): it is stated with the layer. A
// transducer layer is homogeneous: its piezoelectric constants are those of one material.

#include "coupling/EnergyHarvester.h"

#include <string>
#include <vector>

namespace resonant::coupling {

struct ArchitectedLayer {
    int layer = 0;                      // the resonator's layer it stands for
    std::string kind;                   // homogeneous, graded, lattice
    std::vector<BellLayer> sublayers;   // what the cantilever's models solve, from the back face up
    HarvesterFidelity fidelity = HarvesterFidelity::Analytical;
    std::string method;                 // how the constants were obtained
    std::vector<std::string> assumptions, validity;
    nlohmann::json toJson() const;
};
Result<ArchitectedLayer> architectedLayer(const BellLayer& base, const HarvesterLayerArchitecture& architecture);

// The system the device's solvers see: each architected layer replaced by its sublayers, the transducers'
// layer indices moved with them. Without architected layers it is the device's own system.
Result<ElectricBellSystem> harvesterSystem(const HarvesterDevice& device);

}  // namespace resonant::coupling
