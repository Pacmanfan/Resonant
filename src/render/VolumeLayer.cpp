#include "VolumeLayer.h"

#include "visualization/Performance.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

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
uniform bool uHasTransfer;
uniform sampler1D uTransfer;
uniform float uTransferMinimum;
uniform float uTransferMaximum;
uniform bool uTransferLogarithmic;
uniform vec3 uClipMin;
uniform vec3 uClipMax;
uniform int uPlaneCount;
uniform vec4 uPlanes[6];        // in box coordinates: n . box + w >= 0 is kept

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
float rawValue(vec3 box) { return texture(uField, texel(box, uFieldSize)).r; }
// The transfer function's normalized value of a raw value, or -1 where it has none (not
// finite, or not positive on a logarithmic scale).
float transferT(float raw)
{
    if (isnan(raw) || isinf(raw))
        return -1.0;
    if (uTransferLogarithmic)
        return raw > 0.0 && uTransferMaximum > uTransferMinimum ? clamp(log(raw / uTransferMinimum) / log(uTransferMaximum / uTransferMinimum), 0.0, 1.0) : -1.0;
    return uTransferMaximum > uTransferMinimum ? clamp((raw - uTransferMinimum) / (uTransferMaximum - uTransferMinimum), 0.0, 1.0) : 0.5;
}
vec4 transferAt(float t) { return texture(uTransfer, t * (255.0 / 256.0) + 0.5 / 256.0); }
bool clippedAway(vec3 box)
{
    if (any(lessThan(box, uClipMin)) || any(greaterThan(box, uClipMax)))
        return true;
    for (int i = 0; i < uPlaneCount; ++i)
        if (dot(uPlanes[i].xyz, box) + uPlanes[i].w < 0.0)
            return true;
    return false;
}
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
uniform float uDensity;         // transfer: extinction per metre at table opacity 1
uniform float uBrightness;
uniform float uGradientResponse;
uniform bool uSkipEmpty;
uniform sampler3D uBricks;      // per brick of 8^3 samples: the smallest and largest value
uniform sampler2D uRangeOpacity;  // the table's largest opacity over a range of normalized values
uniform vec3 uBrickScale;       // bricks per unit of box coordinate
out vec4 outColor;

float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }

