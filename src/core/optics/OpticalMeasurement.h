// Optical measurements and their analysis (REQ-CHAT-20261206-028, RES-OFAB-010, prompt §16;
// docs/lumaforge/LABORATORY.md). Closes the gap between the calculated and the made optic: what a
// camera, a sensor or a spectrometer recorded is read with its provenance and analysed with the
// same definitions the predictions use, so the two can be compared.
//
// Inputs (no specific hardware: files and manual values; a future camera driver hands in a Raster)
//   images       PNG, JPEG, BMP, TGA, PNM, GIF (first frame) and HDR through stb_image: 8- and
//                16-bit values are taken as stored (sensor counts, as a fraction of the full
//                scale), not decoded from sRGB unless asked; the channel is the luminance (Rec. 709)
//                or one colour; pixels at the top code are counted as saturated
//   grids        CSV or TSV numbers, the first row the top of the picture, "# key: value" lines
//                before it (pixel pitch "# pitch: 5.5 um", unit, provenance)
//   spectra      CSV wavelength (nm unless the header says µm or m), value
// Every import keeps the bytes' SHA-256, the original name and the provenance (measured or
// synthetic; a synthetic measurement is never presented as a measured one).
//
// Conventions: rasters have y up (row 0 at the bottom), cell i spans [i, i + 1) and its centre is
// at i + 0.5; positions in cells use that frame, positions in metres multiply it by the pitch.
//
// Analysis
//   background   the median of a border band, a least-squares plane on that band, a dark frame,
//                or a percentile of all pixels, subtracted
//   normalization peak = 1, total = 1, range 0..1, or mean = 1
//   contrast     minimum, maximum, mean, standard deviation, the 1st and 99th percentiles, Michelson
//                (p99 - p1) / (p99 + p1), RMS contrast (σ / mean), dynamic range p99 / p1
//   registration phase correlation (Kuglin & Hines 1975) of the median-removed images (a Tukey
//                window, flat in the middle, a quarter tapered): the inverse transform of F_m conj(F_r) / (|F_m conj(F_r)| + ε) peaks at
//                the moving image's displacement (ε = 10⁻³ of the strongest product, so that
//                frequencies holding only rounding noise do not count fully); a Gaussian through
//                the peak and its neighbours for the sub-cell part (correct the background first:
//                a pedestal common to both images pulls towards no shift)
//   spatial frequencies  |F|² of the mean-removed, Hann-windowed image, zero frequency in the
//                middle; the strongest component beyond `minimumFrequency` cycles across the
//                picture gives the dominant period and the orientation of its wave vector
//   peaks        local maxima above a fraction of the maximum, separated by `separation` cells,
//                strongest first; each with the intensity-weighted centroid and the power within
//                `radius` cells above the median of the ring just outside
//   orders       peaks on a screen (or sensor) at `distance` from the element, assigned to the
//                predicted orders by their direction: a spot at (X, Y) from the axis travels along
//                (X, Y, L) / |(X, Y, L)|, the grating equation's direction sines; the zeroth order
//                fixes where the axis meets the screen: given; else, with predicted efficiencies,
//                the placement (each of the five strongest spots tried as each order) whose
//                detected shares overlap the predicted ones most, so a weak or undetected zeroth
//                order is placed too; else the strongest spot; the measured period along x is
//                m λ / (s_x(m) - s_x(0)), averaged over the orders (weighted by |m|)
//   beam         ISO 11146 second moments (negative values clipped) within an integration window
//                three widths wide, iterated; D4σ widths along x, y and the principal axes
//   focus        the D4σ width through a z-stack, w²(z) fitted by a parabola (the Gaussian-beam
//                hyperbola w0² (1 + ((z - z0) / zR)²)); at least three planes, else the smallest
//   reconstruction a measured picture against a predicted one on its grid: the predicted one
//                resampled over the same rectangle when the sizes differ, registered, then
//                compareImages (NCC, RMSE, PSNR, SSIM) and the error map measured' - predicted
//   spectra      the peak, the centroid and the FWHM; against a prediction on the overlap
//                (interpolated, scaled to the same total): correlation, RMSE and the peak shift
#pragma once
#include "foundation/Result.h"
#include "optics/ImageMetrics.h"
#include "optics/VectorRaster.h"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace resonant::optics {

struct MeasuredImage {
    Raster values;                   // y up; `unit`
    std::string unit = "relative";   // relative: a fraction of the camera's full scale
    double pixelPitch = 0.0;         // [m] in the measured plane; 0: not stated
    int bitDepth = 0;                // 8 or 16 (images); 0: numbers (a grid) or HDR
    std::string channel;             // luminance, red, green, blue (images), value (grids)
    std::string format, fileName, sha256;
    std::string provenance;          // measured | synthetic | "" (not stated)
    std::size_t saturated = 0;       // pixels at the top code
    nlohmann::json metadata = nlohmann::json::object();
    std::vector<std::string> notes;
    nlohmann::json toJson(bool withValues = false) const;
};

