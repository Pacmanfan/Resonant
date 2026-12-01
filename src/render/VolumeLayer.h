// Displays a real scalar field sampled on a regular grid in three dimensions,
// together with the material it travels through: as a volume (rays marched
// through the grid, front to back), as up to three orthogonal slices, or both.
//
// The layer draws stored data. The field samples are uploaded as one texture
// and replaced in place when a new time step is shown (same size: no
// reallocation); the material map is a second texture uploaded once. The
// quantity, the colour scale, the opacity, the cut-away and the camera are
// uniforms: changing them never re-uploads anything.
//
// What the colours mean is fixed here and exposed to legends and tests
// (signedColor, magnitudeColor, materialColor): a signed quantity uses a
// diverging scale around zero, a magnitude a sequential one. The layer never
// labels anything; the caller knows which physical quantity it handed over.
#pragma once

#include "RenderLayer.h"

#include "foundation/Result.h"
#include "visualization/FieldDataset.h"
#include "visualization/TransferFunction.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant::render {

// A real field on a grid. Sample (iu, iv, iw) is stored at index
// iu + nu * (iv + nv * iw) and lies at origin + iu/(nu-1) axisU + iv/(nv-1) axisV + iw/(nw-1) axisW.
struct ScalarFieldGrid {
    Vec3 origin = Vec3::Zero();
    Vec3 axisU = Vec3::UnitX();
    Vec3 axisV = Vec3::UnitY();
    Vec3 axisW = Vec3::UnitZ();
    int nu = 0, nv = 0, nw = 0;
    std::shared_ptr<const void> owner;  // keeps the samples alive
    const float* samples = nullptr;

    bool empty() const { return !samples || nu < 2 || nv < 2 || nw < 2; }
    size_t count() const { return static_cast<size_t>(nu) * static_cast<size_t>(nv) * static_cast<size_t>(nw); }
};

// The material of every cell of the same box as a number in [0, 1]: 0 is the
// surrounding medium (drawn as nothing), larger values are drawn denser and
// further along the material colour scale. The caller decides what the number
// stands for (for example the refractive index contrast) and labels it.
struct MaterialGrid {
    int nu = 0, nv = 0, nw = 0;
    std::shared_ptr<const std::vector<std::uint8_t>> levels;  // nu*nv*nw, 0..255

    bool empty() const { return !levels || nu < 2 || nv < 2 || nw < 2 || levels->size() != static_cast<size_t>(nu) * nv * nw; }
};

enum class VolumeQuantity {
    Signed,     // value / scale in [-1, 1], diverging colours, opacity from |value|
    Magnitude,  // value / scale in [0, 1], sequential colours, opacity from the value
};

struct VolumeDisplay {
    bool visible = true;
    bool showVolume = true;        // the ray-marched volume
    bool showField = true;         // false: the material alone
    VolumeQuantity quantity = VolumeQuantity::Signed;
    double scale = 1.0;            // the value at the end of the colour scale, in the field's unit
    double fieldOpacity = 1.0;     // 0..1 overall density of the field
    double opacityExponent = 1.4;  // opacity ~ (|value| / scale)^exponent: small values stay transparent
    double materialOpacity = 0.35; // 0 hides the material, 1 makes its bulk nearly opaque
    double edgeStrength = 0.6;     // how strongly material interfaces are drawn
    // Cut-away: everything with a box coordinate above `cutPosition` along
    // `cutAxis` (0, 1, 2) is removed, so the inside can be seen. -1 = none.
    int cutAxis = -1;
    double cutPosition = 0.5;
    // Slices through the box, as fractions in [0, 1] of each axis.
    bool showSliceU = false, showSliceV = false, showSliceW = false;
    double sliceU = 0.5, sliceV = 0.5, sliceW = 0.5;
    int steps = 220;               // samples along the longest ray: visual quality only; 0: twice the samples along the box's diagonal
    // A transfer function (REQ-CHAT-20261128-015; visualization/TransferFunction): when set, the
    // field's colour and opacity come from its table over the normalized value instead of the
    // fixed signed / magnitude scales, with the opacity per metre of ray.
    struct Transfer {
        std::vector<std::array<float, 4>> table;  // 256 RGBA over the normalized value
        double minimum = 0.0, maximum = 1.0;      // the values at the ends of the table
        bool logarithmic = false;
        double density = 50.0;          // extinction per metre at table opacity 1
        double brightness = 1.0;        // emission relative to the colour
        double gradientResponse = 0.0;  // 0..1: opacity weighted by the normalized gradient magnitude
    };
    std::optional<Transfer> transfer;
    // Clipping (box coordinates [0, 1]^3, and world planes n . x + d >= 0 kept, at most six):
    // applied to the volume and the slices alike.
    Eigen::Vector3d clipMin = Eigen::Vector3d::Zero(), clipMax = Eigen::Vector3d::Ones();
    std::vector<Eigen::Vector4d> clipPlanes;
    // With a transfer function: bricks of 8^3 samples whose values the table makes fully
    // transparent are stepped over (the image is the same, the rays shorter).
    bool skipEmptySpace = true;
};

