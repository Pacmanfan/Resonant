#pragma once

// The physical computing design as a document (REQ-CHAT-20261128-143, RES-PHC-005, RES-PHC-006,
// ADR-000259): JSON with a format and a version, read strictly (an unknown field is refused, so a
// misspelt parameter never passes silently), validated against the catalog and against itself
// (every reference resolves, every encoding is one its device declares on that channel, every
// quantity has a unit of the right dimension), and identified by content keys.
//
//   {"format": "resonant.physical-computing", "version": 1,
//    "id", "revision", "parentKey", "name", "description", "provenance": {...},
//    "task": {"id", "name", "description", "representations": [...], "operations": [...], "sequences": [...]},
//    "devices": [{"id", "revision", "name", "backend", "modelFidelity",
//                 "network": {"nodes", "couplings", "inputs", "outputs"}, "encodings",
//                 "programmableElements": [{"id", "name", "target", "parameter", "region", "cells",
//                                           "geometry", "geometryParameters", "materialRevision"}],
//                 "limitations", "provenance"}],
//    "configurations": [{"id", "revision", "device", "nodeParameters", "couplingParameters",
//                        "disabledCouplings", "activeInputs", "activeOutputs",
//                        "materialStates": [{"region", "cells", "controls", "shunt", "snapshot",
//                                            "materialRevision"}], "provenance"}],
//    "encodings", "excitations", "readouts", "calibrations", "noiseModels", "uncertaintyModels",
//    "references", "benchmarks", "validations"}
//
// A content key is the SHA-256 (first 16 hexadecimal digits) of the canonical JSON of the
// object without its identity (id, revision, parent key) and provenance: two objects with the
// same physical content have the same key, whoever wrote them and when.

#include "computing/PhysicalComputing.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace resonant::fpcm {
struct Workspace;
}

namespace resonant::computing {

// One finding of a validation: where (a JSON path such as devices[0].network.couplings[2]) and why.
struct DesignIssue {
    std::string path;
    std::string message;
};

// The JSON form (complete, every default written out) and its strict reading. Reading checks
// the format and the version (a later version is refused with both versions named) and the
// shape; `validate` checks the content.
nlohmann::json toJson(const PhysicalComputingDesign& design);
Result<PhysicalComputingDesign> designFromJson(const nlohmann::json& document);

// Every issue of a design (empty: valid). Parameters are checked against the catalog, so a
// valid design is also normalized: `normalizeDesign` returns it with every parameter as a
// quantity in its kind's unit.
std::vector<DesignIssue> validateDesign(const PhysicalComputingDesign& design);
Result<PhysicalComputingDesign> normalizeDesign(const PhysicalComputingDesign& design);

// The material references of a design against the project's field-programmable materials
// (Prompt 37, REQ-CHAT-20261128-163, RES-PHC-055). Refused (issues): a programmable element whose
// region, cells or material do not exist, whose material's mechanism is an interface (not
// implemented) or does not change the property its geometry needs; a material-state setting whose
// region, cells, channels or snapshot do not exist, whose channel drives no control input of the
// region's material or no electrode of the region, whose value is outside the channel's range or
// beyond the material's hard limit (unsupported), whose shunt the material cannot take; a cell of
// an element without a setting in a configuration of its device; an element or setting that does
// not record the material revision. Reported: a recorded revision that is not the material's
// current one (stale), and a value outside the validated range (warnings, with its envelope class).
struct MaterialReferenceReport {
    std::vector<DesignIssue> issues;
    std::vector<DesignIssue> stale;
    std::vector<DesignIssue> warnings;
    bool ok() const { return issues.empty(); }
};
MaterialReferenceReport checkMaterialReferences(const PhysicalComputingDesign& design, const fpcm::Workspace& workspace);
bool hasMaterialConfiguration(const PhysicalComputingDesign& design);

// Content keys (RES-PHC-005).
std::string contentKey(const PhysicalComputingDesign& design);
std::string contentKey(const PhysicalComputingDevice& device);
std::string contentKey(const Configuration& configuration);
// The key of a configuration together with its device: what a result depends on.
std::string configurationKey(const PhysicalComputingDesign& design, const Configuration& configuration);

// A new revision of a configuration: the revision is one higher than `previous` and the parent
// key is the previous revision's content key. Refused when the ids differ or nothing changed.
Result<Configuration> reviseConfiguration(const Configuration& previous, Configuration changed);
Result<PhysicalComputingDevice> reviseDevice(const PhysicalComputingDevice& previous, PhysicalComputingDevice changed);

// The effective parameters of a node or coupling in a configuration: the device's parameters
// with the configuration's values over them (normalized quantities).
nlohmann::json effectiveNodeParameters(const PhysicalComputingDevice& device, const Configuration& configuration, std::string_view node);
nlohmann::json effectiveCouplingParameters(const PhysicalComputingDevice& device, const Configuration& configuration, std::string_view coupling);
bool couplingActive(const Configuration& configuration, std::string_view coupling);

// Which devices can realize an operation in principle: the device declares an encoding on enough
// input channels for the operation's inputs and has enough outputs, and its backend lists the
// operation kind (RES-PHC-002: the task does not depend on the device; one device may serve
// several operations and one operation several devices). Says why when not.
struct Realizability {
    std::string device;
    bool possible = false;
    std::vector<std::string> reasons;  // why not, or the conditions under which it is
};
std::vector<Realizability> realizability(const PhysicalComputingDesign& design, std::string_view operation);

// A small design of the catalog: one task (a band filter, a weighted combination) on two
// devices (coupled mass-spring resonators, coupled Helmholtz resonators), with configurations,
// an encoding, an excitation, a readout with its calibration, noise and uncertainty models,
// references, a benchmark and a planned validation. Illustrative parameters, labelled as such.
nlohmann::json exampleDesignJson();

// The layer map of a design: for each of the ten layers, the objects of the design that fill it.
nlohmann::json layerMap(const PhysicalComputingDesign& design);

}  // namespace resonant::computing
