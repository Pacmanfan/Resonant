#pragma once

// Three-dimensional material visualization of a stack (REQ-CHAT-20261128-008,
// RES-FAM-025, ADR-000237): the data a viewer draws, in the stack's own frame
// (x along its length, y across it, z its normal from the base). The body is the
// one the layered-solid analyses solve.
//
// What is drawn:
// - Regions: each region's closed boundary surface, triangulated from the
//   quadratic element faces (so curved layers stay curved).
// - Layer boundaries: lines on the outer surface where two layers meet.
// - Interfaces: the perimeter of each declared interface, with its mechanical
//   and thermal model.
// - Directions: in-plane material axes of oriented (anisotropic) layers, and
//   the principal axis of a tensor conductivity field.
// - One field on the surface: material properties (density, modulus,
//   conductivity), the static analysis's von Mises stress, equivalent strain,
//   strain-energy density and displacement, the conduction temperature, and the
//   piezoelectric static electric field.
//
// Every field states its unit, its range, the solver that computed it and its
// sampling:
// - "per element": one value per element at its centre, drawn flat on the
//   element's faces;
// - "per node": the solver's nodal values, drawn on the nodes.
// Nothing is smoothed beyond the solver's own resolution. A field no solver here
// computes for a stack (the magnetic field) is refused with the reason.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class MaterialLibrary;
}

namespace resonant::coupling {

struct ViewLine {
    Vec3 from = Vec3::Zero(), to = Vec3::Zero();
};

// A closed, outward-oriented triangulated surface.
struct ViewSurface {
    std::string id, label, material;
    std::vector<Vec3> positions;
    std::vector<std::array<std::uint32_t, 3>> triangles;
    std::vector<char> outer;  // per triangle: on the body's outer surface (else between two regions)
};

struct ViewField {
    std::string key, label, unit;
    std::string sampling;  // "per element" or "per node"
    std::string source;    // the solver, its fidelity
    double minimum = 0.0, maximum = 0.0;
    std::vector<Vec3> positions;
    std::vector<double> values;  // one per position
    std::vector<std::array<std::uint32_t, 3>> triangles;
};

struct ViewInterface {
    std::string id, mechanical, thermal;
    std::vector<ViewLine> outline;
};

struct ViewGlyph {
    Vec3 at = Vec3::Zero();
    Vec3 direction = Vec3::UnitX();  // scaled to about half the element's size
    std::string layer, basis;        // basis: "material axis 1" or "conductivity principal axis"
};

struct MatterView {
    std::string architecture, stack;
    std::vector<ViewSurface> regions;
    std::vector<ViewLine> layerBoundaries;
    std::vector<ViewInterface> interfaces;
    std::vector<ViewGlyph> directions;
    std::optional<ViewField> field;
    int elements = 0;
    double size = 0.0;  // the body's largest dimension (m)
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

struct ViewFieldInfo {
    std::string key, label, unit, sampling;
    std::string needs;  // what it takes: the options it reads, or why it is unavailable
    bool available = true;
};
const std::vector<ViewFieldInfo>& matterViewFields();

// `field` empty: the geometry only. Options: those of the layered-solid analyses
// (surface, mesh, sublayers, supports, loads, thermal) and, for the electric field,
// "voltage" (V across the piezoelectric layers, default 1).
Result<MatterView> buildMatterView(const matter::Architecture& architecture, const std::string& stack, const MaterialLibrary& library,
                                   const std::string& field = {}, const nlohmann::json& options = nlohmann::json::object());

}  // namespace resonant::coupling
