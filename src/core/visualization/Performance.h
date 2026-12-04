#pragma once

// Rendering performance, budgets and level of detail (REQ-CHAT-20261128-028, RES-VIS-078..080,
// ADR-000271) - the data side, Qt- and OpenGL-free:
//
// - Frame statistics: the frame rate over a moving window, the CPU time of a frame, the GPU time
//   (from timer queries, when the driver has them), GPU memory (when the driver reports it), the
//   process's resident memory, the time spent preparing data, each layer's dataset dimensions,
//   items drawn and GPU bytes, and the active layer count.
// - Budgets: how many particles, glyphs, voxels, triangles and streamline lines and points, and
//   how many GPU bytes, a view draws at most. Above a budget the view is decimated - every n-th particle or glyph, a coarser
//   volume - and the decimation is always stated (a notice in the layer's legend and in the
//   diagnostics): a lower-quality picture is never substituted silently.
// - Quality: draft, normal, high - the ray-marching step, the sphere tessellation, the LIC
//   resolution - chosen by the user, stated.
// - Fallbacks: a feature the GPU lacks (a timer query, a memory report, a texture size) is a
//   capability with what is done instead, and the notice says it.

#include <nlohmann/json.hpp>

#include <cstddef>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::visualization {

struct LayerCost {
    std::string layer, technique;
    std::string dimensions;        // "128 x 128 x 64 grid", "1 000 000 particles"
    std::size_t items = 0;         // glyphs, particles, voxels or triangles drawn
    std::size_t gpuBytes = 0;      // buffers and textures the layer holds on the GPU
    double prepareSeconds = 0.0;   // CPU time to build what it uploads (decimation, derivation, packing)
    std::vector<std::string> notices;  // decimation and fallbacks, as stated in its legend
};

struct FrameStats {
    double frameSeconds = 0.0;               // CPU wall time of the last frame
    std::optional<double> gpuSeconds;        // GPU time of the last measured frame (timer query)
    double framesPerSecond = 0.0;            // over the moving window
    std::optional<std::size_t> gpuMemoryTotal, gpuMemoryAvailable;  // bytes, when the driver reports them
    std::size_t cpuResidentBytes = 0;        // the process's resident memory
    std::size_t layerCount = 0;              // active (visible) layers
    std::vector<LayerCost> layers;
    std::vector<std::string> notices;        // what is not measured on this GPU, and why
};

nlohmann::json toJson(const FrameStats& stats);
// "60.0 fps; frame 16.7 ms (GPU 3.20 ms); 3 layers; GPU memory 120 MB used of 8.00 GB; process 450 MB".
std::string summary(const FrameStats& stats);
std::string formatBytes(std::size_t bytes);

// Frame rate and mean frame time over the last `window` frames.
class FrameClock {
public:
    explicit FrameClock(std::size_t window = 60) : window_(window == 0 ? 1 : window) {}
    // The time since the previous frame (s).
    void frame(double seconds);
    double framesPerSecond() const;
    double meanSeconds() const;
    std::size_t frames() const { return times_.size(); }

private:
    std::size_t window_;
    std::deque<double> times_;
};

struct Budget {
    std::size_t particles = 2'000'000;
    std::size_t glyphs = 250'000;
    std::size_t voxels = 256u * 256u * 256u;
    std::size_t triangles = 4'000'000;
    std::size_t gpuBytes = 1024u * 1024u * 1024u;  // what the visualization may hold on the GPU
    // Streamlines seeded over a whole dataset: the lines (seeds) and the points of all of them. They
    // bound the work of a streamline layer whatever the dataset's size, so the view stays responsive
    // (about 3 microseconds of CPU per point); what is left out is stated (REQ-CHAT-20261203-003).
    std::size_t streamlines = 1'000;
    std::size_t streamlinePoints = 200'000;
};
nlohmann::json toJson(const Budget& budget);
Budget budgetFromJson(const nlohmann::json& value);

// Every n-th item when a count is above its budget.
struct Decimation {
    std::size_t stride = 1, kept = 0, total = 0;
    std::string notice;  // empty when nothing is left out
};
Decimation decimate(std::size_t count, std::size_t budget, std::string_view what);

// A volume at a coarser resolution when its voxels are above the budget: every factor-th sample
// along each axis (the same factor on all three, so the shape is kept).
struct VolumeResolution {
    int nu = 1, nv = 1, nw = 1;
    int factor = 1;
    std::string notice;
};
VolumeResolution volumeResolution(int nu, int nv, int nw, std::size_t budget);

enum class Quality { Draft, Normal, High };
std::string_view toString(Quality q);
std::optional<Quality> qualityFromString(std::string_view text);

struct QualitySettings {
    double volumeStepsPerVoxel = 1.0;  // ray-marching samples per voxel along a ray
    int sphereSubdivision = 2;         // icosphere subdivisions of a particle or tensor glyph
    int licResolution = 256;           // texels along the longer side
    int isosurfaceStride = 1;          // every n-th sample of the field
    std::string statement;             // "draft quality: half the ray steps, coarse spheres, 128-texel LIC"
};
QualitySettings qualitySettings(Quality q);

// A GPU feature, whether it is there, and what is done without it.
struct Capability {
    std::string feature;
    bool available = true;
    std::string fallback;  // what is done instead ("GPU time not shown")
};
std::vector<std::string> fallbackNotices(const std::vector<Capability>& capabilities);

}  // namespace resonant::visualization
