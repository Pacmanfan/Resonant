// GPU performance infrastructure (REQ-CHAT-20261128-028, RES-VIS-078..080) through the real
// OpenGL pipeline: a population of a million particles and 300 000 glyphs is decimated to its
// budget with the decimation stated and drawn as one instanced draw each; the GPU time of a frame
// comes from timer queries read a frame later; GPU memory is reported where the driver can, and
// said missing where it cannot; the capabilities and their fallbacks are listed; the frame
// statistics assemble into one line. Measured times are printed, never asserted against a
// threshold (they are the machine's, not the program's).
#include "VisualizationRenderFixture.h"

#include "render/GlyphLayer.h"
#include "render/GpuDiagnostics.h"
#include "render/ParticleLayer.h"
#include "visualization/Glyphs.h"
#include "visualization/ParticleEncoding.h"
#include "visualization/Performance.h"

#include <QOpenGLVersionFunctionsFactory>

#include <chrono>
#include <cstdio>

using namespace resonant;
using namespace visualization_test;
namespace vis = resonant::visualization;

namespace {

std::shared_ptr<vis::ParticleDataset> population(std::size_t n)
{
    auto d = std::make_shared<vis::ParticleDataset>();
    d->name = "benchmark population";
    d->metadata.sourceSolver = "test.synthetic";
    d->metadata.sourceResult = "benchmark";
    d->metadata.quantity = {"position", "position", "m"};
    d->metadata.computedPrecision = "double";
    d->metadata.provenance = vis::Provenance::Synthetic;
    d->metadata.declareUnknown("uncertainty", "synthetic");
    d->metadata.declareUnknown("resolution", "synthetic");
    d->simulated = true;
    d->representation = "parcel";
    std::vector<double> x(n), y(n), z(n);
    // A deterministic spiral filling the unit disc.
    for (std::size_t i = 0; i < n; ++i) {
        const double r = std::sqrt((i + 0.5) / static_cast<double>(n)), a = 2.399963229728653 * static_cast<double>(i);
        x[i] = 0.9 * r * std::cos(a);
        y[i] = 0.9 * r * std::sin(a);
        z[i] = 0.0;
    }
    d->frames.push_back({0.0, n, {vis::ValueView::own(std::move(x)), vis::ValueView::own(std::move(y)), vis::ValueView::own(std::move(z))}});
    return d;
}

double seconds(std::chrono::steady_clock::time_point since)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

}  // namespace

class GpuPerformance : public VisualizationRender {};

