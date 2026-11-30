#pragma once

// Whether a homogenized description may stand for an architecture
// (REQ-CHAT-20261128-102, RES-FAM-045): the separation of scales it rests on,
// assessed number by number. Every criterion gives its ratio, the thresholds it
// was held against, and a status; one that cannot be assessed says what is
// missing. The thresholds are conventions, stated with the result, not laws.
//
//   wavelength      lambda / a       the wavelength of the excitation over the cell size
//   component       L / a            the cells across the smallest dimension of the component
//   resonance       f / f_res        the excitation over the first resonance of the cell
//   grading         L_g / a          the length over which the properties change, over the cell
//   contrast        max / min        the contrast of the phases (how far apart the bounds are)
//   anisotropy      max / min        of the effective principal values (what a scalar would discard)
//   periodicity                      whether the structure is the periodic one the cell stands for
//
// Classical local homogenization is not assumed valid near a resonance of the
// cell or when the wavelength is not much longer than the cell: those cases
// are reported as invalid, with the reason.

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <vector>

namespace resonant::matter {

struct ScaleInputs {
    double cellSize = 0.0;                  // m: the unit cell, or the RVE
    std::optional<double> componentSize;    // m: the smallest dimension of the region the cells fill
    std::optional<double> frequency;        // Hz: the highest relevant excitation frequency (0 or absent: static)
    std::optional<double> waveSpeed;        // m/s: the slowest relevant wave speed in the homogenized medium
    std::optional<double> firstResonance;   // Hz: the first resonance of the cell, when known
    std::optional<double> gradingLength;    // m: p / |dp/dx|, the length over which a property changes by its own size
    std::optional<double> contrast;         // the ratio of the phases' property (>= 1)
    std::optional<double> anisotropy;       // the ratio of the effective principal values (>= 1)
    std::optional<bool> periodic;           // the structure is periodic (no defects, no stochastic variation)
};

struct ScaleCriterion {
    std::string id, title;
    std::optional<double> value;        // the ratio
    double satisfied = 0.0, violated = 0.0;  // the thresholds it was held against (0: none)
    std::string status;                 // satisfied, marginal, violated, not-assessed, information
    std::string message;
    nlohmann::json toJson() const;
};

struct ScaleAssessment {
    std::vector<ScaleCriterion> criteria;
    std::string verdict;  // valid, marginal, invalid, not-assessed
    std::vector<std::string> notes;
    nlohmann::json toJson() const;
    const ScaleCriterion* criterion(const std::string& id) const;
};

ScaleAssessment assessScaleSeparation(const ScaleInputs& inputs);

// The share of the cells of a component that lie at its surface, for a count of
// cells across each of its dimensions (cells whose surroundings are not those of
// the infinite periodic medium): 1 - prod max(n_i - 2, 0) / prod n_i.
double surfaceCellShare(const std::vector<int>& cellsAcross);

}  // namespace resonant::matter
