// The spectral power distribution of a source (REQ-CHAT-20261206-002, RES-COPT-006).
//
// A spectrum is a set of lines (monochromatic, RGB, a laser) or a continuous distribution
// (a Gaussian band, a table, a blackbody, a white LED's blue die and phosphor). Each ray
// carries one wavelength drawn from it in proportion to power: a tracer's result is the
// sum of its wavelengths' results, incoherently (no interference).
#pragma once

#include "foundation/Result.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>
#include <vector>

namespace resonant::optics {

class Spectrum {
public:
    Spectrum();  // 550 nm, monochromatic

    static Spectrum monochromatic(double wavelength);
    // Lines (wavelength m, relative power); the powers need not sum to one.
    static Spectrum lines(std::vector<std::pair<double, double>> lines);
    static Spectrum gaussian(double center, double fullWidthHalfMaximum);
    // A tabulated distribution: (wavelength m, relative spectral power) ascending, interpolated linearly.
    static Spectrum table(std::vector<std::pair<double, double>> samples);
    // Planck's law at `temperature` K between two wavelengths.
    static Spectrum blackbody(double temperature, double minWavelength = 380e-9, double maxWavelength = 780e-9);
    // A phosphor-converted white LED: a blue Gaussian line (450 nm, 20 nm wide) and a broad
    // phosphor band (centre 560 nm, 110 nm wide); `blueFraction` of the power is blue.
    static Spectrum whiteLed(double blueFraction = 0.28);

    const std::string& kind() const { return kind_; }
    bool isMonochromatic() const { return lines_.size() == 1 && continuous_.empty(); }
    bool isDiscrete() const { return continuous_.empty(); }
    const std::vector<std::pair<double, double>>& discreteLines() const { return lines_; }  // normalized powers
    double minWavelength() const;
    double maxWavelength() const;
    double meanWavelength() const;

    // A wavelength for a uniform number u in [0, 1): the inverse of the cumulative power.
    double sample(double u) const;

    nlohmann::json toJson() const;
    static Result<Spectrum> fromJson(const nlohmann::json& j);

private:
    void normalize();
    std::string kind_ = "monochromatic";
    nlohmann::json definition_;
    std::vector<std::pair<double, double>> lines_;       // discrete: (wavelength, fraction of power)
    std::vector<std::pair<double, double>> continuous_;  // continuous: (wavelength, density) on a fine grid
    std::vector<double> cumulative_;                     // per continuous_ or lines_ entry
};

}  // namespace resonant::optics
