#include "ParticleLayer.h"

#include <algorithm>
#include <cmath>

namespace resonant::render {

namespace vis = visualization;

namespace {

const char* const kVertex = R"(#version 450 core
layout(location = 0) in vec2 inCorner;
layout(location = 1) in vec3 inPosition;
layout(location = 2) in float inRadius;
layout(location = 3) in float inValue;
layout(location = 4) in float inOpacity;
layout(location = 5) in vec3 inDirection;
uniform mat4 uView;
uniform mat4 uProjection;
uniform int uShape;            // 0 spheres, 1 discs, 2 points, 3 streaks
uniform vec2 uViewport;
uniform float uPointPixels;
out vec2 vCorner;
out float vValue;
out float vOpacity;
out vec3 vCentreView;
out float vRadius;
void main()
{
    vec4 centre = uView * vec4(inPosition, 1.0);
    vCorner = inCorner;
    vValue = inValue;
    vOpacity = inOpacity;
    vCentreView = centre.xyz;
    vRadius = inRadius;
    if (uShape == 2) {
        vec4 clip = uProjection * centre;
        clip.xy += inCorner * uPointPixels / uViewport * clip.w;
        gl_Position = clip;
        return;
    }
    vec2 offset = inCorner * inRadius;
    if (uShape == 3) {
        vec3 d = mat3(uView) * inDirection;
        vec2 along = length(d.xy) > 1e-9 ? normalize(d.xy) : vec2(1.0, 0.0);
        vec2 across = vec2(-along.y, along.x);
        offset = along * (inCorner.x * inRadius * 3.0) + across * (inCorner.y * inRadius);
    }
    gl_Position = uProjection * vec4(centre.xyz + vec3(offset, 0.0), 1.0);
}
)";

const char* const kFragment = R"(#version 450 core
in vec2 vCorner;
in float vValue;
in float vOpacity;
in vec3 vCentreView;
in float vRadius;
uniform mat4 uProjection;
uniform int uShape;
uniform sampler1D uTable;
uniform int uConstant;
uniform vec4 uColor;
uniform float uMinimum;
uniform float uMaximum;
uniform int uLogarithmic;
uniform int uCyclic;
uniform int uBands;
uniform float uOpacity;
uniform int uCategories;
uniform int uStops;
uniform int uQualitative;
out vec4 outColor;
void main()
{
    float r2 = dot(vCorner, vCorner);
    if ((uShape == 0 || uShape == 1) && r2 > 1.0)
        discard;
    vec3 c;
    float alpha = uOpacity * vOpacity;
    if (uConstant != 0) {
        c = uColor.rgb;
        alpha *= uColor.a;
    } else {
        float t;
        if (uCategories > 0) {
            float i = floor(vValue + 0.5);
            t = uQualitative != 0 ? (mod(i, float(uStops)) + 0.5) / float(uStops) : (uCategories > 1 ? i / float(uCategories - 1) : 0.5);
        } else {
            if (uLogarithmic != 0)
                t = vValue > 0.0 && uMaximum > uMinimum ? log(vValue / uMinimum) / log(uMaximum / uMinimum) : 0.0;
            else
                t = uMaximum > uMinimum ? (vValue - uMinimum) / (uMaximum - uMinimum) : 0.5;
            t = uCyclic != 0 ? fract(t) : clamp(t, 0.0, 1.0);
            if (uBands > 1)
                t = (min(floor(t * float(uBands)), float(uBands - 1)) + 0.5) / float(uBands);
        }
        c = texture(uTable, t * (255.0 / 256.0) + 0.5 / 256.0).rgb;
    }
    if (uShape == 0) {
        // A sphere impostor: shaded by a headlight and written at its true depth.
        float z = sqrt(max(0.0, 1.0 - r2));
        c *= 0.35 + 0.65 * z;
        vec4 clip = uProjection * vec4(vCentreView + vec3(vCorner * vRadius, z * vRadius), 1.0);
        gl_FragDepth = 0.5 * clip.z / clip.w + 0.5;
    } else {
        gl_FragDepth = gl_FragCoord.z;
    }
    outColor = vec4(c, alpha);
}
)";

}  // namespace

