#include "ScalarFieldLayer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace resonant::render {

namespace vis = visualization;

namespace {

const char* const kVertex = R"(#version 450 core
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec4 inCorners;
layout(location = 2) in vec2 inNatural;
layout(location = 3) in float inQuad;
layout(location = 4) in float inValid;
layout(location = 5) in vec2 inCoord;
layout(location = 6) in vec4 inCornersIm;
uniform mat4 uViewProjection;
out vec4 vCorners;
out vec2 vNatural;
out float vQuad;
out float vValid;
out vec2 vCoord;
out vec4 vCornersIm;
void main()
{
    vCorners = inCorners;
    vCornersIm = inCornersIm;
    vNatural = inNatural;
    vQuad = inQuad;
    vValid = inValid;
    vCoord = inCoord;
    gl_Position = uViewProjection * vec4(inPosition, 1.0);
}
)";

const char* const kFragment = R"(#version 450 core
in vec4 vCorners;
in vec2 vNatural;
in float vQuad;
in float vValid;
in vec2 vCoord;
in vec4 vCornersIm;
uniform int uMode;            // 0: grid texture, 1: mesh vertices
uniform sampler2D uValues;
uniform sampler2D uMask;
uniform int uHasMask;
uniform float uMaskLimit;     // a fragment is drawn when its validity reaches this
uniform sampler1D uTable;
uniform float uMinimum;
uniform float uMaximum;
uniform int uLogarithmic;
uniform int uCyclic;
uniform int uBands;
uniform int uHasBelow;
uniform int uHasAbove;
uniform float uBelow;
uniform float uAbove;
uniform float uOpacity;
uniform int uCategories;
uniform int uStops;
uniform int uQualitative;
uniform int uComplex;
uniform float uPhaseOffset;
uniform int uAmplitudeOpacity;
out vec4 outColor;
float bilinear(vec4 c)
{
    float s = vNatural.x, t = vNatural.y;
    return 0.25 * ((1.0 - s) * (1.0 - t) * c.x + (1.0 + s) * (1.0 - t) * c.y + (1.0 + s) * (1.0 + t) * c.z + (1.0 - s) * (1.0 + t) * c.w);
}
void main()
{
    float v;
    float im = 0.0;
    float valid;
    if (uMode == 0) {
        vec2 stored = texture(uValues, vCoord).rg;
        v = stored.r;
        im = stored.g;
        valid = uHasMask != 0 ? texture(uMask, vCoord).r : 1.0;
    } else {
        if (vQuad > 0.5) {
            v = bilinear(vCorners);
            im = bilinear(vCornersIm);
        } else {
            v = vCorners.x;
            im = vCornersIm.x;
        }
        valid = vValid;
    }
    if (valid < uMaskLimit)
        discard;
    if (uComplex != 0) {
        const float pi = 3.14159265358979;
        float magnitude = length(vec2(v, im));
        float phase = atan(im, v) + uPhaseOffset;
        float hue = fract((phase + pi) / (2.0 * pi));
        float b;
        if (uLogarithmic != 0)
            b = magnitude > 0.0 && uMaximum > uMinimum ? log(magnitude / uMinimum) / log(uMaximum / uMinimum) : 0.0;
        else
            b = uMaximum > uMinimum ? (magnitude - uMinimum) / (uMaximum - uMinimum) : 1.0;
        b = clamp(b, 0.0, 1.0);
        vec3 c = texture(uTable, hue * (255.0 / 256.0) + 0.5 / 256.0).rgb;
        outColor = vec4(c * b, uAmplitudeOpacity != 0 ? uOpacity * b : uOpacity);
        return;
    }
    if ((uHasBelow != 0 && v < uBelow) || (uHasAbove != 0 && v > uAbove))
        discard;
    float t;
    if (uCategories > 0) {
        float i = floor(v + 0.5);
        t = uQualitative != 0 ? (mod(i, float(uStops)) + 0.5) / float(uStops) : (uCategories > 1 ? i / float(uCategories - 1) : 0.5);
    } else {
        if (uLogarithmic != 0) {
            if (v <= 0.0)
                discard;
            t = uMaximum > uMinimum ? log(v / uMinimum) / log(uMaximum / uMinimum) : 0.5;
        } else {
            t = uMaximum > uMinimum ? (v - uMinimum) / (uMaximum - uMinimum) : 0.5;
        }
        t = uCyclic != 0 ? fract(t) : clamp(t, 0.0, 1.0);
        if (uBands > 1)
            t = (min(floor(t * float(uBands)), float(uBands - 1)) + 0.5) / float(uBands);
    }
    outColor = vec4(texture(uTable, t * (255.0 / 256.0) + 0.5 / 256.0).rgb, uOpacity);
}
)";

