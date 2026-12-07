#include "DemoStudio.h"
#include "ColourDesign.h"
#include "ConditionDesign.h"
#include "DiffractiveDesign.h"
#include "HologramPictures.h"

#include "compute/ThreadPool.h"
#include "dsp/FourierTransform.h"
#include "fabrication/ProcessFeasibility.h"
#include "optics/GratingOptics.h"
#include "optics/Hologram.h"
#include "optics/ImageFile.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticalSpectrum.h"
#include "optics/SpectralColour.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"
#include "optics/ZonePlate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace optics = resonant::optics;
namespace dsp = resonant::dsp;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;

// ---------------------------------------------------------------------------------------------
// Parameters: the demo's defaults with the caller's overrides, checked.

Result<json> effectiveParameters(const DemoInfo& demo, const json& overrides) {
    json values = json::object();
    for (auto it = demo.parameters.begin(); it != demo.parameters.end(); ++it) values[it.key()] = it.value().at("value");
    if (overrides.is_null()) return values;
    if (!overrides.is_object()) return Result<json>::failure("the parameters must be an object");
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        const auto spec = demo.parameters.find(it.key());
        if (spec == demo.parameters.end()) return Result<json>::failure("demo " + demo.id + " has no parameter '" + it.key() + "'");
        const json& s = *spec;
        if (s.contains("choices")) {
            if (!it->is_string()) return Result<json>::failure("parameter '" + it.key() + "' takes one of its choices");
            bool known = false;
            for (const json& c : s["choices"]) known = known || c.get<std::string>() == it->get<std::string>();
            if (!known) return Result<json>::failure("parameter '" + it.key() + "' cannot be '" + it->get<std::string>() + "'");
        } else if (s.at("value").is_boolean()) {
            if (!it->is_boolean()) return Result<json>::failure("parameter '" + it.key() + "' is true or false");
        } else if (s.at("value").is_string()) {
            // Text (a message) or a file (a path; empty: none).
            if (!it->is_string()) return Result<json>::failure("parameter '" + it.key() + "' is text");
            const std::size_t longest = s.value("maxLength", std::size_t(256));
            if (it->get<std::string>().size() > longest)
                return Result<json>::failure("parameter '" + it.key() + "' takes at most " + std::to_string(longest) + " characters");
        } else {
            if (!it->is_number()) return Result<json>::failure("parameter '" + it.key() + "' must be a number");
            const double v = it->get<double>();
            if ((s.contains("min") && v < s["min"].get<double>()) || (s.contains("max") && v > s["max"].get<double>())) {
                std::ostringstream text;
                text << "parameter '" << it.key() << "' must lie in [" << s.value("min", -HUGE_VAL) << ", "
                     << s.value("max", HUGE_VAL) << "] " << s.value("unit", std::string());
                return Result<json>::failure(text.str());
            }
        }
        values[it.key()] = *it;
    }
    return values;
}

json statementJson(const optics::WaveModelStatement& m) {
    return {{"model", m.model}, {"method", m.method}, {"approximations", m.approximations}, {"validity", m.validity}};
}


void measure(DemoRun& run, std::string id, std::string name, double value, std::string unit,
             const json& reference = nullptr) {
    json m = {{"id", std::move(id)}, {"name", std::move(name)}, {"value", value}, {"unit", std::move(unit)}};
    if (!reference.is_null()) m["reference"] = reference;
    run.measurements.push_back(m);
}

}  // namespace

void finishView(DemoView& v) {
    if (v.values.empty()) return;
    const auto [lo, hi] = std::minmax_element(v.values.begin(), v.values.end());
    v.minimum = *lo;
    v.maximum = *hi;
}

// The irradiance of a field (or a centred crop of it) as a view, relative to its peak.
DemoView intensityView(std::string id, std::string title, const optics::WaveField& f, const std::string& method,
                       std::size_t crop, double unitScale, const std::string& unitName) {
    const std::size_t wx = crop && crop < f.nx ? crop : f.nx, wy = crop && crop < f.ny ? crop : f.ny;
    const std::size_t ox = f.nx / 2 - wx / 2, oy = f.ny / 2 - wy / 2;
    // At most 512 cells a side: larger windows are shown as averages of square blocks.
    const std::size_t step = (std::max(wx, wy) + 511) / 512;
    const std::size_t cx = wx / step, cy = wy / step;
    DemoView v;
    v.id = std::move(id);
    v.title = std::move(title);
    v.kind = "intensity";
    v.method = method;
    v.quantity = "irradiance";
    v.unit = "relative";
    v.normalization = "relative to the peak of the whole plane";
    v.nx = cx;
    v.ny = cy;
    v.dx = f.dx * unitScale * static_cast<double>(step);
    v.dy = f.dy * unitScale * static_cast<double>(step);
    v.x0 = (f.x(ox) + 0.5 * f.dx * static_cast<double>(step - 1)) * unitScale;
    v.y0 = (f.y(oy) + 0.5 * f.dy * static_cast<double>(step - 1)) * unitScale;
    v.xLabel = "x [" + unitName + "]";
    v.yLabel = "y [" + unitName + "]";
    if (step > 1) v.normalization += " (averaged over blocks of " + std::to_string(step) + " × " + std::to_string(step) + " samples)";
    const double peak = std::max(f.peakIrradiance(), 1e-300);
    v.values.assign(cx * cy, 0.0);
    for (std::size_t j = 0; j < cy * step; ++j)
        for (std::size_t i = 0; i < cx * step; ++i)
            v.values[(j / step) * cx + i / step] += std::norm(f.at(i + ox, j + oy)) / peak / static_cast<double>(step * step);
    finishView(v);
    return v;
}

DemoView phaseView(std::string id, std::string title, const optics::WaveField& f, std::size_t crop) {
    const std::size_t cx = crop && crop < f.nx ? crop : f.nx, cy = crop && crop < f.ny ? crop : f.ny;
    const std::size_t ox = f.nx / 2 - cx / 2, oy = f.ny / 2 - cy / 2;
    DemoView v;
    v.id = std::move(id);
    v.title = std::move(title);
    v.kind = "phase";
    v.method = "the structure's transmission (thin element)";
    v.quantity = "phase";
    v.unit = "rad";
    char text[120];
    std::snprintf(text, sizeof text, "−π..π at %.0f nm", f.wavelength * 1e9);
    v.normalization = text;
    v.nx = cx;
    v.ny = cy;
    v.x0 = f.x(ox) * 1e3;
    v.dx = f.dx * 1e3;
    v.y0 = f.y(oy) * 1e3;
    v.dy = f.dy * 1e3;
    v.xLabel = "x [mm]";
    v.yLabel = "y [mm]";
    v.values.resize(cx * cy);
    for (std::size_t j = 0; j < cy; ++j)
        for (std::size_t i = 0; i < cx; ++i) {
            const auto a = f.at(i + ox, j + oy);
            v.values[j * cx + i] = std::abs(a) > 0.0 ? std::arg(a) : 0.0;
        }
    finishView(v);
    v.minimum = -kPi;
    v.maximum = kPi;
    return v;
}

namespace {

// The peak near an expected position in a 1D profile: the largest sample within ±reach of the
// expected index, refined by a parabola through its neighbours (in samples).
double refinedPeak(const std::vector<double>& profile, double expected, int reach) {
    const long n = static_cast<long>(profile.size());
    const long centre = std::lround(expected);
    long best = std::clamp(centre, 0L, n - 1);
    for (long k = std::max(0L, centre - reach); k <= std::min(n - 1, centre + reach); ++k)
        if (profile[static_cast<std::size_t>(k)] > profile[static_cast<std::size_t>(best)]) best = k;
    if (best <= 0 || best >= n - 1) return static_cast<double>(best);
    const double a = profile[static_cast<std::size_t>(best - 1)], b = profile[static_cast<std::size_t>(best)],
                 c = profile[static_cast<std::size_t>(best + 1)];
    const double d = a - 2.0 * b + c;
    return static_cast<double>(best) + (d < 0.0 ? 0.5 * (a - c) / d : 0.0);
}

double sumNear(const std::vector<double>& profile, double index, int reach) {
    double s = 0.0;
    const long n = static_cast<long>(profile.size()), c = std::lround(index);
    for (long k = std::max(0L, c - reach); k <= std::min(n - 1, c + reach); ++k) s += profile[static_cast<std::size_t>(k)];
    return s;
}

// The irradiance along the row j of a field that is periodic over its window (the angular
// spectrum's padded output), interpolated `factor` times more finely by zero-padding the row's
// spectrum: exact for the band-limited field the method computes. Sample k lies at
// x(0) + k dx / factor.
std::vector<double> interpolatedRow(const optics::WaveField& f, std::size_t j, std::size_t factor) {
    const std::size_t n = f.nx, m = n * factor;
    std::vector<dsp::Complex> row(n), fine(m, dsp::Complex(0.0, 0.0));
    for (std::size_t i = 0; i < n; ++i) row[i] = f.at(i, j);
    dsp::FftPlan(n).forward(row);
    for (std::size_t k = 0; k < n / 2; ++k) fine[k] = row[k];
    for (std::size_t k = n / 2; k < n; ++k) fine[m - n + k] = row[k];
    dsp::FftPlan(m).inverse(fine);
    std::vector<double> irradiance(m);
    for (std::size_t k = 0; k < m; ++k) irradiance[k] = std::norm(fine[k] * static_cast<double>(factor));
    return irradiance;
}

double displayEncode(double linear) {
    linear = std::clamp(linear, 0.0, 1.0);
    return linear <= 0.0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
}

// The power fraction of a spectrum in bins of `width` around each centre: the spectrum's own
// inverse distribution sampled finely and counted.
std::vector<double> spectralWeights(const optics::Spectrum& spectrum, const std::vector<double>& centres, double width) {
    std::vector<double> w(centres.size(), 0.0);
    const int samples = 20000;
    for (int k = 0; k < samples; ++k) {
        const double lambda = spectrum.sample((k + 0.5) / samples);
        for (std::size_t b = 0; b < centres.size(); ++b)
            if (std::abs(lambda - centres[b]) <= width / 2.0) {
                w[b] += 1.0 / samples;
                break;
            }
    }
    return w;
}

Result<optics::Spectrum> spectrumFor(const std::string& id) {
    if (id == "sunlight") return optics::Spectrum::blackbody(5778.0, 380e-9, 780e-9);
    if (id == "white-led") return optics::Spectrum::whiteLed();
    if (id == "halogen-lamp") return optics::Spectrum::blackbody(3000.0, 380e-9, 780e-9);
    return Result<optics::Spectrum>::failure("unknown light '" + id + "'");
}

std::complex<double> materialIndex(const std::string& id, double wavelength) {
    const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(id);
    return m ? m->model.index(wavelength) : std::complex<double>(1.5, 0.0);
}

// Normal-incidence reflectance of a metal from its complex index: |(ñ − 1)/(ñ + 1)|².
double reflectance(const std::string& metal, double wavelength) {
    const std::complex<double> n = materialIndex(metal, wavelength);
    return std::norm((n - 1.0) / (n + 1.0));
}

std::string feasibilityNote(const std::string& resolution) {
    return "Design resolution: " + resolution +
           ". It is not assessed against a process here.";
}

// The demonstration's relief assessed against every process profile of the library (the generic
// family templates): each classification with the as-made relief simulated by the designer's
// model (DiffractiveDesign.h, RES-OFAB-004), on its preview grid.
void assessDemo(DemoRun& run, const DiffractiveDesign& design, const std::string& resolution,
                resonant::compute::ThreadPool* pool) {
    namespace fab = resonant::fabrication;
    const std::vector<fab::ProcessProfile>& library = fab::genericProcessProfiles();
    std::map<std::string, std::vector<std::string>> by;
    run.fabrication = json::array();
    auto all = assessFabrications(design, library, library, true, pool);
    if (!all) {
        run.feasibility = feasibilityNote(resolution) + " Why: " + all.message() + ".";
        return;
    }
    for (std::size_t k = 0; k < library.size(); ++k) {
        const fab::ProcessProfile& process = library[k];
        const FabricationAssessment& a = all.value()[k];
        const fab::ProcessAssessment& pa = a.assessment;
        run.fabrication.push_back({{"process", process.id},
                                   {"name", process.name},
                                   {"classification", pa.classification},
                                   {"summary", pa.summary},
                                   {"ideal", a.ideal},
                                   {"asMade", a.made},
                                   {"figure", a.figureName},
                                   {"reasons", pa.reasons}});
        by[pa.classification].push_back(process.family);
    }
    auto list = [](const std::vector<std::string>& names) {
        std::string out;
        for (std::size_t i = 0; i < names.size(); ++i) out += (i ? (i + 1 == names.size() ? " and " : ", ") : "") + names[i];
        return out;
    };
    std::string text = "Design resolution: " + resolution + ". Against the generic process templates (nominal values, nothing "
                       "demonstrated), each relief simulated as the process would make it:";
    const std::vector<std::pair<std::string, std::string>> order = {{"feasible", "feasible by"},
                                                                    {"feasible-reduced", "feasible with reduced performance by"},
                                                                    {"experimental", "experimental by"},
                                                                    {"insufficient-data", "insufficient data for"},
                                                                    {"not-supported", "not supported by"}};
    bool first = true;
    for (const auto& [id, words] : order)
        if (by.count(id)) {
            text += (first ? " " : "; ") + words + " " + list(by[id]);
            first = false;
        }
    text += ". These are the generic family templates (nominal); a machine's own profile and calibration are judged in "
            "Fabrication Engineering. Nothing has been made.";
    run.feasibility = text;
}

}  // namespace

