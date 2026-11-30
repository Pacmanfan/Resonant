// Draws a real scalar dataset of the visualization model through a colour scale
// (REQ-CHAT-20261128-013, RES-VIS-018, ADR-000253): a planar structured grid as one textured
// rectangle, the triangles and quadrilaterals of a surface mesh as triangles, and contour lines
// over them.
//
// Values are interpolated, never colours: the fragment shader reads the value at the fragment
// (the grid texture filtered linearly for linear point data, nearest for nearest point data and
// for cell data; barycentric on triangles; bilinear from the four corners on quadrilaterals,
// exact for parallelograms) and maps it through the scale's range, scaling (linear,
// logarithmic, symmetric), discrete bands, thresholds and opacity, and the colour map held as
// a 256-entry texture. Masked samples are not drawn; with linear interpolation a fragment next
// to a masked sample is not drawn either (as the data model's probes refuse it).
//
// The values are uploaded once (single precision); a new frame of the same geometry replaces
// them in place; a change of scale, map or camera uploads nothing but the colour table.
//
// A complex scalar (harmonic phasors) is drawn as phase and magnitude together
// (REQ-CHAT-20261128-020, RES-VIS-042): the real and imaginary parts are interpolated (the
// phasor, never its phase, which wraps), and per fragment the hue is the phase (plus an offset,
// wrapped to (-pi, pi]) through a cyclic map, the brightness the magnitude over its scale, and
// optionally the opacity the magnitude too.
#pragma once

#include "GpuMesh.h"
#include "RenderLayer.h"

#include "foundation/Result.h"
#include "visualization/ColorMap.h"
#include "visualization/Contours.h"
#include "visualization/FieldDataset.h"

#include <memory>
#include <vector>

namespace resonant::render {

// How a complex scalar is drawn.
struct PhaseView {
    visualization::ColorScale magnitude;  // resolved on |P|: its range (linear or logarithmic) sets the brightness
    double phaseOffset = 0.0;             // rad, added to the phase before wrapping (a different reference)
    bool opacityFromAmplitude = false;    // the opacity follows the brightness too
};

class ScalarFieldLayer final : public RenderLayer {
public:
    // A real scalar dataset on a planar grid or a triangle / quadrilateral surface mesh, and the
    // frame to show; or a complex scalar there (drawn as phase and magnitude). Refused (and
    // nothing drawn) otherwise, with the reason.
    Status setDataset(std::shared_ptr<const visualization::FieldDataset> dataset, std::size_t frame = 0);
    // A resolved scale (visualization::resolve) and its map.
    Status setScale(const visualization::ColorScale& resolved, const visualization::ColorMap& map);
    // The phase-and-magnitude view of a complex dataset, with the cyclic map of the phase.
    Status setPhaseView(const PhaseView& view, const visualization::ColorMap& cyclic);
    bool complexMode() const { return complex_; }
    void setContours(const visualization::ContourSet& contours, const Eigen::Vector4f& color = Eigen::Vector4f(0.05f, 0.05f, 0.05f, 1.0f));
    void clear();
    void setVisible(bool visible) { visible_ = visible; }
    bool visible() const { return visible_; }

    const visualization::FieldDataset* dataset() const { return dataset_.get(); }
    std::size_t frame() const { return frame_; }
    const visualization::ColorScale& scale() const { return scale_; }
    // GPU work so far (for verifying that a scale change uploads only the colour table).
    int valueUploads() const { return valueUploads_; }
    int geometryUploads() const { return geometryUploads_; }
    int tableUploads() const { return tableUploads_; }

    bool initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders) override;
    void draw(const RenderContext& context) override;
    void shutdown() override;

private:
    void upload();
    void uploadTable();

    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    std::shared_ptr<const visualization::FieldDataset> dataset_;
    std::size_t frame_ = 0;
    visualization::ColorScale scale_;
    visualization::ColorMap map_ = *visualization::findColorMap("viridis");
    visualization::ColorMap phaseMap_ = *visualization::findColorMap("phase-circle");
    bool visible_ = true;
    bool geometryDirty_ = false, valuesDirty_ = false, tableDirty_ = true;
    bool grid_ = false, hasMask_ = false, complex_ = false;
    PhaseView phase_;
    std::vector<LineBuffer::Vertex> contourVertices_;
    bool contoursDirty_ = false;
    int textureSize_[2] = {0, 0};
    int textureChannels_ = 0;
    GLuint valueTexture_ = 0, maskTexture_ = 0, tableTexture_ = 0;
    GLuint vertexArray_ = 0, vertexBuffer_ = 0;
    GLsizei vertexCount_ = 0;
    std::unique_ptr<LineBuffer> contours_;
    int valueUploads_ = 0, geometryUploads_ = 0, tableUploads_ = 0;
};

}  // namespace resonant::render
