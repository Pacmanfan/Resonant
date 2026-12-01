// GPU and process diagnostics for the visualization (REQ-CHAT-20261128-028, RES-VIS-079): the GPU
// time of what is drawn between begin() and end() from timer queries (read a frame later, so
// the pipeline never stalls), the GPU memory where the driver reports it (NVX or ATI memory-info
// extensions), the process's resident memory, and the capabilities the visualization relies on
// with what is done without them.
#pragma once

#include "visualization/Performance.h"

#include <QOpenGLContext>
#include <QOpenGLFunctions_4_5_Core>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace resonant::render {

class GpuTimer {
public:
    // Needs a current context; false (and no GPU time) without timer queries.
    bool initialize(QOpenGLFunctions_4_5_Core& gl);
    void shutdown();
    bool available() const { return gl_ != nullptr; }
    void begin();
    void end();
    // The GPU time of the latest frame whose result is ready (s).
    std::optional<double> lastSeconds() const { return last_; }

private:
    void collect();

    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    std::array<GLuint, 4> queries_{};  // two frames in flight, a start and an end stamp each
    std::array<bool, 2> pending_{false, false};
    int current_ = 0;
    bool open_ = false;
    std::optional<double> last_;
};

struct GpuMemory {
    std::optional<std::size_t> total, available;  // bytes
    std::string source;                           // the extension that reported it, or why nothing did
};
GpuMemory queryGpuMemory(QOpenGLContext& context, QOpenGLFunctions_4_5_Core& gl);

// The process's resident set (bytes; 0 where the system does not say).
std::size_t processResidentBytes();

// What the visualization relies on, on this context: timer queries, a memory report, the 3D
// texture size its volumes need, instanced drawing.
std::vector<visualization::Capability> gpuCapabilities(QOpenGLContext& context, QOpenGLFunctions_4_5_Core& gl);

}  // namespace resonant::render
