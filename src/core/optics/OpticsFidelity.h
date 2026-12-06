// Simulation fidelity (REQ-CHAT-20261206-002, RES-COPT-006; the prompt's PART XI).
//
// A preset names how many rays are traced, how fine the target and design grids are and how
// many design iterations run. No preset changes the physics: the same model is solved with
// more or fewer samples, and every result states its numbers.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace resonant::optics {

enum class Fidelity { Preview, Standard, High };

struct FidelityPreset {
    Fidelity fidelity = Fidelity::Standard;
    std::string name;
    std::uint64_t rays = 0;
    int targetResolution = 0;    // cells per side of a target grid
    int designResolution = 0;    // nodes per side of a designed surface
    int designIterations = 0;    // transport / surface iterations of an inverse design
    std::uint64_t recordedPaths = 0;  // rays whose paths are kept for drawing
};

const FidelityPreset& fidelityPreset(Fidelity fidelity);
std::optional<Fidelity> fidelityFromString(std::string_view text);
std::string toString(Fidelity fidelity);

}  // namespace resonant::optics