Status ParticleLayer::setParticles(const vis::ParticleView& view, ParticleShape shape)
{
    if (view.positions.size() != view.radii.size() || view.positions.size() != view.colorValues.size() || view.positions.size() != view.opacities.size())
        return Status::failure("the particle view's arrays differ in length");
    if (shape == ParticleShape::Streaks && view.directions.size() != view.positions.size())
        return Status::failure("streaks need a direction for every particle (a vector attribute such as the velocity)");
    instances_.clear();
    instances_.reserve(view.positions.size() * 9);
    for (std::size_t n = 0; n < view.positions.size(); ++n) {
        const Vec3& x = view.positions[n];
        const Vec3 d = n < view.directions.size() ? view.directions[n] : Vec3::Zero();
        for (double v : {x.x(), x.y(), x.z(), view.radii[n], view.colorValues[n], view.opacities[n], d.x(), d.y(), d.z()})
            instances_.push_back(static_cast<float>(v));
    }
    count_ = view.positions.size();
    shape_ = shape;
    categories_ = static_cast<int>(view.categories.size());
    // Trails fade from their oldest point (alpha 0.1) to the particle.
    trailVertices_.clear();
    for (std::size_t n = 0; n < view.trails.size(); ++n) {
        const auto& trail = view.trails[n];
        const double t = vis::normalized(scale_, map_, view.colorValues[n]).value_or(0.5);
        const vis::Rgb c = color_ ? vis::Rgb{color_->x(), color_->y(), color_->z()} : map_.at(t);
        for (std::size_t k = 1; k < trail.size(); ++k)
            for (std::size_t e : {k - 1, k}) {
                const float a = static_cast<float>(0.1 + 0.9 * static_cast<double>(e) / static_cast<double>(trail.size() - 1));
                trailVertices_.push_back({{static_cast<float>(trail[e].x()), static_cast<float>(trail[e].y()), static_cast<float>(trail[e].z())},
                                          {static_cast<float>(c.r), static_cast<float>(c.g), static_cast<float>(c.b), a}});
            }
    }
    instancesDirty_ = trailsDirty_ = true;
    return Status::success();
}

Status ParticleLayer::setScale(const vis::ColorScale& resolved, const vis::ColorMap& map)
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

void ParticleLayer::setColor(const Eigen::Vector4f& color)
{
    color_ = color;
}

void ParticleLayer::clear()
{
    instances_.clear();
    trailVertices_.clear();
    count_ = 0;
    instancesDirty_ = trailsDirty_ = true;
}

bool ParticleLayer::initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders)
{
    gl_ = &gl;
    if (!shaders.get("particles") && !shaders.add("particles", kVertex, kFragment))
        return false;
    const float quad[12] = {-1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1};
    gl_->glCreateVertexArrays(1, &vertexArray_);
    gl_->glCreateBuffers(1, &quadBuffer_);
    gl_->glNamedBufferData(quadBuffer_, sizeof quad, quad, GL_STATIC_DRAW);
    gl_->glCreateBuffers(1, &instanceBuffer_);
    gl_->glVertexArrayVertexBuffer(vertexArray_, 0, quadBuffer_, 0, 2 * sizeof(float));
    gl_->glVertexArrayVertexBuffer(vertexArray_, 1, instanceBuffer_, 0, 9 * sizeof(float));
    gl_->glVertexArrayBindingDivisor(vertexArray_, 1, 1);
    const struct {
        GLuint attribute, binding;
        GLint size;
        GLuint offset;
    } layout[] = {{0, 0, 2, 0}, {1, 1, 3, 0}, {2, 1, 1, 3 * sizeof(float)}, {3, 1, 1, 4 * sizeof(float)}, {4, 1, 1, 5 * sizeof(float)}, {5, 1, 3, 6 * sizeof(float)}};
    for (const auto& a : layout) {
        gl_->glEnableVertexArrayAttrib(vertexArray_, a.attribute);
        gl_->glVertexArrayAttribBinding(vertexArray_, a.attribute, a.binding);
        gl_->glVertexArrayAttribFormat(vertexArray_, a.attribute, a.size, GL_FLOAT, GL_FALSE, a.offset);
    }
    gl_->glCreateTextures(GL_TEXTURE_1D, 1, &tableTexture_);
    gl_->glTextureStorage1D(tableTexture_, 1, GL_RGB32F, 256);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl_->glGenQueries(2, queries_);
    trails_ = std::make_unique<LineBuffer>(gl);
    instancesDirty_ = tableDirty_ = trailsDirty_ = true;
    return true;
}

