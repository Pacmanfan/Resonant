// Visualization benchmarks (REQ-CHAT-20261128-032, RES-VIS-092): datasets of increasing size -
// planar scalar fields, volumes, particle populations and glyph sets - drawn through the real
// render layers; for each: the data preparation time, the first frame (with its upload), the
// steady frame time and rate, the GPU time from timer queries, the GPU bytes the layer holds, the
// process's resident memory and the latency of an interaction (a colour-scale change to the next
// finished frame). Results are measurements of the machine they run on: they are printed and,
// with RESONANT_VIS_BENCHMARK_OUT set, written as JSON - never compared with a threshold.
//
// The benchmark runs only when RESONANT_VIS_BENCHMARK=1 (it is skipped in the t2 tier).
#include "VisualizationRenderFixture.h"

#include "render/GlyphLayer.h"
#include "render/GpuDiagnostics.h"
#include "render/ParticleLayer.h"
#include "render/ScalarFieldLayer.h"
#include "render/VolumeLayer.h"
#include "visualization/ColorMap.h"
#include "visualization/Glyphs.h"
#include "visualization/ParticleEncoding.h"
#include "visualization/Performance.h"
#include "visualization/TransferFunction.h"

#include <QOpenGLVersionFunctionsFactory>

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;
using Clock = std::chrono::steady_clock;

namespace {

double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

vis::Metadata metadata(const std::string& unit)
{
    vis::Metadata m;
    m.sourceSolver = "benchmark.synthetic";
    m.sourceResult = "benchmark";
    m.quantity = {"value", "value", unit};
    m.computedPrecision = "single";
    m.provenance = vis::Provenance::Synthetic;
    m.declareUnknown("uncertainty", "synthetic");
    m.declareUnknown("resolution", "synthetic");
    return m;
}

std::shared_ptr<vis::FieldDataset> grid(int n, int dims)
{
    vis::StructuredGrid g;
    g.origin = Vec3(-1, -1, dims == 3 ? -1 : 0);
    g.axisU = Vec3(2, 0, 0);
    g.axisV = Vec3(0, 2, 0);
    g.axisW = dims == 3 ? Vec3(0, 0, 2) : Vec3::Zero();
    g.nu = g.nv = n;
    g.nw = dims == 3 ? n : 1;
    auto d = std::make_shared<vis::FieldDataset>();
    d->name = "benchmark field";
    d->metadata = metadata("Pa");
    d->metadata.spacing = 2.0 / (n - 1);
    d->geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    std::vector<float> v(g.pointCount());
    for (std::size_t i = 0; i < v.size(); ++i) {
        const Vec3 p = d->geometry->position(i);
        v[i] = static_cast<float>(std::exp(-3.0 * p.squaredNorm()) * std::cos(6.0 * p.x()));
    }
    d->frames.push_back({0.0, {vis::ValueView::own(std::move(v))}});
    return d;
}

std::shared_ptr<vis::ParticleDataset> particles(std::size_t n)
{
    auto d = std::make_shared<vis::ParticleDataset>();
    d->name = "benchmark particles";
    d->metadata = metadata("m");
    d->simulated = true;
    d->representation = "parcel";
    std::vector<double> x(n), y(n), z(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double r = std::cbrt((i + 0.5) / static_cast<double>(n)), a = 2.399963229728653 * static_cast<double>(i),
                     h = 1.0 - 2.0 * (i + 0.5) / static_cast<double>(n);
        x[i] = 0.9 * r * std::sqrt(1.0 - h * h) * std::cos(a);
        y[i] = 0.9 * r * std::sqrt(1.0 - h * h) * std::sin(a);
        z[i] = 0.9 * r * h;
    }
    d->frames.push_back({0.0, n, {vis::ValueView::own(std::move(x)), vis::ValueView::own(std::move(y)), vis::ValueView::own(std::move(z))}});
    return d;
}

}  // namespace

class VisualizationBenchmark : public VisualizationRender {
protected:
    struct Case {
        std::string technique, dimensions;
        std::size_t items = 0, gpuBytes = 0;
        double prepare = 0.0, firstFrame = 0.0, frame = 0.0, rate = 0.0, latency = 0.0;
        std::optional<double> gpu;
        std::size_t residentBefore = 0, residentAfter = 0;
    };

