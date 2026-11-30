#pragma once

// Waves guided along a line defect of a two-dimensional crystal (RES-META-024,
// Prompt 31 section 5.5).
//
// A row of the crystal's cells with its inclusions removed - a channel -
// guides waves at frequencies inside a complete gap of the crystal: there the
// crystal has no state at any wavevector, so a wave in the channel cannot
// leave into it. The model is the supercell: `rows` cells of the crystal
// stacked along its second translation, the channel's rows emptied, repeated
// without end (the plane-wave Bloch model, BlochAcoustics.h, with as many
// more harmonics across the supercell as it has rows). Every state of the
// supercell inside the host's complete gap is a defect state; along the
// channel (wavevector k_x from 0 to pi / a at the supercell's k_y = 0) they
// form the guided bands. For each: its dispersion f(k_x), its group velocity,
// the share of its |p|^2 in the channel next to the channel's share of the
// area, and its parity about the channel's centre line (an even mode is the
// one a plane wave arriving along the channel excites).
//
// Coupling of adjacent guides. The supercell repeats, so its guides lie
// `rows` cells apart. Guides that exchange energy split each guided band
// across the supercell's k_y: the band at k_y = pi / (rows b) differs from the
// band at k_y = 0 by the splitting reported (four times the coupling
// coefficient of two neighbouring guides in the tight-binding picture). It
// falls as the cladding between the guides thickens.
//
// Not modelled, and said in every result: leakage (the cladding is infinite;
// a guide in a finite crystal leaks through its outer rows - the full-wave
// experiment, StructureExperiment.h, computes such a crystal); propagation
// loss (the plane-wave model is lossless); guides that are not straight rows.
//
// Fidelity: modal.
#include "acoustics/BlochAcoustics.h"

namespace resonant::acoustics {

// The host cell repeated `rows` times along its second translation, the regions of the rows in `channel`
// removed. The host's lattice must be square or rectangular, its regions not slabs, without resonators.
Result<metastructure::UnitCell> lineDefectSupercell(const metastructure::UnitCell& host, int rows, const std::vector<int>& channel);

struct GuideOptions {
    int rows = 5;                 // cells across the supercell: 3 to 11
    std::vector<int> channel;     // the emptied rows; empty: the middle row
    int points = 11;              // wavevectors from 0 to pi / a along the channel
    int harmonics = 5;            // along the channel; across the supercell harmonics * rows
    bool convergence = true;      // the guided frequencies again with a coarser truncation
};

struct GuidedMode {
    int band = 0;                          // the supercell band, 0-based
    std::vector<double> wavevector;        // 1/m along the channel, where the band lies inside the gap
    std::vector<double> frequency;         // Hz
    std::vector<double> groupVelocity;     // m/s, centred differences of the band
    double lowestHz = 0.0, highestHz = 0.0;
    double evaluatedAt = 0.0;              // 1/m: the band's wavevector whose frequency lies nearest the gap's middle
    double channelShare = 0.0;             // there: the share of |p|^2 in the channel's rows
    double channelArea = 0.0;              // share of the supercell's area in the channel's rows
    double claddingDecay = 0.0;            // there: mean |p|^2 in the row farthest from the channel over its mean in the channel
    double parity = 0.0;                   // overlap of the mode with its mirror image about the channel's centre: +1 even, -1 odd
    std::vector<double> splitting;         // Hz, |f(k_y = pi / (rows b)) - f(k_y = 0)| at each wavevector; -1 where not found in the gap
    nlohmann::json toJson() const;
};

struct GuideAnalysis {
    metastructure::BandGap hostGap;        // the host's complete gap (on its high-symmetry path, at the analysis' truncation)
    double gapLowerHz = 0.0, gapUpperHz = 0.0;  // the gap used: the host's, narrowed to where the crystal's supercell without the
                                                // channel has no state at the sampled wavevectors
    metastructure::UnitCell supercell;
    int rows = 0;
    std::vector<int> channel;
    std::vector<GuidedMode> modes;
    double convergence = -1.0;             // largest relative change of a guided frequency against the coarser truncation; -1 not computed
    std::string method;
    std::vector<std::string> assumptions, notes;
    nlohmann::json toJson() const;
};

Result<GuideAnalysis> guidedModes(const metastructure::UnitCell& host, const StructureMaterials& materials, const GuideOptions& options = {});

}  // namespace resonant::acoustics
