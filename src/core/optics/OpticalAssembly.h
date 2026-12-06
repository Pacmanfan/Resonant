// An optical assembly: optical components placed in space, the structured form of a scene's
// elements (REQ-CHAT-20261206-014, ADR-000337 decision 5, RES-LUMA-011).
//
// A component is a plate (two faces, each flat or a freeform height field), a lens (two
// spherical faces), a mirror (a flat or freeform reflecting face) or an absorber. Each sits in
// its own frame: `position` is its centre, `axis` the direction its front face looks along
// (the +w side) and `up` orients its rectangle. The assembly turns into the elements of an
// OpticalScene, which the engine compiles and traces: the assembly adds no optics of its own,
// it only describes geometry and materials. Lengths are in metres.
//
// JSON form: {"id", "name", "components": [{"id", "name", "kind", "material", "position",
// "axis", "up", "width", "height", "thickness", "diameter", "frontRadius", "backRadius",
// "front": face, "back": face, "coating", "twoSided"}]}, a face being {"shape": "flat"} or
// {"shape": "height-field", "nx", "ny", "heights"}: the same faces as a scene's plates.
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "optics/OpticalScene.h"
#include "optics/OpticalSurface.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::optics {

struct AssemblyFace {
    std::string shape = "flat";  // "flat" | "height-field"
    HeightField field;           // a height-field face: heights along the face's outward normal

    bool isFlat() const { return shape == "flat"; }
    nlohmann::json toJson() const;
    static Result<AssemblyFace> fromJson(const nlohmann::json& j, double width, double height);
};

struct AssemblyComponent {
    std::string id = "component", name;
    std::string kind = "plate";        // "plate" | "lens" | "mirror" | "absorber"
    std::string material = "pmma";     // the medium inside (plate, lens) or the coating (mirror)
    Vec3 position = Vec3::Zero();
    Vec3 axis = Vec3::UnitZ();         // the front face's outward normal
    Vec3 up = Vec3::UnitY();
    double width = 0.1, height = 0.1;  // m: a plate's, mirror's or absorber's rectangle
    double thickness = 0.01;           // m: a plate's (between its faces' base planes) or a lens's centre
    double diameter = 0.025;           // m: a lens
    double frontRadius = 0.0, backRadius = 0.0;  // m: a lens's faces (> 0 convex, < 0 concave, 0 flat)
    AssemblyFace front, back;          // a plate's faces; a mirror's reflecting face is `front`
    bool twoSided = false;             // a mirror reflecting on both sides

    Status validate() const;
    // The scene element of this component.
    nlohmann::json element() const;
    nlohmann::json toJson() const;
    static Result<AssemblyComponent> fromJson(const nlohmann::json& j);
};

struct OpticalAssembly {
    std::string id = "assembly", name;
    std::vector<AssemblyComponent> components;

    Status validate() const;
    const AssemblyComponent* find(const std::string& id) const;
    AssemblyComponent* find(const std::string& id);
    // Appends the components to a scene as its elements.
    void addTo(OpticalScene& scene) const;
    nlohmann::json toJson() const;
    static Result<OpticalAssembly> fromJson(const nlohmann::json& j);
};

}  // namespace resonant::optics
