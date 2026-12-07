// Two pictures, one surface (REQ-CHAT-20261206-026, RES-LUMA-027, RES-WOPT-011, prompt §15, §29.7
// and Demo G): the diffractive designer's two-images goal. One phase element is designed by the
// engine's multi-condition design (optics/WaveConditions) to show the first picture under one
// condition and the second under another - the light at two angles, at two wavelengths, or two
// planes - and is then propagated independently under each condition: the figures shown are those
// propagations, each output measured against its own picture and against the other's, and beside
// what each condition would reach with an element designed for it alone (the compromise).
//
// The element is a phase map of N × N cells (a phase hologram's structure); its relief keeps its
// whole depth (several waves for two wavelengths: never wrapped). Its fabrication feasibility makes
// the relief as a process would, and propagates that relief under both conditions with the same
// model: the figure is the weaker picture's share of the light.
#pragma once

#include "DiffractiveDesign.h"

#include "optics/WaveConditions.h"

#include <string>
#include <vector>

namespace lumaforge {

bool isTwoImagesGoal(const std::string& goal);
// A new two-images design: a heart under one condition and a star under the other, each a third of
// the window, on 64 × 64 cells of 15.6 µm (a 1 mm element, continuous phase) lit at 633 nm, in the
// focal plane of a 200 mm lens, the light at ±0.6°.
DiffractiveDesign defaultTwoImagesDesign();
// The conditions' names in the reports ("lit at −0.60°", "at 633 nm", "at 1.00 m").
std::vector<std::string> twoImagesConditionNames(const DiffractiveDesign& design);
// The range of angles between the two illuminations whose pictures are told apart (the shift
// separates them) and stay within the angles the cells address [rad]; empty when none.
struct AngleRange {
    double minimum = 0.0, maximum = 0.0;
    bool possible = false;
};
AngleRange twoImagesAngleRange(const DiffractiveDesign& design);
// The geometric checks of the goal (validateDiffractiveDesign calls it).
resonant::Status validateTwoImages(const DiffractiveDesign& design);

// The engine's problem on cells × cells cells: each condition's light, plane and picture.
resonant::Result<resonant::optics::WaveConditionsProblem> twoImagesProblem(const DiffractiveDesign& design, std::size_t cells);
// The fingerprint of the problem and whether the design's structure is the element designed for it.
std::string twoImagesKey(const DiffractiveDesign& design);
bool twoImagesDesigned(const DiffractiveDesign& design);

struct TwoImagesDesign {
    resonant::optics::WaveConditionsProblem problem;
    resonant::optics::WaveConditionsResult result;
    DiffractiveDesign design;  // the phase map as its structure (designKey set unless a preview)
};
resonant::Result<TwoImagesDesign> designTwoImages(const DiffractiveDesign& design, bool preview = false,
                                                  resonant::compute::ThreadPool* pool = nullptr,
                                                  const resonant::optics::WaveDesignProgress* progress = nullptr);

// The goal's simulation (simulateDiffractive calls it): the pictures, the element's phase and
// relief, both independent reconstructions and their errors, what each condition reaches alone,
// the convergence and the analysis of the conditions.
resonant::Result<DiffractiveSimulation> simulateTwoImages(const DiffractiveDesign& design, bool preview = false,
                                                          resonant::compute::ThreadPool* pool = nullptr,
                                                          const resonant::optics::WaveDesignProgress* progress = nullptr);
// The relief at the design wavelength (its whole depth), each cell 5 × 5 samples.
resonant::Result<resonant::fabrication::MicroRelief> twoImagesRelief(const DiffractiveDesign& design);
// The feasibility against each process (assessFabrications calls it).
resonant::Result<std::vector<FabricationAssessment>> assessTwoImages(
    const DiffractiveDesign& design, const std::vector<resonant::fabrication::ProcessProfile>& processes,
    const std::vector<resonant::fabrication::ProcessProfile>& library, resonant::compute::ThreadPool* pool = nullptr,
    const FabricationRoute& route = {});

}  // namespace lumaforge
