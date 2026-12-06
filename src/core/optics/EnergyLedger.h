// The energy ledger of a trace (REQ-CHAT-20261206-002, RES-COPT-006; the prompt's PART IV energy analysis).
//
// The ledger follows every emitted watt to where it ends: on a target, absorbed in a medium
// or at a surface (a metal, an absorber), escaped forward or backward (relative to the
// emitted direction) without reaching a target, truncated (below the power threshold or past
// the depth limit) or lost (inconsistent geometry). It closes to the emitted power up to
// rounding. Interface flows (incident, reflected, transmitted, absorbed at each boundary) are
// sums over events and may exceed the emitted power when light crosses a boundary twice.
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <string>

namespace resonant::optics {

struct InterfaceFlow {
    double incident = 0, reflected = 0, transmitted = 0, absorbed = 0;
    std::uint64_t events = 0, totalInternalReflections = 0;
};

struct EnergyLedger {
    double incident = 0;
    std::map<std::string, double> onTarget, absorbedInMedium, absorbedAtSurface;
    double escapedForward = 0, escapedBackward = 0, truncated = 0, lost = 0;
    std::map<std::string, InterfaceFlow> interfaces;

    void add(const EnergyLedger& other);
    double accounted() const;
    double closure() const { return incident - accounted(); }
    double totalOnTarget() const;
    double totalAbsorbed() const;
    nlohmann::json toJson() const;
};

}  // namespace resonant::optics
