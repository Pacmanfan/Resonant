// Deterministic sampling for the optical tracer (REQ-CHAT-20261206-002, RES-COPT-006).
//
// A ray's random numbers depend only on the run's seed, the ray's index and the dimension
// asked for, never on the thread that traces it: a result is the same for any number of
// threads. Emission uses a scrambled Halton sequence (a low-discrepancy sequence, Cranley-
// Patterson rotated by the seed), so an aperture and a cone are covered evenly and the
// irradiance converges faster than with independent samples; anything else uses a hash.
#pragma once

#include "foundation/Types.h"

#include <cstdint>

namespace resonant::optics {

// A 64-bit mix (SplitMix64's finalizer): consecutive inputs give unrelated outputs.
std::uint64_t mix64(std::uint64_t x);

// A uniform number in [0, 1) from (seed, index, dimension): a hash, no state.
double hashUniform(std::uint64_t seed, std::uint64_t index, std::uint32_t dimension);

// The radical inverse of `index` in `base` (the Halton sequence's coordinate).
double radicalInverse(std::uint64_t index, std::uint32_t base);

// Point `index` of the scrambled Halton sequence in dimension `dimension` (0..11): the
// radical inverse in the dimension's prime base, rotated by a seed-dependent offset.
double haltonUniform(std::uint64_t seed, std::uint64_t index, std::uint32_t dimension);

// Two vectors that complete `axis` (unit) to a right-handed orthonormal frame.
void orthonormalBasis(const Vec3& axis, Vec3& u, Vec3& v);

// A direction in the cone of half-angle `halfAngle` about `axis` (unit), uniform in solid
// angle: cos(theta) uniform in [cos(halfAngle), 1].
Vec3 uniformCone(const Vec3& axis, double halfAngle, double u1, double u2);

// A direction about `axis` with probability density proportional to cos(theta)^m over the
// solid angle within `halfAngle` (m = 0: uniform; m = 1: Lambertian).
Vec3 cosinePowerCone(const Vec3& axis, double m, double halfAngle, double u1, double u2);

// A point of the unit disc, uniform in area (concentric mapping of Shirley and Chiu).
void uniformDisc(double u1, double u2, double& x, double& y);

// A standard normal pair from two uniforms (Box-Muller).
void standardNormalPair(double u1, double u2, double& z1, double& z2);

}  // namespace resonant::optics
