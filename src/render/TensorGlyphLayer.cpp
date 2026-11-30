#include "TensorGlyphLayer.h"

#include <cmath>
#include <map>

namespace resonant::render {

namespace vis = visualization;

namespace {

const char* const kVertex = R"(#version 450 core
layout(location = 0) in vec3 inShape;   // a point of the unit glyph (unit sphere, or an axis cylinder)
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec3 inCentre;
layout(location = 3) in vec3 inAxis0;   // eigenvector x half-axis
layout(location = 4) in vec3 inAxis1;
layout(location = 5) in vec3 inAxis2;
layout(location = 6) in vec3 inValues;  // signed principal values
uniform mat4 uViewProjection;
uniform mat4 uView;
out float vValue;
out vec3 vViewNormal;
void main()
{
    mat3 m = mat3(inAxis0, inAxis1, inAxis2);
    vec3 world = inCentre + m * inShape;
    // The normal component in the direction of this point of the unit glyph: sum lambda_i n_i^2.
    vec3 n = normalize(inShape + vec3(1e-12));
    vValue = dot(inValues, n * n);
    vViewNormal = mat3(uView) * normalize(transpose(inverse(m)) * inNormal);
    gl_Position = uViewProjection * vec4(world, 1.0);
}
)";

const char* const kFragment = R"(#version 450 core
in float vValue;
in vec3 vViewNormal;
uniform sampler1D uTable;
uniform float uLargest;
out vec4 outColor;
void main()
{
    float t = clamp(0.5 + 0.5 * vValue / uLargest, 0.0, 1.0);
    vec3 c = texture(uTable, t * (255.0 / 256.0) + 0.5 / 256.0).rgb;
    c *= 0.62 + 0.38 * abs(normalize(vViewNormal).z);
    outColor = vec4(c, 1.0);
}
)";

struct ShapeVertex {
    float p[3];
    float n[3];
};

std::vector<ShapeVertex> sphere()
{
    const double t = (1.0 + std::sqrt(5.0)) / 2.0;
    std::vector<Vec3> pts = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (Vec3& p : pts)
        p.normalize();
    std::vector<std::array<int, 3>> tri = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
                                           {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
    for (int level = 0; level < 2; ++level) {
        std::map<std::pair<int, int>, int> mid;
        const auto m = [&](int a, int b) {
            const auto key = std::minmax(a, b);
            auto it = mid.find(key);
            if (it != mid.end())
                return it->second;
            pts.push_back((pts[static_cast<std::size_t>(a)] + pts[static_cast<std::size_t>(b)]).normalized());
            return mid[key] = static_cast<int>(pts.size() - 1);
        };
        std::vector<std::array<int, 3>> next;
        for (const auto& f : tri) {
            const int a = m(f[0], f[1]), b = m(f[1], f[2]), c = m(f[2], f[0]);
            next.push_back({f[0], a, c});
            next.push_back({f[1], b, a});
            next.push_back({f[2], c, b});
            next.push_back({a, b, c});
        }
        tri = std::move(next);
    }
    std::vector<ShapeVertex> v;
    for (const auto& f : tri)
        for (int k : f) {
            const Vec3& p = pts[static_cast<std::size_t>(k)];
            v.push_back({{static_cast<float>(p.x()), static_cast<float>(p.y()), static_cast<float>(p.z())}, {static_cast<float>(p.x()), static_cast<float>(p.y()), static_cast<float>(p.z())}});
        }
    return v;
}

// Three thin cylinders from -1 to 1 along the glyph's x, y and z.
std::vector<ShapeVertex> axes()
{
    std::vector<ShapeVertex> v;
    constexpr int sides = 10;
    constexpr double r = 0.06, tau = 6.28318530717958647692;
    for (int a = 0; a < 3; ++a) {
        const int b = (a + 1) % 3, c = (a + 2) % 3;
        for (int k = 0; k < sides; ++k) {
            const double t0 = tau * k / sides, t1 = tau * (k + 1) / sides;
            const auto at = [&](double t, double along) {
                float p[3] = {0, 0, 0}, n[3] = {0, 0, 0};
                p[a] = static_cast<float>(along);
                p[b] = static_cast<float>(r * std::cos(t));
                p[c] = static_cast<float>(r * std::sin(t));
                n[b] = static_cast<float>(std::cos(t));
                n[c] = static_cast<float>(std::sin(t));
                return ShapeVertex{{p[0], p[1], p[2]}, {n[0], n[1], n[2]}};
            };
            for (const auto& q : {at(t0, -1), at(t1, -1), at(t1, 1), at(t0, -1), at(t1, 1), at(t0, 1)})
                v.push_back(q);
        }
    }
    return v;
}

}  // namespace

