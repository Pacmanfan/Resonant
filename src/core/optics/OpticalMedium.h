// An optical medium: the complex refractive index n + i k a ray sees (REQ-CHAT-20261206-002,
// RES-COPT-007).
//
// A medium is read from a library material's optical property set (tables over frequency),
// from the reference catalogue (optics/OpticalMaterialData) or given as a constant. The
// absorption coefficient is alpha = 4 pi k / lambda (intensity, Beer-Lambert). A medium is
// opaque at a wavelength when its absorption length is shorter than a micrometre (metals): a
// ray entering it is absorbed at the surface. The sign convention n + i k (k >= 0) is the
// optics convention; every quantity here is a power, so the sign of k does not matter.
#pragma once

#include "foundation/Result.h"
#include "optics/OpticalMaterialData.h"

#include <nlohmann/json.hpp>

#include <complex>
#include <optional>
#include <string>
#include <vector>

namespace resonant {
class Material;
class MaterialLibrary;
}

namespace resonant::optics {

class OpticalMedium {
public:
    OpticalMedium() = default;  // vacuum

    static OpticalMedium vacuum();
    static OpticalMedium constant(std::string id, double n, double k = 0.0);
    static Result<OpticalMedium> fromReference(std::string_view referenceId);
    // The library material's optical set (refractiveIndex is required).
    static Result<OpticalMedium> fromMaterial(const Material& material);

    const std::string& id() const { return id_; }
    const std::string& name() const { return name_; }
    // Where the values come from: "reference catalogue", "library material", "constant".
    const std::string& origin() const { return origin_; }
    // The cited source of the data ("" for a constant).
    const std::string& source() const { return source_; }
    double minWavelength() const { return minWavelength_; }
    double maxWavelength() const { return maxWavelength_; }
    bool inRange(double wavelength) const { return wavelength >= minWavelength_ && wavelength <= maxWavelength_; }

    std::complex<double> index(double wavelength) const;
    double absorptionCoefficient(double wavelength) const;  // 1/m, intensity
    bool opaque(double wavelength) const;                   // absorption length < 1 um

    nlohmann::json describe(double wavelength) const;

private:
    std::string id_ = "vacuum", name_ = "vacuum", origin_ = "constant", source_;
    double minWavelength_ = 0.0, maxWavelength_ = 1.0;
    std::optional<DispersionModel> model_;
    // From the library: (frequency Hz, value) ascending.
    std::vector<std::pair<double, double>> nTable_, kTable_;
    double n_ = 1.0, k_ = 0.0;
};

}  // namespace resonant::optics
