// Manufacturing and physical realization of programmable structures (REQ-CHAT-20261128-136,
// RES-PGM-025, -026): whether a geometrically valid design is also manufacturable under the
// constraints the designer states, the sensitivity of its configurations to joint tolerances,
// its wear-sensitive interfaces, and its export.
//
// Every constraint value is stated (minimum feature, clearance, joint tolerance, the process
// from the catalog of architected matter); nothing is invented. What is not modelled is
// reported "not assessed" with the reason: joint accessibility, assembly feasibility, actuator
// placement, galvanic and wear compatibility of materials, and service life (no fatigue or
// wear model: a cycle count is not a life).
//
// Export: each configuration's components as named faceted solids at their world poses
// (STEP AP214 or STL through geometry/StepWriter), and the assembly document (components,
// joints, connections, configurations, mechanisms) as JSON beside it. STEP faceted solids carry
// no assembly relationships, joint definitions or dynamic behaviour: that information is in
// the JSON only, and the export states its loss.
#pragma once

#include "foundation/Result.h"
#include "geometry/StepWriter.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

struct ManufacturingSpec {
    std::string process;                 // a process kind of the architected-matter catalog ("" = none named)
    std::optional<double> minimumFeature;     // m
    std::optional<double> minimumClearance;   // m, between moving parts, over every configuration
    std::optional<double> jointTolerance;     // m (prismatic) and rad (revolute): each joint's position uncertainty
    int toleranceSamples = 200;
    unsigned seed = 1;
};

struct ManufacturingIssue {
    std::string item;
    std::string check;
    std::string message;
};

struct ToleranceResult {
    std::string component;
    double rmsError = 0.0;               // m, of its frame origin
    double maxError = 0.0;               // m
};

struct WearInterface {
    std::string item;                    // a joint or a switchable connection
    std::string kind;
    int cycles = 0;                      // changes in the recorded transition history
};

struct ManufacturingReport {
    bool geometricallyValid = false;     // every saved configuration is a physical configuration
    std::string manufacturable;          // "yes", "no", "not assessed"
    std::vector<ManufacturingIssue> violations;
    std::vector<ManufacturingIssue> notAssessed;
    std::vector<std::string> assemblySequence;  // parents before children (from the joint tree)
    std::vector<ToleranceResult> tolerance;
    std::vector<WearInterface> wear;
    std::vector<std::string> materialPairs;     // materials meeting at joints and connections
    nlohmann::json toJson() const;
};

ManufacturingReport manufacturingReport(const programmable::Structure& structure, const ManufacturingSpec& spec);

// A closed, outward triangulation of a placed shape (for export and display).
geometry::NamedSolid shapeSolid(const programmable::Shape& shape, const Mat4& pose, const std::string& name, int segments = 24);

struct ExportedConfiguration {
    std::string cad;                     // STEP (AP214) or STL text
    nlohmann::json assembly;             // the assembly document
    std::vector<std::string> lost;       // what the CAD format does not carry
};
Result<ExportedConfiguration> exportConfiguration(const programmable::Structure& structure, const std::string& configuration,
                                                  const std::string& format = "step");

}  // namespace resonant::coupling
