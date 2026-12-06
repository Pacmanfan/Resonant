// Light sources and the rays they emit (REQ-CHAT-20261206-002, RES-COPT-006).
//
// Every source has a total power (W), a spectrum and an angular distribution; none is assumed
// monochromatic, coherent or infinitely small unless it is defined so:
//   directional  collimated light over an aperture (rectangle or disc), uniform or Gaussian
//   sun          sunlight: directions uniform over the solar disc (angular radius 4.65 mrad by
//                default; limb darkening not modelled) over an aperture
//   point        a point emitting uniformly into a cone (isotropic by default)
//   extended     an emitting rectangle or disc, Lambertian (cos^m with m = 1)
//   spotlight    a point emitting into a cone with intensity ~ cos^m
//   led          a small emitting disc with intensity ~ cos^m (m = 1: Lambertian) and, by
//                default, a phosphor-white spectrum
//   laser        a Gaussian beam as rays: positions Gaussian with the 1/e^2 radius w0, directions
//                Gaussian with the far-field half-angle M^2 lambda / (pi w0); its coherence is
//                not modelled (geometric optics)
// Any source is multispectral when its spectrum has several lines or a band.
// A ray's power is the source's power divided by the number of rays it emits (equal-power
// rays drawn from the source's distributions).
#pragma once

#include "foundation/Result.h"
#include "foundation/Types.h"
#include "optics/OpticalSpectrum.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>

namespace resonant::optics {

enum class SourceKind { Directional, Sun, Point, Extended, Spotlight, Led, Laser };
std::string toString(SourceKind kind);

struct Ray {
    Vec3 origin = Vec3::Zero();
    Vec3 direction = Vec3::UnitZ();       // unit
    Vec3 initialDirection = Vec3::UnitZ();
    double wavelength = 550e-9;           // m, in vacuum
    double power = 0.0;                   // W
    double initialPower = 0.0;            // W: the emitted ray's power (truncation threshold)
    double opticalPath = 0.0;             // m: sum of n L along the path
    int medium = 0;                       // index of the medium it travels in
    int depth = 0;                        // interface events so far
    std::uint64_t index = 0;              // emitted ray's index in the run
    int source = 0;
};

struct OpticalSource {
    std::string id = "source", name;
    SourceKind kind = SourceKind::Directional;
    double power = 1.0;  // W
    Spectrum spectrum;
    Vec3 position = Vec3::Zero();   // the point, or the centre of the aperture / emitter
    Vec3 direction = Vec3::UnitZ(); // propagation direction or axis (normalized when read)
    Vec3 up = Vec3::UnitY();        // orientation of a rectangular aperture
    std::string apertureShape = "rectangle";  // "rectangle" | "disc"
    double apertureWidth = 0.1, apertureHeight = 0.1;  // m (a disc's diameter is the width)
    std::string profile = "uniform";  // directional: "uniform" | "gaussian"
    double beamRadius = 0.0;          // directional gaussian: 1/e^2 intensity radius (m)
    double angularRadius = 4.65e-3;   // sun: rad
    double halfAngle = 3.14159265358979323846;  // point, spotlight: cone half-angle (rad)
    double exponent = 1.0;            // spotlight, led, extended: cos^m
    double waist = 1e-3;              // laser: 1/e^2 radius at the waist (m)
    double m2 = 1.0;                  // laser: beam quality factor
    double divergence = 0.0;          // laser: far-field half-angle (rad); 0: M^2 lambda / (pi w0)

    Status validate() const;
    // The emitted ray `index` (0..count-1) of `count`, from the run's seed: deterministic.
    Ray emit(std::uint64_t index, std::uint64_t count, std::uint64_t seed) const;
    // One sentence on the model's assumptions, shown with every result.
    std::string model() const;

    nlohmann::json toJson() const;
    static Result<OpticalSource> fromJson(const nlohmann::json& j);
};

}  // namespace resonant::optics
