#include "GlyphLayer.h"

#include <cmath>

namespace resonant::render {

namespace vis = visualization;

namespace {

const char* const kVertex = R"(#version 450 core
layout(location = 0) in vec3 inShape;    // the glyph's own frame: x, y across (in widths), z along (in lengths)
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inBase;     // per glyph
layout(location = 3) in vec3 inDirection;
layout(location = 4) in float inLength;
layout(location = 5) in float inValue;
uniform mat4 uViewProjection;
uniform mat4 uView;
uniform vec3 uEye;
uniform float uWidth;
uniform int uRibbon;
out float vValue;
out vec3 vViewNormal;
void main()
{
    vec3 d = normalize(inDirection);
    vec3 world;
    vec3 normal;
    if (uRibbon != 0) {
        vec3 side = cross(d, uEye - inBase);
        side = length(side) > 1e-12 ? normalize(side) : (abs(d.z) < 0.9 ? normalize(cross(d, vec3(0, 0, 1))) : normalize(cross(d, vec3(1, 0, 0))));
        world = inBase + d * (inShape.z * inLength) + side * (inShape.x * uWidth);
        normal = normalize(cross(side, d));
    } else {
        vec3 up = abs(d.z) < 0.999 ? vec3(0, 0, 1) : vec3(1, 0, 0);
        vec3 x = normalize(cross(up, d));
        vec3 y = cross(d, x);
        world = inBase + x * (inShape.x * uWidth) + y * (inShape.y * uWidth) + d * (inShape.z * inLength);
        normal = normalize(x * inNormal.x + y * inNormal.y + d * inNormal.z);
    }
    vValue = inValue;
    vViewNormal = mat3(uView) * normal;
    gl_Position = uViewProjection * vec4(world, 1.0);
}
)";

const char* const kFragment = R"(#version 450 core
in float vValue;
in vec3 vViewNormal;
uniform sampler1D uTable;
uniform int uConstant;
uniform vec4 uColor;
uniform float uMinimum;
uniform float uMaximum;
uniform int uLogarithmic;
uniform int uCyclic;
uniform int uBands;
uniform float uOpacity;
uniform int uLit;
out vec4 outColor;
void main()
{
    vec3 c;
    float alpha = uOpacity;
    if (uConstant != 0) {
        c = uColor.rgb;
        alpha *= uColor.a;
    } else {
        float t;
        if (uLogarithmic != 0)
            t = vValue > 0.0 && uMaximum > uMinimum ? log(vValue / uMinimum) / log(uMaximum / uMinimum) : 0.0;
        else
            t = uMaximum > uMinimum ? (vValue - uMinimum) / (uMaximum - uMinimum) : 0.5;
        t = uCyclic != 0 ? fract(t) : clamp(t, 0.0, 1.0);
        if (uBands > 1)
            t = (min(floor(t * float(uBands)), float(uBands - 1)) + 0.5) / float(uBands);
        c = texture(uTable, t * (255.0 / 256.0) + 0.5 / 256.0).rgb;
    }
    if (uLit != 0) {
        vec3 n = normalize(vViewNormal);
        c *= 0.62 + 0.38 * abs(n.z);  // a headlight: shading that never hides the colour
    }
    outColor = vec4(c, alpha);
}
)";

struct ShapeVertex {
    float p[3];
    float n[3];
};

constexpr int kSides = 12;
constexpr double kTau = 6.28318530717958647692;

void ring(std::vector<ShapeVertex>& out, double r0, double z0, double r1, double z1)
{
    // A truncated cone (r0 at z0 to r1 at z1) as triangles with smooth normals.
    const double slope = (r0 - r1) / std::max(z1 - z0, 1e-9);
    for (int k = 0; k < kSides; ++k) {
        const double a = kTau * k / kSides, b = kTau * (k + 1) / kSides;
        const auto v = [&](double angle, double r, double z) {
            const double nx = std::cos(angle), ny = std::sin(angle), norm = std::sqrt(1.0 + slope * slope);
            return ShapeVertex{{static_cast<float>(r * nx), static_cast<float>(r * ny), static_cast<float>(z)},
                               {static_cast<float>(nx / norm), static_cast<float>(ny / norm), static_cast<float>(slope / norm)}};
        };
        out.push_back(v(a, r0, z0));
        out.push_back(v(b, r0, z0));
        out.push_back(v(b, r1, z1));
        out.push_back(v(a, r0, z0));
        out.push_back(v(b, r1, z1));
        out.push_back(v(a, r1, z1));
    }
}

void disc(std::vector<ShapeVertex>& out, double r, double z, double facing)
{
    for (int k = 0; k < kSides; ++k) {
        const double a = kTau * k / kSides, b = kTau * (k + 1) / kSides;
        out.push_back({{0, 0, static_cast<float>(z)}, {0, 0, static_cast<float>(facing)}});
        out.push_back({{static_cast<float>(r * std::cos(a)), static_cast<float>(r * std::sin(a)), static_cast<float>(z)}, {0, 0, static_cast<float>(facing)}});
        out.push_back({{static_cast<float>(r * std::cos(b)), static_cast<float>(r * std::sin(b)), static_cast<float>(z)}, {0, 0, static_cast<float>(facing)}});
    }
}

