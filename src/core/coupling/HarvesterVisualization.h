#pragma once

// The energy harvester in the visualization engine (Prompt 33 stage 6, REQ-CHAT-20261128-119; RES-REH-035..037): the
// device's results as datasets of the Milestone 28 data model (src/core/visualization), grouped by domain in the
// Electric Bell's scene structure (BellScene: one frequency, one time axis). Every dataset is computed by the device's
// own solutions, and every harmonic dataset comes from ONE steady solution at the scene's frequency: the linked views
// read one state. Nothing is shown that was not calculated; what a device does not have (a structure, an architected
// layer, a run) is absent from its scene, not drawn.
//
// - device: the cutaway in the plane through the aperture along the beam - the wall, the acoustic structure's channel,
//   the Helmholtz neck and cavity, the cantilever's layers and its electrode - as cells with their part;
// - acoustic: on that plane in front of the wall, the sound pressure (the incident wave, its reflection by the rigid
//   wall and the aperture's re-radiation as a simple source of the solution's own volume velocity), the particle
//   velocity -grad p / (j omega rho) and the time-averaged intensity 1/2 Re(p v*); the pressure along the normal through
//   the aperture (the standing wave in front of the wall); the collector's state (the blocked pressure, the cavity's
//   pressure); behind an acoustic structure the pressure, the concentration |p| / p_i and the power passed on along
//   its channel (structureStations: concentration, the standing wave in the channel, transmission and loss); behind a
//   resonator duct the unit cell's Bloch phase and attenuation per cell over the frequency range;
// - mechanical: the beam's deflection and velocity along it, its displacement on the centreline in the world (a
//   deformed geometry), the bending strain and the stress at the transducer layer, the time-averaged strain energy per
//   length, the lumped model's mode shape and the coupled natural frequencies; the architected layers' moduli through
//   the thickness;
// - piezoelectric: the electric field across the transducer layer, the upper electrode's potential, the strain's
//   charge density and the electric displacement on the electrode (the free charge per area, Q = theta q - C_p V);
// - electrical: voltage, current and load power against frequency, the load response at the scene's frequency, and in
//   time from rest the voltage, the current (a resistor's), the load power and the energy it has received;
// - energy: the chain's stages at the steady state (the energy-flow diagram's data), the losses by mechanism, the
//   efficiency's factors, the sound's work and the capture efficiency against frequency.
// The deflection is the physical amplitude; a display that magnifies it says by how much.
//
// Presentation styles (RES-REH-037: engineering, analytical, material science, cinematic) change how the datasets are shown, never
// what they are: every style gives every dataset of the scene an encoding with its physical meaning, and a dataset
// without one is a failure, not a default colour map.
//
// The state at an instant (RES-REH-036): at a phase of the steady state, or at a time of a run, every domain's value
// from the one solution - what the linked views show together when a time or a frequency is selected.

#include "coupling/ElectricBellVisualization.h"
#include "coupling/EnergyHarvesterResponse.h"

#include <string>
#include <vector>

namespace resonant::coupling {

struct HarvesterSceneOptions {
    double frequencyHz = 0.0;     // the steady state's; 0: the device's power resonance in [startHz, endHz]
    double startHz = 0.0, endHz = 0.0;  // the frequency response's range (0: 0.7 and 1.3 times the source's frequency)
    int points = 121;
    int gridSamples = 41;         // per axis of the pressure plane
    double gridExtent = 0.0;      // m, the half-width of the plane (0: a tenth of the wavelength, at least twice the resonator)
    int beamPoints = 61;
    int linePoints = 121;         // the pressure along the normal
    int loadPoints = 41;          // the load response (a decade either side of the device's resistor)
    double transientDuration = 0.0;  // s (0: no run); behind a Helmholtz resonator one cantilever only
    int transientSamples = 400;
};

Result<BellScene> harvesterScene(const HarvesterDevice& device, const HarvesterSceneOptions& options = {});

// --- presentation styles ---------------------------------------------------------------------------

struct HarvesterEncoding {
    std::string id;        // the dataset's
    std::string kind;      // diverging, sequential, arrows, deformation, line, bars, categories, flow
    std::string encoding;  // how the style draws it
    std::string meaning;   // what the colour, length, width or position means physically
    std::string colourMap; // the visualization engine's colour map (visualization/ColorMap) for a coloured kind; empty otherwise
};

struct HarvesterPresentationStyle {
    std::string id, title, purpose;
    std::string background;        // light or dark
    bool axes = true, grid = true, colourBars = true, values = true, formulas = false;
    std::string deformation;       // how the beam's deflection is scaled, and that the factor is shown
    std::vector<std::string> emphasis;  // dataset ids the style puts forward, in order (those the scene holds)
    std::vector<std::pair<std::string, std::string>> palettes;  // kind -> how that kind is drawn in this style
    // kind -> the built-in colour map of the visualization engine it is drawn with (diverging, sequential, categories)
    std::vector<std::pair<std::string, std::string>> colourMaps;
    nlohmann::json toJson() const;
};

const std::vector<HarvesterPresentationStyle>& harvesterPresentationStyles();
const HarvesterPresentationStyle* harvesterPresentationStyle(const std::string& id);
// The style's encoding of a dataset of the scene; a failure names a dataset that has no defined meaning.
Result<HarvesterEncoding> harvesterEncoding(const HarvesterPresentationStyle& style, const BellSceneItem& item);

// --- the state at an instant -----------------------------------------------------------------------

struct HarvesterStateValue {
    std::string domain, id, label, unit;
    double value = 0.0;     // at the instant
    double average = 0.0;   // over a period (harmonic) or up to the instant (a run's energies: their value)
    bool hasAverage = false;
};
struct HarvesterInstant {
    std::string kind;       // "harmonic" (a phase of the steady state) or "run" (a time from rest)
    double frequency = 0.0; // Hz
    double phase = 0.0;     // rad, omega t of the steady state
    double time = 0.0;      // s: phase / omega, or the run's time
    std::string device, revision;  // what the instant is of
    std::vector<HarvesterStateValue> values;
    const HarvesterStateValue* find(const std::string& id) const;
    nlohmann::json toJson() const;
};
// The steady state's instantaneous values Re(X e^{j phase}) of every domain, from the one solution.
HarvesterInstant harvesterInstant(const HarvesterDevice& device, const HarvesterHarmonicResult& solution, double phase);
// A run's values at a time (linear between its samples), and the energy the load has received up to it.
Result<HarvesterInstant> harvesterInstant(const HarvesterDevice& device, const HarvesterTransientResult& run, double time);

}  // namespace resonant::coupling
