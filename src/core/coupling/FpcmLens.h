#pragma once

// EPEWL-1, the Electrically Programmable Elastic-Wave Lens (Prompt 36 stage 9,
// REQ-CHAT-20261128-161, RES-FPCM-033..036): the reference application of the field-programmable
// materials. A plate carries a region of addressable piezoelectric patches; every cell's electrodes
// are closed by a programmable passive shunt (a short, a capacitance or an open circuit) - the
// electrical control - and the shunt sets the patch's effective in-plane stiffness (RES-FPCM-009,
// -020: an effective change; the material's c^E does not change). A gradient of the cells' stiffness
// across the region is a gradient of the flexural wavenumber, a gradient-index lens.
//
// The mechanism chosen, and why. Of the two implemented piezoelectric mechanisms, only the shunt
// changes what a flexural wave sees in the plate model. The voltage-driven mechanism (induced strain
// and prestress, RES-FPCM-008) is investigated, not used: in a free plate the layers' in-plane forces
// balance (no net membrane force, so no geometric stiffness), and in a plate restrained in plane the
// resultant N = T t changes the wavenumber through D k^4 + N k^2 = m'' omega^2 - computed here as a
// closed-form estimate (the plate solver has no geometric stiffness) and compared with the shunts'
// range at the same frequency.
//
// The lens law (programLens). A profile across the region - its axis, its half-aperture and the share
// of the achievable range it uses - gives every cell a target wavenumber, largest (all patches short,
// the slowest laminate) on the axis and falling parabolically to the fastest (open) at the
// half-aperture:  k(y) = k_short - c (k_short - k_open) min(1, ((y - axis) / a)^2).  Each cell's
// capacitance is found by bisection on the same laminate model the plate solver uses (cellLaminate),
// so the cell's flexural wavenumber (m'' omega^2 / Re D11)^(1/4) meets its target; a target at either
// end is a short or an open circuit. The law is a design rule: the focus is not assigned - the field
// is solved and the focus is found in it.
//
// The study (runLensStudy). The plate is laid out around the region (an absorbing border, the line
// source in front of the region, a focal zone behind it), and the application calculates: the
// baseline (every patch short: the material's c^E), every configuration of the design (its cells'
// shunts, the commanded state, the property maps, the laminates), each field, its comparison with
// the baseline, the focus (the largest energy density behind the lens, its gain over the baseline at
// the same point, the energy in a window around it, its transverse centroid and width), the change
// between the configurations, the control energy (a passive capacitive shunt draws no time-averaged
// power, checked against every cell's loss factor; the voltage-driven alternative's charge from its
// solved field) and the limitations. Every sentence of its conclusions is formed from these numbers.

#include "coupling/FpcmElectrostatics.h"
#include "coupling/FpcmPropertyFields.h"
#include "coupling/FpcmWaves.h"
#include "foundation/Result.h"
#include "fpcm/FieldProgrammableMaterial.h"

#include <nlohmann/json.hpp>

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class JobContext;
}

