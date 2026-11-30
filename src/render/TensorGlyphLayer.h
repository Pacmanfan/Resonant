// Draws tensor glyphs (visualization::TensorGlyphSet) with GPU instancing
// (REQ-CHAT-20261128-019, RES-VIS-041, ADR-000262): a unit icosphere (ellipsoids) or three
// cylinders along the axes (principal axes), placed, turned and stretched by each glyph's centre,
// eigenvector frame and half-axes; the colour of a surface point is the tensor's normal
// component n^T T n in the direction of that point (the signed principal value on each axis),
// through a diverging map symmetric about zero, so tension and compression read apart.
#pragma once

#include "RenderLayer.h"

#include "foundation/Result.h"
#include "visualization/ColorMap.h"
#include "visualization/TensorGlyphs.h"

#include <vector>

namespace resonant::render {

class TensorGlyphLayer final : public RenderLayer {
public:
    Status setGlyphs(const visualization::TensorGlyphSet& glyphs);
    // The largest |principal value| at the ends of the diverging map (0: the set's largest).
    Status setScale(double largest, const visualization::ColorMap& map);
    void setVisible(bool visible) { visible_ = visible; }
    std::size_t glyphCount() const { return count_; }

    bool initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders) override;
    void draw(const RenderContext& context) override;
    void shutdown() override;

private:
    void uploadShape();

    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    std::vector<float> instances_;  // centre xyz, axes (3 x 3, columns, scaled by radii), values xyz
    std::size_t count_ = 0;
    visualization::TensorGlyphShape shape_ = visualization::TensorGlyphShape::Ellipsoid, uploadedShape_ = visualization::TensorGlyphShape::Ellipsoid;
    double largest_ = 1.0;
    visualization::ColorMap map_ = *visualization::findColorMap("blue-white-red");
    bool visible_ = true, instancesDirty_ = false, shapeDirty_ = true, tableDirty_ = true;
    GLuint vertexArray_ = 0, shapeBuffer_ = 0, instanceBuffer_ = 0, tableTexture_ = 0;
    GLsizei shapeVertices_ = 0;
};

}  // namespace resonant::render