Status TensorGlyphLayer::setGlyphs(const vis::TensorGlyphSet& set)
{
    instances_.clear();
    for (const vis::TensorGlyph& g : set.glyphs) {
        for (double x : {g.centre.x(), g.centre.y(), g.centre.z()})
            instances_.push_back(static_cast<float>(x));
        for (int k = 0; k < 3; ++k) {
            // An axis glyph needs a visible thickness even for a zero principal value: at least 2 % of the largest half-axis.
            const double radius = std::max(g.radii(k), 0.02 * g.radii.maxCoeff());
            const Vec3 axis = g.axes.col(k) * radius;
            for (double x : {axis.x(), axis.y(), axis.z()})
                instances_.push_back(static_cast<float>(x));
        }
        for (double x : {g.values(0), g.values(1), g.values(2)})
            instances_.push_back(static_cast<float>(x));
    }
    count_ = set.glyphs.size();
    if (set.shape != shape_)
        shapeDirty_ = true;
    shape_ = set.shape;
    if (largest_ <= 0.0 || set.largest > 0.0)
        largest_ = set.largest > 0.0 ? set.largest : 1.0;
    instancesDirty_ = true;
    return Status::success();
}

Status TensorGlyphLayer::setScale(double largest, const vis::ColorMap& map)
{
    if (Status s = map.validate(); !s)
        return s;
    if (largest > 0.0)
        largest_ = largest;
    map_ = map;
    tableDirty_ = true;
    return Status::success();
}

bool TensorGlyphLayer::initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders)
{
    gl_ = &gl;
    if (!shaders.get("tensorGlyphs") && !shaders.add("tensorGlyphs", kVertex, kFragment))
        return false;
    gl_->glCreateVertexArrays(1, &vertexArray_);
    gl_->glCreateBuffers(1, &shapeBuffer_);
    gl_->glCreateBuffers(1, &instanceBuffer_);
    gl_->glVertexArrayVertexBuffer(vertexArray_, 0, shapeBuffer_, 0, sizeof(ShapeVertex));
    gl_->glVertexArrayVertexBuffer(vertexArray_, 1, instanceBuffer_, 0, 15 * sizeof(float));
    gl_->glVertexArrayBindingDivisor(vertexArray_, 1, 1);
    const struct {
        GLuint attribute, binding, offset;
    } layout[] = {{0, 0, 0}, {1, 0, 3 * sizeof(float)}, {2, 1, 0}, {3, 1, 3 * sizeof(float)}, {4, 1, 6 * sizeof(float)}, {5, 1, 9 * sizeof(float)}, {6, 1, 12 * sizeof(float)}};
    for (const auto& a : layout) {
        gl_->glEnableVertexArrayAttrib(vertexArray_, a.attribute);
        gl_->glVertexArrayAttribBinding(vertexArray_, a.attribute, a.binding);
        gl_->glVertexArrayAttribFormat(vertexArray_, a.attribute, 3, GL_FLOAT, GL_FALSE, a.offset);
    }
    gl_->glCreateTextures(GL_TEXTURE_1D, 1, &tableTexture_);
    gl_->glTextureStorage1D(tableTexture_, 1, GL_RGB32F, 256);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl_->glTextureParameteri(tableTexture_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    shapeDirty_ = tableDirty_ = instancesDirty_ = true;
    return true;
}

void TensorGlyphLayer::uploadShape()
{
    const std::vector<ShapeVertex> v = shape_ == vis::TensorGlyphShape::Ellipsoid ? sphere() : axes();
    gl_->glNamedBufferData(shapeBuffer_, static_cast<GLsizeiptr>(v.size() * sizeof(ShapeVertex)), v.data(), GL_STATIC_DRAW);
    shapeVertices_ = static_cast<GLsizei>(v.size());
    uploadedShape_ = shape_;
    shapeDirty_ = false;
}

void TensorGlyphLayer::draw(const RenderContext& context)
{
    if (!gl_ || !visible_ || count_ == 0)
        return;
    if (shapeDirty_ || uploadedShape_ != shape_)
        uploadShape();
    if (instancesDirty_) {
        gl_->glNamedBufferData(instanceBuffer_, static_cast<GLsizeiptr>(instances_.size() * sizeof(float)), instances_.data(), GL_DYNAMIC_DRAW);
        instancesDirty_ = false;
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
        tableDirty_ = false;
    }
    QOpenGLShaderProgram* program = context.shaders->get("tensorGlyphs");
    if (!program)
        return;
    program->bind();
    program->setUniformValue("uViewProjection", toQt(context.projection * context.view));
    program->setUniformValue("uView", toQt(context.view));
    program->setUniformValue("uTable", 0);
    program->setUniformValue("uLargest", static_cast<float>(largest_));
    gl_->glBindTextureUnit(0, tableTexture_);
    gl_->glBindVertexArray(vertexArray_);
    gl_->glDrawArraysInstanced(GL_TRIANGLES, 0, shapeVertices_, static_cast<GLsizei>(count_));
    gl_->glBindVertexArray(0);
    program->release();
}

void TensorGlyphLayer::shutdown()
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