namespace resonant::coupling {

inline constexpr const char* kFpcmLensStudyFormat = "resonant.fpcm-lens-study";

// A lens profile across the region (y in the region's frame).
struct FpcmLensProfile {
    std::string id;
    double axisOffset = 0.0;    // m, the axis (where the slowest cells lie) from the region's centre line, across it
    double halfAperture = 0.0;  // m, the distance from the axis at which the profile reaches the fastest state (0: half the region's width)
    double contrast = 1.0;      // the share of the achievable wavenumber range used (0 < c <= 1)
    nlohmann::json toJson() const;
};

struct FpcmLensCell {
    int ix = 0, iy = 0;
    FpcmShunt shunt;
    double targetWavenumber = 0.0, wavenumber = 0.0;  // rad/m, the target and the laminate's
    double bendingStiffness = 0.0;                    // N m, Re D11 of the cell's laminate
    double lossFactor = 0.0;                          // Im D11 / Re D11 of the laminate (the substrate's loss, diluted by the patch)
    double shuntLossFactor = 0.0;                     // Im / Re of the patch layer's dilatational stiffness: what its shunt dissipates
    double openFraction = 0.0;                        // the share of the open-circuit stiffening the shunt leaves (0 short, 1 open)
};

struct FpcmLensProgram {
    std::string region, profile;
    double frequency = 0.0;
    double shortWavenumber = 0.0, openWavenumber = 0.0;  // rad/m, the laminate with every patch short / open
    double substrateWavenumber = 0.0;                    // rad/m, the bare substrate's
    std::vector<FpcmLensCell> cells;                     // row-major, ix fastest
    FpcmConfiguration configuration;
    double largestMismatch = 0.0;  // the largest |k - k_target| / k_target of any cell
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};

// The cells' shunts for a profile on the region of shunted patches (the plate's substrate sets the laminate).
Result<FpcmLensProgram> programLens(const fpcm::Workspace& workspace, const std::string& region, const FpcmPlate& plate, double frequency,
                                    const FpcmLensProfile& profile);

// The focus of a field behind the lens, against a baseline on the same plate and frequency.
struct FpcmFocus {
    double peakX = 0.0, peakY = 0.0;          // m on the plate: the largest energy density in the search region
    double peakEnergyDensity = 0.0;           // J/m^2
    double baselineAtPeak = 0.0;              // J/m^2, the baseline's at the same node
    double gain = 0.0;                        // peakEnergyDensity / baselineAtPeak
    double centroidY = 0.0;                   // m, the energy-weighted centre of the transverse cut x = peakX within the search region
    double width = 0.0;                       // m, the full width at half maximum of that cut around the peak
    double window = 0.0;                      // m, the half-size of the window around the peak
    double windowEnergy = 0.0, baselineWindowEnergy = 0.0, windowRatio = 0.0;  // J (node sums times the node area)
    std::vector<double> transverseY, transverse, baselineTransverse;  // the cut x = peakX (m, J/m^2)
    std::vector<double> axialX, axial, baselineAxial;                 // the cut y = peakY (m, J/m^2)
    nlohmann::json toJson() const;
};
Result<FpcmFocus> focusOf(const FpcmWaveField& field, const FpcmWaveField& baseline, const FpcmWaveTarget& search, double window);

// The voltage-driven mechanism through prestress, assessed for flexural waves.
struct FpcmPrestressAssessment {
    std::string region, material;
    std::map<std::string, double> voltages;
    double meanField = 0.0;            // V/m, the cells' mean solved field
    double prestress = 0.0;            // Pa, the mechanism's restrained biaxial prestress at that field (mean of the cells)
    double layerThickness = 0.0;       // m
    double freeResultant = 0.0;        // N/m: the plate free in plane - the layers' forces balance
    double restrainedResultant = 0.0;  // N/m: the plate restrained in plane at its edges, prestress times thickness
    double wavenumber = 0.0;           // rad/m, the laminate's (patches short: an ideal voltage source shorts them for the wave)
    double restrainedWavenumber = 0.0;  // rad/m, from D k^4 + N k^2 = m'' omega^2
    double relativeChange = 0.0;       // (k_N - k) / k
    double shuntRelativeChange = 0.0;  // (k_open - k_short) / k_short, the shunts' range at the same frequency
    double ratio = 0.0;                // |shunt| / |prestress|
    double suppliedEnergy = 0.0, storedEnergy = 0.0;  // J, the channels' 1/2 sum V Q and the body's energy (the field solve)
    double area = 0.0;                 // m^2, the driven region's
    double energyPerArea = 0.0;        // J/m^2, supplied energy per area
    double cycleEnergyPerArea = 0.0;   // J/m^2, a full cycle 0 -> V -> 0 through a resistive drive: 2 x supplied (RES-FPCM-015)
    std::map<std::string, std::string> envelope;  // channel -> its voltage's class
    std::string fidelity;
    std::vector<std::string> assumptions, warnings;
    nlohmann::json toJson() const;
};
Result<FpcmPrestressAssessment> assessPrestressControl(const fpcm::Workspace& workspace, const std::string& region,
                                                       const std::map<std::string, double>& voltages, const FpcmFieldSettings& settings,
                                                       const FpcmPlate& plate, double patchThickness, double cellArea,
                                                       const fpcm::FieldResponsiveMaterial& shuntMaterial, double frequency);

// The design of the reference application.
struct FpcmLensDesign {
    std::string id = "EPEWL-1";
    std::string region;        // the region of shunted patches
    std::string drivenRegion;  // a voltage-driven region for the prestress investigation ("" or absent: not investigated)
    std::map<std::string, double> drivenVoltages;  // channel -> V
    double frequency = 0.0;                        // Hz
    FpcmPlate substrate;   // the substrate, its loss, the elements per cell, the border (its extent is laid out)
    double gap = 0.0;          // m, from the line source to the region
    double focalLength = 0.0;  // m, the plate behind the region before the border
    double window = 0.0;       // m, the focal window's half-size (0: a quarter of the substrate's wavelength)
    double sourceAmplitude = 1.0;  // N/m
    std::vector<FpcmLensProfile> profiles;  // the electrical configurations
    FpcmFieldSettings fieldSettings;        // the driven region's field solve (its substrate is the plate's when not given)
    std::string provenance;
    nlohmann::json toJson() const;
};
// The reference design (illustrative values, nothing measured).
FpcmLensDesign epewl1Design();
// A design from JSON; absent fields keep `base`'s.
Result<FpcmLensDesign> lensDesignFromJson(const nlohmann::json& j, const FpcmLensDesign& base);

struct FpcmLensCase {
    FpcmLensProfile profile;
    FpcmLensProgram program;
    std::vector<FpcmPropertyMap> maps;
    fpcm::StateSnapshot state;  // the commanded state the configuration is
    FpcmWaveField field;
    FpcmWaveComparison comparison;
    FpcmFocus focus;
    double shuntLoss = 0.0;  // the largest loss factor any cell's shunt gives its patch layer (0: reactive shunts dissipate nothing)
};

struct FpcmLensStudy {
    FpcmLensDesign design;
    FpcmPlate plate;
    FpcmWaveSource source;
    FpcmWaveTarget search;
    FpcmConfiguration baseline;
    std::vector<FpcmPropertyMap> baselineMaps;
    FpcmWaveField baselineField;
    FpcmFocus baselineFocus;  // the baseline against itself: where its own largest density lies (gain 1)
    std::vector<FpcmLensCase> cases;
    // Between the first two cases: how far the focus moved, and how different the fields are
    // (|w_b - w_a| / |w_a| over the search region).
    double focusShiftX = 0.0, focusShiftY = 0.0, axisShift = 0.0, fieldDifference = 0.0;
    std::optional<FpcmPrestressAssessment> prestress;
    std::string prestressNote;
    std::vector<std::string> conclusions, limitations;
    nlohmann::json toJson() const;
};

// The plate laid out around the region (border, gap, region, focal length, border) and the source.
Result<FpcmPlate> lensPlate(const fpcm::Workspace& workspace, const FpcmLensDesign& design);
Result<FpcmLensStudy> runLensStudy(const fpcm::Workspace& workspace, const FpcmLensDesign& design, JobContext* context = nullptr);

}  // namespace resonant::coupling