// =============================================================================================
// A — Rainbow Signature: white light on a reflective grating.

namespace {

Result<DemoRun> rainbowSignature(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DemoRun run;
    const double period = p.at("period").get<double>() * 1e-6;
    const double depth = p.at("depth").get<double>() * 1e-9;
    const double incidence = p.at("incidence").get<double>() * kPi / 180.0;
    const std::string metal = p.at("material").get<std::string>();
    auto profile = optics::gratingProfileFromId(p.at("profile").get<std::string>());
    if (!profile) return Result<DemoRun>::failure(profile.message());
    auto spectrum = spectrumFor(p.at("light").get<std::string>());
    if (!spectrum) return Result<DemoRun>::failure(spectrum.message());
    if (!optics::findReferenceOpticalMaterial(metal)) return Result<DemoRun>::failure("unknown material '" + metal + "'");

    optics::LinearGrating grating;
    grating.period = period;
    grating.profile = profile.value();
    grating.depth = depth;
    grating.dutyCycle = 0.5;
    grating.mode = optics::GratingMode::Reflection;

    // 31 wavelengths, 400..700 nm, each with its share of the light's power.
    std::vector<double> wavelengths;
    for (int k = 0; k <= 30; ++k) wavelengths.push_back((400.0 + 10.0 * k) * 1e-9);
    const std::vector<double> weights = spectralWeights(spectrum.value(), wavelengths, 10e-9);

    const std::size_t n = 8192;
    const double dx = period / 32.0;
    const double envelope = static_cast<double>(n) * dx / 5.0;
    const int bins = 400;  // the map's directions: sin θ from −1 to 1
    std::vector<double> map(static_cast<std::size_t>(bins) * wavelengths.size(), 0.0);
    std::vector<std::array<double, 3>> xyz(bins, {0.0, 0.0, 0.0});
    double worstDirection = 0.0, worstEfficiency = 0.0, cell = 0.0;
    int ordersChecked = 0;
    json orderTable = json::array();
    optics::WaveModelStatement statement;
    for (std::size_t w = 0; w < wavelengths.size(); ++w) {
        const double lambda = wavelengths[w];
        const double R = reflectance(metal, lambda);
        auto made = optics::WaveField::zeros(n, 1, dx, dx, lambda);
        if (!made) return Result<DemoRun>::failure(made.message());
        optics::WaveField f = made.take();
        const double k = f.wavenumber();
        for (std::size_t i = 0; i < n; ++i) {
            const double x = f.x(i);
            const double frac = x / period - std::floor(x / period);
            double h = 0.0;
            switch (grating.profile) {
            case optics::GratingProfile::SinusoidalPhase: h = depth / 2.0 * std::sin(kTwoPi * frac); break;
            case optics::GratingProfile::BinaryPhase: h = frac < grating.dutyCycle ? depth : 0.0; break;
            case optics::GratingProfile::Blazed: h = depth * frac; break;
            default: h = 0.0; break;
            }
            const double phase = optics::reliefPhase(h, lambda, optics::GratingMode::Reflection, 1.0, 1.0, incidence);
            f.u[i] = std::polar(std::sqrt(R) * std::exp(-x * x / (envelope * envelope)), k * std::sin(incidence) * x + phase);
        }
        // Scale so that the field's power is the wavelength's share of the light times R.
        const double scale = std::sqrt(weights[w] * R / std::max(f.power(), 1e-300));
        for (auto& a : f.u) a *= scale;
        auto spectrumResult = optics::directionSpectrum(f, 1, pool);
        if (!spectrumResult) return Result<DemoRun>::failure(spectrumResult.message());
        const optics::DirectionSpectrum& ds = spectrumResult.value();
        statement = ds.model;
        cell = ds.dAlpha;
        // Order directions and powers against the grating equation and the scalar efficiencies.
        optics::GratingConditions c;
        c.wavelength = lambda;
        c.incidence = incidence;
        const auto theory = optics::gratingOrders(grating, c, 3);
        for (const optics::GratingOrder& o : theory) {
            if (!o.propagating || std::abs(o.sine) > 0.97) continue;
            const double expectedIndex = o.sine / ds.dAlpha + static_cast<double>(ds.nx / 2);
            const double found = refinedPeak(ds.power, expectedIndex, 4);
            const double measuredSine = (found - static_cast<double>(ds.nx / 2)) * ds.dAlpha;
            const double measuredEfficiency = sumNear(ds.power, found, 6) / std::max(weights[w] * R, 1e-300);
            if (weights[w] > 0.0 && o.efficiency > 1e-4) {
                worstDirection = std::max(worstDirection, std::abs(measuredSine - o.sine) / ds.dAlpha);
                worstEfficiency = std::max(worstEfficiency, std::abs(measuredEfficiency - o.efficiency));
                ++ordersChecked;
            }
            const double nm = lambda * 1e9;
            if ((std::abs(nm - 450.0) < 1e-6 || std::abs(nm - 550.0) < 1e-6 || std::abs(nm - 650.0) < 1e-6) && o.m != 0)
                orderTable.push_back({{"wavelength", nm}, {"order", o.m}, {"angle", std::asin(measuredSine) * 180.0 / kPi},
                                      {"equationAngle", o.angle * 180.0 / kPi}, {"efficiency", measuredEfficiency},
                                      {"scalarEfficiency", o.efficiency}});
        }
        // The map row and the colour per direction.
        const optics::Xyz cmf = optics::colourMatching(lambda);
        for (std::size_t i = 0; i < ds.nx; ++i) {
            const double a = ds.alpha(i);
            if (std::abs(a) >= 1.0) continue;
            const int b = std::clamp(static_cast<int>((a + 1.0) / 2.0 * bins), 0, bins - 1);
            map[w * bins + static_cast<std::size_t>(b)] += ds.power[i];
            for (int q = 0; q < 3; ++q) xyz[static_cast<std::size_t>(b)][static_cast<std::size_t>(q)] += ds.power[i] * cmf[static_cast<std::size_t>(q)];
        }
    }

    run.values["orderDirectionError"] = worstDirection;
    run.values["orderEfficiencyError"] = worstEfficiency;
    run.values["ordersChecked"] = ordersChecked;
    measure(run, "orders-checked", "Orders checked over the 31 wavelengths", ordersChecked, "");
    measure(run, "angular-resolution", "Angular resolution of the simulation (sin θ per cell)", cell, "");
    measure(run, "reflectance-550", "Reflectance of the metal at 550 nm (normal incidence)", reflectance(metal, 550e-9), "");
    run.measurements.push_back({{"id", "orders"}, {"name", "Order angles at 450, 550 and 650 nm"}, {"table", orderTable}});

    // The rainbow map: direction against wavelength.
    DemoView mapView;
    mapView.id = "orders";
    mapView.title = "Where each colour goes";
    mapView.kind = "map";
    mapView.method = statement.method;
    mapView.quantity = "reflected power";
    mapView.unit = "relative";
    mapView.normalization = "share of the light's power, relative to the strongest diffracted cell";
    mapView.nx = static_cast<std::size_t>(bins);
    mapView.ny = wavelengths.size();
    mapView.x0 = -1.0 + 1.0 / bins;
    mapView.dx = 2.0 / bins;
    mapView.y0 = 400.0;
    mapView.dy = 10.0;
    mapView.xLabel = "direction sin θ (0: the surface normal)";
    mapView.yLabel = "wavelength [nm]";
    // The specular reflection (order 0) goes the same way for every colour; it is shown but the
    // scale is set by the diffracted orders.
    const int specular = std::clamp(static_cast<int>((std::sin(incidence) + 1.0) / 2.0 * bins), 0, bins - 1);
    double strongest = 0.0;
    for (std::size_t w = 0; w < wavelengths.size(); ++w)
        for (int b = 0; b < bins; ++b)
            if (std::abs(b - specular) > 3) strongest = std::max(strongest, map[w * bins + static_cast<std::size_t>(b)]);
    mapView.values.resize(map.size());
    for (std::size_t k = 0; k < map.size(); ++k) mapView.values[k] = std::min(1.0, map[k] / std::max(strongest, 1e-300));
    finishView(mapView);
    run.views.push_back(mapView);

    // The colour seen in each direction.
    DemoView colour;
    colour.id = "colour";
    colour.title = "The colour seen in each direction";
    colour.kind = "colour";
    colour.method = statement.method + " at 31 wavelengths, CIE 1931 colour matching";
    colour.quantity = "colour";
    colour.unit = "sRGB";
    colour.normalization = "the brightest diffracted direction at full brightness; the specular reflection (white) is clipped";
    colour.nx = static_cast<std::size_t>(bins);
    colour.ny = 1;
    colour.x0 = mapView.x0;
    colour.dx = mapView.dx;
    colour.xLabel = mapView.xLabel;
    double brightest = 0.0;
    for (int b = 0; b < bins; ++b)
        if (std::abs(b - specular) > 3) brightest = std::max(brightest, xyz[static_cast<std::size_t>(b)][1]);
    for (int b = 0; b < bins; ++b) {
        optics::Xyz value = xyz[static_cast<std::size_t>(b)];
        for (double& v : value) v /= std::max(brightest, 1e-300);
        const optics::Rgb rgb = optics::intoGamut(optics::linearSrgb(value));
        colour.rgb.push_back({displayEncode(rgb[0]), displayEncode(rgb[1]), displayEncode(rgb[2])});
        colour.values.push_back(std::min(1.0, value[1]));
    }
    finishView(colour);
    run.views.push_back(colour);

    // The relief over three periods.
    DemoView relief;
    relief.id = "relief";
    relief.title = "The grating's surface (three periods)";
    relief.kind = "plot";
    relief.method = "the design";
    relief.quantity = "height";
    relief.unit = "nm";
    relief.normalization = "nanometres";
    relief.nx = 96;
    relief.ny = 1;
    relief.x0 = 0.0;
    relief.dx = 3.0 * period * 1e6 / 96.0;
    relief.xLabel = "x [µm]";
    relief.yLabel = "height [nm]";
    for (int i = 0; i < 96; ++i) {
        const double frac = std::fmod(i / 32.0, 1.0);
        double h = 0.0;
        if (grating.profile == optics::GratingProfile::SinusoidalPhase) h = depth / 2.0 * std::sin(kTwoPi * frac);
        else if (grating.profile == optics::GratingProfile::BinaryPhase) h = frac < 0.5 ? depth : 0.0;
        else h = depth * frac;
        relief.values.push_back(h * 1e9);
    }
    finishView(relief);
    run.views.push_back(relief);

    run.model.push_back(statementJson(statement));
    const optics::ScalarValidity validity = optics::scalarValidity(period, 550e-9);
    run.limitations = info.limitations;
    run.limitations.push_back(validity.statement);
    char resolution[200];
    std::snprintf(resolution, sizeof resolution, "lines %.3g µm wide at a %.3g µm period, %.3g nm deep", period * 1e6 / 2.0,
                  period * 1e6, depth * 1e9);
    {
        // The relief: the metal grating in reflection at 550 nm.
        DiffractiveDesign asDesigned;
        asDesigned.goal = "custom";
        asDesigned.customStructure = true;
        asDesigned.mode = "reflection";
        asDesigned.wavelength = 550e-9;
        asDesigned.incidence = incidence;
        asDesigned.structure.primitive = "linear-grating";
        asDesigned.structure.period = period;
        asDesigned.structure.designWavelength = 550e-9;
        asDesigned.structure.dutyCycle = grating.dutyCycle;
        asDesigned.structure.levels = grating.levels;
        asDesigned.structure.phaseDepth = optics::reliefPhase(depth, 550e-9, optics::GratingMode::Reflection, 1.5, 1.0, incidence);
        const optics::GratingProfile gp = profile.value();
        asDesigned.structure.profile = gp == optics::GratingProfile::Blazed       ? "blazed"
                                   : gp == optics::GratingProfile::Multilevel ? "multilevel"
                                   : (gp == optics::GratingProfile::SinusoidalPhase || gp == optics::GratingProfile::SinusoidalAmplitude)
                                       ? "sinusoidal"
                                       : "binary";
        asDesigned.structure.modulation =
            gp == optics::GratingProfile::BinaryAmplitude || gp == optics::GratingProfile::SinusoidalAmplitude ? "amplitude" : "phase";
        assessDemo(run, asDesigned, resolution, pool);
    }
    return run;
}

}  // namespace

