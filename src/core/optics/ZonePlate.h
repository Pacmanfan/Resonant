#pragma once
// Fresnel zone plates (REQ-CHAT-20261206-022, RES-WOPT-008; docs/optics/WAVE_OPTICS.md "Zone
// plates"): flat lenses made of concentric zones.
//
// The zones are bounded where the path from the plate to the focus grows by half a wavelength:
//   r_n² = n λ f + (n λ / 2)²        (λ the wavelength in the medium after the plate)
// so that the plate's ideal phase is the exact lens phase φ(r) = −(2π/λ)(√(r² + f²) − f), wrapped
// to [0, 2π) and quantized:
//   binary amplitude   alternate zones opaque; foci at f/m for odd m, efficiency 1/(mπ)² of the
//                      incident power (10.1 % in the first), 25 % undiffracted;
//   binary phase       alternate zones delayed by π; 4/(mπ)² (40.5 %) in the first order;
//   multilevel         N phase levels; sinc²(1/N) in the first order (81.1 % at 4, 95.0 % at 8);
//   kinoform           the continuous wrapped phase; all power in the first order (ideal).
// These are the scalar thin-element values (Goodman §5.2, Attwood ch. 9; O'Shea et al. ch. 2).
// A finite plate's axial maximum lies slightly before f (the focal shift of a small Fresnel
// number, Li & Wolf, Opt. Commun. 39, 211 (1981)); it is below 1 % for 20 zones or more.
#include "optics/WaveField.h"

#include <string>
#include <vector>

namespace resonant::optics {

enum class ZonePlateType { BinaryAmplitude, BinaryPhase, Multilevel, Kinoform };

std::string zonePlateTypeId(ZonePlateType type);  // "binary-amplitude", "binary-phase", "multilevel", "kinoform"
Result<ZonePlateType> zonePlateTypeFromId(const std::string& id);

struct ZonePlateDesign {
    double wavelength = 633e-9;  // the design wavelength λ₀ [m]
    double focalLength = 0.1;    // f of the first order [m]
    double aperture = 0.0;       // diameter [m]; 0 takes it from zoneCount
    int zoneCount = 0;           // the number of zones; 0 takes it from the aperture
    ZonePlateType type = ZonePlateType::BinaryPhase;
    int levels = 4;              // multilevel
    double index = 1.0;          // the medium after the plate (the focus lies in it)
};

// The radius of zone boundary n.
double zoneRadius(int n, double wavelengthInMedium, double focalLength);
// Every boundary r_1..r_N, N the design's zone count (or as many as fit in its aperture).
std::vector<double> zoneRadii(const ZonePlateDesign& design);
int zoneCount(const ZonePlateDesign& design);
double apertureDiameter(const ZonePlateDesign& design);
// The narrowest zone, r_N − r_{N−1}: the finest feature to fabricate and to sample.
double outermostZoneWidth(const ZonePlateDesign& design);

struct ZonePlateFocus {
    int order = 1;
    double focalLength = 0.0;  // f/m [m]; negative for a virtual focus
    double efficiency = 0.0;   // the fraction of the incident power, scalar theory
};
// The foci of orders −maxOrder..maxOrder with their efficiencies (orders without power omitted).
std::vector<ZonePlateFocus> zonePlateFoci(const ZonePlateDesign& design, int maxOrder);

// The plate's complex transmission at radius r (1 outside the aperture is not assumed: outside
// it the plate is opaque).
std::complex<double> zonePlateTransmission(const ZonePlateDesign& design, double r);

// The field just after the plate, lit by a plane wave of unit irradiance at normal incidence,
// on an n × n grid of pitch dx centred on the axis. Each sample averages the transmission over
// its area (4 × 4 points), so the zone edges are not a staircase. Refuses a grid that does not
// hold the aperture or samples the outermost zone with fewer than two samples.
Result<WaveField> zonePlateField(const ZonePlateDesign& design, std::size_t n, double dx);

}  // namespace resonant::optics
