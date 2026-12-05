#pragma once

// The singing bowl's wall (REQ-CHAT-20261130-011, Prompt 40 stage 3a, RES-VMF-020..024, ADR-000293).
//
// A bowl of revolution with a closed bottom, meshed with the layered solid's 20-node elements
// (mechanics/LayeredSolid, a surface of revolution whose meridian starts on the axis: the elements
// around the bottom's centre collapse and their nodes merge, as at a sphere's pole). Fidelity Level 1:
// linear elasticity of the wall, every number computed.
//
// 1. The bowl: its inner surface's meridian from the bottom's centre (r = 0) out to the rim - a flat
//    base of a stated radius joined smoothly to a quarter ellipse that rises to the rim, or a meridian
//    given point by point - with a wall thickness that varies linearly along it from the bottom to the
//    rim, and its material.
// 2. Its base: free, or resting on a cushion: springs along the axis (and a stated fraction of their
//    stiffness sideways) under the outer face of the bottom within the cushion's radius, of a stated
//    total stiffness, spread in proportion to each node's distance from the axis (a uniform cushion).
// 3. Its modes: the finite-element eigenproblem; each mode classified by the rim's motion - its kind
//    (the rim moving radially: bending; around the axis: torsional; along it: axial), the dominant
//    circumferential harmonic n (nodal diameters) and the sign changes of the wall's normal
//    displacement along the meridian from the rim to the centre (nodal circles m) - and the modes in
//    which the bowl moves as a body (rigid, or rocking and bouncing on its cushion) told apart by
//    their mass-weighted projection on the six rigid motions. The singing modes are the (n, 0)
//    bending modes, n >= 2; each n > 0 comes as a degenerate pair.
// 4. Its steady response to a harmonic force at the rim (striking or rubbing represented as a force
//    of one frequency: the stick-slip of rubbing is not modelled), with the wall's loss factor: the
//    rim's displacement at the drive point and a quarter and an eighth of the way round, and the
//    mean input power against the damping's dissipation.

#include "foundation/Result.h"
#include "mechanics/Analyses.h"
#include "mechanics/ElasticMaterial.h"
#include "mechanics/LayeredSolid.h"

#include <nlohmann/json.hpp>

#include <array>
#include <complex>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

struct SingingBowl {
    std::string id, name;
    // The inner surface: a flat base of `baseRadius` (0: none) joined to a quarter ellipse that rises
    // `height` to the rim at `rimRadius`. A `profile` given point by point, (r, z) in m from the
    // bottom's centre (r = 0) to the rim, replaces the three.
    double rimRadius = 0.0, height = 0.0, baseRadius = 0.0;  // m
    std::vector<std::array<double, 2>> profile;
    double bottomThickness = 0.0, rimThickness = 0.0;  // m: linear along the meridian
    mechanics::ElasticMaterial material;
    double lossFactor = 0.0;  // the wall's structural loss factor: assumed, and stated
    // The base: "free", or "cushion" (total axial stiffness N/m over the radius cushionRadius m, a
    // fraction cushionLateralRatio of it sideways).
    std::string support = "free";
    double cushionStiffness = 0.0, cushionRadius = 0.0, cushionLateralRatio = 0.0;
    // The mesh: 20-node elements along the meridian, around the axis (a multiple of 8) and through
    // the wall (two or more). The default keeps every element within about three wall thicknesses
    // along and around: 20-node elements through a thin curved wall stiffen when they are much longer
    // than about five (REQ-CHAT-20261130-022); the singing frequencies on it are within 0.3 % of a mesh
    // half as fine again (32 x 96).
    int elementsAlong = 24, elementsAround = 64, elementsThrough = 2;