// =============================================================================================
// B — Light Splitter: a binary phase grating dividing a laser beam, seen in a lens's focal plane.

namespace {

Result<DemoRun> lightSplitter(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DemoRun run;
    const std::string pattern = p.at("pattern").get<std::string>();
    const double lambda = p.at("wavelength").get<double>() * 1e-9;
    const double period = p.at("period").get<double>() * 1e-6;
    const double waist = p.at("beam").get<double>() * 1e-3 / 2.0;
    const double focal = p.at("focalLength").get<double>() * 1e-3;
    const std::string material = p.at("material").get<std::string>();
    // The phase step: π splits into ±1 (the zeroth order vanishes); 2 arctan(π/2) = 2.008 rad
    // gives the zeroth and ±1st orders equal power (cos²(φ/2) = (4/π²) sin²(φ/2)).
    const double phase = pattern == "three" ? 2.0 * std::atan(kPi / 2.0) : kPi;
    const double nMaterial = materialIndex(material, lambda).real();
    const double depth = optics::depthForPhase(phase, lambda, optics::GratingMode::Transmission, nMaterial, 1.0);

    // 64 samples a period: a hard-edged relief is not band-limited, and its orders beyond the
    // grid's Nyquist frequency fold back; at 64 samples less than 0.5 % of the power per axis lies
    // near the Nyquist frequency (the engine's sampling check), and the sampled profile's first
    // order differs from the continuous one's by 0.03 %. The window spans ±2.5 beam radii.
    const double dx = period / 64.0;
    std::size_t n = 512;
    while (static_cast<double>(n) * dx < 5.0 * waist) n += 256;
    if (n > 2560)
        return Result<DemoRun>::failure("the beam needs " + std::to_string(n) +
                                        " samples a side at the grating's resolution (at most 2560); use a smaller beam or a "
                                        "longer period");
    optics::WaveGrid grid;
    grid.nx = grid.ny = n;
    grid.dx = grid.dy = dx;
    grid.wavelength = lambda;
    optics::GaussianBeam beam;
    beam.waist = waist;
    beam.power = 1e-3;
    auto made = optics::gaussianBeam(grid, beam);
    if (!made) return Result<DemoRun>::failure(made.message());
    optics::WaveField incident = made.take();
    optics::WaveField element = incident;
    const bool crossed = pattern == "four";
    for (std::size_t j = 0; j < n; ++j)
        for (std::size_t i = 0; i < n; ++i) {
            const double fx = element.x(i) / period - std::floor(element.x(i) / period);
            const double fy = element.y(j) / period - std::floor(element.y(j) / period);
            double ph = fx < 0.5 ? phase : 0.0;
            if (crossed) ph += fy < 0.5 ? phase : 0.0;
            element.at(i, j) *= std::polar(1.0, ph);
        }
    auto focusResult = optics::lensFourierTransform(element, focal, pool);
    if (!focusResult) return Result<DemoRun>::failure(focusResult.message());
    const optics::WaveField& out = focusResult.value().field;

    // Every order within ±2 in each direction: where it is and how much power it carries.
    optics::LinearGrating g;
    g.period = period;
    g.profile = optics::GratingProfile::BinaryPhase;
    g.dutyCycle = 0.5;
    g.depth = depth;
    optics::GratingConditions c;
    c.wavelength = lambda;
    c.nStructure = nMaterial;
    const auto theory = optics::gratingOrders(g, c, 2);
    const auto eta = [&](int m) { return theory[static_cast<std::size_t>(m + 2)].efficiency; };
    double total = 0.0;
    for (const auto& a : out.u) total += std::norm(a);
    std::vector<double> row(out.nx), column(out.ny);
    double worstPosition = 0.0, worstEnergy = 0.0;
    std::vector<double> intended;
    DemoView bars;
    bars.id = "orders";
    bars.title = "Power in each output beam";
    bars.kind = "bars";
    bars.method = "measured in the propagated field; reference: scalar theory";
    bars.quantity = "share of the power";
    bars.unit = "%";
    bars.normalization = "percent of the light through the element";
    bars.referenceLabel = "scalar theory";
    const int reachY = crossed ? 2 : 0;
    // Each spot is the focused beam, of radius λf/(πw₀): its power is counted within three radii.
    const long reach = std::max(2L, static_cast<long>(std::ceil(3.0 * lambda * focal / (kPi * waist) / out.dx)));
    for (int my = -reachY; my <= reachY; ++my)
        for (int mx = -2; mx <= 2; ++mx) {
            const double xExpected = focal * lambda / period * mx, yExpected = focal * lambda / period * my;
            const double ix = xExpected / out.dx + static_cast<double>(out.nx / 2);
            const double iy = yExpected / out.dy + static_cast<double>(out.ny / 2);
            // The spot: the brightest sample near the expected place, refined along x and y.
            const std::size_t jy = static_cast<std::size_t>(std::clamp(std::lround(iy), 0L, static_cast<long>(out.ny) - 1));
            for (std::size_t i = 0; i < out.nx; ++i) row[i] = std::norm(out.at(i, jy));
            const double fx = refinedPeak(row, ix, 2);
            const std::size_t jx = static_cast<std::size_t>(std::clamp(std::lround(fx), 0L, static_cast<long>(out.nx) - 1));
            for (std::size_t j = 0; j < out.ny; ++j) column[j] = std::norm(out.at(jx, j));
            const double fy = refinedPeak(column, iy, 2);
            double power = 0.0;
            for (long j = std::lround(iy) - reach; j <= std::lround(iy) + reach; ++j)
                for (long i = std::lround(ix) - reach; i <= std::lround(ix) + reach; ++i)
                    if (i >= 0 && j >= 0 && i < static_cast<long>(out.nx) && j < static_cast<long>(out.ny))
                        power += std::norm(out.at(static_cast<std::size_t>(i), static_cast<std::size_t>(j)));
            const double share = power / total;
            const double expected = crossed ? eta(mx) * eta(my) : eta(mx);
            worstEnergy = std::max(worstEnergy, std::abs(share - expected));
            if (expected > 0.05) {
                worstPosition = std::max({worstPosition, std::abs(fx - ix), crossed ? std::abs(fy - iy) : 0.0});
                intended.push_back(share);
            }
            bars.labels.push_back(crossed ? "(" + std::to_string(mx) + ", " + std::to_string(my) + ")" : std::to_string(mx));
            bars.values.push_back(100.0 * share);
            bars.reference.push_back(100.0 * expected);
        }
    finishView(bars);
    const auto [lo, hi] = std::minmax_element(intended.begin(), intended.end());
    const double uniformity = intended.empty() ? 1.0 : (*hi - *lo) / (*hi + *lo);
    double efficiency = 0.0;
    for (double v : intended) efficiency += v;

    run.values["spotPositionError"] = worstPosition;
    run.values["spotEnergyError"] = worstEnergy;
    run.values["uniformity"] = uniformity;
    run.values["beams"] = static_cast<double>(intended.size());
    run.values["efficiency"] = efficiency;
    measure(run, "beams", "Intended output beams", static_cast<double>(intended.size()), "");
    measure(run, "efficiency", "Share of the power in the intended beams", efficiency, "",
            crossed ? json(16.0 / std::pow(kPi, 4.0) * 4.0) : json(pattern == "two" ? 8.0 / (kPi * kPi) : 3.0 * eta(0)));
    measure(run, "spacing", "Spacing of the beams in the focal plane", focal * lambda / period * 1e3, "mm");
    measure(run, "depth", "Relief depth for the phase step in the material", depth * 1e6, "µm");
    measure(run, "output-pitch", "Sample spacing in the focal plane", out.dx * 1e6, "µm");

    run.views.push_back(phaseView("structure", "The element's phase (centre 0.8 mm)", element,
                                  static_cast<std::size_t>(std::min<double>(n, 0.8e-3 / dx))));
    run.views.push_back(intensityView("incident", "The incident beam", incident, "the source (Gaussian beam)"));
    DemoView focalView = intensityView("output", "The focal plane: the computed output beams", out,
                                       focusResult.value().model.method, std::min<std::size_t>(out.nx, 160));
    run.views.push_back(focalView);
    bars.nx = bars.values.size();  // one bar per beam, in the order of the labels
    bars.ny = 1;
    run.views.push_back(bars);
    run.model.push_back(statementJson(focusResult.value().model));
    run.limitations = info.limitations;
    run.limitations.push_back(optics::scalarValidity(period, lambda).statement);
    char resolution[200];
    std::snprintf(resolution, sizeof resolution, "lines %.3g µm wide at a %.3g µm period, %.3g µm deep in %s",
                  period * 1e6 / 2.0, period * 1e6, depth * 1e6, material.c_str());
    {
        DiffractiveDesign asDesigned;
        asDesigned.goal = "custom";
        asDesigned.customStructure = true;
        asDesigned.wavelength = lambda;
        asDesigned.material = material;
        asDesigned.aperture = 4.0 * waist;
        asDesigned.structure.primitive = "linear-grating";
        asDesigned.structure.period = period;
        asDesigned.structure.designWavelength = lambda;
        asDesigned.structure.phaseDepth = phase;
        assessDemo(run, asDesigned, resolution, pool);
    }
    return run;
}

// =============================================================================================
// C — Flat Lens: a Fresnel zone plate focusing a plane wave.

Result<DemoRun> flatLens(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DemoRun run;
    optics::ZonePlateDesign d;
    d.wavelength = p.at("wavelength").get<double>() * 1e-9;
    d.focalLength = p.at("focalLength").get<double>() * 1e-3;
    d.zoneCount = p.at("zones").get<int>();
    auto type = optics::zonePlateTypeFromId(p.at("type").get<std::string>());
    if (!type) return Result<DemoRun>::failure(type.message());
    d.type = type.value();
    d.levels = p.at("levels").get<int>();
    const std::string material = p.at("material").get<std::string>();
    const double aperture = optics::apertureDiameter(d);
    const double zone = optics::outermostZoneWidth(d);
    const double perZone = (d.type == optics::ZonePlateType::BinaryAmplitude || d.type == optics::ZonePlateType::BinaryPhase)
                               ? 3.0
                               : std::max(3.0, d.levels / 1.5);
    const double dx = zone / perZone;
    const std::size_t n = static_cast<std::size_t>(std::ceil(aperture * 1.15 / dx / 2.0)) * 2;
    // Padded four times: a binary plate's diverging third order spreads to four times the
    // aperture's radius by the focal plane, and the window must hold it rather than wrap it round.
    const std::size_t padding = 4;
    if (n > 720)
        return Result<DemoRun>::failure("the plate needs a grid larger than this demonstration computes (" + std::to_string(n) +
                                        " samples a side); use fewer zones or a longer focal length");
    auto plate = optics::zonePlateField(d, n, dx);
    if (!plate) return Result<DemoRun>::failure(plate.message());
    const optics::WaveField& field = plate.value();

    auto scan = optics::axialScan(field, 0.15 * d.focalLength, 1.5 * d.focalLength, 271, padding, pool);
    if (!scan) return Result<DemoRun>::failure(scan.message());
    // The first-order focus: the maximum between 0.6 f and 1.4 f (the third order lies at f/3).
    std::size_t best = 0;
    for (std::size_t q = 0; q < scan.value().z.size(); ++q) {
        const double z = scan.value().z[q];
        if (z < 0.6 * d.focalLength || z > 1.4 * d.focalLength) continue;
        if (best == 0 || scan.value().irradiance[q] > scan.value().irradiance[best]) best = q;
    }
    double focus = scan.value().z[best];
    if (best > 0 && best + 1 < scan.value().z.size()) {
        const double a = scan.value().irradiance[best - 1], b = scan.value().irradiance[best], c = scan.value().irradiance[best + 1];
        const double den = a - 2.0 * b + c;
        if (den < 0.0) focus += 0.5 * (a - c) / den * (scan.value().z[1] - scan.value().z[0]);
    }
    optics::PropagationRequest request;
    request.distance = focus;
    request.method = optics::PropagationMethod::AngularSpectrum;
    request.padding = padding;
    request.keepPadding = true;
    request.pool = pool;
    request.acceptUnreliable = false;
    auto focal = optics::propagate(field, request);
    if (!focal) return Result<DemoRun>::failure(focal.message());
    const optics::WaveField& spot = focal.value().field;
    // The spot's first dark ring along x, on the row through the axis interpolated 16 times more
    // finely (the spot's first zero lies only about four plate samples from its centre).
    const std::size_t fine = 16;
    const std::vector<double> profile = interpolatedRow(spot, spot.ny / 2, fine);
    std::size_t i = (spot.nx / 2) * fine;
    while (i + 1 < profile.size() && profile[i + 1] < profile[i]) ++i;
    double zeroIndex = static_cast<double>(i);
    if (i > 0 && i + 1 < profile.size()) {
        const double den = profile[i - 1] - 2.0 * profile[i] + profile[i + 1];
        if (den > 0.0) zeroIndex += 0.5 * (profile[i - 1] - profile[i + 1]) / den;
    }
    const double firstZero = (zeroIndex / static_cast<double>(fine) - static_cast<double>(spot.nx / 2)) * spot.dx;
    const double airy = 1.22 * d.wavelength / d.index * focus / aperture;
    // The share of the light focused into the spot (inside the second dark ring, 2.23 λf/D).
    double inSpot = 0.0;
    for (std::size_t jj = 0; jj < spot.ny; ++jj)
        for (std::size_t ii = 0; ii < spot.nx; ++ii)
            if (std::hypot(spot.x(ii), spot.y(jj)) <= 2.233 * d.wavelength * focus / aperture) inSpot += std::norm(spot.at(ii, jj));
    inSpot *= spot.dx * spot.dy;
    const double transmitted = field.power();
    double firstOrder = 0.0;
    for (const optics::ZonePlateFocus& f : optics::zonePlateFoci(d, 1))
        if (f.order == 1) firstOrder = f.efficiency;

    run.values["focalLength"] = focus * 1e3;
    run.values["focalLengthError"] = std::abs(focus - d.focalLength) / d.focalLength;
    run.values["spotRadius"] = firstZero * 1e6;
    run.values["airyRadius"] = airy * 1e6;
    run.values["spotRadiusError"] = std::abs(firstZero - airy) / airy;
    run.values["focusedShare"] = inSpot / transmitted;
    measure(run, "aperture", "Aperture", aperture * 1e3, "mm");
    measure(run, "outermost-zone", "Outermost zone width (the finest feature)", zone * 1e6, "µm");
    // The ideal plate's reference: its first-order efficiency (of the incident light) over the
    // share it transmits (an amplitude plate blocks half), times the Airy pattern's 91.0 % inside
    // its second dark ring.
    const double transmittance = d.type == optics::ZonePlateType::BinaryAmplitude ? 0.5 : 1.0;
    measure(run, "focused-share", "Share of the transmitted light inside the spot's second dark ring", inSpot / transmitted, "",
            json(firstOrder / transmittance * 0.910));
    measure(run, "third-order", "Third-order focus (design f/3)", d.focalLength / 3.0 * 1e3, "mm");
    if (d.type != optics::ZonePlateType::BinaryAmplitude) {
        const double nMaterial = materialIndex(material, d.wavelength).real();
        measure(run, "depth", "Relief depth for a 2π phase in the material (multilevel and kinoform: full depth; binary: half)",
                optics::depthForPhase(d.type == optics::ZonePlateType::BinaryPhase ? kPi : kTwoPi, d.wavelength,
                                      optics::GratingMode::Transmission, nMaterial, 1.0) *
                    1e6,
                "µm");
    }

    run.views.push_back(phaseView("structure", "The zone plate's phase", field));
    DemoView axial;
    axial.id = "axial";
    axial.title = "Irradiance along the axis";
    axial.kind = "plot";
    axial.method = scan.value().model.method;
    axial.quantity = "irradiance on the axis";
    axial.unit = "relative";
    axial.normalization = "relative to the first-order focus";
    axial.nx = scan.value().z.size();
    axial.ny = 1;
    axial.x0 = scan.value().z.front() * 1e3;
    axial.dx = (scan.value().z[1] - scan.value().z[0]) * 1e3;
    axial.xLabel = "distance from the plate [mm]";
    axial.yLabel = "irradiance (relative)";
    for (double v : scan.value().irradiance) axial.values.push_back(v / scan.value().irradiance[best]);
    finishView(axial);
    run.views.push_back(axial);
    const std::size_t crop = std::min<std::size_t>(spot.nx, static_cast<std::size_t>(std::ceil(12.0 * airy / spot.dx)) * 2);
    run.views.push_back(intensityView("focus", "The focal plane", spot, focal.value().model.method, crop, 1e6, "µm"));
    auto section = optics::crossSection(field, 0.6 * d.focalLength, 1.4 * d.focalLength, 81, padding, pool);
    if (section) {
        DemoView xz;
        xz.id = "focal-region";
        xz.title = "Through the focal region (the plane y = 0)";
        xz.kind = "map";
        xz.method = section.value().model.method;
        xz.quantity = "irradiance";
        xz.unit = "relative";
        xz.normalization = "relative to the peak, logarithmic over four decades";
        xz.logDecades = 4;
        const std::size_t width = std::min<std::size_t>(section.value().nx, static_cast<std::size_t>(std::ceil(40.0 * airy / field.dx)) * 2);
        const std::size_t ox = section.value().nx / 2 - width / 2;
        xz.nx = width;
        xz.ny = section.value().nz;
        xz.x0 = (section.value().x0 + static_cast<double>(ox) * section.value().dx) * 1e6;
        xz.dx = section.value().dx * 1e6;
        xz.y0 = section.value().z.front() * 1e3;
        xz.dy = (section.value().z[1] - section.value().z[0]) * 1e3;
        xz.xLabel = "x [µm]";
        xz.yLabel = "distance from the plate [mm]";
        double peak = 0.0;
        for (std::size_t q = 0; q < xz.ny; ++q)
            for (std::size_t c = 0; c < width; ++c) peak = std::max(peak, section.value().irradiance[q * section.value().nx + ox + c]);
        for (std::size_t q = 0; q < xz.ny; ++q)
            for (std::size_t c = 0; c < width; ++c)
                xz.values.push_back(section.value().irradiance[q * section.value().nx + ox + c] / std::max(peak, 1e-300));
        finishView(xz);
        run.views.push_back(xz);
    }
    run.model.push_back(statementJson(scan.value().model));
    run.model.push_back(statementJson(focal.value().model));
    run.limitations = info.limitations;
    char sampling[400];
    std::snprintf(sampling, sizeof sampling,
                  "The plate is sampled at %.1f samples across its outermost zone, each sample the mean of the transmission "
                  "over its area: where a sample straddles a zone edge the edge is softened, which moves some light from the "
                  "higher orders into the focus compared with the ideal sharp-edged plate (the focused share above its "
                  "reference). The focus's place and size do not depend on it.",
                  perZone);
    run.limitations.push_back(sampling);
    char resolution[200];
    std::snprintf(resolution, sizeof resolution, "%d zones, the outermost %.3g µm wide, over a %.3g mm aperture", optics::zoneCount(d),
                  zone * 1e6, aperture * 1e3);
    {
        DiffractiveDesign asDesigned;
        asDesigned.goal = "focus";
        asDesigned.customStructure = true;
        asDesigned.wavelength = d.wavelength;
        asDesigned.material = material;
        asDesigned.focalLength = d.focalLength;
        asDesigned.aperture = aperture;
        asDesigned.structure.primitive = "zone-plate";
        asDesigned.structure.designWavelength = d.wavelength;
        asDesigned.structure.zonePlate = d;
        assessDemo(run, asDesigned, resolution, pool);
    }
    return run;
}

}  // namespace