struct Vertex {
    float position[3];
    float corners[4];
    float natural[2];
    float quad;
    float valid;
    float coord[2];
    float cornersIm[4];
};

Vertex vertexAt(const Vec3& p)
{
    Vertex v{};
    v.position[0] = static_cast<float>(p.x());
    v.position[1] = static_cast<float>(p.y());
    v.position[2] = static_cast<float>(p.z());
    v.valid = 1.0f;
    return v;
}

const int kQuadNatural[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};

// The two sampled axes of a planar grid.
std::array<int, 2> planeAxes(const vis::StructuredGrid& g)
{
    std::array<int, 2> axes{0, 1};
    int k = 0;
    const int n[3] = {g.nu, g.nv, g.nw};
    for (int a = 0; a < 3 && k < 2; ++a)
        if (n[a] > 1)
            axes[static_cast<std::size_t>(k++)] = a;
    return axes;
}

}  // namespace

Status ScalarFieldLayer::setDataset(std::shared_ptr<const vis::FieldDataset> dataset, std::size_t frame)
{
    if (!dataset) {
        clear();
        return Status::success();
    }
    const vis::FieldDataset& d = *dataset;
    if (Status s = d.validate(); !s)
        return s;
    if (d.layout.rank != 0)
        return Status::failure("the layer draws a scalar: derive one first (a magnitude, a component, a phase, a level)");
    if (frame >= d.frames.size())
        return Status::failure("the dataset has no frame " + std::to_string(frame));
    const vis::Geometry& g = *d.geometry;
    if (g.kind == vis::GeometryKind::Grid) {
        if (g.grid.dimension() != 2)
            return Status::failure("the layer draws planar grids; a volume is drawn by the volume layer or as slices");
        if (d.metadata.interpolation == vis::Interpolation::None)
            return Status::failure("values known only at their samples are drawn as points, not as a surface");
    } else if (g.kind == vis::GeometryKind::Mesh) {
        for (vis::CellType t : g.mesh.types)
            if (t != vis::CellType::Triangle && t != vis::CellType::Quad)
                return Status::failure("the layer draws triangles and quadrilaterals; the mesh has " + std::string(vis::toString(t)) + " cells");
        if (d.association == vis::Association::Point && d.metadata.interpolation != vis::Interpolation::Linear &&
            d.metadata.interpolation != vis::Interpolation::ElementShape)
            return Status::failure("on a mesh the layer draws point values interpolated linearly; this dataset's interpolation is '" +
                                   std::string(vis::toString(d.metadata.interpolation)) + "'");
    } else {
        return Status::failure("the layer draws planar grids and surface meshes");
    }
    const bool sameGeometry = dataset_ && dataset_->geometry == d.geometry && dataset_->association == d.association &&
                              dataset_->metadata.interpolation == d.metadata.interpolation;
    if (d.complex && !d.categories.empty())
        return Status::failure("categories are not complex");
    if (d.complex && !complex_) {
        // A first view: the magnitude from zero to its largest valid value.
        double largest = 0.0;
        for (std::size_t t = 0; t < d.tupleCount(); ++t)
            if (d.valid(t) && std::isfinite(std::abs(d.value(frame, t))))
                largest = std::max(largest, std::abs(d.value(frame, t)));
        phase_ = PhaseView{};
        phase_.magnitude.automaticRange = false;
        phase_.magnitude.minimum = 0.0;
        phase_.magnitude.maximum = largest > 0.0 ? largest : 1.0;
    }
    if (complex_ != d.complex)
        tableDirty_ = true;  // the table is the phase's cyclic map in the complex view
    complex_ = d.complex;
    dataset_ = std::move(dataset);
    frame_ = frame;
    valuesDirty_ = true;
    geometryDirty_ = geometryDirty_ || !sameGeometry || !dataset_->geometry || dataset_->geometry->kind == vis::GeometryKind::Mesh;
    return Status::success();
}

