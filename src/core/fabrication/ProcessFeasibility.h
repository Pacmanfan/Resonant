#pragma once
// Fabrication processes and the feasibility of a relief (REQ-CHAT-20261206-023, RES-OFAB-002
// foundation, RES-OFAB-004, ADR-000338 decision 5), independent of any physics: the optical side
// (the as-made relief simulated, the expected degradation) is added by its caller and enters
// here as a number.
//
// A process profile states each limit twice: its nominal value (what the process family is
// expected to achieve) and its demonstrated value (what was measured on this machine and
// material). Each value carries its basis: nominal, demonstrated or unknown, and its source.
// The built-in profiles are generic family templates: order-of-magnitude nominal values, no
// demonstrated value, labelled as such. A machine's own profile (the 20 W 1064 nm fiber laser
// among them) replaces them in the fabrication phase (REQ-CHAT-20261206-027).
//
// The three resolutions are kept apart: the design's (what the ideal relief needs), the
// process's (nominal) and the demonstrated one. The classification:
//   feasible                      every check passes on demonstrated or (where none is known)
//                                 nominal values, and the optical loss is small;
//   feasible-reduced              every check passes, with a stated optical loss;
//   experimental                  a check passes only on nominal values beyond the demonstrated;
//   not-supported                 a hard limit fails;
//   insufficient-data             a value a check needs is unknown.
#include "fabrication/MicroRelief.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::fabrication {

struct ProfileValue {
    double value = 0.0;
    std::string basis = "unknown";  // nominal | demonstrated | unknown
    std::string source;
    bool known() const { return basis != "unknown"; }
};

// A limit as the family states it (nominal) and as this machine showed it (demonstrated).
struct ProcessLimit {
    ProfileValue nominal;
    ProfileValue demonstrated;
};

struct ProcessProfile {
    std::string id, name, family, version = "1";
    std::string description;
    ProcessLimit minFeature;       // the narrowest raised feature [m]
    ProcessLimit minGap;           // the narrowest gap between features [m]
    ProcessLimit maxDepth;         // the deepest relief [m]
    ProcessLimit depthStep;        // the depth resolution (the smallest controlled step) [m]
    ProcessLimit maxSlope;         // the steepest wall it makes [rad]
    ProcessLimit workingArea;      // the largest side of a part [m]
    int maxLevels = 0;             // discrete levels it makes in one process (0: any; continuous relief)
    bool continuousRelief = false; // it makes continuous (grey) reliefs
    std::vector<std::string> materials;
    std::vector<std::string> limitations;
    nlohmann::json toJson() const;
};

Result<ProcessProfile> processProfileFromJson(const nlohmann::json& j);

// The generic family templates: fiber laser, UV laser, CO2 laser, ultrashort-pulse laser,
// photolithography, greyscale lithography, two-photon additive manufacturing, diamond turning.
const std::vector<ProcessProfile>& genericProcessProfiles();
const ProcessProfile* findProcessProfile(const std::vector<ProcessProfile>& library, const std::string& id);

struct FeasibilityCheck {
    std::string id, label;
    std::string result;     // pass | beyond-demonstrated | fail | unknown
    double required = 0.0;  // what the relief needs
    double limit = 0.0;     // the limit it was judged against (0 when unknown)
    std::string basis;      // the limit's basis
    std::string unit;       // m | rad | levels
    std::string explanation;
};

struct ProcessAssessment {
    std::string process, processName;
    std::string classification;  // feasible | feasible-reduced | experimental | not-supported | insufficient-data
    std::vector<FeasibilityCheck> checks;
    std::vector<std::string> reasons;       // one sentence per check that is not a plain pass
    std::vector<std::string> alternatives;  // processes of the library that would make it (feasible or reduced)
    double designResolution = 0.0;          // the narrowest feature or gap the relief needs [m]
    double processResolution = 0.0;         // the process's nominal minimum feature [m] (0: unknown)
    double demonstratedResolution = 0.0;    // its demonstrated minimum feature [m] (0: unknown)
    double opticalLoss = -1.0;              // the expected loss of the as-made relief (fraction; < 0: not given)
    std::string summary;
    nlohmann::json toJson() const;
};

// The relief judged against the process; `opticalLoss` is the as-made relief's simulated loss
// (for example 1 − η_made/η_ideal), negative when not computed. A loss above 5 % makes a passing
// relief feasible-reduced. `library` supplies the alternatives (the process itself excluded).
ProcessAssessment assessRelief(const ReliefInspection& relief, const ProcessProfile& process,
                               const std::vector<ProcessProfile>& library, double opticalLoss = -1.0);

// What the process would make of the relief: features narrower than its minimum feature closed
// (a raised run narrower than it lowered, a gap narrower than its minimum gap filled, along the
// rows and the columns), depths quantized to its depth step and clipped to its maximum depth.
// Nominal values are used where nothing is demonstrated; unknown limits leave the relief as it is.
// Returns the as-made relief and what changed.
struct AsMade {
    MicroRelief relief;
    std::vector<std::string> changes;
};
AsMade asMadeRelief(const MicroRelief& relief, const ProcessProfile& process);

}  // namespace resonant::fabrication
