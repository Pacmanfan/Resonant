// What happens to light at an interface (REQ-CHAT-20261206-002, RES-COPT-003).
//
// Pure functions, tested against closed forms (Born and Wolf, Principles of Optics, ch. 1):
//   reflection     r = d - 2 (d . n) n
//   refraction     Snell's law in vector form: with eta = n1 / n2, c = -d . n (n faces the
//                  incident ray), t = eta d + (eta c - sqrt(1 - eta^2 (1 - c^2))) n
//   total internal reflection when eta^2 (1 - c^2) > 1
//   Fresnel        rs = (n1 cos i - n2 cos t) / (n1 cos i + n2 cos t),
//                  rp = (n2 cos i - n1 cos t) / (n2 cos i + n1 cos t), with complex indices and
//                  cos t = sqrt(1 - (n1/n2)^2 sin^2 i) for absorbing media (metals);
//                  unpolarized power reflectance R = (|rs|^2 + |rp|^2) / 2
// Light is unpolarized at every event: the s and p parts are not carried separately
// (polarization transport is not modelled).
#pragma once

#include "foundation/Types.h"

#include <complex>
#include <optional>

namespace resonant::optics {

// The mirror direction of `d` about the unit normal `n` (either orientation).
Vec3 reflect(const Vec3& d, const Vec3& n);

// The refracted direction of unit `d` through the unit normal `n` from index n1 into n2 (real
// parts), or nullopt for total internal reflection. `n` may face either way.
std::optional<Vec3> refract(const Vec3& d, const Vec3& n, double n1, double n2);

struct FresnelResult {
    double rs = 0, rp = 0;  // power reflectances |rs|^2, |rp|^2
    double reflectance = 0; // unpolarized: (Rs + Rp) / 2
    bool totalInternalReflection = false;
};

// Reflectance at incidence cosine `cosIncidence` (in [0, 1]) from medium n1 (real) into n2
// (complex: n + i k).
FresnelResult fresnel(double cosIncidence, double n1, std::complex<double> n2);

// The critical angle (rad) from n1 into n2 < n1, or nullopt when there is none.
std::optional<double> criticalAngle(double n1, double n2);

// Brewster's angle (rad) from n1 into n2 (real).
double brewsterAngle(double n1, double n2);

}  // namespace resonant::optics