// =============================================================================================
// F — Vortex Beam and H — Sculpted Light (REQ-CHAT-20261206-024): both are designs of the
// diffractive designer (DiffractiveDesign.h), computed and judged by its model.

namespace {

void modelStatements(DemoRun& run, const std::vector<std::string>& statements) {
    for (std::string s : statements) {
        if (!s.empty() && s.back() == '.') s.pop_back();
        run.model.push_back({{"model", "Calculation"}, {"method", s}});
    }
}

std::string levelsWords(int levels) { return levels >= 2 ? std::to_string(levels) + " levels" : "continuous"; }

Result<DemoRun> vortexBeam(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DiffractiveDesign d;
    d.goal = "vortex";
    d.charge = p.at("charge").get<int>();
    d.wavelength = p.at("wavelength").get<double>() * 1e-9;
    d.beam = "gaussian";
    d.beamWaist = p.at("beamWaist").get<double>() * 1e-3;
    d.aperture = 8.0 * d.beamWaist;  // the element spans ±4 beam radii: the beam passes whole
    d.focalLength = p.at("focalLength").get<double>() * 1e-3;
    d.levels = p.at("levels").get<int>();
    d.material = p.at("material").get<std::string>();
    if (d.levels == 1) return Result<DemoRun>::failure("the phase levels are 0 (continuous) or 2 to 16");
    auto designed = withRecommendedStructure(d, pool);
    if (!designed) return Result<DemoRun>::failure(designed.message());
    auto sim = simulateDiffractive(designed.value(), false, pool);
    if (!sim) return Result<DemoRun>::failure(sim.message());
    const DiffractiveSimulation& s = sim.value();
    const json& m = s.metrics;
    DemoRun run;
    run.values["charge"] = d.charge;
    run.values["measuredCharge"] = m.at("measuredCharge");
    run.values["winding"] = m.at("winding");
    run.values["windingError"] = m.at("windingError");
    run.values["coreRatio"] = m.at("coreRatio");
    run.values["ringRadius"] = m.at("ringRadius").get<double>() * 1e6;
    run.values["ringReference"] = m.at("ringReference").is_number() ? json(m.at("ringReference").get<double>() * 1e6) : json(nullptr);
    run.values["ringRadiusError"] = m.at("ringRadiusError");
    run.values["profileError"] = m.value("profileError", json(nullptr));
    run.values["purity"] = m.at("purity");
    run.values["purityReference"] = m.at("purityReference");
    measure(run, "charge", "Topological charge read from the computed phase", m.at("measuredCharge").get<int>(), "",
            json(d.charge));
    measure(run, "winding", "Phase turns around the axis (on the brightest ring)", m.at("winding").get<double>(), "turns",
            json(d.charge));
    measure(run, "core", "Irradiance on the axis over the ring's", m.at("coreRatio").get<double>(), "", json(0.0));
    measure(run, "ring", "Radius of the bright ring", m.at("ringRadius").get<double>() * 1e6, "µm", run.values["ringReference"]);
    measure(run, "purity", "Share of the light carrying the charge", m.at("purity").get<double>(), "", m.at("purityReference"));
    const double n = materialIndex(d.material, d.wavelength).real();
    measure(run, "depth", "Relief depth for one wave (2π) in the material", optics::depthForPhase(kTwoPi, d.wavelength,
                                                                                                    optics::GratingMode::Transmission, n, 1.0) * 1e6,
            "µm");
    run.views = s.views;
    modelStatements(run, s.statements);
    run.limitations = info.limitations;
    run.limitations.insert(run.limitations.end(), s.limitations.begin(), s.limitations.end());
    char resolution[200];
    std::snprintf(resolution, sizeof resolution, "a spiral plate of charge %d, %s, over a %.3g mm element on %zu × %zu samples", d.charge,
                  levelsWords(d.levels).c_str(), d.aperture * 1e3, s.nx, s.ny);
    assessDemo(run, designed.value(), resolution, pool);
    return run;
}

Result<DemoRun> sculptedLight(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DiffractiveDesign d;
    d.goal = "beam-shape";
    d.wavelength = p.at("wavelength").get<double>() * 1e-9;
    d.beam = "gaussian";
    d.beamWaist = p.at("beamWaist").get<double>() * 1e-3;
    d.aperture = 6.0 * d.beamWaist;  // ±3 beam radii: the window holds the beam to 10⁻⁸
    d.focalLength = p.at("focalLength").get<double>() * 1e-3;
    d.levels = p.at("levels").get<int>();
    d.material = p.at("material").get<std::string>();
    d.algorithm = p.at("algorithm").get<std::string>();
    d.samples = p.at("samples").get<int>();
    if (d.levels == 1) return Result<DemoRun>::failure("the phase levels are 0 (continuous) or 2 to 16");
    if (d.samples % 2) return Result<DemoRun>::failure("the element's cells are an even number a side");
    const double size = p.at("size").get<double>() * 1e-3, thickness = p.at("thickness").get<double>() * 1e-3;
    d.shape.kind = p.at("shape").get<std::string>();
    d.shape.radius = size;
    d.shape.width = 2.0 * size;
    d.shape.height = size;
    d.shape.length = 2.0 * size;
    d.shape.thickness = thickness;
    d.shape.count = 9;
    d.shape.spacing = size;
    auto sim = simulateDiffractive(d, false, pool);
    if (!sim) return Result<DemoRun>::failure(sim.message());
    const DiffractiveSimulation& s = sim.value();
    const json& m = s.metrics;
    DemoRun run;
    for (const char* key : {"efficiency", "rmsError", "correlation", "uniformity", "speckleContrast", "improvement"})
        run.values[key] = m.at(key);
    run.values["energyUnaccounted"] = m.at("energy").at("unaccountedShare");
    run.values["energy"] = m.at("energy");
    if (m.contains("continuousMetrics")) run.values["continuousEfficiency"] = m["continuousMetrics"]["efficiency"];
    measure(run, "efficiency", "Share of the incident light in the shape", m.at("efficiency").get<double>(), "");
    measure(run, "rms", "RMS error of the light in the shape (relative)", m.at("rmsError").get<double>(), "", json(0.0));
    measure(run, "correlation", "Correlation with the requested shape", m.at("correlation").get<double>(), "", json(1.0));
    if (m.at("initialMetrics").is_object())
        measure(run, "initial-rms", "RMS error of the starting phase", m["initialMetrics"]["rmsError"].get<double>(), "");
    measure(run, "uniformity", "Uniformity inside the shape", m.at("uniformity").get<double>(), "", json(1.0));
    measure(run, "speckle", "Speckle contrast inside the shape", m.at("speckleContrast").get<double>(), "", json(0.0));
    if (m.contains("continuousMetrics"))
        measure(run, "continuous-efficiency", "Share in the shape with a continuous phase (before the levels)",
                m["continuousMetrics"]["efficiency"].get<double>(), "");
    const json& e = m.at("energy");
    const double incident = std::max(e.at("incident").get<double>(), 1e-300);
    measure(run, "beyond-window", "Share of the light beyond the output window", e.at("outsideWindow").get<double>() / incident, "");
    measure(run, "unaccounted", "Energy not accounted for (share of the incident light)", e.at("unaccountedShare").get<double>(), "",
            json(0.0));
    run.views = s.views;
    modelStatements(run, s.statements);
    run.limitations = info.limitations;
    run.limitations.insert(run.limitations.end(), s.limitations.begin(), s.limitations.end());
    if (s.designed) {
        char resolution[240];
        std::snprintf(resolution, sizeof resolution, "an inverse-designed phase element of %d × %d cells of %.3g µm, %s, over %.3g mm",
                      d.samples, d.samples, d.aperture / d.samples * 1e6, levelsWords(d.levels).c_str(), d.aperture * 1e3);
        assessDemo(run, *s.designed, resolution, pool);
    }
    return run;
}

// ---------------------------------------------------------------------------------------------
// D Hidden Message and E Holographic Portrait (REQ-CHAT-20261206-025): computer-generated
// holograms designed by the engine (optics/Hologram) and reconstructed by an independent
// propagation of the designed element; the alternate conditions by the same propagation.

// Where the message is: the centroid of the bright light (above a quarter of the brightest) over
// the part of an output plane above y = fromY [m]; the dim light scattered over the plane, which a
// phase error or the pixels send everywhere, is left out.
std::pair<double, double> centroidAbove(const optics::WaveDesignValidation& v, double fromY) {
    double peak = 0.0;
    for (std::size_t j = 0; j < v.grid.ny; ++j)
        for (std::size_t i = 0; i < v.grid.nx; ++i)
            if (v.grid.y(j) >= fromY) peak = std::max(peak, v.intensity[i + v.grid.nx * j]);
    double s = 0.0, sx = 0.0, sy = 0.0;
    for (std::size_t j = 0; j < v.grid.ny; ++j)
        for (std::size_t i = 0; i < v.grid.nx; ++i) {
            if (v.grid.y(j) < fromY) continue;
            const double w = v.intensity[i + v.grid.nx * j];
            if (w < 0.25 * peak) continue;
            s += w;
            sx += w * v.grid.x(i);
            sy += w * v.grid.y(j);
        }
    return s > 0.0 ? std::make_pair(sx / s, sy / s) : std::make_pair(0.0, 0.0);
}

double pearson(const std::vector<double>& a, const std::vector<double>& b) {
    const double n = static_cast<double>(a.size());
    double ma = 0.0, mb = 0.0;
    for (std::size_t k = 0; k < a.size(); ++k) {
        ma += a[k] / n;
        mb += b[k] / n;
    }
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (std::size_t k = 0; k < a.size(); ++k) {
        ab += (a[k] - ma) * (b[k] - mb);
        aa += (a[k] - ma) * (a[k] - ma);
        bb += (b[k] - mb) * (b[k] - mb);
    }
    return aa > 0.0 && bb > 0.0 ? ab / std::sqrt(aa * bb) : 0.0;
}

// A picture chosen by a demonstration: a built-in one, a text, or a file (read into the design).
Result<json> demoPicture(const std::string& choice, const json& p, bool binary, double& width, double& height) {
    if (choice == "text") {
        std::string text = p.value("text", std::string());
        text.erase(0, text.find_first_not_of(" \t"));
        text.erase(text.find_last_not_of(" \t") + 1);
        if (text.empty()) return Result<json>::failure("enter the message's text");
        return json{{"kind", "text"}, {"text", text}, {"weight", "bold"}};
    }
    if (choice == "image" || choice == "file") {
        const std::string path = p.value(choice == "image" ? "image" : "file", std::string());
        if (path.empty()) return Result<json>::failure("choose a picture file for the '" + choice + "' choice");
        auto spec = pictureFromImageFile(path, 160, binary);
        if (!spec) return Result<json>::failure(spec.message());
        const double nx = spec.value().at("nx").get<double>(), ny = spec.value().at("ny").get<double>();
        if (nx >= ny)
            height = width * ny / nx;
        else
            width = height * nx / ny;
        return spec;
    }
    return json{{"kind", "builtin"}, {"name", choice}};
}

std::vector<optics::Amplitude> transmissionOf(const optics::DiffractiveStructure& s) {
    std::vector<optics::Amplitude> t(s.phaseMap.size());
    for (std::size_t k = 0; k < t.size(); ++k)
        t[k] = std::polar(s.amplitudeMap.empty() ? 1.0 : s.amplitudeMap[k], s.phaseMap[k]);
    return t;
}

void hologramMeasurements(DemoRun& run, const json& m) {
    for (const char* key : {"efficiency", "rmsError", "correlation", "uniformity", "speckleContrast"}) run.values[key] = m.at(key);
    run.values["energyUnaccounted"] = m.at("energy").at("unaccountedShare");
    run.values["energy"] = m.at("energy");
    measure(run, "correlation", "Correlation of the reconstruction with the picture", m.at("correlation").get<double>(), "", json(1.0));
    measure(run, "efficiency", "Share of the incident light in the picture", m.at("efficiency").get<double>(), "");
    measure(run, "rms", "RMS error of the reconstruction (relative)", m.at("rmsError").get<double>(), "", json(0.0));
    measure(run, "speckle", "Speckle contrast in the picture's brightest parts", m.at("speckleContrast").get<double>(), "", json(0.0));
    const json& e = m.at("energy");
    const double incident = std::max(e.at("incident").get<double>(), 1e-300);
    measure(run, "beyond-window", "Share of the light beyond the reconstruction window", e.at("outsideWindow").get<double>() / incident, "");
    measure(run, "unaccounted", "Energy not accounted for (share of the incident light)", e.at("unaccountedShare").get<double>(), "",
            json(0.0));
}

Result<DemoRun> hiddenMessage(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DiffractiveDesign d = defaultHologramDesign();
    d.wavelength = p.at("wavelength").get<double>() * 1e-9;
    d.focalLength = p.at("focalLength").get<double>() * 1e-3;
    d.levels = p.at("levels").get<int>();
    d.material = p.at("material").get<std::string>();
    if (d.levels == 1) return Result<DemoRun>::failure("the phase levels are 0 (continuous) or 2 to 16");
    // The message above the axis: away from the light a wrong wavelength or depth leaves
    // undiffracted on the axis.
    const std::string content = p.at("content").get<std::string>();
    double width = content == "text" ? 0.6 : 0.3, height = content == "text" ? 0.2 : 0.3;
    auto picture = demoPicture(content, p, true, width, height);
    if (!picture) return Result<DemoRun>::failure(picture.message());
    d.hologram.picture = picture.value();
    d.hologram.width = width;
    d.hologram.height = height;
    d.hologram.centreY = 0.05 + 0.5 * height;
    auto sim = simulateDiffractive(d, false, pool);
    if (!sim) return Result<DemoRun>::failure(sim.message());
    const DiffractiveSimulation& s = sim.value();
    const DiffractiveDesign& designed = *s.designed;
    auto problem = hologramProblem(designed, static_cast<std::size_t>(designed.samples));
    if (!problem) return Result<DemoRun>::failure(problem.message());
    const std::vector<optics::Amplitude> t = transmissionOf(designed.structure);
    const std::size_t upsample = s.metrics.at("upsample").get<std::size_t>();
    auto design = optics::reconstructHologram(problem.value(), t, {}, upsample, 3, pool);
    if (!design) return Result<DemoRun>::failure(design.message());
    // The alternate conditions: another wavelength (the relief's dispersion), light at an angle.
    const double other = p.at("alternateWavelength").get<double>() * 1e-9;
    optics::HologramCondition byColour;
    byColour.wavelength = other;
    byColour.phaseScale = hologramPhaseScale(designed, other);
    auto coloured = optics::reconstructHologram(problem.value(), t, byColour, upsample, 3, pool, true);
    if (!coloured) return Result<DemoRun>::failure(coloured.message());
    const double angle = p.at("alternateAngle").get<double>() * kPi / 180.0;
    optics::HologramCondition byAngle;
    byAngle.incidence = std::asin(std::sin(angle) / designed.environmentIndex);
    auto tilted = optics::reconstructHologram(problem.value(), t, byAngle, upsample, 3, pool, true);
    if (!tilted) return Result<DemoRun>::failure(tilted.message());
    const optics::WaveDesignValidation& v0 = design.value();
    const double window = v0.grid.dx * static_cast<double>(v0.grid.nx), from = 0.05 * window;
    const auto [x0, y0] = centroidAbove(v0, from);
    const auto [xc, yc] = centroidAbove(coloured.value(), from);
    const auto [xt, yt] = centroidAbove(tilted.value(), from);
    const double scale = yc / y0, expectedScale = other / d.wavelength;
    const double shift = xt - x0, expectedShift = d.focalLength * std::sin(byAngle.incidence);
    const double hidden = pearson(designed.structure.phaseMap, problem.value().target);
    DemoRun run;
    hologramMeasurements(run, s.metrics);
    run.values["scale"] = scale;
    run.values["expectedScale"] = expectedScale;
    run.values["scaleError"] = std::abs(scale / expectedScale - 1.0);
    run.values["shift"] = shift;
    run.values["expectedShift"] = expectedShift;
    run.values["shiftError"] = std::abs(shift - expectedShift) / window;
    run.values["elementCorrelation"] = std::abs(hidden);
    run.values["alternateEfficiency"] = coloured.value().metrics.efficiency;
    run.values["window"] = window;
    measure(run, "scale", "Size of the message at " + std::to_string(static_cast<int>(std::lround(other * 1e9))) + " nm over its design size",
            scale, "", json(expectedScale));
    measure(run, "shift", "Movement of the message with the light tilted", shift * 1e3, "mm", json(expectedShift * 1e3));
    measure(run, "hidden", "Correlation of the element's own pattern with the message", hidden, "", json(0.0));
    const double top = *std::max_element(v0.target.begin(), v0.target.end());
    const std::size_t n = problem.value().input.nx;
    const std::string scaleText = "relative to the peak of the message under the design condition";
    for (const DemoView& view : s.views) {
        DemoView shown = view;
        if (shown.id == "target") shown.title = "The message asked for (the intended output)";
        if (shown.id == "phase") shown.title = "The element's phase: no message to be seen";
        run.views.push_back(shown);
        if (view.id == "output") {
            char title[160];
            std::snprintf(title, sizeof title, "At %.0f nm instead: the message scaled by %.3f", other * 1e9, scale);
            run.views.push_back(outputPlaneView("alternate-wavelength", title, "intensity", coloured.value().method,
                                                coloured.value().intensity, n, v0.grid.dx, top, scaleText));
            std::snprintf(title, sizeof title, "Lit %.2f° off the axis: the message moves %.3f mm", p.at("alternateAngle").get<double>(),
                          shift * 1e3);
            run.views.push_back(outputPlaneView("alternate-angle", title, "intensity", tilted.value().method, tilted.value().intensity, n,
                                                v0.grid.dx, top, scaleText));
        }
    }
    modelStatements(run, s.statements);
    run.limitations = info.limitations;
    run.limitations.insert(run.limitations.end(), s.limitations.begin(), s.limitations.end());
    char resolution[240];
    std::snprintf(resolution, sizeof resolution, "a phase hologram of %d × %d cells of %.3g µm, %s, over %.3g mm", designed.samples,
                  designed.samples, designed.aperture / designed.samples * 1e6, levelsWords(designed.levels).c_str(),
                  designed.aperture * 1e3);
    assessDemo(run, designed, resolution, pool);
    return run;
}

Result<DemoRun> holographicPortrait(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DiffractiveDesign d = defaultHologramDesign();
    d.goal = "hologram";
    d.wavelength = p.at("wavelength").get<double>() * 1e-9;
    d.levels = p.at("levels").get<int>();
    d.material = p.at("material").get<std::string>();
    d.algorithm = p.at("algorithm").get<std::string>();
    d.samples = p.at("cells").get<int>();
    d.hologram.initial = p.at("start").get<std::string>();
    if (d.levels == 1) return Result<DemoRun>::failure("the phase levels are 0 (continuous) or 2 to 16");
    if (d.samples % 2) return Result<DemoRun>::failure("the hologram's cells are an even number a side");
    const double distance = p.at("distance").get<double>() * 1e-3;
    d.hologram.plane = p.at("plane").get<std::string>();
    if (d.hologram.plane == "lens")
        d.focalLength = distance;
    else
        d.hologram.distance = distance;
    double width = 0.45, height = 0.45;
    auto picture = demoPicture(p.at("picture").get<std::string>(), p, false, width, height);
    if (!picture) return Result<DemoRun>::failure(picture.message());
    d.hologram.picture = picture.value();
    d.hologram.width = width;
    d.hologram.height = height;
    auto sim = simulateDiffractive(d, false, pool);
    if (!sim) return Result<DemoRun>::failure(sim.message());
    const DiffractiveSimulation& s = sim.value();
    const DiffractiveDesign& designed = *s.designed;
    const json& m = s.metrics;
    auto problem = hologramProblem(designed, static_cast<std::size_t>(designed.samples));
    if (!problem) return Result<DemoRun>::failure(problem.message());
    // The control: an element without the hologram, propagated the same way, makes no picture.
    const std::size_t n = problem.value().input.nx;
    auto flat = optics::reconstructHologram(problem.value(), std::vector<optics::Amplitude>(n * n, optics::Amplitude(1.0, 0.0)), {},
                                            m.at("upsample").get<std::size_t>(), 3, pool, true);
    if (!flat) return Result<DemoRun>::failure(flat.message());
    DemoRun run;
    hologramMeasurements(run, m);
    run.values["flatCorrelation"] = flat.value().metrics.correlation;
    run.values["distance"] = distance;
    run.values["window"] = m.at("window");
    // Where the picture is sharpest: the distance sweep's best plane against the design's, in
    // depths of focus.
    double best = distance, bestCorrelation = -1.0;
    if (m.contains("sensitivity") && m["sensitivity"].contains("distance"))
        for (const json& q : m["sensitivity"]["distance"])
            if (q.at("correlation").get<double>() > bestCorrelation) {
                bestCorrelation = q.at("correlation").get<double>();
                best = q.at("distance").get<double>();
            }
    const double focusDepth = m.value("focusDepth", 0.0);
    run.values["focusOffset"] = focusDepth > 0.0 ? std::abs(best - distance) / focusDepth : 1.0;
    measure(run, "distance", designed.hologram.plane == "lens" ? "Reconstruction distance (the lens's focal length)"
                                                               : "Reconstruction distance (from the element, no lens)",
            distance * 1e3, "mm");
    measure(run, "sharpest", "Distance where the picture is sharpest", best * 1e3, "mm", json(distance * 1e3));
    measure(run, "flat", "Correlation with the picture of an element without the hologram (the control)",
            flat.value().metrics.correlation, "");
    run.views = s.views;
    modelStatements(run, s.statements);
    run.limitations = info.limitations;
    run.limitations.insert(run.limitations.end(), s.limitations.begin(), s.limitations.end());
    char resolution[240];
    std::snprintf(resolution, sizeof resolution, "a phase hologram of %d × %d cells of %.3g µm, %s, over %.3g mm", designed.samples,
                  designed.samples, designed.aperture / designed.samples * 1e6, levelsWords(designed.levels).c_str(),
                  designed.aperture * 1e3);
    assessDemo(run, designed, resolution, pool);
    return run;
}

// Demo G: one relief, two pictures, two conditions. The design is the diffractive designer's
// two-images goal; the kept phase map is propagated again under both conditions here, so that the
// outputs measured are those of the one structure.
Result<DemoRun> twoImagesOneSurface(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    DiffractiveDesign d = defaultTwoImagesDesign();
    d.wavelength = p.at("wavelength").get<double>() * 1e-9;
    d.levels = p.at("levels").get<int>();
    d.material = p.at("material").get<std::string>();
    d.samples = p.at("cells").get<int>();
    if (d.levels == 1) return Result<DemoRun>::failure("the phase levels are 0 (continuous) or 2 to 16");
    if (d.samples % 2) return Result<DemoRun>::failure("the element's cells are an even number a side");
    // The element's cells keep their 15.6 µm pitch: the angles the pictures need follow from it.
    d.aperture = 1e-3 * d.samples / 64.0;
    d.twoImages.condition = p.at("condition").get<std::string>();
    d.twoImages.angle = p.at("angle").get<double>() * kPi / 180.0;
    d.twoImages.wavelength = p.at("secondWavelength").get<double>() * 1e-9;
    if (d.twoImages.condition == "distance") {
        d.hologram.plane = "fresnel";
        d.hologram.distance = p.at("distanceA").get<double>() * 1e-3;
        d.twoImages.distance = p.at("distanceB").get<double>() * 1e-3;
    }
    double width = 0.3, height = 0.3;
    json textA = p;
    textA["text"] = p.at("textA");
    auto a = demoPicture(p.at("pictureA").get<std::string>(), textA, false, width, height);
    if (!a) return Result<DemoRun>::failure("the first picture: " + a.message());
    json textB = p;
    textB["text"] = p.at("textB");
    double widthB = 0.3, heightB = 0.3;
    auto b = demoPicture(p.at("pictureB").get<std::string>(), textB, false, widthB, heightB);
    if (!b) return Result<DemoRun>::failure("the second picture: " + b.message());
    d.hologram.picture = a.value();
    d.twoImages.picture = b.value();
    d.hologram.width = width;
    d.hologram.height = height;
    if (Status v = validateDiffractiveDesign(d); !v) return Result<DemoRun>::failure(v.message());
    auto sim = simulateDiffractive(d, false, pool);
    if (!sim) return Result<DemoRun>::failure(sim.message());
    const DiffractiveSimulation& s = sim.value();
    const DiffractiveDesign& designed = *s.designed;
    // The one structure, propagated again under each condition.
    auto problem = twoImagesProblem(designed, static_cast<std::size_t>(designed.structure.mapNx));
    if (!problem) return Result<DemoRun>::failure(problem.message());
    const json& c = s.metrics.at("conditions");
    double sameDifference = 0.0, unaccounted = 0.0;
    for (std::size_t k = 0; k < problem.value().conditions.size(); ++k) {
        auto again = optics::evaluateWaveCondition(problem.value().conditions[k], designed.structure.phaseMap,
                                                   c.at(k).at("upsample").get<std::size_t>(),
                                                   c.at(k).at("padding").get<std::size_t>(), pool, true);
        if (!again) return Result<DemoRun>::failure(again.message());
        sameDifference = std::max(sameDifference, std::abs(again.value().metrics.correlation -
                                                           c.at(k).at("metrics").at("correlation").get<double>()));
        const optics::WaveEnergyLedger& e = again.value().energy;
        unaccounted = std::max(unaccounted, std::abs(e.unaccounted) / std::max(e.incident, 1e-300));
    }
    const char* letters[] = {"A", "B"};
    double separation = 1.0;
    bool alone = true;
    for (std::size_t k = 0; k < 2; ++k) {
        const json& o = c.at(k);
        const std::vector<double> r = o.at("pictureCorrelation").get<std::vector<double>>();
        separation = std::min(separation, r.size() == 2 ? r[k] - r[1 - k] : 0.0);
        alone = alone && o.at("alone").is_object();
    }
    DemoRun run;
    for (std::size_t k = 0; k < 2; ++k) {
        const json& o = c.at(k);
        const std::string L = letters[k];
        const std::vector<double> r = o.at("pictureCorrelation").get<std::vector<double>>();
        run.values["correlation" + L] = o.at("metrics").at("correlation");
        run.values["efficiency" + L] = o.at("metrics").at("efficiency");
        run.values["other" + L] = r.size() == 2 ? r[1 - k] : 0.0;
        if (o.at("alone").is_object()) {
            run.values["aloneCorrelation" + L] = o.at("alone").at("correlation");
            run.values["aloneEfficiency" + L] = o.at("alone").at("efficiency");
        }
        const std::string name = o.at("name").get<std::string>();
        measure(run, "correlation-" + L, "Picture " + L + " " + name + ": correlation of the output with it", o.at("metrics").at("correlation").get<double>(),
                "", json(1.0));
        measure(run, "other-" + L, "The same output's correlation with the other picture", r.size() == 2 ? r[1 - k] : 0.0, "", json(0.0));
        measure(run, "efficiency-" + L, "Share of the light in picture " + L, o.at("metrics").at("efficiency").get<double>(), "");
        if (o.at("alone").is_object())
            measure(run, "alone-" + L, "Share of the light in picture " + L + " with an element designed for it alone",
                    o.at("alone").at("efficiency").get<double>(), "");
    }
    run.values["separation"] = separation;
    run.values["aloneMeasured"] = alone ? 1 : 0;
    run.values["sameStructureDifference"] = sameDifference;
    run.values["energyUnaccounted"] = unaccounted;
    run.values["condition"] = d.twoImages.condition;
    run.values["depthWaves"] = s.metrics.at("depthWaves");
    measure(run, "depth", "The relief's depth in waves at the design wavelength", s.metrics.at("depthWaves").get<double>(), "waves");
    run.views = s.views;
    modelStatements(run, s.statements);
    for (const std::string& line : s.results) run.model.push_back({{"model", "Result"}, {"method", line}});
    run.limitations = info.limitations;
    run.limitations.insert(run.limitations.end(), s.limitations.begin(), s.limitations.end());
    char resolution[240];
    std::snprintf(resolution, sizeof resolution, "one phase relief of %zu × %zu cells of %.3g µm, %s, %.2f waves deep, over %.3g mm",
                  designed.structure.mapNx, designed.structure.mapNy, designed.aperture / designed.structure.mapNx * 1e6,
                  levelsWords(designed.levels).c_str(), s.metrics.at("depthWaves").get<double>(), designed.aperture * 1e3);
    assessDemo(run, designed, resolution, pool);
    return run;
}

// Demo I: colour from structure. A surface of gratings under several conditions, its main patch's
// response and colour, a transmissive sheet, a soap film, and the pigment beside each.
Result<DemoRun> structuralColor(const DemoInfo& info, const json& p, resonant::compute::ThreadPool* pool) {
    constexpr double deg = kPi / 180.0;
    DiffractiveDesign d = defaultColourDesign();
    d.colour.illuminant = p.at("light").get<std::string>();
    d.colour.period = p.at("period").get<double>() * 1e-6;
    d.colour.depth = p.at("depth").get<double>() * 1e-9;
    d.colour.profile = p.at("profile").get<std::string>();
    d.colour.coating = p.at("coating").get<std::string>();
    d.colour.lightAngle = p.at("lightAngle").get<double>() * deg;
    d.colour.viewAngle = p.at("viewAngle").get<double>() * deg;
    d.colour.sourceSize = p.at("sourceSize").get<double>() * deg;
    const double tilt = p.at("tilt").get<double>() * deg;
    if (Status v = validateDiffractiveDesign(d); !v) return Result<DemoRun>::failure(v.message());
    auto sim = simulateDiffractive(d, false, pool);
    if (!sim) return Result<DemoRun>::failure(sim.message());
    const DiffractiveSimulation& s = sim.value();
    DemoRun run;
    // The surface: four periods across, three groove orientations up.
    std::vector<ColourPatch> patches;
    for (double orientation : {0.0, 25.0 * deg, 90.0 * deg})
        for (double period : {0.8e-6, 1.0e-6, 1.2e-6, 1.5e-6}) patches.push_back({period, orientation});
    const std::string layout = " (periods 0.8, 1.0, 1.2, 1.5 µm left to right; grooves at 0°, 25° and 90° bottom to top)";
    struct Setting {
        std::string id, title;
        double light, view, tilt;
    };
    const double L = d.colour.lightAngle, V = d.colour.viewAngle;
    char text[200];
    std::vector<Setting> settings;
    std::snprintf(text, sizeof text, "The surface: light at %.0f°, seen from %.0f°", L / deg, V / deg);
    settings.push_back({"surface", text, L, V, 0.0});
    std::snprintf(text, sizeof text, "Seen from %.0f° instead", (V + 6.0 * deg) / deg);
    settings.push_back({"surface-view", text, L, V + 6.0 * deg, 0.0});
    std::snprintf(text, sizeof text, "The light at %.0f° instead", (L + 15.0 * deg) / deg);
    settings.push_back({"surface-light", text, L + 15.0 * deg, V, 0.0});
    std::snprintf(text, sizeof text, "The surface turned by %.0f°", tilt / deg);
    settings.push_back({"surface-turned", text, L, V, tilt});
    for (const Setting& st : settings) {
        auto view = colourSurfaceView(d, patches, 4, st.light, st.view, st.tilt, st.id, st.title + layout);
        if (!view) return Result<DemoRun>::failure(view.message());
        run.views.push_back(view.value());
    }
    // The main patch: its swatches against the pigment, its response, the light, its hue.
    for (const DemoView& v : s.views) run.views.push_back(v);
    // The colour shown is the spectrum integrated again, here, with the CIE functions.
    auto here = colourAt(d, L, V);
    if (!here) return Result<DemoRun>::failure(here.message());
    const optics::ColourResponse& r = here.value();
    optics::Xyz again{0.0, 0.0, 0.0};
    double y = 0.0;
    for (std::size_t k = 0; k < r.wavelengths.size(); ++k) {
        const optics::Xyz cmf = optics::colourMatching(r.wavelengths[k]);
        for (int i = 0; i < 3; ++i) again[i] += r.illuminant[k] * r.response[k] * cmf[i];
        y += r.illuminant[k] * cmf[1];
    }
    double consistency = 0.0;
    for (int i = 0; i < 3; ++i) consistency = std::max(consistency, std::abs(again[i] / y - r.xyz[i]));
    run.values["colourConsistency"] = consistency;
    const double predicted = r.predictedWavelength, dominant = r.dominantWavelength;
    run.values["dominantWavelength"] = dominant;
    run.values["predictedWavelength"] = predicted;
    run.values["gratingEquationError"] = predicted > 0.0 && dominant > 0.0 ? std::abs(dominant - predicted) / predicted : 1.0;
    run.values["hueShiftDegrees"] = s.metrics.at("angleShift").get<double>() / deg;
    run.values["pigmentHueShiftDegrees"] = s.metrics.at("pigmentAngleShift").get<double>() / deg;
    run.values["luminance"] = r.luminance;
    run.values["whiteLuminance"] = r.whiteLuminance;
    run.values["rgb"] = {r.rgb[0], r.rgb[1], r.rgb[2]};
    double cross = 1.0;
    if (s.metrics.at("crossCheck").is_array() && !s.metrics.at("crossCheck").empty()) {
        cross = 0.0;
        for (const json& o : s.metrics.at("crossCheck"))
            cross = std::max(cross, std::abs(o.at("wave").get<double>() - o.at("model").get<double>()));
    }
    run.values["crossCheckDifference"] = cross;
    measure(run, "dominant", "The main patch's colour: the centre of its seen spectrum", dominant * 1e9, "nm",
            predicted > 0.0 ? json(predicted * 1e9) : json(nullptr));
    measure(run, "luminance", "Its luminance, relative to the source seen directly", r.luminance, "",
            r.whiteLuminance > 0.0 ? json(r.whiteLuminance) : json(nullptr));
    measure(run, "hue-shift", "Hue change of the structure over the viewing angles", s.metrics.at("angleShift").get<double>() / deg, "°");
    measure(run, "pigment-shift", "Hue change of the matched pigment over the same angles", s.metrics.at("pigmentAngleShift").get<double>() / deg,
            "°", json(0.0));
    measure(run, "cross-check", "Largest difference of the colour model's efficiencies from the wave engine's (550 nm)", cross, "", json(0.0));
    // A transmissive sheet (PMMA) lit from straight behind, seen from 25°.
    DiffractiveDesign t = d;
    t.mode = "transmission";
    t.material = "pmma";
    t.colour.depth = p.at("transmissionDepth").get<double>() * 1e-9;
    t.colour.lightAngle = 0.0;
    t.colour.viewAngle = 25.0 * deg;
    t.colour.sourceSize = std::min(d.colour.sourceSize, 1.0 * deg);
    auto through = colourAt(t, 0.0, 25.0 * deg);
    if (!through) return Result<DemoRun>::failure(through.message());
    const double tPredicted = t.colour.period * std::sin(25.0 * deg);
    run.values["transmissionDominant"] = through.value().dominantWavelength;
    run.values["transmissionError"] = tPredicted > 380e-9 && tPredicted < 780e-9 && through.value().dominantWavelength > 0.0
                                          ? std::abs(through.value().dominantWavelength - tPredicted) / tPredicted
                                          : 0.0;
    measure(run, "transmission", "A transmissive PMMA sheet lit from behind, seen from 25°: the centre of its spectrum",
            through.value().dominantWavelength * 1e9, "nm", json(tPredicted * 1e9));
    auto sheet = simulateDiffractive(t, false, pool);
    if (!sheet) return Result<DemoRun>::failure(sheet.message());
    for (DemoView v : sheet.value().views)
        if (v.id == "colour-view") {
            v.id = "transmission-view";
            v.title = "A transmissive sheet lit from behind, seen from different angles (structure above, pigment below)";
            run.views.push_back(v);
        }
    // A soap film: colour by interference of its two faces.
    DiffractiveDesign f = d;
    f.colour.kind = "thin-film";
    f.colour.coating = "water";
    f.colour.depth = p.at("film").get<double>() * 1e-9;
    auto film = simulateDiffractive(f, false, pool);
    if (!film) return Result<DemoRun>::failure(film.message());
    for (DemoView v : film.value().views)
        if (v.id == "colour-view" || v.id == "response") {
            v.id = "film-" + v.id;
            v.title = (v.id == "film-colour-view" ? "A soap film seen from different angles (film above, pigment below)"
                                                  : "The soap film's reflectance at the design angles");
            run.views.push_back(v);
        }
    run.values["filmDominant"] = film.value().metrics.at("dominantWavelength");
    modelStatements(run, s.statements);
    modelStatements(run, {film.value().statements.size() > 1 ? film.value().statements[1] : std::string()});
    run.limitations = info.limitations;
    run.limitations.insert(run.limitations.end(), s.limitations.begin(), s.limitations.end());
    char resolution[240];
    std::snprintf(resolution, sizeof resolution, "a %s grating of %.3g µm, %.0f nm deep (the main patch)", d.colour.profile.c_str(),
                  d.colour.period * 1e6, d.colour.depth * 1e9);
    auto grating = colourGratingDesign(d);
    if (grating)
        assessDemo(run, grating.value(), resolution, pool);
    else
        run.feasibility = feasibilityNote(resolution) + " Why: " + grating.message() + ".";
    return run;
}

}  // namespace

