#pragma once

// The elements of a material architecture beyond regions, layers and
// interfaces (REQ-CHAT-20261128-095, RES-FAM-030..032, ADR-000243):
//
// - **features**: inclusions, voids, channels, lattices, cellular zones,
//   embedded resonators, reinforcements and coatings inside a host region.
//   Each has a physical definition (a shape with its dimensions, or a
//   reference to the unit cell or geometry that resolves it) and a material
//   assignment (a library material or a named substance; a void is "void").
//   A feature is geometry and assignment only: what it does to a property is
//   computed by an analysis or a derivation, never read from its kind.
// - **origins**: every value of an architecture with its provenance, unit,
//   uncertainty and conditions. A value without a provenance is listed as
//   unstated; it is never given one.
// - **revisions**: a calibrated, optimized or otherwise derived architecture
//   is a new record that names the revision it came from. The source is
//   never changed.

#include "matter/MatterArchitecture.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant::matter {

struct FeatureKind {
    std::string id, title;
    bool needsMaterial = true;   // false: a void, or a channel that may be empty
    std::vector<std::string> shapes;
    std::string description;
};
const std::vector<FeatureKind>& featureKinds();
const FeatureKind* findFeatureKind(const std::string& id);

struct FeatureShape {
    std::string id, title;
    std::vector<std::string> dimensions;  // the keys it needs, each in m
    std::string volume;                   // the formula of one body's volume, empty when it has none
};
const std::vector<FeatureShape>& featureShapes();
const FeatureShape* findFeatureShape(const std::string& id);

const std::vector<std::string>& featureDistributions();
const std::vector<std::string>& revisionReasons();

nlohmann::json featureJson(const Feature& feature);
Result<Feature> featureFrom(const nlohmann::json& j);
nlohmann::json revisionRecordJson(const RevisionRecord& record);
RevisionRecord revisionRecordFrom(const nlohmann::json& j);
nlohmann::json conditionsJson(const Conditions& conditions);
Result<Conditions> conditionsFrom(const nlohmann::json& j);

// The volume of one body of the feature (m^3): a sphere, an ellipsoid, a cylinder
// or a box. Networks, layers and custom shapes have no single body: refused.
Result<double> bodyVolume(const Feature& feature);

// The smallest stated size of the feature (m): a diameter, a wall or strut
// thickness, the shortest edge. Empty when it states no dimension.
std::optional<double> smallestDimension(const Feature& feature);

// The volume of a region (m^3) when its extent gives one: a sub-volume box, or a
// layer of a stack with a stated in-plane extent. Empty otherwise.
std::optional<double> regionVolume(const Architecture& architecture, const std::string& region);

// The volume fraction a feature takes of its host region, with where it comes from:
//   stated    the feature's own volumeFraction
//   family    the relative density of the architectural family it names (matter/Families.h)
//   computed  count x bodyVolume / the host region's volume
//   unknown   none is available (nothing is assumed)
struct FeatureFraction {
    std::optional<double> value;
    std::string basis = "unknown";
    std::string note;
};
FeatureFraction featureFraction(const Architecture& architecture, const Feature& feature);

// Identities, host regions, kinds and shapes, the dimensions each shape needs, the
// material assignment, fractions (each within (0, 1], and no more than 1 per host
// region), porosity stated twice and differently. Called by validate().
void validateFeatures(const Architecture& architecture, const Project* project, std::vector<Issue>& out);

// Per host region: its features with their fraction and its basis, the smallest
// size, and what is left for the host material. A report, not an effective property.
nlohmann::json elementsReport(const Architecture& architecture);

// Every sourced value of the architecture: {"values": [{element, kind, key, value,
// unit, provenance, source, uncertainty, conditions}], "byProvenance": {..},
// "unstated": n, "withoutUncertainty": n}.
nlohmann::json propertyOrigins(const Architecture& architecture);

// What differs between two architectures, by section and element id (the
// identity, the name, the parent and the history are not content).
std::vector<std::string> describeChanges(const Architecture& before, const Architecture& after);

struct RevisionRequest {
    std::string newId, name;
    std::string reason;                 // one of revisionReasons() except "original"
    std::string basis;                  // the calibration, optimization run, derivation or record it rests on
    std::vector<std::string> evidence;  // laboratory datasets, validations, test runs
    std::string date;                   // UTC, given by the caller (the core reads no clock)
    std::string note;
};

// A new architecture record from `changed`, derived from `source`: its id is the
// request's, its parent the source's id, and its history the source's history plus
// one record naming the source's revision, the reason, the basis and the changes.
// Refused when the id is the source's (the source is never overwritten), when
// nothing changed, when the reason is unknown, or when a calibrated, optimized or
// derived revision names no basis.
Result<Architecture> deriveRevision(const Architecture& source, Architecture changed, const RevisionRequest& request);

}  // namespace resonant::matter
