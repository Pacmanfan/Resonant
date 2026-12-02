#pragma once

// Distributed optimization and emergent behaviour (Prompt 38 stage 5, REQ-CHAT-20261128-177;
// RES-DPS-029, -030, ADR-000289; docs/physics/DISTRIBUTED_RESILIENCE.md).
//
// The network objective here is cooperative focusing: the phases of the driven nodes' actuators
// that maximize the pressure at a target output. Three ways of choosing them are compared on the
// same network operator, measured by objective quality, convergence, computation time,
// communication, control power, sensitivity to the start, to clock uncertainty and to a node
// failure:
//   independent    every node keeps its own phase: without information about the others it has
//                  no reason to choose any other (the baseline of no coordination);
//   centralized    the existing optimization engine (optimization::runOptimization, the
//                  DistributedEvaluator adapter below) on every phase at once, from the model -
//                  model knowledge at one place, then one command per node;
//   decentralized  simultaneous perturbation (SPSA): every node perturbs its own phase by a random
//                  sign at once, the target broadcasts the two measured |p|^2, and every node
//                  updates its own phase from the correlation of its sign with the change. No
//                  node knows the model or the others' phases; the broadcasts are the only messages.
// The optimum is known in closed form (sum A_i |H_i|); every result is reported against it. A
// decentralized method that is slower, less accurate or does not converge is reported as such.
//
// Emergence (RES-DPS-030) is assessed, not claimed: a collective result is compared with what the
// isolated nodes give (here the incoherent sum of each node's field alone), and the local rules,
// the coupling, the communication, the start and the reproducible test are stated with it.

#include "coupling/DistributedNetwork.h"
#include "optimization/Evaluator.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace resonant::coupling {

inline constexpr const char* kDistributedAdapterId = "distributed.network";

// The optimization adapter of a distributed network: variables "phase:<input>" (rad, -pi..pi) of
// every driven acoustic input at `fraction` of its declared maximum; quantities target-pressure (Pa),
// target-intensity (W/m^2), unwanted-exposure (Pa, when a protected output is given), control-power (W).
class DistributedEvaluator final : public optimization::DesignEvaluator {
public:
    DistributedEvaluator(distributed::System system, double frequencyHz, std::string target, std::string protectedOutput = {},
                         double fraction = 1.0, NetworkOptions options = {});
    const optimization::Capabilities& capabilities() const override { return capabilities_; }
    const std::string& snapshotKey() const override { return key_; }
    optimization::Evaluation evaluate(const std::map<std::string, double, std::less<>>& bindings, const std::string& modelId,
                                      JobContext* context = nullptr) const override;
    Status apply(const std::map<std::string, double, std::less<>>& bindings, Project& project) const override;
    // The drive of a set of phases (rad per input id).
    std::map<std::string, Complex> drive(const std::map<std::string, double, std::less<>>& bindings) const;
    const std::vector<std::string>& inputs() const { return inputs_; }
    const std::map<std::string, double>& amplitudes() const { return amplitude_; }

private:
    distributed::System system_;
    double frequency_ = 0.0, fraction_ = 1.0;
    std::string target_, protected_;
    NetworkOptions options_;
    std::vector<std::string> inputs_;
    std::map<std::string, double> amplitude_;
    optimization::Capabilities capabilities_;
    std::string key_;
};

struct OptimizationStudyOptions {
    std::string target;            // node/sensor (pressure)
    std::string protectedOutput;   // node/sensor whose pressure is unwanted (multiobjective), optional
    double fraction = 1.0;         // of each actuator's declared maximum
    std::string algorithm = "nelder-mead";
    int budget = 400;              // centralized evaluations per start
    int starts = 3;                // random starts (sensitivity to initial conditions)
    std::uint64_t seed = 1;
    int iterations = 300;          // decentralized SPSA iterations
    double gain = 2.0, perturbation = 0.4;  // SPSA a and c (rad)
    double measurementNoise = 0.0; // relative rms noise of each broadcast |p|^2
    std::string failNode;          // a node that fails half-way through the decentralized run
    double clockSigma = 0.0;       // s: clock offsets' standard deviation for the robustness figure
    std::vector<double> weights;   // multiobjective: weights of the unwanted intensity (needs protectedOutput)
};

struct OptimizationOutcome {
    std::string method;
    double objective = 0.0;          // |p| at the target, Pa
    double fractionOfOptimum = 0.0;  // (|p| / optimum)^2
    long evaluations = 0;            // network solves (or measurements, decentralized)
    long iterations = 0;
    long messages = 0;
    double seconds = 0.0;
    double controlPower = 0.0;       // W injected at the result
    long convergedAt = -1;           // iteration (or evaluation) reaching 95 % of its final intensity; -1: never
    std::vector<double> history;     // (|p| / optimum)^2 per iteration
    std::vector<double> startResults;  // fraction of the optimum from each start
    double startSpread = 0.0;        // max - min of startResults
    double underUncertainty = 0.0;   // mean fraction of the optimum with clock offsets of clockSigma (one-way)
    std::string note;
};

struct OptimizationComparison {
    double optimum = 0.0;  // Pa, sum A_i |H_i| (closed form)
    std::vector<OptimizationOutcome> outcomes;  // independent, centralized, decentralized
    struct ParetoPoint {
        double weight = 0.0, target = 0.0, unwanted = 0.0;  // Pa
    };
    std::vector<ParetoPoint> pareto;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};
Result<OptimizationComparison> compareOptimization(const distributed::System& system, double frequencyHz, const OptimizationStudyOptions& options,
                                                   const NetworkOptions& network = {});

// --- emergence --------------------------------------------------------------------------------------

struct EmergenceClaim {
    std::string effect;                 // e.g. "cooperative focusing"
    std::vector<std::string> localRules, physicalCoupling, communication, initialConditions;
    std::string test;                   // the reproducible test (suite.case, seed)
    double collective = 0.0;            // the measured collective result
    double isolated = 0.0;              // the same quantity predicted from isolated nodes
    std::string quantity, unit;
};
struct EmergenceAssessment {
    bool emergent = false;              // the collective result departs from the isolated prediction by more than the threshold
    double ratio = 0.0;                 // collective / isolated
    double threshold = 0.1;
    std::string statement;
    nlohmann::json toJson() const;
};
EmergenceAssessment assessEmergence(const EmergenceClaim& claim, double threshold = 0.1);
// The isolated prediction of a focusing result: the incoherent sum of each driven node's intensity
// alone at the target, from the network operator (Pa^2 -> reported as an rms pressure).
Result<double> isolatedFocusPrediction(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                       const std::string& target, const NetworkOptions& options = {});

}  // namespace resonant::coupling
