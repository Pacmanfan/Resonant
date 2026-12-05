#pragma once

// Engineered wave structures in the visualization engine (RES-META-030,
// Prompt 31 Part VIII): the computed results of the structures' experiments
// and analyses as datasets of the engine's data model (visualization/
// FieldDataset.h, ParticleDataset.h), with their quantity, unit, time
// character, provenance and assumptions, so that its colour maps, contours,
// density maps, glyphs and particle layers show them as they show any other
// field. Nothing here draws, and nothing is invented: every value is the
// solver's or a stated derivation of it.
//
//   pressure        the steady complex pressure of a focusing experiment at its operating frequency
//                   (harmonic phasor, e^{+j w t}, peak amplitude), wrapped without a copy
//   energy density  the time-averaged acoustic energy density w = |p|^2 / (4 K) + rho |v|^2 / 4
//   intensity       the time-averaged intensity I = Re(p conj(v)) / 2, a vector field (glyphs, flow)
//   flow            the same downstream of a given x: streamlines that start where the wave enters
//   materials       the material of each cell, by name
//   propagation     the instantaneous pressure Re(P e^{j w t}) at `frames` instants of one period: the
//                   animated propagation; its zero contours are the wavefronts
//   gain            the energy density with the structure over the same without it (the comparison with
//                   the reference structure), where the reference holds energy
//   tracers         fluid particles at rest positions on a lattice of the fluid cells, each displaced by
//                   the computed particle displacement xi = grad p / (w^2 rho), magnified: visualization
//                   tracers (they show the oscillation of the fluid; they do not travel with the energy
//                   and do not stand for it), with a legend that says so
//   Bloch mode      the pressure of a Bloch mode on its cell (the mode inspection's samples)
#include "acoustics/BlochModes.h"
#include "fdtd/FocusExperiment.h"
#include "visualization/FieldDataset.h"
#include "visualization/ParticleDataset.h"

#include <memory>

namespace resonant::coupling {

// `reference`: the run without the structure (it must have been made).
Result<visualization::FieldDataset> focusPressureDataset(std::shared_ptr<const fdtd::FocusResult> result, bool reference = false);
Result<visualization::FieldDataset> focusEnergyDataset(std::shared_ptr<const fdtd::FocusResult> result, bool reference = false);
Result<visualization::FieldDataset> focusIntensityDataset(std::shared_ptr<const fdtd::FocusResult> result, bool reference = false);
// The intensity of the cells whose centre lies at x >= fromX only (RES-META-033): the energy flow downstream of a plane
// source, for streamlines. On the whole region a streamline traced backwards ends in the source line itself, where every
// line of the flow begins, and crawls along it; on this part it starts where the wave enters the picture.
Result<visualization::FieldDataset> focusFlowDataset(std::shared_ptr<const fdtd::FocusResult> result, double fromX, bool reference = false);
Result<visualization::FieldDataset> focusMaterialDataset(std::shared_ptr<const fdtd::FocusResult> result);
Result<visualization::FieldDataset> focusPropagationDataset(std::shared_ptr<const fdtd::FocusResult> result, int frames = 24);
Result<visualization::FieldDataset> focusGainDataset(std::shared_ptr<const fdtd::FocusResult> result);
// The energy density of one experiment minus another's, cell by cell, signed (J/m^3): an engineered structure against its
// reference geometry (REQ-CHAT-20261128-091). Both must share the grid and the frequency.
Result<visualization::FieldDataset> focusEnergyDifferenceDataset(std::shared_ptr<const fdtd::FocusResult> structure,
                                                                 std::shared_ptr<const fdtd::FocusResult> reference);

struct TracerOptions {
    int stride = 4;              // a tracer every `stride` cells along each axis, in fluid cells only
    double magnification = 0.0;  // 0: the largest displacement becomes a third of the tracer spacing
    int frames = 24;             // instants over one period
};
Result<visualization::ParticleDataset> focusDisplacementTracers(std::shared_ptr<const fdtd::FocusResult> result, const TracerOptions& options = {});
// The legend a display shows with the tracers.
std::string tracerLegend(const visualization::ParticleDataset& tracers);

Result<visualization::FieldDataset> blochModeDataset(const acoustics::BlochModeReport& mode, const metastructure::UnitCell& cell);

}  // namespace resonant::coupling
