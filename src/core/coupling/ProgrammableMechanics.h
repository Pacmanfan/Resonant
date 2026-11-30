// Reconfigurable mechanical structures (REQ-CHAT-20261128-136, RES-PGM-021..024): the frame
// model of a programmable structure in one configuration - built by the mechanics domain's
// finite elements from the components, joints and connection states - and its static, modal,
// forced and buckling response, stresses, strain energy, reactions and validity; the
// comparison of load paths between configurations; effective properties of the finite
// structure.
//
// The mapping (each configuration is assembled independently from the same design):
//
//   beam component                  Euler-Bernoulli frame elements along its local x axis, its
//                                   section from its parameters (area, iy, iz, torsion, cy, cz)
//                                   or from its shape (solid circle, solid rectangle), its
//                                   material from the library (the material state's when it has one)
//   fixed joint, driven joint       a rigid junction: the actuator holds the joint (locked)
//   passive revolute joint          a hinge: the child member's end releases the rotation about
//                                   the joint axis (which must be one of its section axes)
//   rigid connection                a rigid junction
//   compliant connection            a discrete spring (along the attachment line, or isotropic)
//   disconnected connection         nothing
//   joint or connection to ground   a support: rigid fixes the node, a hinge fixes all but the
//                                   rotation about its (world) axis, compliant is a grounded spring
//   other component with mass       a point mass at the node it is rigidly attached to, or its own
//                                   node on its compliant connections (a resonator on the structure)
//
// Refused, with the reason: contact and controlled connections (not linear elements), free
// passive sliders (mechanisms), hinges about an axis that is not a section axis, junctions
// that are not at a member's node.
#pragma once

#include "foundation/Result.h"
#include "materials/Material.h"
#include "mechanics/StructuralModel.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

struct FrameSettings {
    int elementsPerBeam = 8;
    bool planar = false;         // a frame in the x-y plane: z translation and x, y rotations held at every node
    double nodeTolerance = 1e-6; // m: a junction is at a member's node within it
};

struct FrameModel {
    mechanics::StructuralModel model;
    std::map<std::string, std::vector<int>> nodesOf;      // component -> its nodes (a beam's in order)
    std::map<std::string, std::vector<int>> elementsOf;   // beam component -> its elements
    std::map<int, std::string> supportAt;                 // node -> the joint or connection supporting it
    std::vector<std::string> notes;
};

Result<FrameModel> frameModel(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                              const MaterialLibrary& materials, const FrameSettings& settings = {});

struct PointLoad {
    std::string component;
    Vec3 point = Vec3::Zero();   // in the component's frame
    Vec3 force = Vec3::Zero();   // N, world
};

struct LoadCase {
    std::string name;
    std::vector<PointLoad> loads;
    Vec3 gravity = Vec3::Zero(); // m/s^2: self weight when non-zero
};

// A displacement read at a point of a component along a direction: the structure's stiffness
// seen there (load / displacement) is its effective stiffness for the load case.
struct Monitor {
    std::string component;
    Vec3 point = Vec3::Zero();
    Vec3 direction = Vec3::UnitX();
};

struct StructuralSettings {
    FrameSettings frame;
    int modes = 6;
    bool buckling = true;
    double requiredBucklingFactor = 1.0;  // the load case times this must not buckle the frame
    std::optional<Monitor> monitor;
};

struct MemberResult {
    std::string component;
    double maxStress = 0.0;        // Pa, axial + bending at the extreme fibre
    double axialForce = 0.0;       // N, the largest in magnitude (tension positive)
    double strainEnergy = 0.0;     // J
    double allowableStress = 0.0;  // Pa, when the component states one
    double utilization = 0.0;      // maxStress / allowableStress (0: not assessed)
};

struct ReactionResult {
    std::string support;           // the joint or connection
    Vec3 force = Vec3::Zero();     // N, on the structure
    Vec3 moment = Vec3::Zero();    // N m
};

struct StructuralResult {
    std::string fidelity = "finite-element frame (Euler-Bernoulli) of one configuration: linear static, modal, buckling";
    double mass = 0.0;             // kg, of the frame model
    double compliance = 0.0;       // f^T u, J
    double strainEnergy = 0.0;     // J (= compliance / 2)
    double maxDisplacement = 0.0;  // m
    double monitoredDisplacement = std::numeric_limits<double>::quiet_NaN();  // m along the monitor's direction
    double effectiveStiffness = std::numeric_limits<double>::quiet_NaN();     // N/m: load along the monitor / its displacement
    double effectiveDensity = std::numeric_limits<double>::quiet_NaN();       // kg/m^3 over the components' bounding box
    double stiffnessPerMass = std::numeric_limits<double>::quiet_NaN();       // N/m per kg
    std::vector<MemberResult> members;
    std::vector<ReactionResult> reactions;
    std::vector<double> frequenciesHz;
    std::optional<double> bucklingFactor;
    bool valid = false;            // within every stated limit
    std::vector<std::string> issues;      // why not
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

Result<StructuralResult> analyzeConfiguration(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                                              const MaterialLibrary& materials, const LoadCase& load,
                                              const StructuralSettings& settings = {});

// The steady response at the monitor to a harmonic force (peak amplitude) at a point, by the
// mechanics domain's harmonic solver with a modal damping ratio.
struct ForcedResponse {
    std::vector<double> frequenciesHz;
    std::vector<double> amplitude;  // m, peak, along the monitor's direction
};
Result<ForcedResponse> forcedResponse(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                                      const MaterialLibrary& materials, const PointLoad& force, const Monitor& monitor,
                                      const std::vector<double>& frequenciesHz, double dampingRatio, const FrameSettings& frame = {});

// The same load case on several configurations, each assembled and checked on its own: the
// best by a criterion ("stiffness": the largest effective stiffness; "stress": the smallest
// largest utilization or stress; "efficiency": the largest stiffness per mass) among those
// that are valid, with the reasons.
struct LoadPathComparison {
    std::vector<std::string> configurations;
    std::vector<StructuralResult> results;
    std::string criterion, best;
    std::vector<std::string> explanation;
    nlohmann::json toJson() const;
};
Result<LoadPathComparison> compareLoadPaths(const programmable::Structure& structure, const std::vector<std::string>& configurations,
                                            const MaterialLibrary& materials, const LoadCase& load, const std::string& criterion,
                                            const StructuralSettings& settings = {});

}  // namespace resonant::coupling
