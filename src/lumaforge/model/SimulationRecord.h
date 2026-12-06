// Forward simulations of a project and how they are kept in it (REQ-CHAT-20261206-014,
// RES-LUMA-011, RES-LUMA-013, ADR-000337).
//
// A forward simulation is the shared engine's trace of the project's scene (LumaScene): the
// engine compiles and traces it, LumaForge records the result. Each run becomes an entry of
// the project's `history`:
//   {"kind": "forward-simulation", "id", "createdUtc", "quality", "fidelity", "seed", "rays",
//    "configurationHash", "blank", "assembly": {...}, "screen": {...}, "summary": {...},
//    "notes": [...], "files": {"irradiance": path, "paths": path}}
// `summary` is the engine's own summary (fidelity, seed, rays, uncertainty, energy ledger and
// the model's assumptions). The newest run keeps its irradiance grid and its recorded ray
// paths as package files:
//   results/<run id>/irradiance.f64   nx * ny little-endian doubles, W/m², row j * nx + i, with
//                                     i along the screen's local x (the viewer's right) and j
//                                     along its local y (up)
//   results/<run id>/paths.json       [[x0, y0, z0, x1, y1, z1, wavelength nm, relative power], ...]
// Older runs keep their entry and summary; their files are released, so a project does not
// grow with every run. A run is current while the project's scene still has its hash.
#pragma once

#include "LumaProject.h"
#include "LumaScene.h"

#include "OpticsEngine.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct PreparedSimulation {
    BuiltScene built;
    resonant::optics::CompiledScene compiled;
};

Result<PreparedSimulation> prepareSimulation(const LumaProject& project, const SceneOptions& options = {});

// Adds a finished trace to the project's history (and its files to the blobs); returns the entry.
Result<nlohmann::json> recordSimulation(LumaProject& project, const PreparedSimulation& prepared,
                                        const resonant::optics::TraceResult& result);

// The newest forward simulation's entry, or null.
const nlohmann::json* latestSimulation(const LumaProject& project);
const nlohmann::json* findSimulation(const LumaProject& project, const std::string& id);

// Whether the run was made from the project's current configuration.
bool simulationCurrent(const LumaProject& project, const nlohmann::json& run);

struct ScreenImage {
    int nx = 0, ny = 0;
    double width = 0, height = 0;            // m: the recorded region
    double imageWidth = 0, imageHeight = 0;  // m: the intended image within it
    std::vector<double> irradiance;          // W/m², j * nx + i
    double peak() const;
    double mean() const;
};
// The run's irradiance grid (only the newest run keeps one).
Result<ScreenImage> simulationImage(const LumaProject& project, const nlohmann::json& run);

struct RaySegment {
    Vec3 from = Vec3::Zero(), to = Vec3::Zero();
    double wavelength = 550e-9;  // m
    double power = 1.0;          // relative to the strongest recorded segment
};
Result<std::vector<RaySegment>> simulationPaths(const LumaProject& project, const nlohmann::json& run);

// A plain summary of a run: what reached the screen, where the rest went, and the
// uncertainty (one short line each).
std::vector<std::string> describeSimulation(const nlohmann::json& run);

}  // namespace lumaforge