struct MeasurementImportOptions {
    std::string fileName;               // its extension decides the format
    std::string format;                 // "" (from the name), image, csv, tsv
    std::string channel = "luminance";  // luminance | red | green | blue
    bool decodeSrgb = false;            // false: the stored values (sensor counts); true: decode sRGB to linear light
    double pixelPitch = 0.0;            // [m]; 0: the grid's own "# pitch", else not stated
    std::string provenance;             // measured | synthetic; "" : the grid's own, else not stated
};

Result<MeasuredImage> importMeasurement(std::string_view bytes, const MeasurementImportOptions& options);
// A grid as CSV (the first row the top of the picture) with "# key: value" metadata lines:
// what importMeasurement reads back.
std::string measurementGridCsv(const Raster& values, const nlohmann::json& metadata = nlohmann::json::object());

struct MeasuredSpectrum {
    std::vector<double> wavelength;  // [m], increasing
    std::vector<double> value;
    std::string unit, fileName, sha256, provenance;
    std::vector<std::string> notes;
    nlohmann::json toJson(bool withValues = false) const;
};
Result<MeasuredSpectrum> importSpectrum(std::string_view csv, const std::string& fileName = {}, const std::string& provenance = {});

struct SpectrumSummary {
    double peakWavelength = 0.0, centroid = 0.0, fwhm = 0.0, peak = 0.0;  // [m], value
    nlohmann::json toJson() const;
};
Result<SpectrumSummary> summarizeSpectrum(const MeasuredSpectrum& spectrum);

struct SpectrumComparison {
    std::size_t points = 0;
    double correlation = 0.0, rmse = 0.0, peakShift = 0.0;  // rmse relative to the measured peak; shift [m] measured - predicted
    double overlapFrom = 0.0, overlapTo = 0.0;
    nlohmann::json toJson() const;
};
Result<SpectrumComparison> compareSpectra(const MeasuredSpectrum& measured, const MeasuredSpectrum& predicted);

struct BackgroundOptions {
    std::string method = "border";  // border | plane | dark | percentile | none
    int band = 0;                   // border band [cells]; 0: 5 % of the smaller side, at least 2
    double percentile = 5.0;
    const Raster* dark = nullptr;   // method dark
    bool clampNegative = false;
};
struct BackgroundCorrection {
    std::string method;
    double level = 0.0, slopeX = 0.0, slopeY = 0.0;  // the subtracted level (at the centre) and plane slopes per cell
    double noise = 0.0;                              // the standard deviation of the background samples
    std::size_t samples = 0;
    nlohmann::json toJson() const;
};
Result<Raster> correctBackground(const Raster& image, const BackgroundOptions& options, BackgroundCorrection* applied = nullptr);

// peak | total | range | mean; `factor` receives what the values were divided by (range: the span).
Result<Raster> normalizedImage(const Raster& image, const std::string& method, double* factor = nullptr);

struct ContrastStatistics {
    double minimum = 0.0, maximum = 0.0, mean = 0.0, standardDeviation = 0.0;
    double low = 0.0, high = 0.0;  // the 1st and 99th percentiles
    double michelson = 0.0, rms = 0.0, dynamicRange = 0.0;
    nlohmann::json toJson() const;
};
ContrastStatistics contrastStatistics(const Raster& image);

struct Registration {
    double dx = 0.0, dy = 0.0;  // [cells] where the moving image's content lies relative to the reference's
    double peak = 0.0;          // the phase correlation's peak relative to a pure translation's (1)
    nlohmann::json toJson() const;
};
Result<Registration> registerImages(const Raster& reference, const Raster& moving);
// The image moved by (dx, dy) cells (bilinear; 0 where nothing was): translated(moving, -dx, -dy)
// lies on the reference.
Raster translated(const Raster& image, double dx, double dy);

struct SpatialFrequencyAnalysis {
    Raster power;                // |F|², zero frequency at (nx / 2, ny / 2)
    double fx = 0.0, fy = 0.0;   // the dominant component [cycles per cell], fx >= 0
    double period = 0.0;         // [cells] 1 / |f|; 0: none found
    double orientation = 0.0;    // [rad] of the wave vector (across the fringes)
    double share = 0.0;          // its power (both lobes, ±1 bin) of the non-zero-frequency power
    nlohmann::json toJson() const;
};
Result<SpatialFrequencyAnalysis> spatialFrequencies(const Raster& image, double minimumFrequency = 2.0);

