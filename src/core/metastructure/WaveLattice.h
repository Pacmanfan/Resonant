#pragma once

// Lattices of engineered wave structures (RES-META-015): the translations
// that map a periodic structure onto itself, their reciprocal lattice and
// the symmetry operations the translations allow.
//
// This module describes structure only. It contains no physics and includes
// no physics domain or coupling (tools/check_layering.py): each wave domain
// applies its own equations to the description (ADR-000241).
#include "foundation/Result.h"
#include "foundation/Types.h"

#include <nlohmann/json.hpp>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::metastructure {

enum class LatticeKind {
    Chain,        // one dimension: a1 = (a, 0, 0)
    Square,       // a1 = (a, 0), a2 = (0, a)
    Rectangular,  // a1 = (a, 0), a2 = (0, b)
    Triangular,   // a1 = (a, 0), a2 = (a/2, a sqrt(3)/2): one site per cell
    Hexagonal,    // the honeycomb arrangement: the triangular translations with two sites per cell
    Cubic,        // three dimensions: a1, a2, a3 along the axes, equal lengths
    Custom        // any linearly independent vectors
};

std::string_view toString(LatticeKind kind);
Result<LatticeKind> latticeKindFromString(std::string_view text);

struct Lattice {
    LatticeKind kind = LatticeKind::Square;
    int dimensions = 2;                 // 1, 2 or 3: how many of `vectors` are translations
    std::array<Vec3, 3> vectors{Vec3(1, 0, 0), Vec3(0, 1, 0), Vec3(0, 0, 1)};  // m; unused ones are unit axes

    static Lattice chain(double a);
    static Lattice square(double a);
    static Lattice rectangular(double a, double b);
    static Lattice triangular(double a);
    static Lattice hexagonal(double a);  // a: the translation length (sqrt(3) times the site spacing)
    static Lattice cubic(double a);
    static Result<Lattice> custom(const std::vector<Vec3>& translations);

    Status validate() const;

    // Length (1D), area (2D) or volume (3D) of the cell, in m, m^2 or m^3.
    double cellMeasure() const;
    // Reciprocal vectors b_i with a_i . b_j = 2 pi delta_ij, 1/m, spanning the same subspace as the translations.
    std::array<Vec3, 3> reciprocal() const;
    // Cartesian position of fractional coordinates (s1, s2, s3), and the inverse.
    Vec3 position(const Vec3& fractional) const;
    Vec3 fractional(const Vec3& position) const;
    // The fractional coordinates reduced to [0, 1) along each translation; other components unchanged.
    Vec3 wrap(const Vec3& fractional) const;
    // The same lattice turned by `angle` (rad) about the z axis, or scaled along each translation.
    Lattice rotated(double angle) const;
    Lattice scaled(double s1, double s2 = 1.0, double s3 = 1.0) const;
    // Sites of one cell in fractional coordinates: one at the centre, two for the honeycomb.
    std::vector<Vec3> sites() const;
    // Orders n of the rotations about z (by 2 pi / n) that map the translations onto lattice vectors: among 2, 3, 4, 6.
    std::vector<int> rotationOrders() const;
    // True when a point is a lattice translation (to a tolerance relative to the shortest vector).
    bool isTranslation(const Vec3& displacement, double tolerance = 1e-9) const;

    nlohmann::json toJson() const;
    static Result<Lattice> fromJson(const nlohmann::json& value);
    friend bool operator==(const Lattice& a, const Lattice& b);
};

}  // namespace resonant::metastructure