Status ScalarFieldLayer::setScale(const vis::ColorScale& resolved, const vis::ColorMap& map)
{
    if (Status s = resolved.validate(); !s)
        return s;
    if (Status s = map.validate(); !s)
        return s;
    if (resolved.scaling == vis::Scaling::Logarithmic && !(resolved.minimum > 0.0))
        return Status::failure("a logarithmic scale starts above zero: resolve the scale first");
    scale_ = resolved;
    map_ = map;
    tableDirty_ = tableDirty_ || !complex_;
    return Status::success();
}

Status ScalarFieldLayer::setPhaseView(const PhaseView& view, const vis::ColorMap& cyclic)
{
    if (Status s = view.magnitude.validate(); !s)
        return s;
    if (Status s = cyclic.validate(); !s)
        return s;
    if (cyclic.kind != vis::ColorMapKind::Cyclic)
        return Status::failure("the phase is drawn through a cyclic map (the colour map '" + cyclic.id + "' is " + std::string(vis::toString(cyclic.kind)) + ")");
    if (view.magnitude.scaling == vis::Scaling::Symmetric)
        return Status::failure("a magnitude is not signed: its scale is linear or logarithmic");
    if (view.magnitude.scaling == vis::Scaling::Logarithmic && !(view.magnitude.minimum > 0.0))
        return Status::failure("a logarithmic scale starts above zero: resolve the scale first");
    if (!std::isfinite(view.phaseOffset))
        return Status::failure("the phase offset is not finite");
    phase_ = view;
    phaseMap_ = cyclic;
    tableDirty_ = tableDirty_ || complex_;
    return Status::success();
}

void ScalarFieldLayer::setContours(const vis::ContourSet& set, const Eigen::Vector4f& color)
{
    contourVertices_.clear();
    for (const vis::ContourLine& line : set.lines)
        for (const auto& s : line.segments)
            for (const Vec3& p : s)
                contourVertices_.push_back(
                    {{static_cast<float>(p.x()), static_cast<float>(p.y()), static_cast<float>(p.z())}, {color.x(), color.y(), color.z(), color.w()}});
    contoursDirty_ = true;
}

void ScalarFieldLayer::clear()
{
    dataset_.reset();
    vertexCount_ = 0;
    contourVertices_.clear();
    contoursDirty_ = true;
}

bool ScalarFieldLayer::initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders)
{
    gl_ = &gl;
    if (!shaders.get("scalarField") && !shaders.add("scalarField", kVertex, kFragment))
        return false;
    gl_->glCreateVertexArrays(1, &vertexArray_);
    gl_->glCreateBuffers(1, &vertexBuffer_);
    gl_->glVertexArrayVertexBuffer(vertexArray_, 0, vertexBuffer_, 0, sizeof(Vertex));
    const GLint sizes[7] = {3, 4, 2, 1, 1, 2, 4};
    GLuint offset = 0;
    for (GLuint a = 0; a < 7; ++a) {
        gl_->glEnableVertexArrayAttrib(vertexArray_, a);
        gl_->glVertexArrayAttribBinding(vertexArray_, a, 0);
        gl_->glVertexArrayAttribFormat(vertexArray_, a, sizes[a], GL_FLOAT, GL_FALSE, offset);
        offset += static_cast<GLuint>(sizes[a]) * sizeof(float);
    }
    gl_->glCreateTextures(GL_TEXTURE_1D, 1, &tableTexture_);
    gl_->glTextureStorage1D(tableTexture_, 1, GL_RGB32F, 256);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    contours_ = std::make_unique<LineBuffer>(gl);
    geometryDirty_ = valuesDirty_ = tableDirty_ = contoursDirty_ = true;
    return true;
}

void ScalarFieldLayer::uploadTable()
{
    tableDirty_ = false;
    const vis::ColorMap& map = complex_ ? phaseMap_ : map_;
    std::vector<float> table(256 * 3);
    for (int j = 0; j < 256; ++j) {
        const vis::Rgb c = map.stops.empty() ? vis::Rgb{} : map.at(j / 255.0);
        table[static_cast<std::size_t>(3 * j)] = static_cast<float>(c.r);
        table[static_cast<std::size_t>(3 * j + 1)] = static_cast<float>(c.g);
        table[static_cast<std::size_t>(3 * j + 2)] = static_cast<float>(c.b);
    }
    gl_->glTextureSubImage1D(tableTexture_, 0, 0, 256, GL_RGB, GL_FLOAT, table.data());
    const GLint filter = map.kind == vis::ColorMapKind::Qualitative ? GL_NEAREST : GL_LINEAR;
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_MIN_FILTER, filter);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_MAG_FILTER, filter);
    ++tableUploads_;
}

