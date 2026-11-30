#pragma once

// The Electric Bell in the visualization engine (REQ-CHAT-20261128-068, RES-BELL-029, -030):
// the bell's simulation results as datasets of the Milestone 28 data model
// (src/core/visualization), each computed by the bell's own solvers - nothing is shown that was
// not computed - and a coordinated scene that groups them by physical domain on one timeline.
//
// What each dataset is:
// - acoustic: the prescribed source's pressure on a grid with the baffle's image (harmonic
//   phasors; and instants from switch-on, the wavefront and then the steady field), the
//   time-averaged acoustic intensity 1/2 Re(p v*) as vectors;
// - mechanical (the spatially resolved resonator): the undeformed mesh with its layers and
//   electrodes, the displacement at every node (physical amplitude: a display that exaggerates
//   it must say by how much), the strain and stress of every element, the time-averaged strain
//   energy density, and the modal model's mode shapes on the same mesh;
// - piezoelectric: the electric potential at every node, the electric field, the electric
//   displacement and the polarization of every element of the transducer layer, the charge
//   density on the electrode;
// - electrical: voltage, current, instantaneous power, its running average and the stored
//   energy in time from the transient of the chain, and the load response (power and voltage
//   against the load resistance) from the reduced-order solution;
// - energy: the cumulative work of the sound, the re-radiated sound, the structural loss, the
//   piezoelectric transfer, the useful energy and the stored energy in time (the ledger's
//   terms).
//
// The spatial datasets are in the world frame: the resonator's body frame is carried in by
// its rigid transform (visualization::transformDataset), so the source, its field and the
// structure are in one place. Harmonic datasets share the steady state's frequency and the
// e^{+j omega t} convention (an animation at phase omega t shows them in step); series share
// the transient's time axis from switch-on.

#include "coupling/ElectricBellResponse.h"
#include "coupling/HandBell.h"
#include "coupling/ElectricBellSpatial.h"
#include "visualization/FieldDataset.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resonant::coupling {

struct BellVisualizationOptions {
    double frequencyHz = 0.0;       // the steady state's drive; 0: the source's frequency
    // The acoustic volume. Not given: a grid that holds the source and the resonator.
    std::optional<acoustics::GridFrame> grid;
    int gridSamples = 25;           // per axis when the grid is chosen
    int snapshots = 12;             // instants of the switch-on field (0: none)
    BellSpatialOptions spatial;     // the resonator's mesh
    bool spatial3d = true;          // false: no finite-element datasets (the mechanical and piezoelectric domains are then empty)
    int modes = 2;                  // mode shapes from the modal model
    double transientDuration = 0.0; // s; 0: 40 periods of the drive
    int transientSamples = 400;
    std::vector<double> loads;      // ohm, the load response's resistances; empty: a decade around the reference
};

// One dataset of the scene, with the domain it belongs to and the displays it suits.
struct BellSceneItem {
    std::string domain;        // acoustic, mechanical, piezoelectric, electrical, energy
    std::string id, title;
    std::string presentation;  // e.g. "volume, isosurface, slice", "deformed geometry", "vectors", "plot"
    visualization::FieldDataset dataset;
};

struct BellScene {
    std::vector<BellSceneItem> items;
    double frequency = 0.0;          // Hz, of every harmonic dataset
    std::vector<double> times;       // s, the transient's instants, shared by every electrical and energy series
    std::vector<double> snapshotTimes;  // s, the acoustic instants (from switch-on)
    BellSpatialFrame frame;          // the resonator's body frame in the world
    std::string fidelity;            // the model fidelities the datasets come from
    std::vector<std::string> assumptions;
    std::vector<std::string> domains() const;  // in the order of the chain
    std::vector<const BellSceneItem*> ofDomain(const std::string& domain) const;
    const BellSceneItem* find(const std::string& id) const;
    nlohmann::json toJson() const;   // the catalogue: items with their metadata, without the values
};

Result<BellScene> bellScene(const ElectricBellSystem& system, const BellVisualizationOptions& options = {});

// The struck hand bell's scene (REQ-CHAT-20261129-006): the bell's mesh where it hangs, its
// ringing displacement at instants after the strike (physical size), its mode shapes, its sound
// on the ringing's field grid at the same instants (when the ringing was computed with one),
// the pressure at the face and the listener in time, and the chain's electrical and energy
// records with the bell's own energy and the ledger's terms.
struct HandBellSceneOptions {
    std::vector<double> instants;   // s after the strike; empty: 12 over the first 20 ms
    int modeShapes = 4;             // of the kept partials
};
Result<BellScene> handBellScene(const HandBellRinging& ringing, const HandBellSceneOptions& options = {});

// The grid bellScene chooses: the source and the resonator's face with a margin, in the
// half-space in front of a baffle.
acoustics::GridFrame bellSceneGrid(const ElectricBellSystem& system, int samples);

}  // namespace resonant::coupling