TEST_F(GpuPerformance, LargePopulationsAreOneDrawWithinTheirBudgets)
{
    vis::Budget budget;
    budget.particles = 250'000;
    budget.glyphs = 100'000;
    // A million particles: every 4th drawn, and said so.
    const auto prepareStart = std::chrono::steady_clock::now();
    auto particles = population(1'000'000);
    vis::ParticleEncoding encoding;
    encoding.maximumParticles = budget.particles;
    encoding.radius = 0.002;
    auto view = vis::particleView(*particles, 0.0, encoding);
    ASSERT_TRUE(view) << view.message();
    const double prepared = seconds(prepareStart);
    EXPECT_EQ(view.value().positions.size(), 250'000u);
    bool stated = false;
    for (const std::string& n : view.value().notes)
        stated = stated || n == "every 4th particle drawn: 250 000 of 1 000 000 (budget 250 000)";
    EXPECT_TRUE(stated);
    auto* layer = add<render::ParticleLayer>();
    ASSERT_NE(layer, nullptr);
    ASSERT_TRUE(layer->setParticles(view.value(), render::ParticleShape::Points));
    layer->setColor(Eigen::Vector4f(0.9f, 0.8f, 0.3f, 1.0f));
    // 300 000 glyphs: every 3rd drawn, and said so.
    vis::GlyphSet glyphs;
    glyphs.shape = vis::GlyphShape::Line;
    glyphs.width = 0.001;
    for (int i = 0; i < 300'000; ++i) {
        const double a = 0.0001 * i;
        glyphs.glyphs.push_back({Vec3(0.5 * std::cos(a), 0.5 * std::sin(a), 0), Vec3(-std::sin(a), std::cos(a), 0), 0.01, 0.01, 0.0});
    }
    const vis::GlyphSet decimated = vis::decimateGlyphs(glyphs, budget.glyphs);
    EXPECT_EQ(decimated.glyphs.size(), 100'000u);
    ASSERT_FALSE(decimated.notes.empty());
    EXPECT_EQ(decimated.notes.back(), "every 3rd glyph drawn: 100 000 of 300 000 (budget 100 000)");
    auto* glyphLayer = add<render::GlyphLayer>();
    ASSERT_TRUE(glyphLayer->setGlyphs(decimated));
    glyphLayer->setColor(Eigen::Vector4f(0.3f, 0.8f, 0.9f, 1.0f));
    // Frames, timed on the CPU and the GPU.
    render::GpuTimer timer;
    const bool timed = timer.initialize(*QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_5_Core>(&context_));
    vis::FrameClock clock;
    for (int f = 0; f < 6; ++f) {
        const auto start = std::chrono::steady_clock::now();
        timer.begin();
        draw();
        timer.end();
        clock.frame(seconds(start));
    }
    EXPECT_EQ(layer->particleCount(), 250'000u);
    EXPECT_EQ(layer->instanceUploads(), 1);  // one buffer for the population, uploaded once
    EXPECT_EQ(glyphLayer->glyphCount(), 100'000u);
    EXPECT_TRUE(drawnNear(Vec3(0.5, 0.0, 0)));
    vis::FrameStats stats;
    stats.frameSeconds = clock.meanSeconds();
    stats.framesPerSecond = clock.framesPerSecond();
    stats.gpuSeconds = timed ? timer.lastSeconds() : std::nullopt;
    stats.cpuResidentBytes = render::processResidentBytes();
    stats.layerCount = 2;
    stats.layers.push_back({"particles", "particles", "1 000 000 particles", view.value().positions.size(), 250'000u * 36u, prepared, view.value().notes});
    stats.layers.push_back({"glyphs", "glyphs", "300 000 glyphs", decimated.glyphs.size(), 100'000u * 32u, 0.0, decimated.notes});
    std::printf("[ MEASURED ] %s\n", vis::summary(stats).c_str());
    EXPECT_GT(stats.cpuResidentBytes, 0u);
    timer.shutdown();
}

TEST_F(GpuPerformance, TheGpuTimeMemoryAndCapabilitiesAreReportedOrSaidMissing)
{
    auto& gl = *QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_4_5_Core>(&context_);
    render::GpuTimer timer;
    ASSERT_TRUE(timer.initialize(gl));
    EXPECT_FALSE(timer.lastSeconds());  // nothing measured yet
    for (int f = 0; f < 4; ++f) {
        timer.begin();
        draw();
        timer.end();
    }
    gl.glFinish();
    timer.begin();  // collects the previous frames' results
    timer.end();
    ASSERT_TRUE(timer.lastSeconds().has_value());
    EXPECT_GE(*timer.lastSeconds(), 0.0);
    timer.shutdown();
    const render::GpuMemory memory = render::queryGpuMemory(context_, gl);
    if (memory.total || memory.available)
        EXPECT_FALSE(memory.source.empty());
    else
        EXPECT_NE(memory.source.find("reports no GPU memory"), std::string::npos);
    const auto capabilities = render::gpuCapabilities(context_, gl);
    ASSERT_EQ(capabilities.size(), 4u);
    EXPECT_EQ(capabilities[0].feature, "GPU timer queries");
    EXPECT_TRUE(capabilities[0].available);
    EXPECT_TRUE(capabilities[3].available);  // instancing: core in OpenGL 4.5
    for (const std::string& notice : vis::fallbackNotices(capabilities))
        EXPECT_NE(notice.find("is not available on this GPU"), std::string::npos);
    std::printf("[ MEASURED ] GPU memory: %s; %zu fallback(s)\n", memory.source.c_str(), vis::fallbackNotices(capabilities).size());
}