void ScalarFieldLayer::upload()
{
    const vis::FieldDataset& d = *dataset_;
    const vis::Geometry& g = *d.geometry;
    const bool cells = d.association == vis::Association::Cell;
    if (g.kind == vis::GeometryKind::Grid) {
        grid_ = true;
        const vis::StructuredGrid& grid = g.grid;
        const auto axes = planeAxes(grid);
        const int n[3] = {grid.nu, grid.nv, grid.nw};
        const int na = n[axes[0]], nb = n[axes[1]];
        const int w = cells ? na - 1 : na, h = cells ? nb - 1 : nb;
        const Vec3 axisA = axes[0] == 0 ? grid.axisU : axes[0] == 1 ? grid.axisV : grid.axisW;
        const Vec3 axisB = axes[1] == 0 ? grid.axisU : axes[1] == 1 ? grid.axisV : grid.axisW;
        // Values (and validity) in texel order: texel (i, j) along the two sampled axes.
        const std::size_t cu = static_cast<std::size_t>(std::max(grid.nu - 1, 1)), cv = static_cast<std::size_t>(std::max(grid.nv - 1, 1));
        const auto tupleOf = [&](int i, int j) -> std::size_t {
            std::array<std::size_t, 3> c{0, 0, 0};
            c[static_cast<std::size_t>(axes[0])] = static_cast<std::size_t>(i);
            c[static_cast<std::size_t>(axes[1])] = static_cast<std::size_t>(j);
            return cells ? c[0] + cu * (c[1] + cv * c[2]) : grid.index(static_cast<int>(c[0]), static_cast<int>(c[1]), static_cast<int>(c[2]));
        };
        const std::size_t channels = d.complex ? 2 : 1;
        std::vector<float> values(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * channels);
        std::vector<std::uint8_t> valid(values.size() / channels, 255);
        bool masked = false;
        for (int j = 0; j < h; ++j)
            for (int i = 0; i < w; ++i) {
                const std::size_t t = tupleOf(i, j), texel = static_cast<std::size_t>(i) + static_cast<std::size_t>(w) * static_cast<std::size_t>(j);
                if (d.complex) {
                    const std::complex<double> z = d.value(frame_, t);
                    values[2 * texel] = static_cast<float>(z.real());
                    values[2 * texel + 1] = static_cast<float>(z.imag());
                } else {
                    values[texel] = static_cast<float>(d.real(frame_, t));
                }
                if (!d.valid(t)) {
                    valid[texel] = 0;
                    masked = true;
                }
            }
        if (geometryDirty_ || textureSize_[0] != w || textureSize_[1] != h || textureChannels_ != static_cast<int>(channels)) {
            if (valueTexture_)
                gl_->glDeleteTextures(1, &valueTexture_);
            if (maskTexture_)
                gl_->glDeleteTextures(1, &maskTexture_);
            gl_->glCreateTextures(GL_TEXTURE_2D, 1, &valueTexture_);
            gl_->glTextureStorage2D(valueTexture_, 1, channels == 2 ? GL_RG32F : GL_R32F, w, h);
            textureChannels_ = static_cast<int>(channels);
            gl_->glCreateTextures(GL_TEXTURE_2D, 1, &maskTexture_);
            gl_->glTextureStorage2D(maskTexture_, 1, GL_R8, w, h);
            const GLint filter = (!cells && d.metadata.interpolation == vis::Interpolation::Linear) ? GL_LINEAR : GL_NEAREST;
            for (GLuint t : {valueTexture_, maskTexture_}) {
                gl_->glTextureParameteri(t, GL_TEXTURE_MIN_FILTER, filter);
                gl_->glTextureParameteri(t, GL_TEXTURE_MAG_FILTER, filter);
                gl_->glTextureParameteri(t, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                gl_->glTextureParameteri(t, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            }
            textureSize_[0] = w;
            textureSize_[1] = h;
            // The rectangle: point samples at texel centres, cells covering the texture.
            const float s0 = cells ? 0.0f : 0.5f / static_cast<float>(w), s1 = cells ? 1.0f : 1.0f - 0.5f / static_cast<float>(w);
            const float t0 = cells ? 0.0f : 0.5f / static_cast<float>(h), t1 = cells ? 1.0f : 1.0f - 0.5f / static_cast<float>(h);
            const Vec3 o = grid.origin;
            const Vec3 corners[4] = {o, o + axisA, o + axisA + axisB, o + axisB};
            const float coords[4][2] = {{s0, t0}, {s1, t0}, {s1, t1}, {s0, t1}};
            std::vector<Vertex> vertices;
            for (int k : {0, 1, 2, 0, 2, 3}) {
                Vertex v = vertexAt(corners[k]);
                v.coord[0] = coords[k][0];
                v.coord[1] = coords[k][1];
                vertices.push_back(v);
            }
            gl_->glNamedBufferData(vertexBuffer_, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), GL_STATIC_DRAW);
            vertexCount_ = 6;
            ++geometryUploads_;
        }
        gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        gl_->glTextureSubImage2D(valueTexture_, 0, 0, 0, w, h, channels == 2 ? GL_RG : GL_RED, GL_FLOAT, values.data());
        gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // rows of single bytes are not padded
        gl_->glTextureSubImage2D(maskTexture_, 0, 0, 0, w, h, GL_RED, GL_UNSIGNED_BYTE, valid.data());
        gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        hasMask_ = masked;
        ++valueUploads_;
    } else {
        grid_ = false;
        const vis::CellMesh& m = g.mesh;
        std::vector<Vertex> vertices;
        vertices.reserve(m.cellCount() * 6);
        for (std::size_t c = 0; c < m.cellCount(); ++c) {
            const bool quad = m.types[c] == vis::CellType::Quad;
            const int nodes = quad ? 4 : 3;
            float corners[4] = {0, 0, 0, 0}, cornersIm[4] = {0, 0, 0, 0};
            bool allValid = true;
            for (int k = 0; k < nodes; ++k) {
                const std::complex<double> z = d.value(frame_, cells ? c : m.node(c, k));
                corners[k] = static_cast<float>(z.real());
                cornersIm[k] = static_cast<float>(z.imag());
                allValid = allValid && (cells ? d.valid(c) : d.valid(m.node(c, k)));
            }
            const auto pushVertex = [&](int k) {
                Vertex v = vertexAt((*m.points)[m.node(c, k)]);
                if (quad && !cells) {
                    for (int q = 0; q < 4; ++q) {
                        v.corners[q] = corners[q];
                        v.cornersIm[q] = cornersIm[q];
                    }
                    v.natural[0] = static_cast<float>(kQuadNatural[k][0]);
                    v.natural[1] = static_cast<float>(kQuadNatural[k][1]);
                    v.quad = 1.0f;
                    v.valid = allValid ? 1.0f : 0.0f;
                } else {
                    v.corners[0] = cells ? corners[0] : corners[k];
                    v.cornersIm[0] = cells ? cornersIm[0] : cornersIm[k];
                    v.valid = cells || quad ? (allValid ? 1.0f : 0.0f) : (d.valid(m.node(c, k)) ? 1.0f : 0.0f);
                }
                vertices.push_back(v);
            };
            for (int k : quad ? std::vector<int>{0, 1, 2, 0, 2, 3} : std::vector<int>{0, 1, 2})
                pushVertex(k);
        }
        gl_->glNamedBufferData(vertexBuffer_, static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)), vertices.data(), GL_DYNAMIC_DRAW);
        vertexCount_ = static_cast<GLsizei>(vertices.size());
        ++geometryUploads_;
        ++valueUploads_;
    }
    geometryDirty_ = valuesDirty_ = false;
}