class VolumeLayer final : public RenderLayer {
public:
    // Sets (or clears, with an empty grid) the field. A grid of the same size
    // as the current one replaces the texture's contents in place.
    void setField(const ScalarFieldGrid& grid);
    // A real scalar dataset of the data model on a three-dimensional grid, frame `frame`. Packed
    // single-precision values are uploaded from the dataset's own memory; other types are
    // converted once. A grid larger than the GPU's 3D-texture limit is shown at a level of detail
    // (every n-th sample), stated in notes().
    Status setDataset(std::shared_ptr<const visualization::FieldDataset> dataset, std::size_t frame = 0);
    const std::vector<std::string>& notes() const { return notes_; }
    // The most samples a volume may hold (REQ-CHAT-20261128-028; 0: no budget beyond the GPU's texture
    // limit); a larger dataset is sampled every n-th voxel on all axes and notes() says so.
    void setVoxelBudget(std::size_t voxels) { voxelBudget_ = voxels; }
    // GPU memory the layer's textures hold (bytes).
    std::size_t gpuBytes() const;
    void setMaterial(const MaterialGrid& material);
    void setDisplay(const VolumeDisplay& display) { display_ = display; }
    const VolumeDisplay& display() const { return display_; }
    bool hasField() const { return !grid_.empty(); }
    const ScalarFieldGrid& field() const { return grid_; }
    // Texture allocations and content uploads so far (for verifying that a
    // new time step re-uses the texture and a display change uploads nothing).
    int allocationCount() const { return allocations_; }
    int uploadCount() const { return uploads_; }
    // False when the graphics driver could not build the ray-marching program:
    // the volume is then not drawn (slices still are) and the caller falls back to them.
    bool volumeAvailable() const { return volumeAvailable_; }

    bool initialize(QOpenGLFunctions_4_5_Core& gl, ShaderLibrary& shaders) override;
    void draw(const RenderContext& context) override;
    void shutdown() override;

private:
    void uploadField();
    void uploadBricks();
    void uploadTransfer();
    void uploadMaterial();
    void setCommonUniforms(QOpenGLShaderProgram& program);

    QOpenGLFunctions_4_5_Core* gl_ = nullptr;
    ScalarFieldGrid grid_;
    MaterialGrid material_;
    VolumeDisplay display_;
    bool fieldDirty_ = false, materialDirty_ = false;
    int textureSize_[3] = {0, 0, 0};
    GLuint fieldTexture_ = 0, materialTexture_ = 0;
    GLuint transferTexture_ = 0, brickTexture_ = 0, rangeTexture_ = 0;
    int bricks_[3] = {0, 0, 0};
    bool bricksDirty_ = false;
    std::vector<std::array<float, 4>> uploadedTable_;
    std::shared_ptr<const visualization::FieldDataset> dataset_;
    std::shared_ptr<const std::vector<float>> converted_;  // the dataset's values as float when they are not packed float
    std::vector<std::string> notes_;
    std::size_t voxelBudget_ = 0;
    int maxTextureSize_ = 2048;
    bool nearest_ = false;  // the dataset's values are nearest-sample (voxels): no trilinear filtering
    GLuint vertexArray_ = 0, vertexBuffer_ = 0;
    int allocations_ = 0, uploads_ = 0;
    bool volumeAvailable_ = true;
};

// The colours as the shader computes them: a signed value s in [-1, 1], a
// magnitude and a material level in [0, 1].
Eigen::Vector3f signedColor(float s);
Eigen::Vector3f magnitudeColor(float t);
Eigen::Vector3f materialColor(float level);
// The opacity (per unit of the box's diagonal, before the overall density) the
// volume gives a normalized magnitude: zero at zero, increasing.
float volumeOpacity(float normalizedMagnitude, float exponent);

// The layer's form of a transfer function: its 256-entry table through the map, its range and
// scaling, density, brightness and gradient response.
VolumeDisplay::Transfer displayTransfer(const visualization::TransferFunction& transfer, const visualization::ColorMap& map);

}  // namespace resonant::render
