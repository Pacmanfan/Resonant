#include "visualization/Performance.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>

namespace resonant::visualization {

namespace {

std::string fixed(double v, int digits)
{
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%.*f", digits, v);
    return buffer;
}

// 1234567 -> "1 234 567"
std::string grouped(std::size_t n)
{
    std::string digits = std::to_string(n), out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0)
            out += ' ';
        out += digits[i];
    }
    return out;
}

}  // namespace

std::string formatBytes(std::size_t bytes)
{
    const double b = static_cast<double>(bytes);
    if (b >= 1024.0 * 1024.0 * 1024.0)
        return fixed(b / (1024.0 * 1024.0 * 1024.0), 2) + " GB";
    if (b >= 1024.0 * 1024.0)
        return fixed(b / (1024.0 * 1024.0), 0) + " MB";
    if (b >= 1024.0)
        return fixed(b / 1024.0, 0) + " kB";
    return std::to_string(bytes) + " B";
}

nlohmann::json toJson(const FrameStats& s)
{
    nlohmann::json layers = nlohmann::json::array();
    for (const LayerCost& l : s.layers)
        layers.push_back({{"layer", l.layer},
                          {"technique", l.technique},
                          {"dimensions", l.dimensions},
                          {"items", l.items},
                          {"gpuBytes", l.gpuBytes},
                          {"prepareSeconds", l.prepareSeconds},
                          {"notices", l.notices}});
    nlohmann::json j{{"frameSeconds", s.frameSeconds},
                     {"framesPerSecond", s.framesPerSecond},
                     {"cpuResidentBytes", s.cpuResidentBytes},
                     {"layerCount", s.layerCount},
                     {"layers", layers},
                     {"notices", s.notices}};
    j["gpuSeconds"] = s.gpuSeconds ? nlohmann::json(*s.gpuSeconds) : nlohmann::json();
    j["gpuMemoryTotal"] = s.gpuMemoryTotal ? nlohmann::json(*s.gpuMemoryTotal) : nlohmann::json();
    j["gpuMemoryAvailable"] = s.gpuMemoryAvailable ? nlohmann::json(*s.gpuMemoryAvailable) : nlohmann::json();
    return j;
}

std::string summary(const FrameStats& s)
{
    std::string out = fixed(s.framesPerSecond, 1) + " fps; frame " + fixed(s.frameSeconds * 1e3, 1) + " ms";
    out += s.gpuSeconds ? " (GPU " + fixed(*s.gpuSeconds * 1e3, 2) + " ms)" : " (GPU time not measured)";
    out += "; " + std::to_string(s.layerCount) + (s.layerCount == 1 ? " layer" : " layers");
    std::size_t held = 0;
    for (const LayerCost& l : s.layers)
        held += l.gpuBytes;
    out += "; layers hold " + formatBytes(held) + " on the GPU";
    if (s.gpuMemoryTotal && s.gpuMemoryAvailable)
        out += "; GPU memory " + formatBytes(*s.gpuMemoryTotal - std::min(*s.gpuMemoryTotal, *s.gpuMemoryAvailable)) + " used of " +
               formatBytes(*s.gpuMemoryTotal);
    else
        out += "; GPU memory not reported by the driver";
    out += "; process " + formatBytes(s.cpuResidentBytes);
    return out;
}

void FrameClock::frame(double seconds)
{
    if (!(seconds > 0.0) || !std::isfinite(seconds))
        return;
    times_.push_back(seconds);
    while (times_.size() > window_)
        times_.pop_front();
}

double FrameClock::meanSeconds() const
{
    return times_.empty() ? 0.0 : std::accumulate(times_.begin(), times_.end(), 0.0) / static_cast<double>(times_.size());
}

double FrameClock::framesPerSecond() const
{
    const double mean = meanSeconds();
    return mean > 0.0 ? 1.0 / mean : 0.0;
}

nlohmann::json toJson(const Budget& b)
{
    return {{"particles", b.particles},     {"glyphs", b.glyphs},           {"voxels", b.voxels},
            {"triangles", b.triangles},     {"gpuBytes", b.gpuBytes},       {"streamlines", b.streamlines},
            {"streamlinePoints", b.streamlinePoints}};
}