void ParticleLayer::draw(const RenderContext& context)
{
    if (!gl_ || !visible_ || count_ == 0)
        return;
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
    }
    if (trailsDirty_) {
        trails_->set(trailVertices_);
        trailsDirty_ = false;
    }
    // The previous measurement, if the GPU has finished it.
    const int other = queryIndex_ ^ 1;
    if (queryPending_[other]) {
        GLint available = 0;
        gl_->glGetQueryObjectiv(queries_[other], GL_QUERY_RESULT_AVAILABLE, &available);
        if (available) {
            GLuint64 ns = 0;
            gl_->glGetQueryObjectui64v(queries_[other], GL_QUERY_RESULT, &ns);
            lastDraw_ = static_cast<double>(ns) * 1e-6;
            queryPending_[other] = false;
        }
    }
    QOpenGLShaderProgram* program = context.shaders->get("particles");
    if (!program)
        return;
    const bool start = !queryPending_[queryIndex_];
    if (start)
        gl_->glBeginQuery(GL_TIME_ELAPSED, queries_[queryIndex_]);
    program->bind();
    program->setUniformValue("uView", toQt(context.view));
    program->setUniformValue("uProjection", toQt(context.projection));
    program->setUniformValue("uShape", static_cast<int>(shape_));
    program->setUniformValue("uViewport", QVector2D(static_cast<float>(context.width), static_cast<float>(context.height)));
    program->setUniformValue("uPointPixels", 2.0f);
    program->setUniformValue("uTable", 0);
    program->setUniformValue("uConstant", color_ ? 1 : 0);
    const Eigen::Vector4f c = color_.value_or(Eigen::Vector4f::Ones());
    program->setUniformValue("uColor", QVector4D(c.x(), c.y(), c.z(), c.w()));
    program->setUniformValue("uMinimum", static_cast<float>(scale_.minimum));
    program->setUniformValue("uMaximum", static_cast<float>(scale_.maximum));
    program->setUniformValue("uLogarithmic", scale_.scaling == vis::Scaling::Logarithmic ? 1 : 0);
    program->setUniformValue("uCyclic", map_.kind == vis::ColorMapKind::Cyclic ? 1 : 0);
    program->setUniformValue("uBands", scale_.bands);
    program->setUniformValue("uOpacity", static_cast<float>(scale_.opacity));
    program->setUniformValue("uCategories", categories_);
    program->setUniformValue("uStops", static_cast<int>(map_.stops.size()));
    program->setUniformValue("uQualitative", map_.kind == vis::ColorMapKind::Qualitative ? 1 : 0);
    gl_->glBindTextureUnit(0, tableTexture_);
    bool translucent = scale_.opacity < 1.0 || (color_ && color_->w() < 1.0f);
    for (std::size_t n = 0; n < count_ && !translucent; ++n)
        translucent = instances_[9 * n + 5] < 1.0f;
    if (translucent) {
        gl_->glEnable(GL_BLEND);
        gl_->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // the frame stays opaque
        gl_->glDepthMask(GL_FALSE);
    }
    gl_->glBindVertexArray(vertexArray_);
    gl_->glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(count_));
    gl_->glBindVertexArray(0);
    program->release();
    if (!trailVertices_.empty()) {
        if (!translucent) {
            gl_->glEnable(GL_BLEND);
            gl_->glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);  // the frame stays opaque
        }
        QOpenGLShaderProgram* lines = context.shaders->get("line");
        if (lines) {
            lines->bind();
            lines->setUniformValue("uViewProjection", toQt(context.projection * context.view));
            trails_->draw();
            lines->release();
        }
        if (!translucent)
            gl_->glDisable(GL_BLEND);
    }
    if (translucent) {
        gl_->glDepthMask(GL_TRUE);
        gl_->glDisable(GL_BLEND);
    }
    if (start) {
        gl_->glEndQuery(GL_TIME_ELAPSED);
        queryPending_[queryIndex_] = true;
        queryIndex_ ^= 1;
    }
}

void ParticleLayer::shutdown()
{
    if (!gl_)
        return;
    gl_->glDeleteQueries(2, queries_);
    gl_->glDeleteBuffers(1, &quadBuffer_);
    gl_->glDeleteBuffers(1, &instanceBuffer_);
    gl_->glDeleteTextures(1, &tableTexture_);
    gl_->glDeleteVertexArrays(1, &vertexArray_);
    quadBuffer_ = instanceBuffer_ = tableTexture_ = vertexArray_ = 0;
    queries_[0] = queries_[1] = 0;
    queryPending_[0] = queryPending_[1] = false;
    trails_.reset();
    gl_ = nullptr;
    instancesDirty_ = tableDirty_ = trailsDirty_ = true;
}

vis::GlyphSet particleGlyphs(const vis::ParticleView& view, vis::GlyphShape shape, double length)
{
    vis::GlyphSet set;
    set.shape = shape;
    double radius = 0.0;
    for (double r : view.radii)
        radius = std::max(radius, r);
    set.width = 2.0 * radius;
    set.spacing = 4.0 * radius;
    for (std::size_t n = 0; n < view.positions.size() && n < view.directions.size(); ++n) {
        if (view.directions[n].squaredNorm() == 0.0)
            continue;
        set.glyphs.push_back({view.positions[n], view.directions[n], length > 0.0 ? length : 4.0 * view.radii[n], 0.0, view.colorValues[n]});
    }
    set.unit = view.colorUnit;
    set.colorUnit = view.colorUnit;
    set.notes.push_back("directional particles: one glyph along each particle's direction");
    return set;
}

}  // namespace resonant::render
