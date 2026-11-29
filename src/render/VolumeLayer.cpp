#include "VolumeLayer.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace resonant::render {

namespace {

// Signed values: cool for negative, warm for positive, dark at zero so that a
// quiet region stays quiet on a dark background.
constexpr std::array<float, 3> kNegativeFar = {0.55f, 0.90f, 1.00f};
constexpr std::array<float, 3> kNegativeNear = {0.05f, 0.35f, 0.95f};
constexpr std::array<float, 3> kPositiveNear = {0.95f, 0.30f, 0.05f};
constexpr std::array<float, 3> kPositiveFar = {1.00f, 0.92f, 0.55f};
// Magnitudes: black-body-like, dark to bright (monotonic in lightness).
constexpr std::array<std::array<float, 3>, 6> kMagnitude = {{
    {0.02f, 0.02f, 0.10f}, {0.30f, 0.06f, 0.45f}, {0.72f, 0.16f, 0.42f},
    {0.96f, 0.42f, 0.20f}, {0.99f, 0.76f, 0.25f}, {1.00f, 0.98f, 0.80f},
}};
// Material levels: pale glass to deep teal.
constexpr std::array<float, 3> kMaterialLow = {0.62f, 0.80f, 0.84f};
constexpr std::array<float, 3> kMaterialHigh = {0.16f, 0.52f, 0.62f};

const char* const kVertex = R"(#version 450 core
layout(location = 0) in vec3 inCoordinate;  // box coordinate in [0, 1]^3
uniform mat4 uViewProjection;
uniform mat4 uBoxToWorld;
out vec3 vBox;
void main()
{
    vBox = inCoordinate;
    gl_Position = uViewProjection * uBoxToWorld * vec4(inCoordinate, 1.0);
}
)";

const char* const kCommon = R"(#version 450 core
uniform sampler3D uField;
uniform sampler3D uMaterial;
uniform bool uHasField;
uniform bool uHasMaterial;
uniform int uQuantity;          // 0 signed, 1 magnitude
uniform float uScale;
uniform vec3 uFieldSize;        // samples along each axis
uniform vec3 uMaterialSize;
uniform vec3 uNegativeFar, uNegativeNear, uPositiveNear, uPositiveFar;
uniform vec3 uMagnitude[6];
uniform vec3 uMaterialLow, uMaterialHigh;

// Texel centres are at (i + 0.5) / n; sample i lies at box coordinate i / (n - 1).
vec3 texel(vec3 box, vec3 size) { return (box * (size - 1.0) + 0.5) / size; }

float fieldValue(vec3 box) { return texture(uField, texel(box, uFieldSize)).r / uScale; }
float materialLevel(vec3 box) { return texture(uMaterial, texel(box, uMaterialSize)).r; }

vec3 signedColor(float s)
{
    float a = clamp(abs(s), 0.0, 1.0);
    return s < 0.0 ? mix(uNegativeNear, uNegativeFar, a) : mix(uPositiveNear, uPositiveFar, a);
}

vec3 magnitudeColor(float t)
{
    float x = clamp(t, 0.0, 1.0) * 5.0;
    int i = min(int(floor(x)), 4);
    return mix(uMagnitude[i], uMagnitude[i + 1], x - float(i));
}

vec3 fieldColor(float v) { return uQuantity == 0 ? signedColor(v) : magnitudeColor(v); }
vec3 materialColor(float level) { return mix(uMaterialLow, uMaterialHigh, clamp(level, 0.0, 1.0)); }
)";

const char* const kVolumeFragment = R"(
in vec3 vBox;
uniform vec3 uEyeBox;           // the eye in box coordinates
uniform mat3 uBoxToWorldLinear; // box directions to world (for lengths)
uniform mat3 uNormalMatrix;     // box gradients to world normals
uniform float uDiagonal;        // world length of the box diagonal
uniform float uFieldOpacity;
uniform float uOpacityExponent;
uniform float uMaterialOpacity;
uniform float uEdgeStrength;
uniform int uCutAxis;
uniform float uCutPosition;
uniform int uSteps;
uniform bool uShowField;
out vec4 outColor;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

