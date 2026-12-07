#pragma once
// Material profiles for fabrication (REQ-CHAT-20261206-027, RES-OFAB-003, prompt §11.3;
// docs/lumaforge/FABRICATION_ENGINEERING.md). A material as the optics, the fabrication and the
// replication need it, with where each value comes from. It extends the shared catalogue; it is
// not a second one: its optics are a reference catalogue entry (OpticalMaterialData) or, for a
// material the catalogue lacks, its own dispersion with its source.
//
//   provenance     generic (an order of magnitude for the kind of material, not a batch),
//                  manufacturer (a data sheet) or measured (on a sample, with its source);
//   optics         `reference` (the catalogue's id) or `dispersion` (its own model) and the
//                  wavelength range it holds for;
//   thermal        conductivity, expansion, the highest service temperature, the glass
//                  transition, density and specific heat, each with its basis and source;
//   fabrication    the processes it is used with (process ids), and processing values that
//                  belong to the machine they were measured on (the ablation threshold and the
//                  absorptance at the laser's wavelength, with that machine's id);
//   replication    the roles it takes (master, mold, cast), its cure shrinkage.
//
// materialForDevice keeps the processing values only for the machine they were measured on:
// for another machine they are set aside (unknown), with the reason. materialIndex gives n + i k
// from the reference or the own dispersion; materialMedium gives the tracer's medium (a reference
// as the catalogue's medium; an own dispersion as a constant medium at the stated wavelength,
// stated, until the engine builds a medium from a dispersion model).
#include "foundation/Result.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticalMedium.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <optional>
#include <string>
#include <vector>

namespace resonant::optics {

struct MaterialQuantity {
    double value = 0.0;
    std::string basis = "unknown";  // nominal | manufacturer | measured | unknown
    std::string source;
    bool known() const { return basis != "unknown"; }
};

struct MaterialProfile {
    std::string id, name, version = "1";
    std::string category;                  // polymer | glass | metal | elastomer | resin | crystal
    std::string provenance = "generic";    // generic | manufacturer | measured
    std::string reference;                 // the catalogue's id ("" an own dispersion)
    std::optional<DispersionModel> dispersion;
    std::string opticalSource;
    MaterialQuantity conductivity;         // W/(m K)
    MaterialQuantity expansion;            // 1/K
    MaterialQuantity maxServiceTemperature;  // K
    MaterialQuantity glassTransition;      // K
    MaterialQuantity density;              // kg/m³
    MaterialQuantity specificHeat;         // J/(kg K)
    std::vector<std::string> processes;    // the process ids it is used with
    std::vector<std::string> replicationRoles;  // master | mold | cast
    MaterialQuantity cureShrinkage;        // linear fraction
    std::string processedOn;               // the device its processing values were measured on
    MaterialQuantity ablationThreshold;    // J/m²
    MaterialQuantity laserAbsorptance;     // fraction at the device's wavelength
    std::vector<std::string> limitations;
    nlohmann::json toJson() const;
};

Result<MaterialProfile> materialProfileFromJson(const nlohmann::json& j);
Status validateMaterialProfile(const MaterialProfile& material);

// The built-in profiles: the catalogue's PMMA, polycarbonate, fused silica, N-BK7, borosilicate,
// stainless steel and aluminium with their generic thermal values, and the casting and printing
// materials the catalogue lacks (PDMS silicone, a polyurethane casting resin, a UV-curing resin,
// a generic photopolymer resin), their indices nominal and labelled.
const std::vector<MaterialProfile>& materialProfiles();
const MaterialProfile* findMaterialProfile(const std::vector<MaterialProfile>& list, const std::string& id);

struct MaterialUse {
    MaterialProfile material;
    std::vector<std::string> statements;
};
// The material as used on `device`: its processing values kept only for the machine they were
// measured on.
MaterialUse materialForDevice(const MaterialProfile& material, const std::string& device);

// n + i k at a vacuum wavelength [m]; refused for a material without optics.
Result<std::complex<double>> materialIndex(const MaterialProfile& material, double wavelength);
// The tracer's medium (see above); `statement` says how it was made.
Result<OpticalMedium> materialMedium(const MaterialProfile& material, double wavelength, std::string* statement = nullptr);

}  // namespace resonant::optics
