// Reconfigurable wave structures (REQ-CHAT-20261128-137, RES-PGM-027..030): the acoustic
// waveguide network of a programmable structure in one configuration, its transmission,
// reflection and energy distribution per port, the comparison of configurations, and the
// dispersion of a reconfigurable unit cell with the finite structure that checks it.
//
// The mapping (each configuration assembled on its own):
//
//   channel component       a duct of the plane-wave network (acoustics/DuctNetwork): its length
//                           and cross-section from its parameters (length, area) or its shape
//                           (cylinder: pi r^2; box: 4 hy hz, the radius for losses 2 S / perimeter)
//   coincident channel ends a junction (common pressure, volume velocities summing to zero)
//   aperture component      at a junction: a series orifice between the channels on its two sides
//                           (its local x axis tells them apart) with its open area (parameter
//                           openArea, which a gate's joint may drive) and thickness; closed when
//                           the area is zero; stowed (retracted): the sides joined directly
//   resonator component     at a junction: a side Helmholtz resonator (parameters neckRadius,
//                           neckLength, cavityRadius, cavityLength, any of them joint-driven);
//                           stowed: sealed by its cover, no shunt
//   ports                   stated by the analysis: a source (an incident wave), anechoic or open
//                           ends; every other free channel end is rigid (closed), and listed
//
// Fidelity: "plane-wave network of one configuration (frequency domain)". It is a finite
// structure; the dispersion of a cell is an infinite periodic approximation and is labelled so.
// No time-dependent wave field during a transition is computed.
#pragma once

#include "acoustics/DuctNetwork.h"
#include "foundation/Result.h"
#include "manipulators/ResonatorDuct.h"
#include "programmable/ProgrammableStructure.h"

#include <nlohmann/json.hpp>

#include <array>
#include <map>
#include <string>
#include <vector>

namespace resonant::coupling {

struct WavePort {
    std::string id;
    std::string channel;
    int end = 0;                     // 0: the channel's local -x end, 1: its +x end
    std::string kind = "anechoic";   // "source", "anechoic", "open", "rigid"
    double amplitude = 1.0;          // Pa, peak, of a source's incident wave
};

struct WaveSettings {
    std::vector<WavePort> ports;
    bool wallLosses = true;
    acoustics::DuctMedium medium;
    double tolerance = 1e-6;         // m: channel ends, apertures and resonators within it are at one junction
};

struct WaveModel {
    acoustics::DuctNetwork network;
    std::map<std::string, std::array<int, 2>> channelNodes;  // channel -> the nodes of its two ends
    std::map<std::string, std::size_t> ductOf;              // channel -> its duct in the network
    std::vector<std::string> activeResonators, sealedResonators;
    std::map<std::string, double> apertureArea;             // aperture -> its open area in this configuration
    double cutoffHz = 0.0;                                   // the lowest cut-off of the channels
    std::vector<std::string> notes;
};

Result<WaveModel> waveModel(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                            const WaveSettings& settings);

// The channel ends joined to nothing in a state (no other channel, aperture or resonator), in
// the order of the components: where ports can be.
std::vector<std::pair<std::string, int>> freeChannelEnds(const programmable::Structure& structure,
                                                         const programmable::ConfigurationState& state, double tolerance = 1e-6);
// Ports a first analysis can use: a source at the first free end, anechoic ends at the others.
WaveSettings suggestedPorts(const programmable::Structure& structure, const programmable::ConfigurationState& state);

struct WaveResponse {
    std::string fidelity = "plane-wave network of one configuration (frequency domain)";
    std::vector<double> frequenciesHz;
    std::map<std::string, std::vector<double>> transmission;  // per output port: transmitted / incident power
    std::vector<double> reflection;                            // reflected / incident power
    std::vector<double> absorption;                            // (resonators, apertures, walls) / incident power
    std::vector<double> residual;                              // the balance's residual / incident power
    double cutoffHz = 0.0;
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
};

Result<WaveResponse> waveResponse(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                                  const WaveSettings& settings, const std::vector<double>& frequenciesHz);

// The configurations of one structure side by side: their responses, the band-averaged
// transmission to each port and the port that receives most of the power in the band.
struct WaveComparison {
    std::vector<std::string> configurations;
    std::vector<WaveResponse> responses;
    double bandLowHz = 0.0, bandHighHz = 0.0;
    std::vector<std::map<std::string, double>> bandTransmission;  // per configuration, per port
    std::vector<double> bandReflection;
    std::vector<std::string> dominantPort;                         // per configuration ("" when most is reflected or absorbed)
    nlohmann::json toJson() const;
};

Result<WaveComparison> compareWaveResponses(const programmable::Structure& structure, const std::vector<std::string>& configurations,
                                            const WaveSettings& settings, const std::vector<double>& frequenciesHz, double bandLowHz,
                                            double bandHighHz);

// A reconfigurable unit cell: a resonator in a channel, repeated at a spacing.
struct CellSpec {
    std::string resonator;
    std::string channel;            // the channel whose cross-section the cell has
    double spacing = 0.0;           // m
};

struct CellDispersion {
    std::string approximation = "infinite periodic approximation of one cell (Bloch-Floquet, plane-wave transfer matrix)";
    bool resonatorActive = false;
    manipulators::ResonatorDuctSpec spec;
    std::vector<double> frequenciesHz;
    std::vector<Complex> blochWavenumber;       // per m: Re the phase, Im the attenuation
    std::vector<manipulators::DuctGap> gaps;
    nlohmann::json toJson() const;
};

Result<CellDispersion> cellDispersion(const programmable::Structure& structure, const programmable::ConfigurationState& state,
                                      const CellSpec& cell, const WaveSettings& settings, const std::vector<double>& frequenciesHz,
                                      double gapSearchMaxHz);

}  // namespace resonant::coupling
