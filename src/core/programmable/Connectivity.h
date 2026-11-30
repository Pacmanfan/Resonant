// The connectivity of a programmable structure (REQ-CHAT-20261128-134, RES-PGM-012..014):
// the graph of components joined by joints and connections in a configuration, its
// analysis, its changes between configurations, the mechanical element each connection
// state stands for, and what happens physically when a connection is switched.
//
// The graph says what is joined to what. It is not a stiffness or a transmission: two
// components joined in the graph can be joined by a soft spring, and wave transmission needs
// the wave analysis. No metric here is weighted by stiffness.
#pragma once

#include "foundation/Result.h"
#include "programmable/ProgrammableStructure.h"

#include <map>
#include <string>
#include <vector>

namespace resonant::programmable {

// What the analyses apply for a connection state.
struct MechanicalElement {
    std::string kind;              // "none", "unilateral-constraint", "unilateral-spring", "spring-damper",
                                   // "rigid-constraint", "actuator-force"
    double stiffness = 0.0;        // N/m
    double rotationalStiffness = 0.0;  // N m/rad
    double damping = 0.0;          // N s/m
    bool tension = false;          // transmits a pulling force
    bool compression = false;      // transmits a pushing force
    std::string description;
};
MechanicalElement mechanicalElement(const ConnectionState& state);

struct GraphEdge {
    std::string id;
    std::string kind;              // "joint" or "connection"
    std::string a, b;              // components or kGround
    std::string state;             // the connection state ("" for a joint)
    std::string engagement;        // fixed, revolute, prismatic (joints) or the connection engagement
    bool active = false;           // joins its ends in this configuration
    bool bonded = false;           // transmits tension and compression without relative motion
};

struct ConnectivityGraph {
    std::vector<std::string> nodes;  // kGround first, then the components
    std::vector<GraphEdge> edges;
};

// The graph of a state: every joint is an active edge (a joint always joins its ends); a
// connection is active unless its state is disconnected; bonded edges are fixed joints and
// rigid connections.
Result<ConnectivityGraph> connectivity(const Structure& structure, const ConfigurationState& state);

// Which edges an analysis counts: every active edge, or the bonded ones only.
enum class EdgeSet { Active, Bonded };

struct TopologyMetrics {
    int nodes = 0;
    int edges = 0;                       // the edges counted
    int connectedComponents = 0;
    std::vector<std::vector<std::string>> groups;  // the connected components (sorted ids)
    std::vector<std::string> detachedFromGround;   // components with no path to the ground
    std::map<std::string, int> degree;
    int independentLoops = 0;            // cycle rank: edges - nodes + connected components
    std::vector<std::string> bridges;    // edges whose loss splits a connected component
    double algebraicConnectivity = 0.0;  // second-smallest eigenvalue of the unweighted graph Laplacian
    std::map<std::string, int> engagements;  // count of counted edges by engagement
};
// Active: every active edge (each transmits force in some direction). Bonded: fixed joints and
// rigid connections only - what moves as one body.
TopologyMetrics analyzeTopology(const ConnectivityGraph& graph, EdgeSet set = EdgeSet::Active);

// The shortest chain of counted edges between two nodes (edge ids), empty when none.
std::vector<std::string> pathBetween(const ConnectivityGraph& graph, const std::string& from, const std::string& to,
                                     EdgeSet set = EdgeSet::Active);
// The number of edge-disjoint chains between two nodes (Menger: the minimum number of edges
// whose loss separates them) - the redundancy of their connection.
int edgeDisjointPaths(const ConnectivityGraph& graph, const std::string& from, const std::string& to,
                      EdgeSet set = EdgeSet::Active);

struct TopologyChange {
    std::vector<std::string> activated, deactivated, switched;  // edge ids
    int componentsBefore = 0, componentsAfter = 0;               // connected components (active edges)
    std::vector<std::string> newlyDetached, newlyAttached;       // components losing or gaining a path to the ground
};
TopologyChange compareTopology(const ConnectivityGraph& before, const ConnectivityGraph& after);

// What happens physically when a connection is switched at an instant: the two sides are
// separated by `extension` (m, the attachment points' distance along the connection,
// positive = apart) and approach or recede with `relativeVelocity` (m/s, positive =
// approaching); `reducedMass` (kg) is m1 m2 / (m1 + m2) of the two sides.
//
//   stored energy    compliant: k x^2 / 2; contact with stiffness k: k x^2 / 2 when pressed
//                    (x < 0); disconnected, rigid, controlled: 0 (a spring that stays loaded
//                    when a latch locks is a separate connection in parallel with the latch)
//   engagement       switching to rigid (or a rigid contact that closes) stops the relative
//                    motion: a perfectly plastic impact with impulse mu v and the loss
//                    mu v^2 / 2 of kinetic energy of the relative motion; momentum is kept
//   stored change    released (into the bodies' motion) when the stored energy falls; supplied
//                    by the switching mechanism when it rises
struct SwitchingEffect {
    double storedBefore = 0.0, storedAfter = 0.0;  // J
    double released = 0.0;     // J, handed to the motion of the two sides
    double supplied = 0.0;     // J, work the switching mechanism must do
    double impactLoss = 0.0;   // J, kinetic energy of the relative motion lost in the engagement
    double impulse = 0.0;      // N s, exchanged between the two sides
    std::string handling;      // how a solver applies the switch
};
SwitchingEffect switchingEffect(const ConnectionState& from, const ConnectionState& to, double extension,
                                double relativeVelocity, double reducedMass);

nlohmann::json toJson(const ConnectivityGraph& graph);
nlohmann::json toJson(const TopologyMetrics& metrics);

}  // namespace resonant::programmable
