#pragma once
// Scalar optical fields on a plane (REQ-CHAT-20261206-022, RES-WOPT-002, ADR-000338 decision 1):
// the wave-optics counterpart of the tracer's rays.
//
// A field is a complex amplitude U on a regular nx × ny grid in a plane perpendicular to the
// optical axis z, with:
//   dx, dy          the pitch [m];
//   centreX/Y       the position of the grid's centre in the plane [m]; sample (i, j) lies at
//                   x = centreX + (i − nx/2) dx, y = centreY + (j − ny/2) dy (integer division,
//                   so the centre sample is the one the shifted FFT puts the zero frequency at);
//   z               the plane's position on the axis [m];
//   wavelength      the vacuum wavelength λ₀ [m] (one spectral sample: broadband light is a set
//                   of fields, summed in intensity);
//   index           the refractive index n of the medium the plane lies in (the wavelength in
//                   the medium is λ₀/n).
// U is in √(W/m²): the irradiance is |U|² and the power through the plane is Σ|U|² dx dy. The
// grid is row-major with x fastest (index i + nx j).
//
// A field is scalar: one polarization component, or unpolarized light whose two components
// propagate alike. PolarizedField carries two (Jones x and y) for the components that act on
// polarization; the others state that they treat light as scalar.
#include "foundation/Result.h"

#include <complex>
#include <cstddef>
#include <string>
#include <vector>

namespace resonant::optics {

using Amplitude = std::complex<double>;

struct WaveField {
    std::size_t nx = 0, ny = 0;
    double dx = 0.0, dy = 0.0;
    double centreX = 0.0, centreY = 0.0;
    double z = 0.0;
    double wavelength = 0.0;
    double index = 1.0;
    std::vector<Amplitude> u;

    // A field of zeros; refuses non-positive sizes, pitches or wavelength.
    static Result<WaveField> zeros(std::size_t nx, std::size_t ny, double dx, double dy, double wavelength,
                                   double index = 1.0);

    std::size_t size() const { return nx * ny; }
    Amplitude& at(std::size_t i, std::size_t j) { return u[i + nx * j]; }
    const Amplitude& at(std::size_t i, std::size_t j) const { return u[i + nx * j]; }
    double x(std::size_t i) const;
    double y(std::size_t j) const;
    double widthX() const { return static_cast<double>(nx) * dx; }
    double widthY() const { return static_cast<double>(ny) * dy; }
    double wavelengthInMedium() const { return wavelength / index; }
    double wavenumber() const;  // k = 2π n / λ₀ [rad/m]

    double power() const;                    // Σ|U|² dx dy [W]
    double peakIrradiance() const;           // max |U|² [W/m²]
    std::vector<double> irradiance() const;  // |U|² [W/m²]
    std::vector<double> phase() const;       // arg U in (−π, π]; 0 where U = 0

    // The same plane on a larger grid (zeros around the field, centred) or a smaller one (the
    // centre kept); the pitch, centre and everything else unchanged. cropped reports the power
    // it removes through `removed` when given.
    Result<WaveField> padded(std::size_t nx2, std::size_t ny2) const;
    Result<WaveField> cropped(std::size_t nx2, std::size_t ny2, double* removed = nullptr) const;

    // The smallest centred rectangle holding all but `fraction` of the power: its half-widths
    // [m] (the field's support, for the sampling checks).
    void support(double fraction, double& halfWidthX, double& halfWidthY) const;
};

// Two Jones components on the same grid (x and y polarization).
struct PolarizedField {
    WaveField x, y;
    double power() const { return x.power() + y.power(); }
};

// What produced a result and under which approximations (RES-WOPT-001): shown with every wave
// result, as the tracer's fidelity statement is with every ray result.
struct WaveModelStatement {
    std::string model;                        // "scalar wave optics"
    std::string method;                       // "angular spectrum (band-limited)", ...
    std::vector<std::string> approximations;  // "scalar (one polarization component)", ...
    std::string validity;                     // when the method holds, in a sentence
};

}  // namespace resonant::optics