void ScalarFieldLayer::draw(const RenderContext& context)
{
    if (!gl_ || !visible_ || !dataset_)
        return;
    if (tableDirty_)
        uploadTable();
    if (geometryDirty_ || valuesDirty_)
        upload();
    QOpenGLShaderProgram* program = context.shaders->get("scalarField");
    if (!program || vertexCount_ == 0)
        return;
    program->bind();
    program->setUniformValue("uViewProjection", toQt(context.projection * context.view));
    program->setUniformValue("uMode", grid_ ? 0 : 1);
    program->setUniformValue("uValues", 0);
    program->setUniformValue("uMask", 1);
    program->setUniformValue("uTable", 2);
    program->setUniformValue("uHasMask", hasMask_ ? 1 : 0);
    const bool linear = dataset_->association == vis::Association::Point && dataset_->metadata.interpolation == vis::Interpolation::Linear;
    // Linear filtering blends the validity of neighbouring samples: anything short of fully valid touches a masked sample.
    program->setUniformValue("uMaskLimit", grid_ && linear ? 0.999f : 0.5f);
    const vis::ColorScale& scale = complex_ ? phase_.magnitude : scale_;
    program->setUniformValue("uComplex", complex_ ? 1 : 0);
    program->setUniformValue("uPhaseOffset", static_cast<float>(phase_.phaseOffset));
    program->setUniformValue("uAmplitudeOpacity", phase_.opacityFromAmplitude ? 1 : 0);
    program->setUniformValue("uMinimum", static_cast<float>(scale.minimum));
    program->setUniformValue("uMaximum", static_cast<float>(scale.maximum));
    program->setUniformValue("uLogarithmic", scale.scaling == vis::Scaling::Logarithmic ? 1 : 0);
    program->setUniformValue("uCyclic", map_.kind == vis::ColorMapKind::Cyclic ? 1 : 0);
    program->setUniformValue("uBands", scale_.bands);
    program->setUniformValue("uHasBelow", scale_.below ? 1 : 0);
    program->setUniformValue("uHasAbove", scale_.above ? 1 : 0);
    program->setUniformValue("uBelow", static_cast<float>(scale_.below.value_or(0.0)));
    program->setUniformValue("uAbove", static_cast<float>(scale_.above.value_or(0.0)));
    program->setUniformValue("uOpacity", static_cast<float>(scale.opacity));
    program->setUniformValue("uCategories", static_cast<int>(dataset_->categories.size()));
    program->setUniformValue("uStops", static_cast<int>(map_.stops.size()));
    program->setUniformValue("uQualitative", map_.kind == vis::ColorMapKind::Qualitative ? 1 : 0);
    if (grid_) {
        gl_->glBindTextureUnit(0, valueTexture_);
        gl_->glBindTextureUnit(1, maskTexture_);
    }
    gl_->glBindTextureUnit(2, tableTexture_);
    const bool translucent = scale.opacity < 1.0 || (complex_ && phase_.opacityFromAmplitude);
    if (translucent) {
        gl_->glEnable(GL_BLEND);
        gl_->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // the frame stays opaque
        gl_->glDepthMask(GL_FALSE);
    }
    gl_->glEnable(GL_POLYGON_OFFSET_FILL);
    gl_->glPolygonOffset(1.0f, 1.0f);  // the contour lines drawn on the surface stay in front of it
    gl_->glBindVertexArray(vertexArray_);
    gl_->glDrawArrays(GL_TRIANGLES, 0, vertexCount_);
    gl_->glBindVertexArray(0);
    gl_->glDisable(GL_POLYGON_OFFSET_FILL);
    if (translucent) {
        gl_->glDepthMask(GL_TRUE);
        gl_->glDisable(GL_BLEND);
    }
    program->release();
    if (contours_ && contoursDirty_) {
        contours_->set(contourVertices_);
        contoursDirty_ = false;
    }
    if (contours_ && !contourVertices_.empty()) {
        QOpenGLShaderProgram* lines = context.shaders->get("line");
        if (lines) {
            lines->bind();
            lines->setUniformValue("uViewProjection", toQt(context.projection * context.view));
            contours_->draw();
            lines->release();
        }
    }
}

void ScalarFieldLayer::shutdown()
{
    if (!gl_)
        return;
    for (GLuint* t : {&valueTexture_, &maskTexture_, &tableTexture_})
        if (*t) {
            gl_->glDeleteTextures(1, t);
            *t = 0;
        }
    gl_->glDeleteBuffers(1, &vertexBuffer_);
    gl_->glDeleteVertexArrays(1, &vertexArray_);
    vertexBuffer_ = vertexArray_ = 0;
    vertexCount_ = 0;
    textureSize_[0] = textureSize_[1] = 0;
    contours_.reset();
    gl_ = nullptr;
    geometryDirty_ = valuesDirty_ = tableDirty_ = true;
}

}  // namespace resonant::render
