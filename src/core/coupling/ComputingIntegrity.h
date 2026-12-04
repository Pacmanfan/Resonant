#pragma once

// The numerical integrity of a physical computation (Prompt 37 section 21, REQ-CHAT-20261128-168,
// RES-PHC-069, RES-PHC-071, ADR-000302): explicit checks, each with what it measured, its limit and
// its status, of the model a configuration's results come from:
//
//   solver-convergence        the response to a tone in time, integrated at a step and at half of it:
//                             the change (fourth-order Runge-Kutta: about 1/16 of the error at the step)
//   time-step-stability       omega_max dt against the stability limit of the method (2.785 on the
//                             imaginary axis for RK4)
//   frequency-resolution      the analysis grid's spacing against the narrowest half-power bandwidth
//   boundary-condition        where the model has one: the lumped acoustic network's validity k D < 0.5,
//                             the free field (stated, not verified), the FDTD's absorbing layers
//   mesh-discretization       the FDTD's points per wavelength at the highest frequency
//   numerical-dispersion      the FDTD's axial phase-velocity error at that resolution
//   energy-conservation       the harmonic power balance and the integrated ledger's residual
//   phase-accuracy            the tone's phase in time against the frequency-domain (phasor) solution
//   coupling-stability        the network's modes: none growing, no negative stiffness
//   transient-settling        the time the slowest mode needs to decay to the tolerance
//   sampling-aliasing         the sample rate against twice the highest frequency the network carries
//   material-state-validity   a programmed configuration: its material state resolved stage by stage,
//                             and the quasi-static strips below their first longitudinal resonance
//
// and the claims the result's record permits: a computed transfer is labelled computed, never
// measured; a linear model is never the validation of a nonlinear operation; a reduced-order model
// lists what it omits; a configuration that its materials cannot realize is refused, not shown.
// A check that does not apply to the model is "not-applicable" with the reason; one that could not
// be evaluated is "not-evaluated" with the reason. Nothing is reported verified that was not computed.

#include "coupling/ComputingBackends.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace resonant {
class JobContext;
}
namespace resonant::fpcm {
struct Workspace;
}

namespace resonant::coupling {

inline constexpr const char* kIntegrityFormat = "resonant.computing-integrity";

struct IntegrityOptions {
    std::vector<double> frequenciesHz;  // the analysis grid whose resolution is checked (empty: not applicable)
    double frequencyHz = 0.0;           // the tone of the time-domain checks (0: the lowest natural frequency)
    double sampleRateHz = 0.0;          // the sampling checked for aliasing (0: the design's readouts', if any)
    double settlingTolerance = 1e-6;    // the decay the transient must reach
    double maximumDuration = 60.0;      // s: a longer settling is reported, and the time-domain checks are not run
    ModelOptions model;
};

struct IntegrityCheck {
    std::string id, title;
    std::string status;  // verified, failed, assumed, not-applicable, not-evaluated
    double value = std::numeric_limits<double>::quiet_NaN(), limit = std::numeric_limits<double>::quiet_NaN();
    std::string unit, method, statement;
    nlohmann::json toJson() const;
};

// The check identifiers, in the order of section 21.
const std::vector<std::string>& integrityCheckIds();

// The checks of one configuration's model. A programmed configuration (one with material states) is
// resolved through `workspace` first; without it its material-state validity is not evaluated.
Result<nlohmann::json> checkNumericalIntegrity(const computing::PhysicalComputingDesign& design, std::string_view configuration,
                                               const IntegrityOptions& options = {}, const fpcm::Workspace* workspace = nullptr,
                                               JobContext* context = nullptr);

// One label for a computation record, the same in every report, view and request: its class, its data
// label and, where a model computed it, the model's fidelity ("reduced-order model; simulated data;
// fidelity ReducedOrder").
std::string fidelityLabel(const computing::ComputationRecord& record);

}  // namespace resonant::coupling