// The unit glyph of a shape: x, y in widths (radius 0.5 = half the width), z in lengths.
std::vector<ShapeVertex> shapeOf(vis::GlyphShape shape, GLenum& mode)
{
    std::vector<ShapeVertex> v;
    mode = GL_TRIANGLES;
    switch (shape) {
    case vis::GlyphShape::Arrow:
        ring(v, 0.2, 0.0, 0.2, 0.7);
        disc(v, 0.2, 0.0, -1.0);
        ring(v, 0.5, 0.7, 0.0, 1.0);
        disc(v, 0.5, 0.7, -1.0);
        break;
    case vis::GlyphShape::Cone:
        ring(v, 0.5, 0.0, 0.0, 1.0);
        disc(v, 0.5, 0.0, -1.0);
        break;
    case vis::GlyphShape::Axis:
        ring(v, 0.2, -0.5, 0.2, 0.5);
        disc(v, 0.2, -0.5, -1.0);
        disc(v, 0.2, 0.5, 1.0);
        break;
    case vis::GlyphShape::Ribbon:
        // A strip across (x) and along (z), turned to face the camera in the shader.
        for (const auto& p : {std::array<float, 2>{-0.5f, 0.0f}, {0.5f, 0.0f}, {0.5f, 1.0f}, {-0.5f, 0.0f}, {0.5f, 1.0f}, {-0.5f, 1.0f}})
            v.push_back({{p[0], 0.0f, p[1]}, {0, 1, 0}});
        break;
    case vis::GlyphShape::Line:
        mode = GL_LINES;
        v.push_back({{0, 0, 0}, {0, 0, 1}});
        v.push_back({{0, 0, 1}, {0, 0, 1}});
        break;
    }
    return v;
}

}  // namespace

Status GlyphLayer::setGlyphs(const vis::GlyphSet& glyphs)
{
    if (!(glyphs.width >= 0.0) || !(glyphs.opacity >= 0.0 && glyphs.opacity <= 1.0))
        return Status::failure("the glyph set needs a width and an opacity of 0 to 1");
    instances_.clear();
    instances_.reserve(glyphs.glyphs.size() * 8);
    for (const vis::Glyph& g : glyphs.glyphs) {
        for (double x : {g.base.x(), g.base.y(), g.base.z(), g.direction.x(), g.direction.y(), g.direction.z(), g.length, g.colorValue})
            instances_.push_back(static_cast<float>(x));
    }
    count_ = glyphs.glyphs.size();
    if (glyphs.shape != shape_)
        shapeDirty_ = true;
    shape_ = glyphs.shape;
    width_ = glyphs.width;
    opacity_ = glyphs.opacity;
    instancesDirty_ = true;
    return Status::success();
}

Status GlyphLayer::setScale(const vis::ColorScale& resolved, const vis::ColorMap& map)
{
    if (Status s = resolved.validate(); !s)
        return s;
    if (Status s = map.validate(); !s)
        return s;
    scale_ = resolved;
    map_ = map;
    color_.reset();
    tableDirty_ = true;
    return Status::success();
}

void GlyphLayer::setColor(const Eigen::Vector4f& color)
{
    color_ = color;
}

void GlyphLayer::clear()
{
    instances_.clear();
    count_ = 0;
    instancesDirty_ = true;
}

bool GlyphLayer::initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders)
{
    gl_ = &gl;
    if (!shaders.get("glyphs") && !shaders.add("glyphs", kVertex, kFragment))
        return false;
    gl_->glCreateVertexArrays(1, &vertexArray_);
    gl_->glCreateBuffers(1, &shapeBuffer_);
    gl_->glCreateBuffers(1, &instanceBuffer_);
    gl_->glVertexArrayVertexBuffer(vertexArray_, 0, shapeBuffer_, 0, sizeof(ShapeVertex));
    gl_->glVertexArrayVertexBuffer(vertexArray_, 1, instanceBuffer_, 0, 8 * sizeof(float));
    gl_->glVertexArrayBindingDivisor(vertexArray_, 1, 1);
    const struct {
        GLuint attribute, binding;
        GLint size;
        GLuint offset;
    } layout[] = {{0, 0, 3, 0}, {1, 0, 3, 3 * sizeof(float)}, {2, 1, 3, 0}, {3, 1, 3, 3 * sizeof(float)}, {4, 1, 1, 6 * sizeof(float)}, {5, 1, 1, 7 * sizeof(float)}};
    for (const auto& a : layout) {
        gl_->glEnableVertexArrayAttrib(vertexArray_, a.attribute);
        gl_->glVertexArrayAttribBinding(vertexArray_, a.attribute, a.binding);
        gl_->glVertexArrayAttribFormat(vertexArray_, a.attribute, a.size, GL_FLOAT, GL_FALSE, a.offset);
    }
    gl_->glCreateTextures(GL_TEXTURE_1D, 1, &tableTexture_);
    gl_->glTextureStorage1D(tableTexture_, 1, GL_RGB32F, 256);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    shapeDirty_ = tableDirty_ = instancesDirty_ = true;
    return true;
}

