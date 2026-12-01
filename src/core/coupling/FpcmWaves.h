#pragma once

// Programmable elastic waves (Prompt 36, REQ-CHAT-20261128-158, RES-FPCM-020..023): the flexural
// wave field of a plate carrying a programmable region of shunted piezoelectric patches, solved for
// a configuration by the existing Kirchhoff-plate finite elements, and compared with a baseline.
//
// The plate. A substrate plate (isotropic, its own loss factor) with the region's cells bonded on
// it as piezoelectric patches of the region's thickness. Each patch cell is a two-layer laminate:
// the patch in plane stress with its field across the thickness, its electrodes closed by the
// cell's shunt, adds to its dilatational stiffness
//     Delta = e31p^2 / (eps33p + C_s t / A),  e31p = d31 Y / (1 - nu),  eps33p = eps33^T - 2 d31^2 Y / (1 - nu),
// (C_s the shunt's equivalent capacitance Y_s / (j omega): open 0, short infinite, a resistance
// 1 / (j omega R)) - an effective change: the material's c^E is unchanged and the shear stiffness
// with it. The laminate's bending stiffnesses D11 = sum Q11 int (z - z_n)^2, D12 likewise, about its
// neutral axis, give the cell's element an equivalent isotropic plate (nu = D12 / D11, E from D11 at
// the laminate's thickness, the mass per area kept) and a loss factor Im(D11) / Re(D11) added to the
// substrate's. Outside the region the plate is the substrate.
//
// The wave. A harmonic line force across the plate (or a point force), the out-of-plane
// displacement on every node from the direct harmonic solution (complex stiffness K (1 + j eta)), an
// absorbing border of graded loss factor that takes up most of the outgoing waves (its residual
// reflection is not zero: configurations are compared on the same plate and border). Energies: the
// time-averaged kinetic energy per area 1/4 m'' omega^2 |w|^2, its integral over target regions, the
// input power 1/2 Re(F^* v) and the dissipated power 1/2 omega u^H K_eta u, which balance.
//
// Metrics (section 9, defined on these energies): a target's energy ratio to the baseline's
// E_cfg / E_base, its suppression S = 1 - E_cfg / E_base, its share of the plate's kinetic energy,
// and the location of the largest energy density in a search region. Nothing is assigned: every
// field is solved from the configuration.
//
// Not modelled: in-plane prestress (a plate's geometric stiffness: the converse-strain mechanism's
// effect on flexural waves needs it), the patches' rotary inertia and shear deformation, the bond
// layer, the electrodes' mass, a patch's own resonance in thickness.

#include "coupling/FpcmPropertyFields.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <complex>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

struct FpcmPlate {
    double length = 0.0, width = 0.0;  // m, the plate (the region lies on it)
    double regionX = 0.0, regionY = 0.0;  // m, where the region's origin lies on the plate
    double youngsModulus = 0.0, poissonRatio = 0.0, density = 0.0, thickness = 0.0, lossFactor = 0.0;  // the substrate
    std::string substrate = "substrate", provenance;
    double elementSize = 0.0;      // m, the largest element outside the region (0: the region's cell size divided by elementsPerCell)
    int elementsPerCell = 2;
    double border = 0.0;           // m, the absorbing border's width (0: none)
    double borderLoss = 0.5;       // the loss factor at the plate's edge, graded quadratically to the substrate's inwards
    Status validate() const;
};

struct FpcmWaveSource {
    std::string kind = "line";  // line: across the plate at x = position (uniform in y); point: at (position, y)
    double position = 0.0, y = 0.0;  // m
    double amplitude = 1.0;     // N/m (line) or N (point), peak
};

struct FpcmWaveTarget {
    std::string id;
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;  // m, on the plate
};

struct FpcmWaveField {
    double frequency = 0.0;
    int nodesX = 0, nodesY = 0;
    double dx = 0.0, dy = 0.0;  // m, the node spacing (uniform)
    std::vector<std::complex<double>> displacement;  // m, w at every node, row-major
    std::vector<double> energyDensity;               // J/m^2, 1/4 m'' omega^2 |w|^2 at every node
    std::map<std::string, double> targetEnergy;      // J, the time-averaged kinetic energy in each target
    double totalEnergy = 0.0;                        // J, over the plate
    double inputPower = 0.0, dissipatedPower = 0.0;  // W
    double substrateWavelength = 0.0;                // m, the bare substrate's flexural wavelength
    double elementsPerWavelength = 0.0;
    std::vector<double> cellLossFactor, cellBendingStiffness;  // per region cell: the laminate's loss factor and Re(D11) (N m)
    std::string fidelity;
    std::vector<std::string> assumptions, warnings;
    std::complex<double> at(int ix, int iy) const { return displacement[size_t(iy * nodesX + ix)]; }
    nlohmann::json toJson(bool withField = false) const;
};

// The field for a configuration of shunts (one per cell; every cell needs a shunt).
Result<FpcmWaveField> solvePlateWave(const fpcm::Workspace& workspace, const FpcmConfiguration& configuration, const FpcmPlate& plate,
                                     const FpcmWaveSource& source, const std::vector<FpcmWaveTarget>& targets, double frequency);

struct FpcmTargetComparison {
    std::string id;
    double baseline = 0.0, configured = 0.0;  // J
    double ratio = 0.0;                       // E_cfg / E_base
    double suppression = 0.0;                 // 1 - E_cfg / E_base
    double baselineShare = 0.0, configuredShare = 0.0;  // of the plate's total kinetic energy
};
struct FpcmWaveComparison {
    std::vector<FpcmTargetComparison> targets;
    // The largest energy density within the search region, baseline and configured.
    double baselinePeakX = 0.0, baselinePeakY = 0.0, configuredPeakX = 0.0, configuredPeakY = 0.0;
    nlohmann::json toJson() const;
};
Result<FpcmWaveComparison> compareWaveFields(const FpcmWaveField& baseline, const FpcmWaveField& configured, const FpcmWaveTarget& search);

// The laminate of one cell: the bending stiffnesses (complex), the mass per area and the neutral axis.
struct FpcmLaminate {
    std::complex<double> d11, d12;  // N m
    double massPerArea = 0.0;       // kg/m^2
    double neutralAxis = 0.0;       // m from the substrate's bottom
};
Result<FpcmLaminate> cellLaminate(const fpcm::FieldResponsiveMaterial& material, const FpcmPlate& plate, double patchThickness, double cellArea,
                                  const FpcmShunt& shunt, double frequency);

}  // namespace resonant::coupling
