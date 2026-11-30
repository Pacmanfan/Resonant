#pragma once

// The electrical control field of a programmable region (Prompt 36, REQ-CHAT-20261128-155,
// RES-FPCM-010..012): the potential and the electric field solved from the electrodes' boundary
// conditions, not assumed uniform.
//
// A region of a piezoelectric field-responsive material is built as a flat layered body - an
// optional elastic substrate and the piezoelectric layer of the region's thickness on it - with
// its electrodes as equipotential segments of the layer's faces (top: the outer face, bottom: the
// inner one), each channel a driven terminal at its commanded voltage and "ground" at 0 V. The
// coupled static problem of mechanics/PiezoelectricSolid
//     div (eps^S grad phi) = div (e S)   (no free charge in the dielectric),  E = -grad phi,
// with the elastic equilibrium it is coupled to, gives the potential at every node and the
// field in every element: fringing at electrode edges, the field's decay beyond them and the
// layers' coupling are in it. Each addressable cell gets the mean, minimum and maximum of its
// elements' field through the thickness, compared with the reduced-order V / t.
//
// Energy: the channels' supplied work 1/2 sum(V Q) (charging slowly from zero) equals the stored
// elastic and dielectric energy of the body - an independent check of the solution.
//
// Not modelled: dielectric layers other than the piezoelectric one (the substrate carries no
// potential), the electrodes' own thickness and stiffness, free charge, breakdown (the envelope
// states the limits), the field in the surrounding air.

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

struct FpcmFieldSettings {
    // An elastic substrate under the piezoelectric layer (none: a free-standing layer).
    struct Substrate {
        std::string name = "substrate";
        double youngsModulus = 0.0, poissonRatio = 0.0, density = 0.0, thickness = 0.0;  // Pa, -, kg/m^3, m
        std::string provenance;
    };
    std::optional<Substrate> substrate;
    int elementsPerCell = 2;  // along each in-plane direction
    int elementsThrough = 1;  // through the piezoelectric layer
    std::string supports = "clamped-edges";  // clamped-edges, bottom-held
};

struct FpcmCellField {
    int ix = 0, iy = 0;
    double meanField = 0.0, minField = 0.0, maxField = 0.0;  // V/m, E3 along the layer normal (positive outwards)
    double reducedOrderField = 0.0;  // V/m: -(V_top - V_bottom) / t of the electrodes over the cell's centre (0 where none)
    int elements = 0;
};

struct FpcmFieldResult {
    std::string region, material, materialRevision;
    std::vector<FpcmCellField> cells;           // row-major: ix fastest
    std::map<std::string, double> channelCharge;  // C, per channel
    std::map<std::string, std::string> channelEnvelope;  // channel -> its voltage's class in the envelope
    double suppliedEnergy = 0.0;  // J: 1/2 sum V Q
    double storedEnergy = 0.0;    // J: the body's elastic and dielectric energy
    double maxField = 0.0;        // V/m, the largest |E| of any element
    std::string fieldEnvelope;    // the class of maxField in the envelope (electric-field), when it states one
    std::vector<double> nodePotential;  // V, per mesh node of the piezoelectric layer and the substrate (0 there)
    std::vector<Vec3> nodes;            // m, the mesh nodes in the region's frame (x along its length, y its width, z up from the bottom)
    // The piezoelectric layer's elements, at their centres: the field, the strain and the stress
    // (Voigt order xx yy zz xy yz zx, engineering shear: the solver's), for the visualization.
    std::vector<Vec3> elementCentres, elementField;
    std::vector<std::array<double, 6>> elementStrain, elementStress;
    std::string fidelity;
    std::vector<std::string> assumptions, warnings;
    const FpcmCellField* cell(int ix, int iy) const;
    nlohmann::json toJson() const;
};

// The field of `region` for the channel voltages (channel -> V); channels not given are at 0 V.
Result<FpcmFieldResult> solveControlField(const fpcm::Workspace& workspace, const std::string& region, const std::map<std::string, double>& voltages,
                                          const FpcmFieldSettings& settings = {});

// The solved field as an "actual" snapshot of the region's state variable `electricField`.
Result<fpcm::StateSnapshot> fieldSnapshot(const fpcm::Workspace& workspace, const FpcmFieldResult& field, const std::string& id, double time = 0.0);

}  // namespace resonant::coupling
