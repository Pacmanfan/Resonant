#pragma once

// The material stage of programmable physical computing (Prompt 37, REQ-CHAT-20261128-164,
// RES-PHC-057..059): control input -> material state -> constitutive response of one cell of a
// programmable region in one configuration, and material-state encoding - information carried by
// a commanded material state and read back from the state or from the constitutive response it
// produces. The network stage (element parameters, the programmed network) builds on it
// (coupling/ComputingProgrammable, REQ-CHAT-20261128-165).
//
// One cell, stage by stage:
//   setting       the configuration's material-state setting that covers the cell - controls by
//                 channel (a channel drives one control input of the region's material), a shunt,
//                 or a commanded state snapshot - mapped onto the material's control inputs
//   state         the commanded state; the actual one follows it through the material's transition
//                 law: a first-order electric-potential input charges through its drive (the cell's
//                 free capacitance C^T = eps33^T A / t and R = tau / C^T, coupling/FpcmSwitching);
//                 a shunt switches at once (quasi-static, labelled so)
//   constitutive  the mechanism's response for the cell's geometry - the region's thickness, the
//                 cell's electrode area - and the frequency (coupling/FpcmMechanisms): Y_eff and its
//                 loss factor, strain, prestress
//
// Material-state encoding (catalog kind "material-state"). A value v in [min, max] of a scalar
// representation, or a symbol k of an alphabet, is carried by one control of the cells of a
// programmable element: the shunt capacitance C_s (F; 0 is the open circuit) of a material that
// takes a shunt, or the voltage (V) of a channel. The device declares the support - the control,
// its range and its resolution (the control's step: a capacitor bank's, a DAC's) - and nothing
// outside it is encoded:
//   mapping "control"    c(v) = c_min + (v - min) / (max - min) (c_max - c_min)
//   mapping "property"   P(c(v)) = P(c_min) + (v - min) / (max - min) (P(c_max) - P(c_min)): the value
//                        is linear in the constitutive property the network sees; c(v) is found by
//                        bisection, the property being monotonic over the range (checked)
//   symbols              k -> the k-th declared level of the control
// and c is rounded to the step. Readout "property" decodes from the constitutive property of the
// actual state, as measured with a stated relative standard uncertainty; readout "control" from
// the actual control. The round trip reports, per value, the commanded and actual control, the
// property, the decoded value and its error, the standard uncertainty (the material's parameter
// uncertainties by Monte Carlo through the mechanism, the measurement's, the step's) and the
// encoding's resolution: the number of levels the property separates at a coverage factor.

#include "computing/PhysicalComputing.h"
#include "coupling/FpcmMechanisms.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

// The commanded material state of one cell in one configuration, with the cell's geometry.
struct MaterialCell {
    std::string region;
    int cell = 0;
    std::string material, materialRevision, mechanism;
    double length = 0.0, width = 0.0, thickness = 0.0;  // m: the cell's extent in the region's frame, the layer's thickness
    std::map<std::string, double> controls;             // the material's control input id -> commanded value (its unit)
    std::optional<computing::MaterialShunt> shunt;
    std::string source;                                 // the setting or snapshot that commands it
    double area() const { return length * width; }
    nlohmann::json toJson() const;
};
Result<MaterialCell> materialCell(const fpcm::Workspace& workspace, const computing::Configuration& configuration, const std::string& region, int cell);

// The constitutive response of a cell's state at a frequency (Hz; a resistive shunt depends on it).
FpcmCellInput cellInput(const MaterialCell& cell, double frequencyHz);
Result<FpcmResponse> cellResponse(const fpcm::Workspace& workspace, const MaterialCell& cell, double frequencyHz);
// One number of a response: the real part of a complex property (stiffness), else a component.
Result<double> propertyValue(const FpcmResponse& response, const std::string& property, int component = 0);

// --- material-state encoding -------------------------------------------------------------------

// A device's declared material-state support on one of its programmable elements: the control
// that carries a state, its range and its step, and the levels of a symbol alphabet; checked
// against the material (a shunt only where it takes one, a voltage inside its validated range).
struct MaterialSupport {
    std::string device, element, region;
    std::vector<int> cells;                               // the element's cells (resolved: never empty)
    std::string control = "shunt-capacitance";            // shunt-capacitance (F) or electric-potential (V)
    std::string channel;                                  // the channel of an electric-potential control
    double minimum = 0.0, maximum = 0.0, resolution = 0.0;  // the control's range and step (its unit)
    std::vector<double> levels;                           // symbols: the control of each symbol
    double quantize(double control) const;                // onto the step, inside the range
};
Result<MaterialSupport> materialSupport(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace, const std::string& device,
                                        const std::string& element);
// The base configuration with the element's cells at `control` (the other cells keep the base's state).
Result<computing::Configuration> withMaterialControl(const computing::Configuration& base, const MaterialSupport& support,
                                                     const fpcm::Workspace& workspace, double control, const std::string& id);

struct MaterialEncodingSpec : MaterialSupport {
    std::string encoding, base;                           // the base configuration the encoded state modifies
    std::string mapping = "control";                      // control, property
    std::string readout = "property";                     // property, control
    std::string property = "mechanical.stiffness";
    int component = 0;
    double frequencyHz = 0.0;                             // where the property is evaluated (a resistive shunt)
    double settlingTime = 0.0;                            // s: the state is read this long after the command
    double readoutUncertainty = 0.0;                      // relative standard uncertainty of the measured property or control
    double valueMin = 0.0, valueMax = 1.0;                // the representation's range (scalar)
    int alphabet = 0;                                     // symbols (0: a scalar)
    nlohmann::json toJson() const;
};
Result<MaterialEncodingSpec> materialEncodingSpec(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                  const computing::InformationEncoding& encoding);

// One value through the chain.
struct MaterialEncodedValue {
    double value = 0.0;
    double control = 0.0, quantized = 0.0;     // the mapped control and the control on the step
    double actual = 0.0;                       // the actual control at the read time
    double property = 0.0;                     // the constitutive property of the actual state
    double decoded = 0.0, error = 0.0, uncertainty = 0.0;
    computing::Configuration configuration;    // the base configuration with the encoded state
    nlohmann::json chain;                      // the stages: setting, state (with its transition), constitutive
};
// The configuration that carries `value` (id "<base>~<encoding>=<value>").
Result<MaterialEncodedValue> encodeMaterialState(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                                 const std::string& encoding, double value);
// The value a measured property (or control, with readout "control") decodes to.
Result<double> decodeMaterialState(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace, const std::string& encoding,
                                   double measured);

struct MaterialRoundTripOptions {
    int samples = 400;          // Monte Carlo samples of the material's parameters per value
    unsigned seed = 1;
    double coverage = 2.0;      // the coverage factor of the resolution (levels separated by 2 k u)
};
// The round trip of values (a symbol encoding: the symbol indices), with its accuracy, its
// uncertainty and the encoding's resolution. JSON: {"format": "resonant.material-state-round-trip",
// "spec", "values": [...], "maximumError", "maximumUncertainty", "resolution": {"propertyRange",
// "propertyUncertainty", "levels", "valueStep"}, "record", "assumptions"}.
Result<nlohmann::json> materialStateRoundTrip(const computing::PhysicalComputingDesign& design, const fpcm::Workspace& workspace,
                                              const std::string& encoding, const std::vector<double>& values, const MaterialRoundTripOptions& options = {});

}  // namespace resonant::coupling