// =============================================================================================

json DemoCriterion::toJson() const {
    json j = resonant::demo::toJson(criterion);
    j["passed"] = result.passed;
    j["message"] = result.message;
    if (result.value) j["value"] = *result.value;
    return j;
}

json DemoView::toJson(bool withValues) const {
    json j = {{"id", id}, {"title", title}, {"kind", kind}, {"method", method}, {"quantity", quantity}, {"unit", unit},
              {"normalization", normalization}, {"nx", nx}, {"ny", ny}, {"x0", x0}, {"dx", dx}, {"y0", y0}, {"dy", dy},
              {"xLabel", xLabel}, {"yLabel", yLabel}, {"minimum", minimum}, {"maximum", maximum}, {"logDecades", logDecades}};
    if (!labels.empty()) j["labels"] = labels;
    if (!reference.empty()) {
        j["reference"] = reference;
        j["referenceLabel"] = referenceLabel;
    }
    if (withValues || kind == "bars") j["values"] = values;
    if (withValues && !rgb.empty()) j["rgb"] = rgb;
    return j;
}

DemoView demoViewFromJson(const json& j) {
    DemoView v;
    if (!j.is_object()) return v;
    auto text = [&](const char* key) { return j.contains(key) && j[key].is_string() ? j[key].get<std::string>() : std::string(); };
    auto real = [&](const char* key) { return j.contains(key) && j[key].is_number() ? j[key].get<double>() : 0.0; };
    v.id = text("id");
    v.title = text("title");
    v.kind = text("kind");
    v.method = text("method");
    v.quantity = text("quantity");
    v.unit = text("unit");
    v.normalization = text("normalization");
    v.nx = j.contains("nx") && j["nx"].is_number_unsigned() ? j["nx"].get<std::size_t>() : 0;
    v.ny = j.contains("ny") && j["ny"].is_number_unsigned() ? j["ny"].get<std::size_t>() : 0;
    v.x0 = real("x0");
    v.dx = real("dx");
    v.y0 = real("y0");
    v.dy = real("dy");
    v.xLabel = text("xLabel");
    v.yLabel = text("yLabel");
    v.minimum = real("minimum");
    v.maximum = real("maximum");
    v.logDecades = j.contains("logDecades") && j["logDecades"].is_number_integer() ? j["logDecades"].get<int>() : 0;
    if (j.contains("values") && j["values"].is_array())
        for (const json& x : j["values"]) v.values.push_back(x.is_number() ? x.get<double>() : 0.0);
    if (j.contains("rgb") && j["rgb"].is_array())
        for (const json& c : j["rgb"])
            if (c.is_array() && c.size() == 3) v.rgb.push_back({c[0].get<double>(), c[1].get<double>(), c[2].get<double>()});
    if (j.contains("labels") && j["labels"].is_array())
        for (const json& l : j["labels"]) v.labels.push_back(l.is_string() ? l.get<std::string>() : std::string());
    if (j.contains("reference") && j["reference"].is_array())
        for (const json& x : j["reference"]) v.reference.push_back(x.is_number() ? x.get<double>() : 0.0);
    v.referenceLabel = text("referenceLabel");
    // A view whose values do not fill its grid is shown empty rather than read out of bounds.
    if (v.kind != "bars" && v.values.size() != v.nx * v.ny) v.values.clear();
    return v;
}