    // Draws `frames` frames; returns the mean CPU frame time (to completion) and the last GPU time.
    std::pair<double, std::optional<double>> frames(int count)
    {
        auto& gl = *QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_5_Core>(&context_);
        render::GpuTimer timer;
        const bool timed = timer.initialize(gl);
        vis::FrameClock clock(static_cast<std::size_t>(count));
        for (int f = 0; f < count; ++f) {
            const auto start = Clock::now();
            timer.begin();
            draw();
            timer.end();
            gl.glFinish();
            clock.frame(since(start));
        }
        timer.begin();
        timer.end();
        std::optional<double> gpu = timed ? timer.lastSeconds() : std::nullopt;
        timer.shutdown();
        return {clock.meanSeconds(), gpu};
    }

    void record(Case c)
    {
        std::printf("[ MEASURED ] %-10s %-24s items %9zu  prepare %8.3f s  first frame %8.3f s  frame %8.4f s (%6.1f fps)  GPU %s  layer GPU %s  "
                    "process %s -> %s  scale change %8.4f s\n",
                    c.technique.c_str(), c.dimensions.c_str(), c.items, c.prepare, c.firstFrame, c.frame, c.rate,
                    c.gpu ? (std::to_string(*c.gpu * 1e3) + " ms").c_str() : "not measured", vis::formatBytes(c.gpuBytes).c_str(),
                    vis::formatBytes(c.residentBefore).c_str(), vis::formatBytes(c.residentAfter).c_str(), c.latency);
        results_.push_back({{"technique", c.technique},
                            {"dimensions", c.dimensions},
                            {"items", c.items},
                            {"gpuBytes", c.gpuBytes},
                            {"prepareSeconds", c.prepare},
                            {"firstFrameSeconds", c.firstFrame},
                            {"frameSeconds", c.frame},
                            {"framesPerSecond", c.rate},
                            {"gpuSeconds", c.gpu ? nlohmann::json(*c.gpu) : nlohmann::json()},
                            {"residentBytesBefore", c.residentBefore},
                            {"residentBytesAfter", c.residentAfter},
                            {"scaleChangeSeconds", c.latency}});
    }

    void TearDown() override
    {
        if (const char* out = std::getenv("RESONANT_VIS_BENCHMARK_OUT"); out && !results_.empty()) {
            auto& gl = *QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_5_Core>(&context_);
            const auto memory = render::queryGpuMemory(context_, gl);
            nlohmann::json report{{"format", "resonant.vis-benchmark"},
                                  {"version", 1},
                                  {"renderer", renderer_.contextDescription()},
                                  {"viewport", {kSize, kSize}},
                                  {"gpuMemory", memory.source},
                                  {"cases", results_}};
            std::ofstream(out) << report.dump(1) << "\n";
        }
        VisualizationRender::TearDown();
    }

    nlohmann::json results_ = nlohmann::json::array();
};

