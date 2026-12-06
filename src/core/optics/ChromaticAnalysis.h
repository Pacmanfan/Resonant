// The chromatic behaviour of a designed element (REQ-CHAT-20261206-004, RES-COPT-022,
// demonstration E).
//
// The same element is traced at each of several wavelengths. The element's medium gives its
// index n(lambda) from the catalogue's dispersion formula, so each wavelength refracts by its own
// Snell's law. Each channel is traced twice:
// - under the design's own source, for the picture and its comparison with the target;
// - under a perfectly collimated beam, for the image's geometric size.
// The size against the reference channel's is the chromatic scale. It is checked against a
// prediction that uses no tracer: Snell's law applied at the surface, from a fine grid over the
// aperture, each ray carried straight to the screen with its Fresnel transmission. Lateral colour
// is the spread of the channels' sizes; the centroid spread is how far the channels' pictures
// move apart. Both are measured on a detector three times the screen's size, so no light is
// clipped from the measure.
//
// Multispectral simulation: the element is also traced under a broad spectrum (by default the
// sun's, a 5778 K blackbody from 380 to 780 nm), each ray at its own wavelength, the screen
// splitting the power into bands; the bands make the colour picture a person would see
// (`SpectralColour`), white balanced to the source.
//
// A study (`ChromaticStudySpec`, demonstration E) runs the design and the analysis for a base
// design and for variants of it, each a JSON merge patch on the design (another medium, another
// screen size or position), and reports lateral colour against each medium's Abbe number.
//
// Geometric optics of incoherent light: no diffraction, interference or coherent colour mixing.
#pragma once
#include "foundation/Result.h"
#include "optics/CausticDesign.h"
#include "optics/SpectralColour.h"

#include <Eigen/Core>
#include <nlohmann/json.hpp>

#include <vector>

namespace resonant::optics {

struct ChromaticSettings {
    std::vector<double> wavelengths{630e-9, 532e-9, 450e-9};  // m: red, green and blue lines
    int reference = -1;  // the channel the others are measured against (-1: nearest the design wavelength)
    TraceSettings trace; // each channel's traces
    // The broad spectrum of the white-light trace and the number of bands the screen splits it into
    // (0: no white-light trace).
    nlohmann::json whiteSpectrum = {{"kind", "blackbody"}, {"temperature", 5778.0}, {"minWavelength", 380e-9}, {"maxWavelength", 780e-9}};
    int bands = 16;
    nlohmann::json toJson() const;
    static Result<ChromaticSettings> fromJson(const nlohmann::json& j);
};

struct ChromaticChannel {
    double wavelength = 0;
    double index = 0;                 // the element's refractive index (0: a mirror)
    Raster raster;                    // power per target cell under the design's source
    ImageComparison toTarget;
    double efficiency = 0;
    Eigen::Vector2d centroid{0, 0};   // m, the target's local frame: the collimated image's
    double radius = 0;                // m: its rms radius about the centroid
    double scale = 1;                 // radius / the reference channel's
    Eigen::Vector2d predictedCentroid{0, 0};
    double predictedRadius = 0, predictedScale = 1;  // the same by Snell's law alone
};

struct ChromaticResult {
    std::vector<ChromaticChannel> channels;
    int reference = 0;
    double lateralColour = 0;           // m: largest - smallest rms radius (traced)
    double predictedLateralColour = 0;  // m: the same predicted
    double centroidSpread = 0;          // m: the largest distance between two channels' centroids
    double predictedCentroidSpread = 0; // m: the same predicted
    double blur = 0;                    // m: the source's own blur on the target (0: a point or collimated source)
    double abbe = 0;                    // the medium's Abbe number (n_d - 1) / (n_F - n_C) (0: a mirror)
    ColorImage combined;                // the channels together (equal powers), as seen
    Raster whiteRaster;                 // power per target cell under the broad spectrum
    ColorImage whiteLight;              // the same in colour (empty without a white-light trace)
    double whiteEfficiency = 0;
    ImageComparison whiteToTarget;
    nlohmann::json report;
};

// The design's chosen element, its source and target. `control.progress` receives the fraction done.
Result<ChromaticResult> analyseChromatic(const DesignResult& design, const ChromaticSettings& settings,
                                         const TraceControl& control = {});

// channel-<nm>.png (each channel's picture on the target's scale), combined.png (the channels
// together, in colour), white-light.png, target.png and report.json in `folder`.
Status writeChromaticOutputs(const ChromaticResult& result, const DesignResult& design, const std::string& folder);

// A chromatic study: a caustic design file with a "chromatic" block:
//   "chromatic": {"wavelengths": [...], "reference": k, "whiteSpectrum": {...}, "bands": 16,
//                 "variants": [{"id", "name", "patch": {a JSON merge patch on the design}}]}
struct ChromaticVariant {
    std::string id, name;
    nlohmann::json patch;
};

struct ChromaticStudySpec {
    nlohmann::json design;  // the design file without its "chromatic" block
    std::string baseDirectory;
    ChromaticSettings settings;
    std::vector<ChromaticVariant> variants;
    static Result<ChromaticStudySpec> fromJson(const nlohmann::json& j, const std::string& baseDirectory = {});
};

struct ChromaticStudyCase {
    std::string id, name;  // "base" for the design itself
    DesignResult design;
    ChromaticResult chromatic;
};

struct ChromaticStudy {
    std::vector<ChromaticStudyCase> cases;  // the base first, then the variants in order
    nlohmann::json report;                  // "resonant.chromatic-study" version 1
};

// `fidelity` (when not empty) overrides the design's and the traces' fidelity.
Result<ChromaticStudy> runChromaticStudy(const ChromaticStudySpec& spec, const std::string& fidelity = {},
                                         const TraceControl& control = {});

// The base case's outputs (writeChromaticOutputs), each variant's in variant-<id>/, and study.json.
Status writeChromaticStudy(const ChromaticStudy& study, const std::string& folder);

}  // namespace resonant::optics
