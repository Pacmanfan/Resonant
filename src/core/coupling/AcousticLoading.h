#pragma once

// Sound pressure loading a structure's face, and the face radiating back
// (REQ-CHAT-20261128-058, RES-BELL-005, ADR-000242): the coupling model
// "acoustic.pressure-to-structure" for a flat rectangular face whose back is
// shielded.
//
// The traction on the face is t = -p_b n, with p_b the blocked pressure: the
// pressure on the face held still. For a face flush in a large rigid baffle it
// is exactly twice the incident pressure, for any source (the image source). For
// a face over a sealed housing small against the wavelength it is the incident
// pressure. With the structure's deflection w(x) = q phi(x) along +n (q the
// modal coordinate, phi the shape), the generalized force is
//     F = - integral p_b(x) phi(x) dA,
// integrated here over the face with the field's own variation in amplitude and
// phase (Gauss-Legendre). The uniform-pressure value -p_b(centre) integral phi dA
// is also given, named as the approximation it is, with the field's
// non-uniformity over the face.
//
// The moving face radiates. For a face short against the wavelength it is a
// simple source of volume velocity U = j omega q S_phi, S_phi = integral phi dA:
//     baffle:   P_rad = rho c k^2 |U|^2 / (4 pi),   housing: rho c k^2 |U|^2 / (8 pi),
// that is a resistance R_rad = rho c k^2 S_phi^2 / (2 pi) or / (4 pi) at the modal
// coordinate. Load and radiation are reciprocal: a resonator whose other damping
// equals R_rad absorbs I lambda^2 / (2 pi) (baffle) or I lambda^2 / (4 pi) from a
// plane wave of intensity I - the largest absorption cross-section of a simple
// source, which the tests reproduce.
//
// Not modelled: the reactive loading by the fluid (its added mass, estimated and
// reported but not applied), a face long against the wavelength (k L above 1 is
// refused for the radiation), diffraction at a finite baffle or housing.

#include "acoustics/SourceExcitation.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace resonant::coupling {

struct ExposedFace {
    Vec3 origin = Vec3::Zero();    // the middle of the root edge, m (world)
    Vec3 axis = Vec3(1, 0, 0);     // along the length
    Vec3 normal = Vec3(0, 0, 1);   // out of the exposed face
    double length = 0.0, width = 0.0;  // m
    std::string mounting = "baffle";   // baffle, housing
    Status validate() const;
    double blockedFactor() const { return mounting == "baffle" ? 2.0 : 1.0; }
    Vec3 centre() const { return origin + axis.normalized() * (0.5 * length); }
    // The world point at s (0..1 along the length) and t (-1/2..1/2 across the width).
    Vec3 point(double s, double t) const;
};

// The deflection along +n per unit modal coordinate at s = x / L.
using FaceShape = std::function<double(double)>;

struct FaceLoad {
    Complex generalizedForce;         // N per unit modal coordinate, with the field's variation over the face
    Complex uniformGeneralizedForce;  // N: the uniform-pressure approximation with the pressure at the centre
    Complex netForce;                 // N along +n on the whole face
    Complex centrePressure;           // Pa, incident, at the middle of the face
    Complex blockedPressure;          // Pa, at the middle of the face
    double nonUniformity = 0.0;       // max |P - P_centre| / |P_centre| over the quadrature points
    double shapeArea = 0.0;           // m^2: integral phi dA (the volume displaced per unit coordinate)
    double incidentIntensity = 0.0;   // W/m^2 into the face at its middle, the structure absent
    double incidentPower = 0.0;       // W: that intensity times the face's area (a reference, not a bound)
    int points = 0;
    std::vector<std::string> assumptions;
};

Result<FaceLoad> faceLoad(const acoustics::Excitation& excitation, const acoustics::Medium& medium, double frequencyHz, const ExposedFace& face,
                          const FaceShape& shape, int pointsAlong = 16, int pointsAcross = 4);

// The generalized force in time, for a transient: -sum w phi p_b(x, t).
class FaceLoadSignal {
public:
    static Result<FaceLoadSignal> create(const acoustics::Excitation& excitation, const acoustics::Medium& medium, const ExposedFace& face,
                                         const FaceShape& shape, int pointsAlong = 16, int pointsAcross = 4);
    double force(double t) const;          // N per unit modal coordinate
    double centrePressure(double t) const; // Pa, incident, at the middle of the face
    double firstArrival() const { return firstArrival_; }  // s
    double lastArrival() const { return lastArrival_; }    // s: when the sound has reached the whole face

private:
    std::shared_ptr<acoustics::ExcitationSignal> signal_;
    std::vector<Vec3> points_;
    std::vector<double> weights_;  // -gamma w phi, N/Pa
    Vec3 centre_ = Vec3::Zero();
    double firstArrival_ = 0.0, lastArrival_ = 0.0;
};

struct FaceRadiation {
    double resistance = 0.0;         // N s/m at the modal coordinate
    double compactness = 0.0;        // k L
    double addedMassEstimate = 0.0;  // kg at the modal coordinate: a baffled piston of the same displaced volume; not applied
    std::vector<std::string> assumptions;
};
Result<FaceRadiation> faceRadiation(const acoustics::Medium& medium, double frequencyHz, const ExposedFace& face, double shapeArea);

// Gauss-Legendre nodes (on 0..1) and weights (summing to 1).
void gaussLegendre01(int n, std::vector<double>& nodes, std::vector<double>& weights);

}  // namespace resonant::coupling
