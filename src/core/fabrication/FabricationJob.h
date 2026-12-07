#pragma once
// Fabrication jobs: prepared, previewed, checked and exported, never executed (REQ-CHAT-20261206-027,
// RES-OFAB-007, RES-LUMA-031, prompt §11.5 and §22; docs/lumaforge/FABRICATION_ENGINEERING.md).
// Independent of any physics.
//
// A job turns a relief into what a device makes, layer by layer:
//   - a subtractive process (laser ablation) removes, for layer k, the region that must lie below
//     the k-th level from the top: its passes (the layer's thickness over the depth one pass
//     removes, when that is known) and its hatch;
//   - an additive process deposits, for layer k, the region at or above the k-th level;
//   - a lithographic process exposes one mask per level (the same regions as the additive layers).
// A continuous relief is first quantized to `levels` equal steps (stated).
// The hatch is a raster of lines along x or y (alternating by layer when asked), `hatchSpacing`
// apart, clipped to the layer's region: each line a segment from the first to the last sample
// of a run. The preview reports each layer's area, passes, line count and length and, when the
// device states its scan speed, the marking time (lines only: jumps, delays and acceleration are
// not included, stated).
//
// The preflight checks the job against the device and the process: the device runs the process;
// the format is one the device reads; the part fits the working area at its placement; the laser
// parameters the job needs are stated (spot size, scan speed, power, pulse duration and rate);
// the hatch overlaps (spacing at most the spot); the depth per pass is known; the smallest
// feature is not narrower than the spot; the material is one the device and process are used
// on; the device is calibrated; the safety requirements; and that no validated integration runs
// it. A job with a failure or an unknown required value is not ready.
//
// Exports: the job as JSON (every layer with its hatch), the hatch as SVG (one group per layer,
// in millimetres, the device's placement), one PNG mask per layer, the height map (PNG and CSV)
// and the relief as a mesh (STL, 3MF). Nothing is sent to any machine: there is no execute.
#include "fabrication/DeviceProfile.h"
#include "fabrication/MicroRelief.h"
#include "fabrication/ProcessFeasibility.h"
#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace resonant::fabrication {

struct JobSettings {
    std::string format = "lumaforge-job-json";  // lumaforge-job-json | svg-hatch | png-layers | png-height-map | csv-height-grid | stl | 3mf
    std::string material;
    double hatchSpacing = 0.0;  // [m]; 0: the device's spot size if stated, else the relief's pitch
    bool alongY = false;        // the first layer's lines along y
    bool alternate = true;      // the next layer's lines across the previous
    double depthPerPass = 0.0;  // [m]; 0: unknown (the passes per layer are then unknown)
    int levels = 8;             // the quantization of a continuous relief
    double originX = 0.0, originY = 0.0;  // the part's centre in the device's coordinates [m]
    double baseThickness = 0.0;  // a mesh export's base [m]; 0: as thick as the relief is deep
    nlohmann::json toJson() const;
};
Result<JobSettings> jobSettingsFromJson(const nlohmann::json& j);

struct HatchLine {
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;  // the device's coordinates [m]
};

struct JobLayer {
    std::size_t index = 0;          // 1-based, in the order made
    double level = 0.0;             // the level the layer reaches (subtractive: removed down to it) [m]
    double thickness = 0.0;         // [m]
    int passes = 0;                 // 0: unknown
    double area = 0.0;              // [m²]
    std::vector<unsigned char> mask;  // nx × ny, x fastest, 1 inside
    std::vector<HatchLine> hatch;
    double length = 0.0;            // the hatch's length [m]
};

struct FabricationJob {
    std::string device, deviceVersion, process, material, format, mode;  // mode: subtractive | additive | lithographic
    std::size_t nx = 0, ny = 0;
    double dx = 0.0, dy = 0.0;
    JobSettings settings;
    std::vector<JobLayer> layers;
    double hatchSpacing = 0.0;
    double totalLength = 0.0;       // every pass's lines [m]
    double markingTime = -1.0;      // [s]; < 0: unknown
    double width = 0.0, height = 0.0;  // the part's extent [m]
    std::vector<std::string> statements;
    nlohmann::json toJson(bool withHatch = false) const;
};

// The relief as a job for the device running the process.
Result<FabricationJob> prepareJob(const MicroRelief& relief, const DeviceProfile& device, const ProcessProfile& process,
                                  const JobSettings& settings);

struct PreflightItem {
    std::string id, label;
    std::string result;  // pass | fail | unknown | warning | info
    std::string explanation;
};

struct Preflight {
    std::vector<PreflightItem> items;
    bool ready = false;  // no fail and no unknown
    std::string summary;
    nlohmann::json toJson() const;
};

Preflight preflightJob(const FabricationJob& job, const DeviceProfile& device, const ProcessProfile& process,
                       const ReliefInspection& relief);

// Writes the job's files into `directory` as <stem>.job.json plus the format's own files; returns
// the files written.
Result<std::vector<std::filesystem::path>> exportJob(const FabricationJob& job, const MicroRelief& relief,
                                                     const std::filesystem::path& directory, const std::string& stem);

// The hatch of every layer as an SVG document (millimetres).
std::string jobSvg(const FabricationJob& job);

const std::vector<std::string>& jobFormats();

}  // namespace resonant::fabrication