void main()
{
    // The ray from the eye through this fragment (a point of the box's surface), in box coordinates.
    vec3 direction = vBox - uEyeBox;
    vec3 boxMax = min(vec3(1.0), uClipMax);
    if (uCutAxis >= 0)
        boxMax[uCutAxis] = min(boxMax[uCutAxis], clamp(uCutPosition, 0.0, 1.0));
    vec3 boxMin = max(vec3(0.0), uClipMin);
    vec3 invDirection = 1.0 / direction;
    vec3 t0 = (boxMin - uEyeBox) * invDirection;
    vec3 t1 = (boxMax - uEyeBox) * invDirection;
    vec3 tNear = min(t0, t1), tFar = max(t0, t1);
    float enter = max(max(tNear.x, tNear.y), max(tNear.z, 0.0));
    float leave = min(min(tFar.x, tFar.y), tFar.z);
    // Clipping planes: each keeps a half-space, so the ray keeps an interval.
    for (int k = 0; k < uPlaneCount; ++k) {
        float along = dot(uPlanes[k].xyz, direction);
        float at = dot(uPlanes[k].xyz, uEyeBox) + uPlanes[k].w;
        if (abs(along) < 1e-12) {
            if (at < 0.0)
                discard;
        } else if (along > 0.0) {
            enter = max(enter, -at / along);
        } else {
            leave = min(leave, -at / along);
        }
    }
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
        if (uHasField && uShowField && uHasTransfer) {
            if (uSkipEmpty) {
                // Empty-space skipping: a brick whose values the table makes transparent is stepped over.
                vec2 range = texture(uBricks, (floor(p * uBrickScale) + 0.5) / max(ceil(uBrickScale), vec3(1.0))).rg;
                float lo = transferT(range.x), hi = transferT(range.y);
                if (uTransferLogarithmic && range.x <= 0.0)
                    lo = 0.0;
                if (lo >= 0.0 && hi >= 0.0) {
                    float maxOpacity = texelFetch(uRangeOpacity, ivec2(int(floor(lo * 63.0)), int(ceil(hi * 63.0))), 0).r;
                    if (maxOpacity <= 0.0) {
                        vec3 cell = floor(p * uBrickScale);
                        vec3 exitBox = (cell + step(0.0, direction)) / uBrickScale;
                        vec3 tExit = (exitBox - uEyeBox) * invDirection;
                        float exitT = min(min(tExit.x, tExit.y), tExit.z);
                        float skipped = max(0.0, floor((exitT - t) / dt));
                        t += skipped * dt;
                        i += int(skipped);
                        continue;
                    }
                }
            }
            float tv = transferT(rawValue(p));
            if (tv >= 0.0) {
                vec4 tf = transferAt(tv);
                float opacity = tf.a;
                if (uGradientResponse > 0.0) {
                    vec3 e = 1.0 / max(uFieldSize - 1.0, vec3(1.0));
                    vec3 g = vec3(transferT(rawValue(p + vec3(e.x, 0.0, 0.0))) - transferT(rawValue(p - vec3(e.x, 0.0, 0.0))),
                                  transferT(rawValue(p + vec3(0.0, e.y, 0.0))) - transferT(rawValue(p - vec3(0.0, e.y, 0.0))),
                                  transferT(rawValue(p + vec3(0.0, 0.0, e.z))) - transferT(rawValue(p - vec3(0.0, 0.0, e.z))));
                    // Full response at a change of a tenth of the range per sample.
                    opacity *= mix(1.0, clamp(length(g) * 5.0, 0.0, 1.0), uGradientResponse);
                }
                float a = 1.0 - exp(-uDensity * opacity * stepWorld);
                color += (1.0 - alpha) * a * tf.rgb * uBrightness;
                alpha += (1.0 - alpha) * a;
            }
        } else if (uHasField && uShowField && uFieldOpacity > 0.0) {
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
    if (clippedAway(vBox))
        discard;
    vec3 color = vec3(0.03, 0.035, 0.05);
    if (uHasField && uShowField && uHasTransfer) {
        float tv = transferT(rawValue(vBox));
        if (tv >= 0.0)
            color = transferAt(tv).rgb;
    } else if (uHasField && uShowField) {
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
    if (!same) {
        fieldDirty_ = true;
        bricksDirty_ = true;
    }
}

Status VolumeLayer::setDataset(std::shared_ptr<const visualization::FieldDataset> dataset, std::size_t frame)
{
    namespace vis = visualization;
    notes_.clear();
    if (!dataset) {
        dataset_.reset();
        converted_.reset();
        setField({});
        return Status::success();
    }
    const vis::FieldDataset& d = *dataset;
    if (Status s = d.validate(); !s)
        return s;
    if (d.layout.rank != 0 || d.complex)
        return Status::failure("a volume shows a real scalar: derive one first (a magnitude, a component, a level)");
    if (d.geometry->kind != vis::GeometryKind::Grid || d.geometry->grid.dimension() != 3)
        return Status::failure("a volume needs a three-dimensional grid");
    if (d.association != vis::Association::Point)
        return Status::failure("the volume layer draws values at the grid's samples (point association)");
    if (frame >= d.frames.size())
        return Status::failure("the dataset has no frame " + std::to_string(frame));
    const vis::StructuredGrid& g = d.geometry->grid;
    const vis::ValueView& v = d.frames[frame].components[0];
    const int largest = std::max({g.nu, g.nv, g.nw});
    const int textureStride = largest > maxTextureSize_ ? (largest + maxTextureSize_ - 1) / maxTextureSize_ : 1;
    const vis::VolumeResolution budget = voxelBudget_ > 0 ? vis::volumeResolution(g.nu, g.nv, g.nw, voxelBudget_) : vis::VolumeResolution{};
    const int stride = std::max(textureStride, budget.factor);
    if (budget.factor > textureStride)
        notes_.push_back(budget.notice);
    ScalarFieldGrid grid;
    grid.origin = g.origin;
    grid.nu = (g.nu - 1) / stride + 1;
    grid.nv = (g.nv - 1) / stride + 1;
    grid.nw = (g.nw - 1) / stride + 1;
    // The axes span the samples kept: (n' - 1) * stride of the (n - 1) intervals.
    grid.axisU = g.axisU * (static_cast<double>((grid.nu - 1) * stride) / (g.nu - 1));
    grid.axisV = g.axisV * (static_cast<double>((grid.nv - 1) * stride) / (g.nv - 1));
    grid.axisW = g.axisW * (static_cast<double>((grid.nw - 1) * stride) / (g.nw - 1));
    const bool packed = v.type() == vis::ScalarType::Float32 && v.stride() == static_cast<std::ptrdiff_t>(sizeof(float));
    if (packed && stride == 1 && !d.mask) {
        // The solver's own single-precision memory goes to the GPU: no copy.
        grid.owner = v.owner();
        grid.samples = static_cast<const float*>(v.data());
        converted_.reset();
    } else {
        auto values = std::make_shared<std::vector<float>>(grid.count());
        for (int w = 0; w < grid.nw; ++w)
            for (int iv = 0; iv < grid.nv; ++iv)
                for (int u = 0; u < grid.nu; ++u) {
                    const std::size_t t = g.index(u * stride, iv * stride, w * stride);
                    (*values)[static_cast<std::size_t>(u) + static_cast<std::size_t>(grid.nu) * (static_cast<std::size_t>(iv) + static_cast<std::size_t>(grid.nv) * static_cast<std::size_t>(w))] =
                        d.valid(t) ? static_cast<float>(v.real(t)) : std::numeric_limits<float>::quiet_NaN();
                }
        converted_ = values;
        grid.owner = values;
        grid.samples = values->data();
        if (!packed)
            notes_.push_back("values converted to single precision for the GPU (one copy of the frame)");
        if (d.mask)
            notes_.push_back("masked samples are not drawn (" + d.mask->reason + ")");
        if (stride > 1 && textureStride >= budget.factor)
            notes_.push_back("level of detail: every " + std::to_string(stride) + " sample(s) along each axis (the GPU holds at most " +
                             std::to_string(maxTextureSize_) + " per axis)");
    }
    nearest_ = d.metadata.interpolation == vis::Interpolation::Nearest;
    dataset_ = std::move(dataset);
    setField(grid);
    return Status::success();
}

std::size_t VolumeLayer::gpuBytes() const
{
    std::size_t bytes = static_cast<std::size_t>(textureSize_[0]) * static_cast<std::size_t>(textureSize_[1]) * static_cast<std::size_t>(textureSize_[2]) * sizeof(float);
    if (materialTexture_)
        bytes += static_cast<std::size_t>(material_.nu) * static_cast<std::size_t>(material_.nv) * static_cast<std::size_t>(material_.nw);
    if (transferTexture_)
        bytes += 256 * 4 * sizeof(float) + 64 * 64 * sizeof(float);
    if (brickTexture_)
        bytes += static_cast<std::size_t>(bricks_[0]) * static_cast<std::size_t>(bricks_[1]) * static_cast<std::size_t>(bricks_[2]) * 2 * sizeof(float);
    return bytes;
}

void VolumeLayer::uploadBricks()
{
    bricksDirty_ = false;
    if (brickTexture_)
        gl_->glDeleteTextures(1, &brickTexture_);
    brickTexture_ = 0;
    if (grid_.empty())
        return;
    const int n[3] = {grid_.nu, grid_.nv, grid_.nw};
    for (int a = 0; a < 3; ++a)
        bricks_[a] = std::max(1, (n[a] - 1 + 7) / 8);
    std::vector<float> range(static_cast<std::size_t>(bricks_[0]) * static_cast<std::size_t>(bricks_[1]) * static_cast<std::size_t>(bricks_[2]) * 2);
    for (int bw = 0; bw < bricks_[2]; ++bw)
        for (int bv = 0; bv < bricks_[1]; ++bv)
            for (int bu = 0; bu < bricks_[0]; ++bu) {
                float lo = std::numeric_limits<float>::infinity(), hi = -lo;
                // Samples 8b .. 8b + 8 inclusive: everything trilinear interpolation inside the brick reads.
                for (int w = 8 * bw; w <= std::min(8 * bw + 8, n[2] - 1); ++w)
                    for (int v = 8 * bv; v <= std::min(8 * bv + 8, n[1] - 1); ++v)
                        for (int u = 8 * bu; u <= std::min(8 * bu + 8, n[0] - 1); ++u) {
                            const float x = grid_.samples[static_cast<std::size_t>(u) + static_cast<std::size_t>(n[0]) * (static_cast<std::size_t>(v) + static_cast<std::size_t>(n[1]) * static_cast<std::size_t>(w))];
                            if (std::isfinite(x)) {
                                lo = std::min(lo, x);
                                hi = std::max(hi, x);
                            }
                        }
                const std::size_t b = static_cast<std::size_t>(bu) + static_cast<std::size_t>(bricks_[0]) * (static_cast<std::size_t>(bv) + static_cast<std::size_t>(bricks_[1]) * static_cast<std::size_t>(bw));
                range[2 * b] = std::isfinite(lo) ? lo : std::numeric_limits<float>::quiet_NaN();
                range[2 * b + 1] = std::isfinite(hi) ? hi : std::numeric_limits<float>::quiet_NaN();
            }
    gl_->glCreateTextures(GL_TEXTURE_3D, 1, &brickTexture_);
    gl_->glTextureStorage3D(brickTexture_, 1, GL_RG32F, bricks_[0], bricks_[1], bricks_[2]);
    gl_->glTextureSubImage3D(brickTexture_, 0, 0, 0, 0, bricks_[0], bricks_[1], bricks_[2], GL_RG, GL_FLOAT, range.data());
    gl_->glTextureParameteri(brickTexture_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl_->glTextureParameteri(brickTexture_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    for (const GLenum wrap : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
        gl_->glTextureParameteri(brickTexture_, wrap, GL_CLAMP_TO_EDGE);
}

void VolumeLayer::uploadTransfer()
{
    const auto& table = display_.transfer->table;
    if (table.size() != 256)
        return;
    if (!transferTexture_) {
        gl_->glCreateTextures(GL_TEXTURE_1D, 1, &transferTexture_);
        gl_->glTextureStorage1D(transferTexture_, 1, GL_RGBA32F, 256);
        gl_->glTextureParameteri(transferTexture_, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        gl_->glTextureParameteri(transferTexture_, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gl_->glTextureParameteri(transferTexture_, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl_->glCreateTextures(GL_TEXTURE_2D, 1, &rangeTexture_);
        gl_->glTextureStorage2D(rangeTexture_, 1, GL_R32F, 64, 64);
        gl_->glTextureParameteri(rangeTexture_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        gl_->glTextureParameteri(rangeTexture_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    gl_->glTextureSubImage1D(transferTexture_, 0, 0, 256, GL_RGBA, GL_FLOAT, table.data());
    // The largest opacity of the table between normalized values i / 63 and j / 63 (conservative:
    // every table entry the linear filter can blend in that range).
    std::vector<float> range(64 * 64, 0.0f);
    for (int i = 0; i < 64; ++i)
        for (int j = i; j < 64; ++j) {
            const int from = std::max(0, static_cast<int>(std::floor(i / 63.0 * 255.0)) - 1), to = std::min(255, static_cast<int>(std::ceil(j / 63.0 * 255.0)) + 1);
            float m = 0.0f;
            for (int k = from; k <= to; ++k)
                m = std::max(m, table[static_cast<std::size_t>(k)][3]);
            range[static_cast<std::size_t>(i) + 64 * static_cast<std::size_t>(j)] = m;
        }
    gl_->glTextureSubImage2D(rangeTexture_, 0, 0, 0, 64, 64, GL_RED, GL_FLOAT, range.data());
    uploadedTable_ = table;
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
    GLint maxSize = 0;
    gl_->glGetIntegerv(GL_MAX_3D_TEXTURE_SIZE, &maxSize);
    if (maxSize > 0)
        maxTextureSize_ = maxSize;
    fieldDirty_ = !grid_.empty();
    materialDirty_ = !material_.empty();
    bricksDirty_ = !grid_.empty();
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
        const GLint filter = nearest_ ? GL_NEAREST : GL_LINEAR;
        gl_->glTextureParameteri(fieldTexture_, GL_TEXTURE_MIN_FILTER, filter);
        gl_->glTextureParameteri(fieldTexture_, GL_TEXTURE_MAG_FILTER, filter);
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
    const bool transfer = display_.transfer && display_.transfer->table.size() == 256 && transferTexture_;
    program.setUniformValue("uHasTransfer", transfer);
    program.setUniformValue("uTransfer", 2);
    if (transfer) {
        program.setUniformValue("uTransferMinimum", static_cast<float>(display_.transfer->minimum));
        program.setUniformValue("uTransferMaximum", static_cast<float>(display_.transfer->maximum));
        program.setUniformValue("uTransferLogarithmic", display_.transfer->logarithmic);
    }
    const Eigen::Vector3d lo = display_.clipMin.cwiseMax(0.0), hi = display_.clipMax.cwiseMin(1.0);
    program.setUniformValue("uClipMin", QVector3D(static_cast<float>(lo.x()), static_cast<float>(lo.y()), static_cast<float>(lo.z())));
    program.setUniformValue("uClipMax", QVector3D(static_cast<float>(hi.x()), static_cast<float>(hi.y()), static_cast<float>(hi.z())));
    // World planes n . x + d >= 0 in box coordinates: x = O + A s gives (A^T n) . s + (n . O + d) >= 0.
    const Eigen::Matrix3d a = (Eigen::Matrix3d() << grid_.axisU, grid_.axisV, grid_.axisW).finished();
    QVector4D planes[6];
    const int count = static_cast<int>(std::min<std::size_t>(display_.clipPlanes.size(), 6));
    for (int k = 0; k < count; ++k) {
        const Eigen::Vector4d& p = display_.clipPlanes[static_cast<std::size_t>(k)];
        const Eigen::Vector3d n = p.head<3>();
        const Eigen::Vector3d nb = a.transpose() * n;
        planes[k] = QVector4D(static_cast<float>(nb.x()), static_cast<float>(nb.y()), static_cast<float>(nb.z()), static_cast<float>(n.dot(grid_.origin) + p.w()));
    }
    program.setUniformValue("uPlaneCount", count);
    program.setUniformValueArray("uPlanes", planes, 6);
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
    if (display_.transfer && display_.transfer->table.size() == 256 && (!transferTexture_ || uploadedTable_ != display_.transfer->table))
        uploadTransfer();
    if (display_.transfer && display_.skipEmptySpace && (bricksDirty_ || !brickTexture_))
        uploadBricks();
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
    gl_->glBindTextureUnit(2, transferTexture_);
    gl_->glBindTextureUnit(3, brickTexture_);
    gl_->glBindTextureUnit(4, rangeTexture_);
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
        // Steps: as set, or (0) twice the samples along the box's diagonal: the data's own resolution.
        const int adaptive = static_cast<int>(2.0 * std::sqrt(static_cast<double>(grid_.nu * grid_.nu + grid_.nv * grid_.nv + grid_.nw * grid_.nw)));
        volume->setUniformValue("uSteps", std::clamp(display_.steps > 0 ? display_.steps : adaptive, 16, 2048));
        const bool transfer = display_.transfer && display_.transfer->table.size() == 256;
        volume->setUniformValue("uDensity", static_cast<float>(transfer ? display_.transfer->density : 0.0));
        volume->setUniformValue("uBrightness", static_cast<float>(transfer ? display_.transfer->brightness : 1.0));
        volume->setUniformValue("uGradientResponse", static_cast<float>(transfer ? std::clamp(display_.transfer->gradientResponse, 0.0, 1.0) : 0.0));
        volume->setUniformValue("uSkipEmpty", transfer && display_.skipEmptySpace && brickTexture_ != 0);
        volume->setUniformValue("uBricks", 3);
        volume->setUniformValue("uRangeOpacity", 4);
        volume->setUniformValue("uBrickScale", QVector3D(static_cast<float>((grid_.nu - 1) / 8.0), static_cast<float>((grid_.nv - 1) / 8.0),
                                                         static_cast<float>((grid_.nw - 1) / 8.0)));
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
    for (GLuint* t : {&transferTexture_, &brickTexture_, &rangeTexture_})
        if (*t) {
            gl_->glDeleteTextures(1, t);
            *t = 0;
        }
    uploadedTable_.clear();
    gl_->glDeleteVertexArrays(1, &vertexArray_);
    gl_->glDeleteBuffers(1, &vertexBuffer_);
    fieldTexture_ = materialTexture_ = vertexArray_ = vertexBuffer_ = 0;
    textureSize_[0] = textureSize_[1] = textureSize_[2] = 0;
    gl_ = nullptr;
    fieldDirty_ = !grid_.empty();
    materialDirty_ = !material_.empty();
    bricksDirty_ = !grid_.empty();
}

VolumeDisplay::Transfer displayTransfer(const visualization::TransferFunction& tf, const visualization::ColorMap& map)
{
    VolumeDisplay::Transfer t;
    t.table = tf.table(map);
    t.minimum = tf.scale.minimum;
    t.maximum = tf.scale.maximum;
    if (tf.scale.scaling == visualization::Scaling::Symmetric) {
        const double m = std::max(std::abs(tf.scale.minimum), std::abs(tf.scale.maximum));
        t.minimum = -m;
        t.maximum = m;
    }
    t.logarithmic = tf.scale.scaling == visualization::Scaling::Logarithmic;
    t.density = tf.density;
    t.brightness = tf.brightness;
    t.gradientResponse = tf.gradientResponse;
    return t;
}

}  // namespace resonant::render
