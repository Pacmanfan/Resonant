#pragma once
// Colour from structure (REQ-CHAT-20261206-026, RES-WOPT-013, prompt §15 and Demo I;
// docs/optics/WAVE_OPTICS.md "Colour from structure"): the colour a viewer sees of a patch of
// grating lit by broadband light, computed from its wavelength-dependent response, never painted.
//
// The geometry: the patch lies in the x-y plane with its normal z towards the viewer. The light
// comes from (θ_L, φ_L): in front of the patch for a reflective one, behind it for a transmissive
// one; the viewer is at (θ_V, φ_V) in front. In direction cosines on the surface (the tangential
// wave vector over k₀), the incident light is a = −n₀ sin θ_L (cos φ_L, sin φ_L) and order m
// leaves at a + m (λ/Λ) K̂ (the grating equation in vector form, optics/GratingOptics), propagating
// while its length is below n₀. A source of angular radius ρ_s is a disc of directions; the
// grating carries it rigidly to each order, so the viewer looking along v sees, at each
// wavelength, the source's radiance times the order's efficiency wherever v lies inside an order's
// disc (as one sees the sun in a mirror). The viewer's eye or camera accepts a cone of half-angle
// ρ_v; both cones are projected onto the surface's direction cosines as discs of equal area
// (radius ρ √cos θ). The response at λ is
//     R(λ) = Σ_m F(λ) η_m(λ) · area(order disc ∩ viewer disc) / area(viewer disc)
// with η_m the scalar thin-element efficiency of the profile at its phase depth (reflection:
// 4π n₀ h cos θ_L / λ; transmission: 2π (n(λ) − n₀) h / λ, the material's dispersion included) and
// F the coating's unpolarized Fresnel reflectance at θ_L from its n + ik (reflection) or 1
// (transmission: the sheet's own Fresnel losses, about 8 %, are left out). R is the share of the
// source's radiance the viewer sees: a perfect mirror aligned with the source gives 1.
//
// The colour: XYZ = Σ_λ S(λ) R(λ) (x̄, ȳ, z̄)(λ) / Σ_λ S(λ) ȳ(λ) (optics/SpectralColour's CIE 1931
// functions; S the illuminant), so that the source seen directly has Y = 1; shown as linear sRGB
// white-balanced to the illuminant (von Kries scaling of XYZ to D65) and brought into gamut.
// A white diffuser under the same light has Y = Ω_s cos θ_L / π relative to the source (Ω_s = π ρ_s²):
// a grating's colours are images of the source, much brighter than paper under a small source.
//
// Pigment, for contrast: a diffuse (Lambertian) reflector of reflectance ρ(λ) looks the same from
// every angle: XYZ = Σ S ρ x̄ / Σ S ȳ times the diffuser's Y. Structural colour changes with the
// angles; pigment colour does not (structuralColourAngleShift measures it).
//
// Limits (stated with every result): scalar thin-element efficiencies (periods ≳ 2λ; below,
// rigorous electromagnetics is needed), unpolarized light, evanescent orders' scalar share lost,
// no multiple reflections, the source's and viewer's cones as discs.
#include "foundation/Result.h"
#include "optics/GratingOptics.h"
#include "optics/OpticalSpectrum.h"
#include "optics/SpectralColour.h"

#include <complex>
#include <functional>
#include <string>
#include <vector>

namespace resonant::optics {

struct ColourGrating {
    double period = 1.2e-6;     // Λ [m]
    double orientation = 0.0;   // the grating vector's angle from x on the surface [rad]
    GratingProfile profile = GratingProfile::SinusoidalPhase;
    double depth = 120e-9;      // the relief's depth [m]
    double dutyCycle = 0.5;     // binary profiles
    int levels = 4;             // multilevel profiles
    GratingMode mode = GratingMode::Reflection;
    std::string material = "aluminium";  // reflection: the coating; transmission: the relief's material (engine catalogue)
    double environmentIndex = 1.0;
    int maxOrder = 3;
};

struct ColourGeometry {
    double lightPolar = 0.5235987755982988, lightAzimuth = 3.141592653589793;  // where the light is [rad]
    double viewPolar = 0.0, viewAzimuth = 0.0;                                 // where the viewer is [rad]
    double sourceRadius = 0.0872664625997165;  // the source's angular radius [rad] (5°: a lamp behind a diffuser; the sun 0.267°)
    double viewRadius = 0.0174532925199433;    // the viewer's acceptance half-angle [rad] (1°)
};

struct ColourResponse {
    std::vector<double> wavelengths;  // the integration's wavelengths [m] (5 nm steps, 380–780 nm)
    std::vector<double> response;     // R(λ): the share of the source's radiance seen at each
    std::vector<double> illuminant;   // S(λ) on the same wavelengths, normalized to a sum of 1
    std::vector<int> orders;          // the orders that reach the viewer at some wavelength
    Xyz xyz{0.0, 0.0, 0.0};           // the source seen directly has Y = 1
    Rgb rgb{0.0, 0.0, 0.0};           // linear sRGB, white-balanced to the illuminant, in gamut (not scaled)
    double luminance = 0.0;           // Y
    double whiteLuminance = 0.0;      // a white diffuser's Y under the same light (Ω_s cos θ_L / π)
    double dominantWavelength = 0.0;  // the centroid of S·R [m] (0 when nothing is seen)
    double predictedWavelength = 0.0; // the first order's grating equation at the view's centre [m] (0: none in 380–780 nm)
    std::string statement;            // the model and its limits
};

// The response and colour of a grating patch; refused for a non-positive period, a light or a
// viewer at or beyond grazing (polar angle ≥ 89°), radii outside (0, 0.5 rad], or an unknown material.
Result<ColourResponse> structuralColour(const ColourGrating& grating, const ColourGeometry& geometry, const Spectrum& illuminant);

// A diffuse (Lambertian) pigment of reflectance ρ(λ) under the same light and geometry.
ColourResponse pigmentColour(const std::function<double(double)>& reflectance, const ColourGeometry& geometry,
                             const Spectrum& illuminant);

// White-balanced linear sRGB of a colour (XYZ scaled by D65 over the illuminant's white, per
// component), in gamut.
Rgb balancedRgb(const Xyz& xyz, const Xyz& white);
// The illuminant's own XYZ with Y = 1.
Xyz illuminantWhite(const Spectrum& illuminant);
// The CIE 1931 chromaticity hue angle of a colour about the illuminant's white point [rad], and the
// largest hue change over a set of colours (the angle dependence; 0 for a pigment) [rad].
double hueAngle(const Xyz& xyz, const Xyz& white);
double structuralColourAngleShift(const std::vector<Xyz>& colours, const Xyz& white);

// The unpolarized Fresnel reflectance of a material (n + ik) at incidence θ from a medium of index n₀.
double fresnelReflectance(std::complex<double> index, double incidence, double environmentIndex = 1.0);

}  // namespace resonant::optics
