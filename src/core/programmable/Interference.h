// Interference of the components of a programmable structure (REQ-CHAT-20261128-134,
// RES-PGM-011): the distance between two occupied shapes, the pairs that intersect or come
// closer than a clearance, components outside the structure's envelope, and the check of a
// path through configurations.
//
// Distances are exact for convex shapes: GJK (Gilbert-Johnson-Keerthi) on the shapes'
// support functions, with spheres and capsules as a point and a segment with a radius. An
// intersection is reported as an intersection (distance 0); its depth is not computed.
//
// A path is checked at samples and, between samples, by conservative advancement: a bound on
// how far any point of a component can move per unit change of the joint coordinates (1 for a
// prismatic joint, the largest distance from a revolute joint's axis to a point it carries,
// bounded over every configuration by the chain's lengths) refines an interval until the
// motion bound is smaller than the distance at its ends. For a path that is linear in the joint
// coordinates between waypoints, a pair reported free is free everywhere on it. Passive joints
// of closed loops are solved at the samples; between them their motion is assumed monotone
// (stated with the result). The discrete method checks the samples only and says so.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <map>
#include <string>
#include <vector>

namespace resonant::programmable {

// The distance between two shapes placed by world poses; 0 when they intersect.
struct ShapeDistance {
    double distance = 0.0;   // m, 0 when intersecting
    bool intersecting = false;
    Vec3 pointA = Vec3::Zero(), pointB = Vec3::Zero();  // the closest points (world) when apart
    int iterations = 0;
};
ShapeDistance shapeDistance(const Shape& a, const Mat4& poseA, const Shape& b, const Mat4& poseB);

// The world-axis-aligned box around a placed shape: exact for every shape kind.
void shapeBounds(const Shape& shape, const Mat4& pose, Vec3& lower, Vec3& upper);
// The radius of the smallest sphere about the frame origin that holds the shape.
double shapeRadius(const Shape& shape);

struct InterferenceSettings {
    double clearance = 0.0;      // m: pairs closer than this (and not intersecting) are reported
    bool continuous = true;      // conservative advancement between path samples (else discrete)
    int samplesPerSegment = 16;  // the first sampling of each path segment
    double resolution = 1e-6;    // m: the smallest interval refinement for a continuous check
};

struct Contact {
    std::string a, b;
    double distance = 0.0;       // m, 0 when intersecting
    bool intersecting = false;
};

struct InterferenceReport {
    std::vector<Contact> intersections;   // pairs that intersect
    std::vector<Contact> tooClose;        // pairs closer than the clearance
    std::vector<std::string> outside;     // components outside the envelope
    std::map<std::string, double> minimumDistance;  // "a|b" -> distance (m) of every checked pair
    bool clear() const { return intersections.empty() && tooClose.empty() && outside.empty(); }
    std::string summary() const;
};

// The pairs a state is checked for: every two components with a shape, except a joint's
// parent and child and the pairs the design allows to touch.
std::vector<std::pair<std::string, std::string>> checkedPairs(const Structure& structure);

// Interference of a valid state (its passive joints as given).
Result<InterferenceReport> interference(const Structure& structure, const ConfigurationState& state,
                                        const InterferenceSettings& settings = {});

// A violation found along a path; s is the path parameter (waypoint index + fraction).
struct PathViolation {
    double s = 0.0;
    std::string kind;            // "intersection", "clearance", "envelope", "joint-limit", "closure", "state"
    std::string items;
    std::string message;
};

struct PathCheck {
    bool valid = false;          // no violation found
    bool certified = false;      // continuous: every interval verified (not only samples)
    std::string method;          // "continuous (conservative advancement)" or "discrete (samples only)"
    std::vector<PathViolation> violations;
    std::map<std::string, double> minimumDistance;  // over the path, per pair
    int samples = 0;
    std::vector<std::string> limitations;
    nlohmann::json toJson() const;
};

// Checks the path through the waypoints: joint coordinates linear between successive
// waypoints, connection, material and service changes at the waypoints. Each waypoint and
// sample must be a valid state whose closed loops close (passive joints solved, starting from
// the previous sample), within joint limits, free of intersections, at least the clearance
// apart and inside the envelope.
PathCheck checkPath(const Structure& structure, const std::vector<ConfigurationState>& waypoints,
                    const InterferenceSettings& settings = {});

}  // namespace resonant::programmable