struct ImagePeak {
    double x = 0.0, y = 0.0;  // [cells] the centroid
    double value = 0.0;       // the brightest cell
    double power = 0.0;       // within the radius, above the local background
    nlohmann::json toJson() const;
};
struct PeakOptions {
    double threshold = 0.05;      // of the image's maximum
    int separation = 5;           // [cells]
    int radius = 0;               // [cells]; 0: max(1, separation / 2)
    std::size_t maximum = 64;
};
std::vector<ImagePeak> findPeaks(const Raster& image, const PeakOptions& options = {});

struct PredictedOrder {
    int mx = 0, my = 0;
    double sx = 0.0, sy = 0.0;  // direction sines in the exit medium
    double efficiency = -1.0;   // the predicted fraction of the incident power (< 0: none)
};
struct ScreenGeometry {
    double distance = 0.0;      // [m] element to screen (or sensor), the screen normal to the axis
    double pixelPitch = 0.0;    // [m] in the screen plane
    double wavelength = 0.0;    // [m] in vacuum
    double periodX = 0.0, periodY = 0.0;  // [m]; the orders when `predicted` is empty (normal incidence, air)
    double zeroX = std::numeric_limits<double>::quiet_NaN();  // [cells] the zeroth order; NaN: found (see above)
    double zeroY = std::numeric_limits<double>::quiet_NaN();
    std::vector<PredictedOrder> predicted;
    int maximumOrder = 3;
};
struct MeasuredOrder {
    int mx = 0, my = 0;
    double x = 0.0, y = 0.0;                    // [cells] the spot
    double sx = 0.0, sy = 0.0;                  // its measured direction sines
    double predictedX = 0.0, predictedY = 0.0;  // [cells] where the predicted order meets the screen
    double positionError = 0.0;                 // [cells]
    double power = 0.0, share = 0.0;            // above the background; share of the assigned orders' power
    double predictedShare = -1.0;               // the predicted efficiency over the same orders' (< 0: none)
    nlohmann::json toJson() const;
};
struct OrderAnalysis {
    std::vector<MeasuredOrder> orders;
    std::vector<ImagePeak> unassigned;
    double axisX = 0.0, axisY = 0.0;    // [cells] where the axis meets the screen
    double periodX = 0.0, periodY = 0.0, periodXSpread = 0.0, periodYSpread = 0.0;  // measured [m]; 0: none
    bool zeroGiven = false;
    std::vector<std::string> statements;
    nlohmann::json toJson() const;
};
Result<OrderAnalysis> analyzeOrders(const Raster& image, const ScreenGeometry& geometry, const PeakOptions& peaks = {});

struct BeamProfile {
    double centroidX = 0.0, centroidY = 0.0;           // [m] from the lower left corner (cells when no pitch)
    double d4SigmaX = 0.0, d4SigmaY = 0.0;             // along the image axes
    double d4SigmaMajor = 0.0, d4SigmaMinor = 0.0;     // along the principal axes
    double angle = 0.0;                                // [rad] of the major axis from x
    double ellipticity = 1.0;                          // minor / major
    double peak = 0.0, total = 0.0;
    double pitch = 0.0;                                // [m]; 0: cells
    int iterations = 0;
    nlohmann::json toJson() const;
};
Result<BeamProfile> beamProfile(const Raster& image, double pitch = 0.0);

struct FocusScan {
    std::vector<double> z, width, peak;  // [m], D4σ (the mean of x and y) [m or cells], the peak value
    double focus = 0.0, waist = 0.0, rayleighRange = 0.0;
    double fitResidual = 0.0;            // the RMS of w - fit, relative to the waist
    std::string method;                  // "parabola fit of w²" | "the smallest frame"
    nlohmann::json toJson() const;
};
Result<FocusScan> focusFromStack(const std::vector<Raster>& frames, const std::vector<double>& z, double pitch,
                                 const BackgroundOptions& background = {});

struct ReconstructionComparison {
    Registration registration;
    bool resampled = false;
    ImageComparison metrics;
    Raster predicted;  // on the measured grid, aligned
    Raster error;      // measured (scaled to the prediction's total) - predicted
    nlohmann::json toJson(bool withValues = false) const;
};
struct ReconstructionOptions {
    bool registerShift = true;
    std::vector<unsigned char> mask;  // on the measured grid; empty: none
};
Result<ReconstructionComparison> compareReconstruction(const Raster& measured, const Raster& predicted,
                                                       const ReconstructionOptions& options = {});

nlohmann::json rasterJson(const Raster& r);
Result<Raster> rasterFromJson(const nlohmann::json& j);

}  // namespace resonant::optics