Budget budgetFromJson(const nlohmann::json& v)
{
    Budget b;
    if (!v.is_object())
        return b;
    b.particles = v.value("particles", b.particles);
    b.glyphs = v.value("glyphs", b.glyphs);
    b.voxels = v.value("voxels", b.voxels);
    b.triangles = v.value("triangles", b.triangles);
    b.gpuBytes = v.value("gpuBytes", b.gpuBytes);
    b.streamlines = v.value("streamlines", b.streamlines);
    b.streamlinePoints = v.value("streamlinePoints", b.streamlinePoints);
    return b;
}

Decimation decimate(std::size_t count, std::size_t budget, std::string_view what)
{
    Decimation d;
    d.total = count;
    budget = std::max<std::size_t>(budget, 1);
    d.stride = count > budget ? (count + budget - 1) / budget : 1;
    d.kept = d.stride > 1 ? (count + d.stride - 1) / d.stride : count;
    if (d.stride > 1)
        d.notice = "every " + std::to_string(d.stride) + (d.stride == 2 ? "nd " : d.stride == 3 ? "rd " : "th ") + std::string(what) + " drawn: " +
                   grouped(d.kept) + " of " + grouped(d.total) + " (budget " + grouped(budget) + ")";
    return d;
}

VolumeResolution volumeResolution(int nu, int nv, int nw, std::size_t budget)
{
    VolumeResolution r;
    r.nu = std::max(nu, 1);
    r.nv = std::max(nv, 1);
    r.nw = std::max(nw, 1);
    budget = std::max<std::size_t>(budget, 1);
    const auto voxels = [&](int f) {
        const auto n = [f](int m) { return static_cast<std::size_t>((m - 1) / f + 1); };
        return n(r.nu) * n(r.nv) * n(r.nw);
    };
    const std::size_t full = voxels(1);
    while (voxels(r.factor) > budget && r.factor < std::max({r.nu, r.nv, r.nw}))
        ++r.factor;
    if (r.factor > 1) {
        const int f = r.factor;
        const int fu = (r.nu - 1) / f + 1, fv = (r.nv - 1) / f + 1, fw = (r.nw - 1) / f + 1;
        r.notice = "volume sampled every " + std::to_string(f) + " voxels: " + std::to_string(fu) + " x " + std::to_string(fv) + " x " +
                   std::to_string(fw) + " of " + std::to_string(r.nu) + " x " + std::to_string(r.nv) + " x " + std::to_string(r.nw) + " (" +
                   grouped(full) + " voxels, budget " + grouped(budget) + ")";
        r.nu = fu;
        r.nv = fv;
        r.nw = fw;
    }
    return r;
}

std::string_view toString(Quality q)
{
    switch (q) {
    case Quality::Draft: return "draft";
    case Quality::Normal: return "normal";
    case Quality::High: return "high";
    }
    return "normal";
}

std::optional<Quality> qualityFromString(std::string_view text)
{
    for (Quality q : {Quality::Draft, Quality::Normal, Quality::High})
        if (text == toString(q))
            return q;
    return std::nullopt;
}

QualitySettings qualitySettings(Quality q)
{
    QualitySettings s;
    switch (q) {
    case Quality::Draft:
        s.volumeStepsPerVoxel = 0.5;
        s.sphereSubdivision = 1;
        s.licResolution = 128;
        s.isosurfaceStride = 2;
        s.statement = "draft quality: half the ray steps per voxel, coarse spheres, 128-texel LIC, isosurfaces from every 2nd sample";
        break;
    case Quality::Normal:
        s.statement = "normal quality: one ray step per voxel, 256-texel LIC, isosurfaces from every sample";
        break;
    case Quality::High:
        s.volumeStepsPerVoxel = 2.0;
        s.sphereSubdivision = 3;
        s.licResolution = 512;
        s.statement = "high quality: two ray steps per voxel, fine spheres, 512-texel LIC";
        break;
    }
    return s;
}

std::vector<std::string> fallbackNotices(const std::vector<Capability>& capabilities)
{
    std::vector<std::string> out;
    for (const Capability& c : capabilities)
        if (!c.available)
            out.push_back(c.feature + " is not available on this GPU: " + c.fallback);
    return out;
}

}  // namespace resonant::visualization