json DemoRun::toJson(bool withValues) const {
    json j = {{"id", id}, {"letter", letter}, {"title", title}, {"passed", passed}, {"seconds", seconds},
              {"measurements", measurements}, {"model", model}, {"manufacturing", manufacturing},
              {"feasibility", feasibility}, {"fabrication", fabrication}, {"limitations", limitations}, {"parameters", parameters}, {"values", values}};
    j["criteria"] = json::array();
    for (const DemoCriterion& c : criteria) j["criteria"].push_back(c.toJson());
    j["views"] = json::array();
    for (const DemoView& v : views) j["views"].push_back(v.toJson(withValues));
    return j;
}

json DemoInfo::toJson() const {
    return {{"id", id}, {"letter", letter}, {"title", title}, {"objective", objective}, {"explanation", explanation},
            {"phase", phase}, {"request", request}, {"available", available}, {"parameters", parameters},
            {"limitations", limitations}};
}

Result<std::vector<DemoInfo>> loadDemoCatalogue(const std::string& directory) {
    namespace fs = std::filesystem;
    const fs::path root(directory);
    std::ifstream catalogueFile(root / "catalog.json");
    if (!catalogueFile) return Result<std::vector<DemoInfo>>::failure("no Demo Studio catalogue in " + directory);
    json catalogue;
    try {
        catalogueFile >> catalogue;
    } catch (const std::exception& e) {
        return Result<std::vector<DemoInfo>>::failure(std::string("the Demo Studio catalogue cannot be read: ") + e.what());
    }
    std::vector<DemoInfo> demos;
    for (const json& entry : catalogue.value("demos", json::array())) {
        const std::string id = entry.value("id", std::string());
        std::ifstream file(root / id / "demo.json");
        if (!file) return Result<std::vector<DemoInfo>>::failure("demo " + id + " has no demo.json");
        json d;
        try {
            file >> d;
        } catch (const std::exception& e) {
            return Result<std::vector<DemoInfo>>::failure("demo " + id + ": " + e.what());
        }
        DemoInfo info;
        info.id = id;
        info.letter = d.value("letter", std::string());
        info.title = d.value("title", std::string());
        info.objective = d.value("objective", std::string());
        info.explanation = d.value("explanation", std::string());
        info.phase = d.value("phase", 1);
        info.request = d.value("request", std::string());
        info.parameters = d.value("parameters", json::object());
        info.limitations = d.value("limitations", std::vector<std::string>());
        for (const json& c : d.value("criteria", json::array())) {
            auto criterion = resonant::demo::criterionFromJson(c);
            if (!criterion) return Result<std::vector<DemoInfo>>::failure("demo " + id + ": " + criterion.message());
            if (Status valid = criterion.value().validate(); !valid)
                return Result<std::vector<DemoInfo>>::failure("demo " + id + ": " + valid.message());
            info.criteria.push_back(criterion.take());
        }
        info.directory = (root / id).string();
        info.available = id == "rainbow-signature" || id == "light-splitter" || id == "flat-lens" || id == "vortex-beam" ||
                         id == "sculpted-light" || id == "hidden-message" || id == "holographic-portrait" ||
                         id == "two-images-one-surface" || id == "structural-color";
        demos.push_back(std::move(info));
    }
    return demos;
}

