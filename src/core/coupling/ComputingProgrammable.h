#pragma once

// Programmed networks (Prompt 37, REQ-CHAT-20261128-165, RES-PHC-060..063): the parameters a
// configuration's material state gives the programmable elements of its device, computed stage
// by stage from the material stage (coupling/ComputingMaterialState), and the device with them in
// place, which every backend of Prompt 36 then computes - nothing jumps from a control value to a
// transfer function.
//
//   control -> state -> constitutive   per cell (coupling/ComputingMaterialState)
//   element parameter                  axial strips: each cell is a strip of the layer - its length L
//                                      along the element's axis, its width w across it, the region's
//                                      thickness t - in uniaxial stress along its length (the 31 mode):
//                                          k_i = Y_eff,i w t / L,   k = sum_i k_i + k_passive
//                                      complex with a resistive shunt: k = k' (1 + j eta). Quasi-static:
//                                      valid below the strips' first longitudinal resonance
//                                      f_L = (1 / 2L) sqrt(Y_eff / rho), which is reported; the strips'
//                                      own mass (rho L w t) is reported against the node masses.
//   network                            the device with the computed parameters in place, the elements
//                                      resolved. A frequency-independent state (open, short or
//                                      capacitive shunts, voltages) gives one network for every analysis;
//                                      a resistive shunt makes the stiffness frequency dependent: the
//                                      network is resolved at each frequency (the loss as a damper
//                                      c = k'' / omega in parallel), and a transient is refused.
//
// H(omega; q, c) of a programmed configuration is a TransferRelationship whose key is the
// configuration's own (its material state included), computed by the device's backend.

#include "computing/PhysicalComputing.h"
#include "coupling/ComputingBackends.h"
#include "coupling/ComputingOperations.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct ProgrammedElement {
    std::string id, target, targetKind, parameter, region, geometry, axis = "x";
    std::vector<int> cells;
    std::complex<double> value{0.0, 0.0};  // the parameter (N/m), complex with a loss factor
    double passive = 0.0;                  // N/m, the stated passive part
    double longitudinalResonanceHz = 0.0;  // the strips' lowest first longitudinal resonance
    double stripMass = 0.0;                // kg, all the element's strips
    bool frequencyDependent = false;       // a resistive shunt: the value holds at `frequencyHz` only
    nlohmann::json chain;                  // per cell: setting, state, constitutive, the strip's stiffness
};

struct ProgrammedConfiguration {
    std::string configuration, device, configurationKey;  // the key covers the material state
    double frequencyHz = 0.0;                              // where frequency-dependent values were evaluated
    std::vector<ProgrammedElement> elements;
    bool frequencyDependent() const;
    nlohmann::json toJson() const;
};

// The element parameters of one configuration (frequencyHz: where a resistive shunt is evaluated).
// The design's material references are checked first (computing::checkMaterialReferences).
Result<ProgrammedConfiguration> programConfiguration(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                     std::string_view configuration, double frequencyHz = 0.0);

// The design every backend computes: each configuration of a programmed device with its elements'
// parameters in place (and, at a frequency, their losses as dampers), the elements removed from
// the devices. `materials` holds, per configuration, its own key and the programmed chain. Without
// a frequency, a frequency-dependent configuration has no network: it is left out of the resolved
// design and listed in `unresolved` with the reason (never computed with a substitute value).
struct ResolvedDesign {
    computing::PhysicalComputingDesign design;
    nlohmann::json materials = nlohmann::json::object();   // configuration id -> ProgrammedConfiguration JSON
    nlohmann::json unresolved = nlohmann::json::object();  // configuration id -> why it has no network here
    bool frequencyDependent = false;
};
Result<ResolvedDesign> resolveMaterialConfiguration(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                    double frequencyHz = 0.0);

// H(omega; q, c) from an input channel to an output channel, frequency by frequency where the
// state is frequency dependent.
Result<computing::TransferRelationship> programmedTransfer(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                           std::string_view configuration, const std::string& input, const std::string& output,
                                                           const std::vector<double>& frequenciesHz, const ModelOptions& options = {},
                                                           JobContext* context = nullptr);

// An operation of the library (coupling/ComputingOperations) on a programmed device: it runs on
// the resolved network; its result gains, for the configuration it used, the material state, the
// control conditions and the programmed chain, with that configuration's own key. A
// frequency-dependent state is refused here (programmedTransfer computes it).
Result<nlohmann::json> runProgrammedOperation(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                              const OperationRequest& request, JobContext* context = nullptr);

}  // namespace resonant::coupling