void main()
{
    // The ray from the eye through this fragment (a point of the box's surface), in box coordinates.
    vec3 direction = vBox - uEyeBox;
    vec3 boxMax = vec3(1.0);
    if (uCutAxis >= 0)
        boxMax[uCutAxis] = clamp(uCutPosition, 0.0, 1.0);
    vec3 invDirection = 1.0 / direction;
    vec3 t0 = (vec3(0.0) - uEyeBox) * invDirection;
    vec3 t1 = (boxMax - uEyeBox) * invDirection;
    vec3 tNear = min(t0, t1), tFar = max(t0, t1);
    float enter = max(max(tNear.x, tNear.y), max(tNear.z, 0.0));
    float leave = min(min(tFar.x, tFar.y), tFar.z);
    if (leave <= enter)
        discard;

    float worldPerT = length(uBoxToWorldLinear * direction);
    float stepWorld = uDiagonal / float(uSteps);
    float dt = stepWorld / worldPerT;
    int count = min(int((leave - enter) / dt) + 1, 2 * uSteps);
    float t = enter + dt * hash(gl_FragCoord.xy);
    float unit = stepWorld / uDiagonal;  // the step as a fraction of the diagonal

    vec3 color = vec3(0.0);
    float alpha = 0.0;
    float previousLevel = -1.0;
    for (int i = 0; i < count && alpha < 0.985; ++i, t += dt) {
        vec3 p = uEyeBox + t * direction;
        if (uHasMaterial && uMaterialOpacity > 0.0) {
            float level = materialLevel(p);
            if (previousLevel < 0.0)
                previousLevel = level;
            // The bulk: a faint tint that thickens with the level.
            if (level > 0.004) {
                float a = 1.0 - exp(-uMaterialOpacity * (0.6 + 2.4 * level) * 3.0 * unit);
                color += (1.0 - alpha) * a * materialColor(level) * 0.55;
                alpha += (1.0 - alpha) * a;
            }
            // An interface: where the level changes along the ray. Lit by the
            // surface normal (the gradient of the level), brighter at grazing view.
            float jump = abs(level - previousLevel);
            if (jump > 0.02 && uEdgeStrength > 0.0) {
                vec3 e = 1.5 / uMaterialSize;
                vec3 gradient = vec3(materialLevel(p + vec3(e.x, 0.0, 0.0)) - materialLevel(p - vec3(e.x, 0.0, 0.0)),
                                     materialLevel(p + vec3(0.0, e.y, 0.0)) - materialLevel(p - vec3(0.0, e.y, 0.0)),
                                     materialLevel(p + vec3(0.0, 0.0, e.z)) - materialLevel(p - vec3(0.0, 0.0, e.z)));
                vec3 normal = normalize(uNormalMatrix * gradient + vec3(1e-6));
                vec3 view = normalize(uBoxToWorldLinear * direction);
                float facing = abs(dot(normal, view));
                float rim = pow(1.0 - facing, 2.0);
                float a = clamp(uEdgeStrength * uMaterialOpacity * (0.10 + 0.9 * rim) * min(1.0, jump * 12.0), 0.0, 0.9);
                vec3 lit = materialColor(max(level, previousLevel)) * (0.55 + 0.45 * facing) + vec3(0.35) * rim;
                color += (1.0 - alpha) * a * lit;
                alpha += (1.0 - alpha) * a;
            }
            previousLevel = level;
        }
        if (uHasField && uShowField && uFieldOpacity > 0.0) {
            float v = fieldValue(p);
            float m = clamp(abs(v), 0.0, 1.0);
            float density = pow(m, uOpacityExponent);
            float a = 1.0 - exp(-uFieldOpacity * density * 60.0 * unit);
            // Emission: brighter than its opacity alone, so wavefronts glow.
            color += (1.0 - alpha) * a * fieldColor(v) * (0.8 + 0.6 * m);
            alpha += (1.0 - alpha) * a;
        }
    }
    outColor = vec4(color, alpha);  // premultiplied
}
)";