const DemoInfo* findDemo(const std::vector<DemoInfo>& demos, const std::string& id) {
    for (const DemoInfo& d : demos)
        if (d.id == id || d.letter == id) return &d;
    return nullptr;
}

Result<DemoRun> runDemo(const DemoInfo& demo, const json& overrides, resonant::compute::ThreadPool* pool) {
    if (!demo.available)
        return Result<DemoRun>::failure("demonstration " + demo.letter + " (" + demo.title + ") arrives with " + demo.request +
                                        " (the prompt's phase " + std::to_string(demo.phase) + ")");
    auto parameters = effectiveParameters(demo, overrides);
    if (!parameters) return Result<DemoRun>::failure(parameters.message());
    const auto start = std::chrono::steady_clock::now();
    Result<DemoRun> result = Result<DemoRun>::failure("no calculation for demonstration " + demo.id);
    if (demo.id == "rainbow-signature")
        result = rainbowSignature(demo, parameters.value(), pool);
    else if (demo.id == "light-splitter")
        result = lightSplitter(demo, parameters.value(), pool);
    else if (demo.id == "flat-lens")
        result = flatLens(demo, parameters.value(), pool);
    else if (demo.id == "vortex-beam")
        result = vortexBeam(demo, parameters.value(), pool);
    else if (demo.id == "sculpted-light")
        result = sculptedLight(demo, parameters.value(), pool);
    else if (demo.id == "hidden-message")
        result = hiddenMessage(demo, parameters.value(), pool);
    else if (demo.id == "holographic-portrait")
        result = holographicPortrait(demo, parameters.value(), pool);
    else if (demo.id == "two-images-one-surface")
        result = twoImagesOneSurface(demo, parameters.value(), pool);
    else if (demo.id == "structural-color")
        result = structuralColor(demo, parameters.value(), pool);
    if (!result) return result;
    DemoRun run = result.take();
    run.id = demo.id;
    run.letter = demo.letter;
    run.title = demo.title;
    run.parameters = parameters.value();
    // The acceptance criteria read the manifest's computed values.
    const json manifest = {{"values", run.values}};
    for (const resonant::demo::VerificationCriterion& c : demo.criteria)
        run.criteria.push_back({c, resonant::demo::evaluateCriterion(c, manifest)});
    run.passed = !run.criteria.empty() &&
                 std::all_of(run.criteria.begin(), run.criteria.end(), [](const DemoCriterion& c) { return c.result.passed; });
    run.manufacturing = "Simulated only: no object has been made or measured for this demonstration.";
    run.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return run;
}