TEST_F(VisualizationBenchmark, DatasetsOfIncreasingSize)
{
    if (const char* on = std::getenv("RESONANT_VIS_BENCHMARK"); !on || std::string(on) != "1")
        GTEST_SKIP() << "set RESONANT_VIS_BENCHMARK=1 to run the visualization benchmark";
    const vis::ColorMap& viridis = *vis::findColorMap("viridis");
    const vis::ColorMap& gray = *vis::findColorMap("gray");
    const auto fixed = [](double lo, double hi) {
        vis::ColorScale s;
        s.automaticRange = false;
        s.minimum = lo;
        s.maximum = hi;
        return s;
    };
    // Planar scalar fields.
    for (int n : {128, 512, 2048}) {
        auto* layer = add<render::ScalarFieldLayer>();
        Case c{"colour map", std::to_string(n) + " x " + std::to_string(n) + " grid"};
        c.residentBefore = render::processResidentBytes();
        const auto t0 = Clock::now();
        auto d = grid(n, 2);
        ASSERT_TRUE(layer->setDataset(d));
        ASSERT_TRUE(layer->setScale(fixed(-1, 1), viridis));
        c.prepare = since(t0);
        const auto t1 = Clock::now();
        frames(1);
        c.firstFrame = since(t1);
        std::tie(c.frame, c.gpu) = frames(10);
        c.rate = c.frame > 0 ? 1.0 / c.frame : 0.0;
        const auto t2 = Clock::now();
        ASSERT_TRUE(layer->setScale(fixed(-1, 1), gray));
        frames(1);
        c.latency = since(t2);
        c.items = d->tupleCount();
        c.gpuBytes = d->tupleCount() * 5;  // a float value and a mask byte per sample
        c.residentAfter = render::processResidentBytes();
        record(c);
        layer->clear();
        layer->setVisible(false);
    }
    // Volumes.
    for (int n : {64, 128, 256}) {
        auto* layer = add<render::VolumeLayer>();
        Case c{"volume", std::to_string(n) + "^3 grid"};
        c.residentBefore = render::processResidentBytes();
        const auto t0 = Clock::now();
        auto d = grid(n, 3);
        ASSERT_TRUE(layer->setDataset(d));
        auto tf = vis::transferPreset("transparent-density", fixed(0, 1));
        ASSERT_TRUE(tf);
        render::VolumeDisplay display;
        display.transfer = render::displayTransfer(tf.value(), viridis);
        layer->setDisplay(display);
        c.prepare = since(t0);
        const auto t1 = Clock::now();
        frames(1);
        c.firstFrame = since(t1);
        std::tie(c.frame, c.gpu) = frames(5);
        c.rate = c.frame > 0 ? 1.0 / c.frame : 0.0;
        const auto t2 = Clock::now();
        display.transfer = render::displayTransfer(tf.value(), gray);
        layer->setDisplay(display);
        frames(1);
        c.latency = since(t2);
        c.items = d->tupleCount();
        c.gpuBytes = layer->gpuBytes();
        c.residentAfter = render::processResidentBytes();
        record(c);
        display.visible = false;
        layer->setDisplay(display);
    }
    // Particle populations (spheres), within the default budget.
    for (std::size_t n : {std::size_t(10'000), std::size_t(100'000), std::size_t(1'000'000)}) {
        auto* layer = add<render::ParticleLayer>();
        Case c{"particles", std::to_string(n) + " particles"};
        c.residentBefore = render::processResidentBytes();
        const auto t0 = Clock::now();
        auto p = particles(n);
        vis::ParticleEncoding e;
        e.radius = 0.6 / std::cbrt(static_cast<double>(n));
        e.maximumParticles = vis::Budget{}.particles;
        auto view = vis::particleView(*p, 0.0, e);
        ASSERT_TRUE(view) << view.message();
        ASSERT_TRUE(layer->setParticles(view.value(), render::ParticleShape::Spheres));
        layer->setColor(Eigen::Vector4f(0.9f, 0.7f, 0.3f, 1.0f));
        c.prepare = since(t0);
        const auto t1 = Clock::now();
        frames(1);
        c.firstFrame = since(t1);
        std::tie(c.frame, c.gpu) = frames(5);
        c.rate = c.frame > 0 ? 1.0 / c.frame : 0.0;
        const auto t2 = Clock::now();
        ASSERT_TRUE(layer->setScale(fixed(0, 1), gray));
        frames(1);
        c.latency = since(t2);
        c.items = layer->particleCount();
        c.gpuBytes = layer->particleCount() * 36;
        c.residentAfter = render::processResidentBytes();
        record(c);
        layer->setVisible(false);
    }
    // Glyph sets (arrows).
    for (int n : {64, 256, 512}) {
        auto* layer = add<render::GlyphLayer>();
        Case c{"glyphs", std::to_string(n) + " x " + std::to_string(n) + " arrows"};
        c.residentBefore = render::processResidentBytes();
        const auto t0 = Clock::now();
        vis::GlyphSet set;
        set.shape = vis::GlyphShape::Arrow;
        set.width = 0.5 / n;
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                const Vec3 p(-1.0 + 2.0 * (i + 0.5) / n, -1.0 + 2.0 * (j + 0.5) / n, 0.0);
                set.glyphs.push_back({p, Vec3(-p.y(), p.x(), 0).normalized(), 1.5 / n, p.norm(), p.norm()});
            }
        set = vis::decimateGlyphs(set, vis::Budget{}.glyphs);
        ASSERT_TRUE(layer->setGlyphs(set));
        ASSERT_TRUE(layer->setScale(fixed(0, 1.5), viridis));
        c.prepare = since(t0);
        const auto t1 = Clock::now();
        frames(1);
        c.firstFrame = since(t1);
        std::tie(c.frame, c.gpu) = frames(5);
        c.rate = c.frame > 0 ? 1.0 / c.frame : 0.0;
        const auto t2 = Clock::now();
        ASSERT_TRUE(layer->setScale(fixed(0, 1.5), gray));
        frames(1);
        c.latency = since(t2);
        c.items = layer->glyphCount();
        c.gpuBytes = layer->glyphCount() * 32;
        c.residentAfter = render::processResidentBytes();
        record(c);
        layer->setVisible(false);
    }
    EXPECT_FALSE(results_.empty());
}
