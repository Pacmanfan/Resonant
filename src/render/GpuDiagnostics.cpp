#include "GpuDiagnostics.h"

#include <QFile>

#include <unistd.h>

namespace resonant::render {

namespace {

constexpr GLenum kGpuMemoryTotalNvx = 0x9048;      // GPU_MEMORY_INFO_TOTAL_AVAILABLE_MEMORY_NVX (kB)
constexpr GLenum kGpuMemoryAvailableNvx = 0x9049;  // GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX (kB)
constexpr GLenum kTextureFreeMemoryAti = 0x87FC;   // TEXTURE_FREE_MEMORY_ATI (kB, 4 values)

}  // namespace

bool GpuTimer::initialize(QOpenGLFunctions_4_5_Core& gl)
{
    gl.glGenQueries(static_cast<GLsizei>(queries_.size()), queries_.data());
    for (GLuint q : queries_)
        if (q == 0)
            return false;
    gl_ = &gl;
    return true;
}

void GpuTimer::shutdown()
{
    if (gl_)
        gl_->glDeleteQueries(static_cast<GLsizei>(queries_.size()), queries_.data());
    queries_.fill(0);
    pending_ = {false, false};
    gl_ = nullptr;
    open_ = false;
}

void GpuTimer::collect()
{
    // The other frame's result, if it is ready (never waiting for it).
    const int other = 1 - current_;
    if (!pending_[static_cast<std::size_t>(other)])
        return;
    GLint ready = 0;
    gl_->glGetQueryObjectiv(queries_[static_cast<std::size_t>(2 * other + 1)], GL_QUERY_RESULT_AVAILABLE, &ready);
    if (!ready)
        return;
    GLuint64 start = 0, stop = 0;
    gl_->glGetQueryObjectui64v(queries_[static_cast<std::size_t>(2 * other)], GL_QUERY_RESULT, &start);
    gl_->glGetQueryObjectui64v(queries_[static_cast<std::size_t>(2 * other + 1)], GL_QUERY_RESULT, &stop);
    pending_[static_cast<std::size_t>(other)] = false;
    if (stop >= start)
        last_ = static_cast<double>(stop - start) * 1e-9;
}

void GpuTimer::begin()
{
    if (!gl_ || open_)
        return;
    collect();
    if (pending_[static_cast<std::size_t>(current_)])
        return;  // this slot's previous frame has not reported yet: skip timing this frame
    gl_->glQueryCounter(queries_[static_cast<std::size_t>(2 * current_)], GL_TIMESTAMP);
    open_ = true;
}

void GpuTimer::end()
{
    if (!gl_ || !open_)
        return;
    gl_->glQueryCounter(queries_[static_cast<std::size_t>(2 * current_ + 1)], GL_TIMESTAMP);
    pending_[static_cast<std::size_t>(current_)] = true;
    open_ = false;
    current_ = 1 - current_;
}

GpuMemory queryGpuMemory(QOpenGLContext& context, QOpenGLFunctions_4_5_Core& gl)
{
    GpuMemory m;
    while (gl.glGetError() != GL_NO_ERROR) {
    }
    if (context.hasExtension("GL_NVX_gpu_memory_info")) {
        GLint total = 0, available = 0;
        gl.glGetIntegerv(kGpuMemoryTotalNvx, &total);
        gl.glGetIntegerv(kGpuMemoryAvailableNvx, &available);
        if (gl.glGetError() == GL_NO_ERROR && total > 0) {
            m.total = static_cast<std::size_t>(total) * 1024u;
            m.available = static_cast<std::size_t>(available) * 1024u;
            m.source = "GL_NVX_gpu_memory_info";
            return m;
        }
    }
    if (context.hasExtension("GL_ATI_meminfo")) {
        GLint free[4] = {0, 0, 0, 0};
        gl.glGetIntegerv(kTextureFreeMemoryAti, free);
        if (gl.glGetError() == GL_NO_ERROR && free[0] > 0) {
            m.available = static_cast<std::size_t>(free[0]) * 1024u;  // the total is not reported
            m.source = "GL_ATI_meminfo (free texture memory only)";
            return m;
        }
    }
    m.source = "the driver reports no GPU memory (neither GL_NVX_gpu_memory_info nor GL_ATI_meminfo)";
    return m;
}

std::size_t processResidentBytes()
{
    QFile statm(QStringLiteral("/proc/self/statm"));
    if (!statm.open(QIODevice::ReadOnly))
        return 0;
    const QList<QByteArray> fields = statm.readAll().split(' ');
    if (fields.size() < 2)
        return 0;
    bool ok = false;
    const qulonglong pages = fields[1].trimmed().toULongLong(&ok);
    const long pageSize = ::sysconf(_SC_PAGESIZE);
    return ok && pageSize > 0 ? static_cast<std::size_t>(pages) * static_cast<std::size_t>(pageSize) : 0;
}

std::vector<visualization::Capability> gpuCapabilities(QOpenGLContext& context, QOpenGLFunctions_4_5_Core& gl)
{
    std::vector<visualization::Capability> out;
    GLint bits = 0;
    gl.glGetQueryiv(GL_TIMESTAMP, GL_QUERY_COUNTER_BITS, &bits);
    out.push_back({"GPU timer queries", bits > 0, "the GPU time of a frame is not shown (the CPU time is)"});
    const bool memory = context.hasExtension("GL_NVX_gpu_memory_info") || context.hasExtension("GL_ATI_meminfo");
    out.push_back({"a GPU memory report", memory, "GPU memory is not shown; each layer's own GPU bytes are"});
    GLint size3d = 0;
    gl.glGetIntegerv(GL_MAX_3D_TEXTURE_SIZE, &size3d);
    out.push_back({"3D textures of 512 samples per side", size3d >= 512,
                   "volumes are resampled to at most " + std::to_string(size3d) + " samples per side, and the legend says so"});
    // Instanced drawing is core in OpenGL 4.5: always there on a context the renderer accepts.
    out.push_back({"instanced drawing", true, ""});
    return out;
}

}  // namespace resonant::render
