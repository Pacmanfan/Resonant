// Draws a set of vector glyphs (visualization::GlyphSet) with GPU instancing
// (REQ-CHAT-20261128-014, RES-VIS-021, ADR-000254): one small mesh per shape - an arrow (shaft
// and head), a cone, a line, a camera-facing ribbon or a two-sided axis - drawn once per glyph,
// placed, turned and stretched in the vertex shader from four numbers per glyph (base,
// direction, length, colour value). Colour comes from the colour scale through the map's
// table, as in the scalar-field layer, or is one colour; opacity blends.
//
// Every layer has its own glyphs and style, so several vector fields (E and H, velocity and
// acceleration) are drawn together, each configured on its own. Changing the scale or the
// colour uploads only the colour table; new glyphs replace the instance buffer.
#pragma once

#include "RenderLayer.h"

#include "foundation/Result.h"
#include "visualization/ColorMap.h"
#include "visualization/Glyphs.h"

#include <optional>
#include <vector>

namespace resonant::render {

class GlyphLayer final : public RenderLayer {
public:
    Status setGlyphs(const visualization::GlyphSet& glyphs);
    // Colour by value through a resolved scale and its map ...
    Status setScale(const visualization::ColorScale& resolved, const visualization::ColorMap& map);
    // ... or one colour for every glyph.
    void setColor(const Eigen::Vector4f& color);
    void setVisible(bool visible) { visible_ = visible; }
    void clear();

    std::size_t glyphCount() const { return count_; }
    visualization::GlyphShape shape() const { return shape_; }
    int instanceUploads() const { return instanceUploads_; }
    int tableUploads() const { return tableUploads_; }

    bool initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders) override;
    void draw(const RenderContext& context) override;
    void shutdown() override;

private:
    void uploadShape();

    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    std::vector<float> instances_;  // base xyz, direction xyz, length, colour value
    std::size_t count_ = 0;
    visualization::GlyphShape shape_ = visualization::GlyphShape::Arrow;
    double width_ = 0.0;
    double opacity_ = 1.0;
    visualization::ColorScale scale_;
    visualization::ColorMap map_ = *visualization::findColorMap("viridis");
    std::optional<Eigen::Vector4f> color_;
    bool visible_ = true;
    bool instancesDirty_ = false, shapeDirty_ = true, tableDirty_ = true;
    visualization::GlyphShape uploadedShape_ = visualization::GlyphShape::Arrow;
    GLuint vertexArray_ = 0, shapeBuffer_ = 0, instanceBuffer_ = 0, tableTexture_ = 0;
    GLsizei shapeVertices_ = 0;
    GLenum mode_ = GL_TRIANGLES;
    int instanceUploads_ = 0, tableUploads_ = 0;
};

}  // namespace resonant::render
