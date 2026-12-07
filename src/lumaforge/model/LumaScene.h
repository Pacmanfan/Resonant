// A project's optical scene: the assembly, the light and the projection surface, built for the
// shared optical engine (REQ-CHAT-20261206-014, RES-LUMA-009, RES-LUMA-010, RES-LUMA-011,
// ADR-000337).
//
// LumaForge's scene frame, in metres: the optic's centre at the origin; the light travels
// along +z; +y is up in the projected image.
//   refractive  the optic is a plate of the design's material, its light-facing (front) face
//               at z = -thickness/2, its exit (back) face at +thickness/2; the screen faces it
//               at z = distance (measured from the optic's centre)
//   reflective  the optic is a mirror at the origin tilted 45° about x, its reflecting face
//               towards the light and towards +y; the screen faces it at y = distance
// Until a design exists the optic is a blank: flat faces, so a forward simulation shows the
// light before any design. The project's `assembly`, once it holds components, replaces the
// blank. The screen records the irradiance over 1.5 times the intended image in each
// direction, so light that falls outside the image is seen.
//
// The scene is the input of the engine's tracer; LumaForge traces nothing itself.
#pragma once

#include "LumaProject.h"
#include "SourcePresets.h"

#include "OpticsEngine.h"

#include <cstdint>
#include <string>
#include <vector>

namespace lumaforge {

// The optic's outline (design.advanced: opticWidth, opticHeight, thickness).
struct OpticGeometry {
    double width = 0.10, height = 0.10, thickness = 0.008;  // m
};
OpticGeometry opticGeometry(const LumaProject& project);

// The advanced design values, checked when they are set: the optic's opticWidth and
// opticHeight (0 to 2 m), its thickness (0 to 0.2 m) and the trace seed (a whole number >= 1);
// the design's objectives (LumaDesign): weightNcc, weightSsim, weightRmse and weightEfficiency
// (0 to 10), smoothing (0 to 100), maxSlope (0 to 5), maxSag (0 to 0.1 m), floor (0 to 0.5) and
// corrections (a whole number, 0 to 10); the further illumination conditions (LumaConditions);
// a custom material (below); the curved projection surface's surfaceRadius (a number, at least
// 1 cm either way).
Status validateDesignAdvanced(const DesignSettings& design);
Status validateProjectionAdvanced(const ProjectionSettings& projection);

// A material of the user's own (REQ-CHAT-20261206-019, RES-LUMA-010): design.material "custom"
// with design.advanced.customMaterial = {"name", "index" (1.2 to 2.6), "absorption" (1/m, the
// intensity coefficient at 550 nm)}; without it, n = 1.5 and no absorption. It becomes a
// constant medium of the optical engine: one index at every wavelength (no dispersion in this
// version) and k = alpha * 550 nm / (4 pi).
inline constexpr const char* kCustomMaterial = "custom";
struct CustomMaterial {
    std::string name = "Custom material";
    double index = 1.5;
    double absorption = 0.0;  // 1/m
    double extinction() const;
    nlohmann::json medium() const;  // the engine scene's medium declaration
};
Result<CustomMaterial> customMaterial(const nlohmann::json& definition);
// The optic's medium (the catalogue's, or the custom one) and the media a scene must declare.
Result<resonant::optics::OpticalMedium> projectMedium(const LumaProject& project);
nlohmann::json projectMedia(const LumaProject& project);

// Whether the optic is a mirror (a reflective projection or architecture).
bool isReflective(const LumaProject& project);

// The unshaped optic for the project: a flat plate, or a flat mirror.
Result<resonant::optics::OpticalAssembly> blankAssembly(const LumaProject& project);
// The project's assembly when it has components, otherwise the blank.
Result<resonant::optics::OpticalAssembly> projectAssembly(const LumaProject& project);
// Whether every component of the assembly is flat (no design applied).
bool isBlank(const resonant::optics::OpticalAssembly& assembly);

// Where the image should appear.
struct ScreenFrame {
    std::string shape = "plane";  // plane | sphere
    Vec3 center = Vec3(0, 0, 1), normal = Vec3(0, 0, -1), up = Vec3(0, 1, 0);
    double imageWidth = 0.2, imageHeight = 0.2;  // m: the intended image
    double width = 0.3, height = 0.3;            // m: the recorded region
    double radius = 0.0;                         // sphere: signed radius (> 0: concave towards the optic)
};
Result<ScreenFrame> screenFrame(const LumaProject& project);

struct SceneOptions {
    std::string quality;          // "" : the project's (preview | design | validation)
    std::uint64_t rays = 0;       // 0: the quality's
    std::uint64_t seed = 0;       // 0: the project's (design.advanced.seed, else 1)
    int threads = 0;              // 0: every hardware thread
    int resolution = 0;           // screen cells across; 0: the quality's
};

struct BuiltScene {
    resonant::optics::OpticalScene scene;
    resonant::optics::OpticalAssembly assembly;
    ApertureFrame aperture;
    ScreenFrame screen;
    std::string quality;
    std::string configurationHash;  // SHA-256 of what determines the result
    std::vector<std::string> notes; // plain sentences shown with the result
};

Result<BuiltScene> buildScene(const LumaProject& project, const SceneOptions& options = {});

// The hash of a scene's optics and trace settings (not the thread count, nor the scene's id and
// name, which are the project's).
std::string configurationHash(const resonant::optics::OpticalScene& scene);

}  // namespace lumaforge
