#pragma once

// The energy harvester's ledger and its conservation diagnostics (Prompt 33 stage 4, REQ-CHAT-20261128-117;
// RES-REH-024..026): the device's chain in the accounting framework, and the checks that decide whether a result
// may be presented as a design result of its stated fidelity.
//
// The ledger is the chain's (conversion/ConversionStage chainLedger): one source (the incident sound's work at the
// control volume's inflow surface), each stage a body, each join an internal transfer counted once, every loss to
// the surroundings, the useful output into the load. The diagnostics, each with its value, its tolerance and where
// the tolerance comes from:
// - energy imbalance, absolute and normalized against the input;
// - missing pathways (a stage that declares a contribution it does not compute);
// - double counting (one external input; the internal transfers are joins, never inputs);
// - inconsistent intervals (a transient's run against the boundary's interval);
// - units (every reported quantity's unit parses into SI dimensions);
// - negative dissipation (a loss below zero beyond the solver's rounding);
// - numerical stability (the linear solve's backward error; a transient's balance against its own tolerance).
// A result that fails one is not presented as a validated design result.

#include "accounting/AccountingLedger.h"
#include "coupling/EnergyHarvesterResponse.h"

#include <string>
#include <vector>

namespace resonant::coupling {

accounting::Ledger harvesterLedger(const HarvesterHarmonicResult& result);
accounting::Ledger harvesterLedger(const HarvesterTransientResult& result);

struct HarvesterDiagnostic {
    std::string id, name;
    std::string status;      // pass, warning, fail, unavailable
    double value = 0.0;
    std::string unit;
    double tolerance = 0.0;
    std::string basis;       // where the tolerance comes from
    std::string detail;
};

struct HarvesterDiagnostics {
    std::string basis;               // rate (W) or interval (J)
    double input = 0.0;              // W or J
    double absoluteResidual = 0.0;   // input - every output and loss - stored change
    double relativeResidual = 0.0;
    std::vector<HarvesterDiagnostic> checks;
    bool presentable = false;        // every check passes: a design result of its stated fidelity
    std::string statement;
    nlohmann::json toJson() const;
};
HarvesterDiagnostics harvesterDiagnostics(const HarvesterDevice& device, const HarvesterHarmonicResult& result);
HarvesterDiagnostics harvesterDiagnostics(const HarvesterDevice& device, const HarvesterTransientResult& result, double duration);

}  // namespace resonant::coupling