Status writeDemoRun(const DemoRun& run, const std::string& directory) {
    namespace fs = std::filesystem;
    std::error_code error;
    fs::create_directories(directory, error);
    if (error) return Status::failure("cannot create " + directory + ": " + error.message());
    {
        std::ofstream manifest(fs::path(directory) / "manifest.json");
        if (!manifest) return Status::failure("cannot write the manifest in " + directory);
        manifest << run.toJson(false).dump(2) << "\n";
    }
    {
        std::ofstream views(fs::path(directory) / "views.json");
        if (!views) return Status::failure("cannot write the views in " + directory);
        json all = json::array();
        for (const DemoView& v : run.views) all.push_back(v.toJson(true));
        views << all.dump() << "\n";
    }
    for (const DemoView& v : run.views) {
        if (v.ny < 2 || v.kind == "bars" || v.kind == "plot") continue;
        const std::string path = (fs::path(directory) / (v.id + ".png")).string();
        if (v.kind == "phase" || v.kind == "difference") {
            optics::Raster r(static_cast<int>(v.nx), static_cast<int>(v.ny));
            for (std::size_t k = 0; k < v.values.size(); ++k) r.v[k] = v.values[k];
            const double range = v.kind == "phase" ? kPi : std::max(std::max(std::abs(v.minimum), std::abs(v.maximum)), 1e-300);
            if (Status s = optics::writeDivergingPng(path, r, range); !s) return s;
        } else if (v.logDecades > 0) {
            optics::Raster r(static_cast<int>(v.nx), static_cast<int>(v.ny));
            const double top = std::max(v.maximum, 1e-300), floor = top * std::pow(10.0, -v.logDecades);
            for (std::size_t k = 0; k < v.values.size(); ++k)
                r.v[k] = std::log10(std::max(v.values[k], floor) / floor);
            if (Status s = optics::writeHeatmapPng(path, r, static_cast<double>(v.logDecades)); !s) return s;
        } else {
            optics::Raster r(static_cast<int>(v.nx), static_cast<int>(v.ny));
            for (std::size_t k = 0; k < v.values.size(); ++k) r.v[k] = v.values[k];
            if (Status s = optics::writeHeatmapPng(path, r, std::max(v.maximum, 1e-300)); !s) return s;
        }
    }
    return Status::success();
}

}  // namespace lumaforge
