// The forward ray tracer (REQ-CHAT-20261206-002, RES-COPT-003, RES-COPT-005, RES-COPT-006).
//
// One tracer serves every forward result, every design's validation and every view
// (ADR-000336). It is non-sequential: a ray goes to the nearest surface whatever the order of
// the elements. At each boundary it splits into a reflected and a transmitted branch with the
// Fresnel power fractions (unpolarized), or is reflected entirely (total internal reflection),
// or reflected and absorbed (a metal), or absorbed (an absorber). Along each segment the
// medium absorbs by Beer-Lambert, exp(-4 pi k L / lambda). A branch is followed until it
// reaches a matte target, escapes, falls below `minRelativePower` of its emitted ray's power
// or passes `maxDepth` interface events; whatever is dropped is counted in the ledger as
// truncated, so the ledger closes.
//
// Deterministic: the rays are split into a fixed number of blocks, each with its own
// accumulators, merged in block order; ray i's samples depend only on (seed, i). The result
// is bit-identical for any number of threads.
#pragma once

#include "optics/EnergyLedger.h"
#include "optics/Irradiance.h"
#include "optics/OpticalScene.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace resonant::optics {

// A recorded piece of a ray's path, for drawing.
struct PathSegment {
    Vec3 from = Vec3::Zero(), to = Vec3::Zero();
    double power = 0;       // W carried along it (at its start)
    double wavelength = 0;  // m
    std::uint64_t ray = 0;  // the emitted ray it belongs to
    int depth = 0;
    char end = 'b';         // 'b' a boundary, 't' a target, 'e' escaped, 'x' stopped (truncated or lost)
};

struct TraceControl {
    std::function<bool()> cancelled;            // polled between groups of rays
    std::function<void(double)> progress;       // fraction in [0, 1]
};

struct TraceResult {
    std::vector<IrradianceMap> maps;  // one per target, in the scene's order
    EnergyLedger ledger;
    std::vector<PathSegment> paths;
    std::vector<FluenceGrid> volumes;  // one per volume, in the scene's order (RES-COPT-026)
    std::vector<ProbeResult> probes;   // one per probe, in the scene's order
    std::uint64_t rays = 0, events = 0, branches = 0;
    int deepest = 0;
    int threads = 1, blocks = 1;
    double seconds = 0;
    bool cancelled = false;
    TraceSettings settings;
    std::vector<std::string> sourceModels;
    double meanWavelength = 0;

    const IrradianceMap* map(const std::string& target) const;
    const FluenceGrid* volume(const std::string& id) const;
    const ProbeResult* probe(const std::string& id) const;
    // Fidelity, seed, rays, uncertainty, ledger and the model's assumptions (RES-COPT-006).
    nlohmann::json summary(const CompiledScene& scene) const;
};

// The statement every optical result carries.
std::string geometricOpticsStatement();

TraceResult trace(const CompiledScene& scene, const TraceControl& control = {});

}  // namespace resonant::optics
