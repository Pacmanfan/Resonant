// An optical scene: media, elements, sources, targets and the trace settings
// (REQ-CHAT-20261206-002, RES-COPT-004). JSON form `resonant.optical-scene`, version 1.
//
// Elements are made of boundaries. A boundary is a surface with a medium on its front (+w)
// side and one on its back side; light crossing it is reflected and refracted (Fresnel), or
// reflected and absorbed when the far medium is opaque (a metal), or absorbed (an absorber).
//   plate     a slab of a medium between a front face (+w, at +thickness/2) and a back face
//             (-w, at -thickness/2), each flat or a freeform height field measured along its
//             own outward normal, with four flat edges
//   mirror    a surface whose back side is a metal (or any opaque medium)
//   lens      a singlet: two spherical faces a centre thickness apart (each face's radius > 0:
//             it bulges outward, convex; < 0: concave; 0: flat); no edge surface (rays that
//             would reach the edge are not traced correctly: keep them inside the aperture)
//   surface   any surface between two named media
//   absorber  a surface that absorbs whatever reaches it (a baffle, a beam dump)
// A medium is named by id: an entry of `media` ({"reference": catalogue id}, {"material":
// library id} or {"n": .., "k": ..}), or directly a catalogue id ("air", "pmma", ...), or
// "vacuum". The ambient medium fills everything outside the elements.
// Targets are surfaces that record the irradiance on a grid (plane or sphere cap) or per
// triangle (a mesh, e.g. a scene object's tessellation); a matte target absorbs what reaches
// it, a detector lets it pass. Volumes record the fluence rate and energy density in voxels,
// and probes the power passing near a point (optics/Fluence.h, RES-COPT-026); neither stops the
// light.
#pragma once

#include "foundation/Result.h"
#include "optics/OpticsFidelity.h"
#include "optics/OpticalMedium.h"
#include "optics/OpticalSource.h"
#include "optics/Fluence.h"
#include "optics/OpticalSurface.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant {
class MaterialLibrary;
}

namespace resonant::optics {

struct OpticalTarget {
    std::string id = "screen", name;
    OpticalSurface surface = OpticalSurface::plane(Vec3(0, 0, 0.5), Vec3(0, 0, -1), Vec3(0, 1, 0), 0.3, 0.3);
    bool absorbs = true;  // matte screen; false: a detector light passes through
    int nx = 128, ny = 128;
    std::vector<std::pair<double, double>> bands;  // wavelength bands (m) recorded separately

    // The cell a hit falls in (-1: none), and the cells' areas on the surface.
    int cell(const SurfaceHit& hit) const;
    std::vector<double> cellAreas() const;
    nlohmann::json toJson() const;
    static Result<OpticalTarget> fromJson(const nlohmann::json& j);
};

struct TraceSettings {
    Fidelity fidelity = Fidelity::Standard;
    std::uint64_t rays = 0;           // 0: the fidelity's
    std::uint64_t seed = 1;
    int maxDepth = 32;                // interface events per ray before it is truncated
    double minRelativePower = 1e-4;   // a branch below this fraction of its emitted ray's power is truncated
    std::uint64_t recordPaths = 0;    // 0: the fidelity's
    bool bilinearDeposit = false;     // spread a hit over the 4 nearest cells (cloud in cell)
    int threads = 0;                  // 0: every hardware thread
    int targetResolution = 0;         // 0: each target's own grid

    std::uint64_t effectiveRays() const;
    std::uint64_t effectivePaths() const;
    nlohmann::json toJson() const;
    static Result<TraceSettings> fromJson(const nlohmann::json& j);
};

struct OpticalBoundary {
    std::string id, element;
    std::string kind = "refractive";  // "refractive" | "mirror" | "absorber"
    OpticalSurface surface;
    int front = 0, back = 0;          // media indices
    int coating = -1;                 // mirror: the reflecting (opaque) medium
    bool twoSided = false;            // mirror: reflects on its back side too (else absorbs there)
};

struct OpticalScene {
    std::string id = "scene", name;
    std::string ambient = "air";
    nlohmann::json media = nlohmann::json::array();     // [{"id", "reference" | "material" | "n"/"k"}]
    nlohmann::json elements = nlohmann::json::array();  // element definitions (see above)
    std::vector<OpticalSource> sources;
    std::vector<OpticalTarget> targets;
    std::vector<OpticalVolume> volumes;
    std::vector<OpticalProbe> probes;
    TraceSettings settings;

    nlohmann::json toJson() const;
    static Result<OpticalScene> fromJson(const nlohmann::json& j);
};

// A scene resolved for tracing: media with their data, elements as boundaries.
struct CompiledScene {
    std::vector<OpticalMedium> media;   // [0] is the ambient medium
    std::vector<std::string> mediumIds;
    std::vector<OpticalBoundary> boundaries;
    std::vector<OpticalSource> sources;
    std::vector<OpticalTarget> targets;
    std::vector<OpticalVolume> volumes;
    std::vector<OpticalProbe> probes;
    TraceSettings settings;
    double extent = 1.0;                // m: the size of the scene (escaped rays are drawn this far)

    int medium(const std::string& id) const;
    OpticalBoundary* boundary(const std::string& id);
};

// `library` resolves {"material": id} media; it may be null when none is used.
Result<CompiledScene> compile(const OpticalScene& scene, const MaterialLibrary* library = nullptr);

}  // namespace resonant::optics
