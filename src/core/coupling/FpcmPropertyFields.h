#pragma once

// Spatially programmable material properties (Prompt 36, REQ-CHAT-20261128-157, RES-FPCM-017..019):
// a configuration commands every addressable cell of a programmable region (its control values,
// its shunt), and the material's mechanism turns it into maps of the constitutive properties it
// changes - stiffness, damping, prestress, strain - one value per cell, each with the kind of the
// change, the material revision and every cell's place in the operating envelope.
//
// Resolution. A map is cell-constant: the value of a cell holds over the cell, and nothing is
// interpolated between cells (the mechanism is evaluated at the cells only). A map can be refined
// by an integer factor (each sub-cell keeps its cell's value) or coarsened by one (the mean of the
// cells merged, labelled so); any other resampling is refused rather than interpolated beyond the
// validity of its source.
//
// Graded configurations. A control can follow a one-dimensional field across the region
// (matter::PropertyField along x or y): each cell takes the field's value at its centre, and the
// discretization's relative error (the field's own estimate between n and 2n cells) is stated.
//
// From the solved field. The cells' mean solved field (coupling/FpcmElectrostatics) gives each
// cell its equivalent potential difference across the layer, -E t, so the response follows the
// solved, not the assumed, field (one-way: the response does not change the field).

#include "coupling/FpcmElectrostatics.h"
#include "coupling/FpcmMechanisms.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"
#include "matter/PropertyField.h"

#include <complex>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

struct FpcmCellCommand {
    std::map<std::string, double> controls;  // the material's control ids -> values
    std::optional<FpcmShunt> shunt;
};

struct FpcmConfiguration {
    std::string id, region;
    std::vector<FpcmCellCommand> cells;  // one per addressable cell, row-major (ix fastest)
    double frequency = 0.0;              // Hz, for frequency-dependent mechanisms (shunts)
    std::string source;                  // what produced it (the user, a graded field, the solved field, an optimizer)
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

struct FpcmPropertyMap {
    std::string region, property, kind, unit, mechanism, materialRevision;
    int component = 0;
    int cellsX = 1, cellsY = 1;
    double length = 0.0, width = 0.0;  // m, the region's extent
    std::string interpolation = "cell-constant";
    std::vector<double> values;                   // one per cell, row-major
    std::vector<std::complex<double>> complexValues;  // one per cell when the property is complex (a shunted modulus), else empty
    std::vector<std::string> envelope;            // per cell: the worst class of its controls
    std::string fidelity, resolution;
    std::vector<std::string> assumptions, warnings;
    double value(int ix, int iy) const { return values[size_t(iy * cellsX + ix)]; }
    // The value at a point of the region (m, in the region's frame): its cell's. Outside: refused.
    Result<double> at(double x, double y) const;
    nlohmann::json toJson() const;
};

// Every property map of the configuration's mechanism (one per property and component).
Result<std::vector<FpcmPropertyMap>> evaluateConfiguration(const fpcm::Workspace& workspace, const FpcmConfiguration& configuration);
// One control of every cell from a field along x or y of the region (other controls from `base`).
Result<FpcmConfiguration> gradedConfiguration(const fpcm::Workspace& workspace, const std::string& region, const std::string& control,
                                              const matter::PropertyField& field, const FpcmCellCommand& base = {});
// The cells' equivalent potential differences from a solved field (the material's electric-potential control).
Result<FpcmConfiguration> configurationFromField(const fpcm::Workspace& workspace, const FpcmFieldResult& field);
// Refine (factor > 1 means finer) or coarsen by integer factors along x and y.
Result<FpcmPropertyMap> resample(const FpcmPropertyMap& map, int cellsX, int cellsY);

}  // namespace resonant::coupling