    Status validate() const;
    // The longest element edge along the meridian or around the axis, in local wall thicknesses (on
    // the outer face). Above 5, the results carry a warning.
    double elementAspect() const;
    // The meridian the mesh uses: the profile, or the one the dimensions generate (41 points evenly
    // spaced along it).
    std::vector<std::array<double, 2>> meridian() const;
    nlohmann::json toJson() const;
    static Result<SingingBowl> fromJson(const nlohmann::json& j);
    // An illustrative bowl: 180 mm across the rim, 75 mm deep, a 50 mm flat base, a wall 3.5 mm thick
    // at the bottom and 4.5 mm at the rim, of bell bronze (typical values), loss factor 0.001.
    static SingingBowl reference();
};

// A wall of revolution on a meridian (any, r >= 0; a meridian starting on the axis closes it), its
// thickness linear along the meridian from `startThickness` to `endThickness`: the layered body the
// bowl and its reference tests mesh.
struct RevolvedWall {
    std::vector<std::array<double, 2>> meridian;  // (r, z) m, listed so that the wall builds outwards
    double startThickness = 0.0, endThickness = 0.0;
    mechanics::ElasticMaterial material;
    int elementsAlong = 16, elementsAround = 32, elementsThrough = 2;
    std::string name = "wall";
};
Result<mechanics::LayeredBody> revolvedWallBody(const RevolvedWall& wall);

struct RevolvedMode {
    double frequency = 0.0;   // Hz
    std::string kind;         // body (rigid, or on its support), bending, torsional, axial
    int nodalDiameters = 0;   // n: 2n nodal meridians
    int nodalCircles = 0;     // m (bending)
    int partner = -1;         // the other mode of a degenerate pair, or -1
    double bodyFraction = 0.0;  // the share of the mode's kinetic energy in rigid motion
    Eigen::VectorXd shape;    // full dofs, mass-normalized
};

// Classifies modes of a revolved wall by the motion of its edge at u = `edgeU` (the rim: 1). `shapes`
// are mass-normalized; `system` gives the mass for the body fraction.
std::vector<RevolvedMode> classifyRevolvedModes(const mechanics::LayeredBody& body, const mechanics::LayeredMesh& mesh,
                                                const mechanics::SystemMatrices& system, const std::vector<double>& frequencies,
                                                const std::vector<Eigen::VectorXd>& shapes, double edgeU = 1.0);

struct SingingBowlModes {
    mechanics::LayeredMesh mesh;
    std::vector<RevolvedMode> modes;
    int bodyModes = 0;        // rigid, or on the cushion
    double elementAspect = 0.0;  // SingingBowl::elementAspect()
    double mass = 0.0;        // kg
    double bounceFrequency = 0.0;  // Hz, sqrt(k / M) / (2 pi) on a cushion; 0 when free
    int springs = 0;          // the cushion's springs
    std::vector<std::string> assumptions;
    // The singing modes: the lowest (n, 0) bending mode for each n >= 2, in order of n.
    std::vector<const RevolvedMode*> singing() const;
    nlohmann::json toJson() const;  // without the shapes
};

// A job's context, when given, is asked during the eigensolve whether to stop.
Result<SingingBowlModes> singingBowlModes(const SingingBowl& bowl, int count = 24, JobContext* context = nullptr);

struct SingingBowlResponseOptions {
    std::vector<double> frequencies;  // Hz
    double force = 1.0;               // N, amplitude
    std::string direction = "radial"; // radial (a strike, inwards) | tangential (along the rim, as a rubbing stick drags it)
    mechanics::HarmonicMethod method = mechanics::HarmonicMethod::Direct;
    int modeCount = 40;               // Modal
};

struct SingingBowlResponse {
    std::vector<double> frequencies;
    // The rim's radial displacement (m) on the outer face, at the drive point (angle 0) and 45 and 90
    // degrees round from it.
    std::vector<std::complex<double>> atDrive, at45, at90;
    std::vector<double> inputPower, dissipated;  // W, time-averaged (Direct)
    std::string method;
    std::vector<std::string> assumptions;
    nlohmann::json toJson() const;
};
Result<SingingBowlResponse> singingBowlResponse(const SingingBowl& bowl, const SingingBowlResponseOptions& options, JobContext* context = nullptr);

}  // namespace resonant::coupling
