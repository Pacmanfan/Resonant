#pragma once

// Inverse design of physical computation (Prompt 37, REQ-CHAT-20261128-167, RES-PHC-064..068): the
// optimization framework's adapter for a physical computing device, so that its engines search for a
// physical configuration that performs a computational operation of the design's task. The engineer
// states the objective (an operation with its digital reference, and figures of merit); the
// optimizer changes only what can be built or commanded - material states, structural parameters,
// switched couplings, the channels in use - and every candidate is computed through the chain
//     control -> material state -> constitutive response -> element parameter -> network -> operation
// (coupling/ComputingMaterialState, coupling/ComputingProgrammable, coupling/ComputingOperations).
// No binding names an output, a weight, a transfer function or a programmed parameter: those are
// computed, never assigned. The optimization core includes no domain (ADR-000214); this adapter is
// where it meets the physical computing design (ADR-000294).
//
// Configuration:
//   {"design": "<a design of the project's physical computing workspace>",
//    "configuration": "<the base configuration>"        (its device is the device designed),
//    "operation": "<an operation of the design's task>",
//    "inputs": {"<representation>": [values]}          (the operation's inputs, when it has any),
//    "frequencies": [Hz]                                 (the operation's grid; empty: the library's),
//    "frequency": Hz                                     (the operating frequency; default from the operation),
//    "shunts": ["open", "short", "capacitance"]          (what a cell's electrodes may be closed by),
//    "bounds": {"<binding>": [lower, upper]}             (structural bounds; default 0.5 to 2 times the value),
//    "inputAmplitude": value                             (in the input channel's unit; default its stated maximum, else 1),
//    "switchEnergy": {"value": J, "source": "..."}      (stated energy to switch one cell's shunt; default 0, not modelled),
//    "settlingTolerance": fraction                       (default the operation's precision tolerance, else 1e-3),
//    "sensitivity": true                                 (computes robustness.sensitivity),
//    "repeatability": {"relative": r, "source": "..."}  (the controls' stated setting repeatability),
//    "result": "<configuration id a promoted design is stored under>"}
//
// Bindings (offered for the device; a problem chooses among them):
//   cell/<element>/<cell>/shunt        categorical: the shunt across the cell's electrodes (open = disconnected)
//   cell/<element>/<cell>/capacitance  F: the shunt capacitance, on the device's declared capacitor bank (range, step)
//   channel/<id>/voltage               V: a control channel the base configuration commands, within its range and
//                                      the material's validated range
//   element/<id>/axis                  categorical x, y: the strips' orientation in the region's frame
//   node/<id>/<parameter>              a resonator's geometry, mass, stiffness or damping (not a programmed one)
//   node/<id>/flanged                  0/1: a Helmholtz mouth in a baffle or not (a boundary condition)
//   coupling/<id>/<parameter>          a coupling's stiffness, damping or dimensions (not a programmed one)
//   coupling/<id>/active               0/1: the coupling built or left out (topology; to the ground: a boundary condition)
//   io/input, io/output                categorical: the input and output channel used
// Quantities: accuracy.error (the operation against its digital reference), filter.centerErrorHz,
//   filter.bandwidthErrorHz, response.gain, bandwidth.hz, snr.db, size.mass or size.volume,
//   control.energy, control.switchedCells, switching.time, robustness.sensitivity,
//   repeatability.spread, manufacturing.components, .connectedCells, .distinctParts, .complexity,
//   readout.channels, material.outsideValidated. Model: the device's backend (lumped networks).

#include "computing/PhysicalComputing.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "optimization/Evaluator.h"

#include <nlohmann/json.hpp>

#include <map>
#include <memory>
#include <string>

namespace resonant::coupling {

inline constexpr const char* kInverseDesignAdapterId = "computing.inverse-design";

// Binds the adapter to a project snapshot (the design is read from its physical computing workspace,
// the materials from its field-programmable materials).
Result<std::shared_ptr<const optimization::DesignEvaluator>> bindInverseDesignAdapter(const nlohmann::json& projectSnapshot,
                                                                                      const nlohmann::json& configuration);
// The same on a design and materials held directly.
Result<std::shared_ptr<const optimization::DesignEvaluator>> bindInverseDesign(const computing::PhysicalComputingDesign& design,
                                                                               const fpcm::Workspace& workspace, const nlohmann::json& configuration);
void registerInverseDesignOptimization(optimization::AdapterRegistry& registry);

// The configuration a design point stands for (values by binding), with `id`: the base configuration
// with the point applied, its provenance naming the base's key. `device` receives the device with the
// point's orientations when the point changes one.
Result<computing::Configuration> inverseDesignConfiguration(const optimization::DesignEvaluator& adapter,
                                                            const std::map<std::string, double, std::less<>>& bindings, const std::string& id,
                                                            computing::PhysicalComputingDevice* device = nullptr);

}  // namespace resonant::coupling
