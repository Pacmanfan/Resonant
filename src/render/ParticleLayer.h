// Draws a particle view (visualization::ParticleView) with GPU instancing (REQ-CHAT-20261128-016,
// RES-VIS-028, ADR-000257): every particle is one instance of a camera-facing quad that the
// fragment shader turns into a shaded sphere (with its true depth), a flat disc, a point, or a
// streak stretched along the particle's direction; colour through a colour scale's table (or the
// categories' colours), radius and opacity per particle; trails as lines that fade towards their
// oldest point. No object exists per particle: positions, radii and colours are one buffer.
//
// Directional and custom glyph shapes are drawn by the glyph layer from the same view
// (render::particleGlyphs).
//
// The draw time of the last frame is measured on the GPU (a timer query read one frame later,
// so the measurement never stalls the pipeline).
#pragma once

#include "GpuMesh.h"
#include "RenderLayer.h"

#include "foundation/Result.h"
#include "visualization/ColorMap.h"
#include "visualization/Glyphs.h"
#include "visualization/ParticleEncoding.h"

#include <optional>
#include <vector>

namespace resonant::render {

enum class ParticleShape { Spheres, Discs, Points, Streaks };

class ParticleLayer final : public RenderLayer {
public:
    Status setParticles(const visualization::ParticleView& view, ParticleShape shape = ParticleShape::Spheres);
    Status setScale(const visualization::ColorScale& resolved, const visualization::ColorMap& map);
    void setColor(const Eigen::Vector4f& color);
    void setVisible(bool visible) { visible_ = visible; }
    void clear();

    std::size_t particleCount() const { return count_; }
    ParticleShape shape() const { return shape_; }
    int instanceUploads() const { return instanceUploads_; }
    // GPU time of the last measured draw, ms (nothing before one was measured or without timer queries).
    std::optional<double> lastDrawMilliseconds() const { return lastDraw_; }

    bool initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders) override;
    void draw(const RenderContext& context) override;
    void shutdown() override;

private:
    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    std::vector<float> instances_;  // position xyz, radius, colour value, opacity, direction xyz
    std::vector<LineBuffer::Vertex> trailVertices_;
    std::size_t count_ = 0;
    ParticleShape shape_ = ParticleShape::Spheres;
    visualization::ColorScale scale_;
    visualization::ColorMap map_ = *visualization::findColorMap("viridis");
    int categories_ = 0;
    std::optional<Eigen::Vector4f> color_;
    bool visible_ = true;
    bool instancesDirty_ = false, tableDirty_ = true, trailsDirty_ = false;
    GLuint vertexArray_ = 0, quadBuffer_ = 0, instanceBuffer_ = 0, tableTexture_ = 0;
    GLuint queries_[2] = {0, 0};
    int queryIndex_ = 0;
    bool queryPending_[2] = {false, false};
    std::optional<double> lastDraw_;
    std::unique_ptr<LineBuffer> trails_;
    int instanceUploads_ = 0;
};

// The particles of a view as glyphs (directional particles, custom shapes): one glyph per
// particle with a direction, `length` metres long (0: four radii).
visualization::GlyphSet particleGlyphs(const visualization::ParticleView& view, visualization::GlyphShape shape, double length = 0.0);

}  // namespace resonant::render