const char* const kSliceFragment = R"(
in vec3 vBox;
uniform float uMaterialOpacity;
uniform bool uShowField;
out vec4 outColor;
void main()
{
    vec3 color = vec3(0.03, 0.035, 0.05);
    if (uHasField && uShowField) {
        float v = fieldValue(vBox);
        // On a slice the scale is read directly: no opacity curve, values beyond the scale are clipped.
        color = uQuantity == 0 ? mix(color, signedColor(v), clamp(abs(v), 0.0, 1.0)) : magnitudeColor(v);
    }
    if (uHasMaterial && uMaterialOpacity > 0.0) {
        float level = materialLevel(vBox);
        vec3 e = 1.0 / uMaterialSize;
        float edge = abs(materialLevel(vBox + vec3(e.x, 0.0, 0.0)) - materialLevel(vBox - vec3(e.x, 0.0, 0.0)))
                   + abs(materialLevel(vBox + vec3(0.0, e.y, 0.0)) - materialLevel(vBox - vec3(0.0, e.y, 0.0)))
                   + abs(materialLevel(vBox + vec3(0.0, 0.0, e.z)) - materialLevel(vBox - vec3(0.0, 0.0, e.z)));
        if (level > 0.004)
            color = mix(color, materialColor(level), 0.30 * uMaterialOpacity);
        color = mix(color, vec3(0.85, 0.95, 1.0), clamp(edge * 6.0, 0.0, 1.0) * min(1.0, 2.0 * uMaterialOpacity));
    }
    outColor = vec4(color, 1.0);
}
)";

template <typename T>
Eigen::Vector3f toVector(const T& c)
{
    return Eigen::Vector3f(c[0], c[1], c[2]);
}

QVector3D toQt(const std::array<float, 3>& c)
{
    return QVector3D(c[0], c[1], c[2]);
}

}  // namespace

Eigen::Vector3f signedColor(float s)
{
    const float a = std::clamp(std::abs(s), 0.0f, 1.0f);
    return s < 0.0f ? ((1.0f - a) * toVector(kNegativeNear) + a * toVector(kNegativeFar)).eval()
                    : ((1.0f - a) * toVector(kPositiveNear) + a * toVector(kPositiveFar)).eval();
}

Eigen::Vector3f magnitudeColor(float t)
{
    const float x = std::clamp(t, 0.0f, 1.0f) * 5.0f;
    const int i = std::min(static_cast<int>(std::floor(x)), 4);
    const float f = x - static_cast<float>(i);
    return (1.0f - f) * toVector(kMagnitude[static_cast<size_t>(i)]) + f * toVector(kMagnitude[static_cast<size_t>(i + 1)]);
}

Eigen::Vector3f materialColor(float level)
{
    const float a = std::clamp(level, 0.0f, 1.0f);
    return (1.0f - a) * toVector(kMaterialLow) + a * toVector(kMaterialHigh);
}

float volumeOpacity(float normalizedMagnitude, float exponent)
{
    return std::pow(std::clamp(normalizedMagnitude, 0.0f, 1.0f), exponent);
}

void VolumeLayer::setField(const ScalarFieldGrid& grid)
{
    const bool same = grid.samples == grid_.samples && grid.nu == grid_.nu && grid.nv == grid_.nv && grid.nw == grid_.nw;
    grid_ = grid;
    if (!same)
        fieldDirty_ = true;
}

void VolumeLayer::setMaterial(const MaterialGrid& material)
{
    const bool same = material.levels == material_.levels && material.nu == material_.nu && material.nv == material_.nv
                      && material.nw == material_.nw;
    material_ = material;
    if (!same)
        materialDirty_ = true;
}