void GlyphLayer::uploadShape()
{
    const std::vector<ShapeVertex> v = shapeOf(shape_, mode_);
    gl_->glNamedBufferData(shapeBuffer_, static_cast<GLsizeiptr>(v.size() * sizeof(ShapeVertex)), v.data(), GL_STATIC_DRAW);
    shapeVertices_ = static_cast<GLsizei>(v.size());
    uploadedShape_ = shape_;
    shapeDirty_ = false;
}

void GlyphLayer::draw(const RenderContext& context)
{
    if (!gl_ || !visible_ || count_ == 0)
        return;
    if (shapeDirty_ || uploadedShape_ != shape_)
        uploadShape();
    if (instancesDirty_) {
        gl_->glNamedBufferData(instanceBuffer_, static_cast<GLsizeiptr>(instances_.size() * sizeof(float)), instances_.data(), GL_DYNAMIC_DRAW);
        instancesDirty_ = false;
        ++instanceUploads_;
    }
    if (tableDirty_) {
        std::vector<float> table(256 * 3);
        for (int j = 0; j < 256; ++j) {
            const vis::Rgb c = map_.at(j / 255.0);
            table[static_cast<std::size_t>(3 * j)] = static_cast<float>(c.r);
            table[static_cast<std::size_t>(3 * j + 1)] = static_cast<float>(c.g);
            table[static_cast<std::size_t>(3 * j + 2)] = static_cast<float>(c.b);
        }
        gl_->glTextureSubImage1D(tableTexture_, 0, 0, 256, GL_RGB, GL_FLOAT, table.data());
        const GLint filter = map_.kind == vis::ColorMapKind::Qualitative ? GL_NEAREST : GL_LINEAR;
        gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_MIN_FILTER, filter);
        gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_MAG_FILTER, filter);
        tableDirty_ = false;
        ++tableUploads_;
    }
    QOpenGLShaderProgram* program = context.shaders->get("glyphs");
    if (!program)
        return;
    program->bind();
    program->setUniformValue("uViewProjection", toQt(context.projection * context.view));
    program->setUniformValue("uView", toQt(context.view));
    const Vec3 eye = context.camera ? context.camera->eye() : Vec3(0, 0, 10);
    program->setUniformValue("uEye", QVector3D(static_cast<float>(eye.x()), static_cast<float>(eye.y()), static_cast<float>(eye.z())));
    program->setUniformValue("uWidth", static_cast<float>(width_));
    program->setUniformValue("uRibbon", shape_ == vis::GlyphShape::Ribbon ? 1 : 0);
    program->setUniformValue("uTable", 0);
    program->setUniformValue("uConstant", color_ ? 1 : 0);
    const Eigen::Vector4f c = color_.value_or(Eigen::Vector4f::Ones());
    program->setUniformValue("uColor", QVector4D(c.x(), c.y(), c.z(), c.w()));
    program->setUniformValue("uMinimum", static_cast<float>(scale_.minimum));
    program->setUniformValue("uMaximum", static_cast<float>(scale_.maximum));
    program->setUniformValue("uLogarithmic", scale_.scaling == vis::Scaling::Logarithmic ? 1 : 0);
    program->setUniformValue("uCyclic", map_.kind == vis::ColorMapKind::Cyclic ? 1 : 0);
    program->setUniformValue("uBands", scale_.bands);
    program->setUniformValue("uOpacity", static_cast<float>(opacity_ * scale_.opacity));
    program->setUniformValue("uLit", mode_ == GL_TRIANGLES && shape_ != vis::GlyphShape::Ribbon ? 1 : 0);
    gl_->glBindTextureUnit(0, tableTexture_);
    const bool translucent = opacity_ * scale_.opacity < 1.0 || (color_ && color_->w() < 1.0f);
    if (translucent) {
        gl_->glEnable(GL_BLEND);
        gl_->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // the frame stays opaque
        gl_->glDepthMask(GL_FALSE);
    }
    gl_->glBindVertexArray(vertexArray_);
    gl_->glDrawArraysInstanced(mode_, 0, shapeVertices_, static_cast<GLsizei>(count_));
    gl_->glBindVertexArray(0);
    if (translucent) {
        gl_->glDepthMask(GL_TRUE);
        gl_->glDisable(GL_BLEND);
    }
    program->release();
}

void GlyphLayer::shutdown()
{
    if (!gl_)
        return;
    gl_->glDeleteBuffers(1, &shapeBuffer_);
    gl_->glDeleteBuffers(1, &instanceBuffer_);
    gl_->glDeleteTextures(1, &tableTexture_);
    gl_->glDeleteVertexArrays(1, &vertexArray_);
    shapeBuffer_ = instanceBuffer_ = tableTexture_ = vertexArray_ = 0;
    gl_ = nullptr;
    shapeDirty_ = tableDirty_ = instancesDirty_ = true;
}

}  // namespace resonant::render
