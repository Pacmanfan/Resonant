#pragma once

// The acoustic view of the materials an engineered wave structure refers to
// (RES-META-017): density, sound speed and attenuation at a stated frequency,
// with where each value comes from and how uncertain it is.
//
// The structure's description holds material references only
// (metastructure/UnitCell.h). This is where the acoustic domain resolves
// them against the project's material library. What the acoustic solvers
// cannot represent is said, not approximated silently: the library's
// acoustic properties are isotropic scalars, and the time-domain solver uses
// one value per material, so a frequency table is read at one frequency.
#include "foundation/Result.h"
#include "materials/Material.h"
#include "metastructure/CellAssembly.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::acoustics {

struct StructureMaterial {
    std::string id;    // the reference as the structure wrote it
    std::string name;
    double density = 0.0;      // kg/m^3
    double soundSpeed = 0.0;   // m/s
    double attenuation = 0.0;  // Np/m
    double frequencyHz = 0.0;  // the frequency the values were read at (0: nominal values)
    // The least certain origin among the values used, and every source text.
    Provenance provenance = Provenance::Illustrative;
    std::map<std::string, Provenance> provenanceByProperty;
    std::vector<std::string> sources;
    // Standard uncertainties, where the library states them.
    std::optional<double> densityUncertainty, soundSpeedUncertainty, attenuationUncertainty;
    bool frequencyDependent = false;  // at least one value has a frequency table
    bool outsideValidity = false;     // `frequencyHz` lies outside a value's stated validity range
    std::vector<std::string> notes;

    double impedance() const { return density * soundSpeed; }                 // Pa s/m
    double bulkModulus() const { return density * soundSpeed * soundSpeed; }  // Pa
    // First-order propagation of independent uncertainties; unset unless both inputs state one.
    std::optional<double> impedanceUncertainty() const;
    std::optional<double> bulkModulusUncertainty() const;
    nlohmann::json toJson() const;
};

// Where a material is used in a structure, by level (RES-META-017).
struct MaterialUse {
    std::string materialId;
    std::string level;   // "cell" (a cell's background), "region", "inclusion", "layer", "interface"
    std::string target;  // region or interface id; "" for the background
    size_t cells = 0;    // how many cells use it there
};

struct StructureMaterials {
    std::map<std::string, StructureMaterial, std::less<>> byId;
    std::vector<MaterialUse> uses;
    std::vector<std::string> notes;  // what the acoustic solvers do not represent

    const StructureMaterial* find(std::string_view id) const;
    nlohmann::json toJson() const;
};

// The material a reference names: by id first, then by name.
const Material* findStructureMaterial(const MaterialLibrary& library, std::string_view reference);

// The acoustic view of one library material at a frequency (0: nominal values). Fails when the material
// has no acoustic density or sound speed.
Result<StructureMaterial> acousticStructureMaterial(const Material& material, double frequencyHz);

// Resolves every material a structure uses. Fails, naming the reference and where it is used, when a
// reference is unknown or has no acoustic properties. Regions treated as rigid or pressure-release need
// no material; interface materials are resolved and listed, and a note says that the acoustic solvers
// apply continuity at interfaces and do not model an interface layer.
Result<StructureMaterials> resolveStructureMaterials(const MaterialLibrary& library, const metastructure::ResolvedAssembly& structure,
                                                     double frequencyHz);

}  // namespace resonant::acoustics