bool VolumeLayer::initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders)
{
    gl_ = &gl;
    const std::string volume = std::string(kCommon) + kVolumeFragment;
    const std::string slice = std::string(kCommon) + kSliceFragment;
    // The slice program is plain texturing and must build. The ray marcher is the demanding one:
    // without it the layer still draws slices and says so (volumeAvailable), instead of failing the renderer.
    if (!shaders.get("volume-slice") && !shaders.add("volume-slice", kVertex, slice.c_str()))
        return false;
    volumeAvailable_ = shaders.get("volume") || shaders.add("volume", kVertex, volume.c_str());
    gl_->glCreateBuffers(1, &vertexBuffer_);
    gl_->glNamedBufferData(vertexBuffer_, 36 * 3 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    gl_->glCreateVertexArrays(1, &vertexArray_);
    gl_->glVertexArrayVertexBuffer(vertexArray_, 0, vertexBuffer_, 0, 3 * sizeof(float));
    gl_->glEnableVertexArrayAttrib(vertexArray_, 0);
    gl_->glVertexArrayAttribFormat(vertexArray_, 0, 3, GL_FLOAT, GL_FALSE, 0);
    gl_->glVertexArrayAttribBinding(vertexArray_, 0, 0);
    fieldDirty_ = !grid_.empty();
    materialDirty_ = !material_.empty();
    return true;
}

void VolumeLayer::uploadField()
{
    fieldDirty_ = false;
    const bool sameSize = fieldTexture_ && grid_.nu == textureSize_[0] && grid_.nv == textureSize_[1] && grid_.nw == textureSize_[2];
    if (grid_.empty() || !sameSize) {
        if (fieldTexture_)
            gl_->glDeleteTextures(1, &fieldTexture_);
        fieldTexture_ = 0;
        textureSize_[0] = textureSize_[1] = textureSize_[2] = 0;
    }
    if (grid_.empty())
        return;
    if (!fieldTexture_) {
        gl_->glCreateTextures(GL_TEXTURE_3D, 1, &fieldTexture_);
        gl_->glTextureStorage3D(fieldTexture_, 1, GL_R32F, grid_.nu, grid_.nv, grid_.nw);
        gl_->glTextureParameteri(fieldTexture_, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        gl_->glTextureParameteri(fieldTexture_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        for (const GLenum wrap : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
            gl_->glTextureParameteri(fieldTexture_, wrap, GL_CLAMP_TO_EDGE);
        textureSize_[0] = grid_.nu;
        textureSize_[1] = grid_.nv;
        textureSize_[2] = grid_.nw;
        ++allocations_;
    }
    gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl_->glTextureSubImage3D(fieldTexture_, 0, 0, 0, 0, grid_.nu, grid_.nv, grid_.nw, GL_RED, GL_FLOAT, grid_.samples);
    ++uploads_;
}

void VolumeLayer::uploadMaterial()
{
    materialDirty_ = false;
    if (materialTexture_)
        gl_->glDeleteTextures(1, &materialTexture_);
    materialTexture_ = 0;
    if (material_.empty())
        return;
    gl_->glCreateTextures(GL_TEXTURE_3D, 1, &materialTexture_);
    gl_->glTextureStorage3D(materialTexture_, 1, GL_R8, material_.nu, material_.nv, material_.nw);
    gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    gl_->glTextureSubImage3D(materialTexture_, 0, 0, 0, 0, material_.nu, material_.nv, material_.nw, GL_RED, GL_UNSIGNED_BYTE,
                             material_.levels->data());
    gl_->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl_->glTextureParameteri(materialTexture_, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl_->glTextureParameteri(materialTexture_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (const GLenum wrap : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
        gl_->glTextureParameteri(materialTexture_, wrap, GL_CLAMP_TO_EDGE);
    ++allocations_;
    ++uploads_;
}

void VolumeLayer::setCommonUniforms(QOpenGLShaderProgram& program)
{
    program.setUniformValue("uField", 0);
    program.setUniformValue("uMaterial", 1);
    program.setUniformValue("uHasField", fieldTexture_ != 0);
    program.setUniformValue("uHasMaterial", materialTexture_ != 0);
    program.setUniformValue("uQuantity", static_cast<int>(display_.quantity));
    program.setUniformValue("uScale", static_cast<float>(display_.scale > 0.0 ? display_.scale : 1.0));
    program.setUniformValue("uFieldSize", QVector3D(static_cast<float>(std::max(2, grid_.nu)), static_cast<float>(std::max(2, grid_.nv)),
                                                    static_cast<float>(std::max(2, grid_.nw))));
    program.setUniformValue("uMaterialSize", QVector3D(static_cast<float>(std::max(2, material_.nu)), static_cast<float>(std::max(2, material_.nv)),
                                                       static_cast<float>(std::max(2, material_.nw))));
    program.setUniformValue("uNegativeFar", toQt(kNegativeFar));
    program.setUniformValue("uNegativeNear", toQt(kNegativeNear));
    program.setUniformValue("uPositiveNear", toQt(kPositiveNear));
    program.setUniformValue("uPositiveFar", toQt(kPositiveFar));
    QVector3D magnitude[6];
    for (size_t i = 0; i < 6; ++i)
        magnitude[i] = toQt(kMagnitude[i]);
    program.setUniformValueArray("uMagnitude", magnitude, 6);
    program.setUniformValue("uMaterialLow", toQt(kMaterialLow));
    program.setUniformValue("uMaterialHigh", toQt(kMaterialHigh));
    program.setUniformValue("uMaterialOpacity", static_cast<float>(std::clamp(display_.materialOpacity, 0.0, 1.0)));
    program.setUniformValue("uShowField", display_.showField);
}

void VolumeLayer::draw(const RenderContext& context)
{
    if (!gl_)
        return;
    if (fieldDirty_)
        uploadField();
    if (materialDirty_)
        uploadMaterial();
    if (!display_.visible || grid_.empty() || !fieldTexture_)
        return;
    QOpenGLShaderProgram* volume = volumeAvailable_ ? context.shaders->get("volume") : nullptr;
    QOpenGLShaderProgram* slice = context.shaders->get("volume-slice");
    if (!slice)
        return;

    Eigen::Matrix4d boxToWorld = Eigen::Matrix4d::Identity();
    boxToWorld.block<3, 1>(0, 0) = grid_.axisU;
    boxToWorld.block<3, 1>(0, 1) = grid_.axisV;
    boxToWorld.block<3, 1>(0, 2) = grid_.axisW;
    boxToWorld.block<3, 1>(0, 3) = grid_.origin;
    const Eigen::Matrix4d viewProjection = context.projection * context.view;
    gl_->glBindTextureUnit(0, fieldTexture_);
    gl_->glBindTextureUnit(1, materialTexture_);
    gl_->glBindVertexArray(vertexArray_);

    std::vector<float> vertices;
    const auto quad = [&](const Eigen::Vector3f& corner, const Eigen::Vector3f& a, const Eigen::Vector3f& b) {
        for (const auto& [s, t] : {std::pair{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}) {
            const Eigen::Vector3f p = corner + s * a + t * b;
            vertices.insert(vertices.end(), {p.x(), p.y(), p.z()});
        }
    };
    const Eigen::Vector3f ex = Eigen::Vector3f::UnitX(), ey = Eigen::Vector3f::UnitY(), ez = Eigen::Vector3f::UnitZ();

    // --- slices: opaque, depth-tested like any surface ---
    if (display_.showSliceU)
        quad(static_cast<float>(std::clamp(display_.sliceU, 0.0, 1.0)) * ex, ey, ez);
    if (display_.showSliceV)
        quad(static_cast<float>(std::clamp(display_.sliceV, 0.0, 1.0)) * ey, ex, ez);
    if (display_.showSliceW)
        quad(static_cast<float>(std::clamp(display_.sliceW, 0.0, 1.0)) * ez, ex, ey);
    if (!vertices.empty()) {
        gl_->glNamedBufferSubData(vertexBuffer_, 0, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data());
        slice->bind();
        slice->setUniformValue("uViewProjection", toQt(viewProjection));
        slice->setUniformValue("uBoxToWorld", toQt(boxToWorld));
        setCommonUniforms(*slice);
        gl_->glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size() / 3));
        slice->release();
    }

    // --- the volume: the box's far faces, rays marched from the eye, blended over the frame ---
    if (display_.showVolume && volume) {
        vertices.clear();
        quad(Eigen::Vector3f::Zero(), ey, ex);  // w = 0 (outward normal -w)
        quad(ez, ex, ey);                       // w = 1
        quad(Eigen::Vector3f::Zero(), ex, ez);  // v = 0
        quad(ey, ez, ex);                       // v = 1
        quad(Eigen::Vector3f::Zero(), ez, ey);  // u = 0
        quad(ex, ey, ez);                       // u = 1
        gl_->glNamedBufferSubData(vertexBuffer_, 0, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data());
        const Eigen::Matrix4d worldToBox = boxToWorld.inverse();
        const Vec3 eye = context.camera ? context.camera->eye() : Vec3(0.0, 0.0, 1.0);
        const Eigen::Vector4d eyeBox = worldToBox * Eigen::Vector4d(eye.x(), eye.y(), eye.z(), 1.0);
        const Eigen::Matrix3d linear = boxToWorld.block<3, 3>(0, 0);
        const Eigen::Matrix3d normalMatrix = linear.inverse().transpose();
        QMatrix3x3 linearQt, normalQt;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) {
                linearQt(r, c) = static_cast<float>(linear(r, c));
                normalQt(r, c) = static_cast<float>(normalMatrix(r, c));
            }
        volume->bind();
        volume->setUniformValue("uViewProjection", toQt(viewProjection));
        volume->setUniformValue("uBoxToWorld", toQt(boxToWorld));
        setCommonUniforms(*volume);
        volume->setUniformValue("uEyeBox", QVector3D(static_cast<float>(eyeBox.x()), static_cast<float>(eyeBox.y()), static_cast<float>(eyeBox.z())));
        volume->setUniformValue("uBoxToWorldLinear", linearQt);
        volume->setUniformValue("uNormalMatrix", normalQt);
        volume->setUniformValue("uDiagonal", static_cast<float>((grid_.axisU + grid_.axisV + grid_.axisW).norm()));
        volume->setUniformValue("uFieldOpacity", static_cast<float>(std::clamp(display_.fieldOpacity, 0.0, 1.0)));
        volume->setUniformValue("uOpacityExponent", static_cast<float>(std::clamp(display_.opacityExponent, 0.2, 6.0)));
        volume->setUniformValue("uEdgeStrength", static_cast<float>(std::clamp(display_.edgeStrength, 0.0, 1.0)));
        volume->setUniformValue("uCutAxis", display_.cutAxis >= 0 && display_.cutAxis <= 2 ? display_.cutAxis : -1);
        volume->setUniformValue("uCutPosition", static_cast<float>(display_.cutPosition));
        volume->setUniformValue("uSteps", std::clamp(display_.steps, 16, 1024));
        gl_->glEnable(GL_BLEND);
        gl_->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        gl_->glDepthMask(GL_FALSE);
        gl_->glEnable(GL_CULL_FACE);
        // The far faces: one fragment per pixel, also with the eye inside the box.
        gl_->glCullFace(linear.determinant() >= 0.0 ? GL_FRONT : GL_BACK);
        gl_->glDrawArrays(GL_TRIANGLES, 0, 36);
        gl_->glDisable(GL_CULL_FACE);
        gl_->glCullFace(GL_BACK);
        gl_->glDepthMask(GL_TRUE);
        gl_->glDisable(GL_BLEND);
        volume->release();
    }
    gl_->glBindVertexArray(0);
}

void VolumeLayer::shutdown()
{
    if (!gl_)
        return;
    if (fieldTexture_)
        gl_->glDeleteTextures(1, &fieldTexture_);
    if (materialTexture_)
        gl_->glDeleteTextures(1, &materialTexture_);
    gl_->glDeleteVertexArrays(1, &vertexArray_);
    gl_->glDeleteBuffers(1, &vertexBuffer_);
    fieldTexture_ = materialTexture_ = vertexArray_ = vertexBuffer_ = 0;
    textureSize_[0] = textureSize_[1] = textureSize_[2] = 0;
    gl_ = nullptr;
    fieldDirty_ = !grid_.empty();
    materialDirty_ = !material_.empty();
}

}  // namespace resonant::render
