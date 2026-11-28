#pragma once

// Experimental energy accounting (REQ-CHAT-20261126-023, RES-LAB-013): measured energies
// and powers, each with its standard uncertainty and whether it was measured directly or
// derived (P = V I, Q = m c dT: a derivation is named, never called a direct energy
// measurement), become an accounting ledger marked measured. The accounting module judges
// such a balance against the expanded measurement uncertainty instead of a numerical
// tolerance; unmeasured pathways are declared missing, so the balance is then "insufficient
// data" rather than verified.

#include "accounting/AccountingLedger.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <set>
#include <string>
#include <vector>

namespace resonant::laboratory {

struct MeasuredTerm {
    std::string id, role;          // input, output, dissipated, stored
    std::string from, to;          // entities (the system's members and the outside); stored: `to` is the member
    std::string mechanism;
    double value = 0.0, standard = 0.0;
    bool direct = false;           // measured directly (a calorimeter, a power meter) or derived
    std::string derivation;        // how it was obtained when not direct
    std::vector<std::string> datasets;
    std::string domain;            // the physical form: acoustic, mechanical, electrical, thermal, magnetic, optical, chemical
                                   // (REQ-CHAT-20261128-009); empty: unstated (last, so existing aggregate initializers stay valid)
};

struct ExperimentalBalance {
    std::string title;
    std::string basis = "interval";  // interval (J) or rate (W)
    std::vector<std::string> members;
    std::vector<MeasuredTerm> terms;
    std::vector<std::pair<std::string, std::string>> unmeasured;  // what, why
    double coverage = 2.0;
    nlohmann::json toJson() const;
    static Result<ExperimentalBalance> fromJson(const nlohmann::json& j);
};

Result<accounting::Ledger> experimentalLedger(const ExperimentalBalance& balance);

// The domains a measured term may name.
const std::vector<std::string>& energyDomains();

// The cross-domain report (REQ-CHAT-20261128-009, RES-LAB-020, ADR-000238): the measured terms
// grouped by physical domain, with the fraction of the input leaving as each domain's output
// (a conversion when the output's domain is not an input's), each with its standard
// uncertainty from the terms' (combined as uncorrelated; terms sharing a dataset are named,
// since there the assumption does not hold). The closure is the accounting module's own
// judgement of the same ledger, not a second one. Terms from synthetic datasets are listed,
// and the report says so first: it verifies a method, it is not physical evidence.
struct DomainFlow {
    std::string domain;
    double input = 0.0, output = 0.0, dissipated = 0.0, stored = 0.0;
    double inputStandard = 0.0, outputStandard = 0.0, dissipatedStandard = 0.0, storedStandard = 0.0;
    int direct = 0, derived = 0;
    std::vector<std::string> terms;
};
struct DomainConversion {
    std::vector<std::string> from;  // the input domains
    std::string to;                 // the output's domain
    double fraction = 0.0, standard = 0.0;
    bool conversion = true;         // false: the output's domain is the only input's (a transmission)
    std::vector<std::string> notes;
};
struct CrossDomainReport {
    std::string title, basis, unit;
    double coverage = 2.0;
    std::vector<DomainFlow> domains;
    std::vector<DomainConversion> conversions;
    double input = 0.0, output = 0.0, dissipated = 0.0, stored = 0.0;
    double residual = 0.0, residualStandard = 0.0;  // the accounting module's: the change held less the net inflow
    std::string closure, attribution;     // the accounting check's status and attribution
    std::vector<std::string> unmeasured;  // what: why
    std::vector<std::string> synthetic;   // the terms from synthetic datasets
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
    std::string markdown() const;
};
CrossDomainReport crossDomainReport(const ExperimentalBalance& balance, const accounting::Check& energy, const std::set<std::string>& syntheticDatasets);

}  // namespace resonant::laboratory
