#include "Playground.h"

#include "ColourDesign.h"
#include "DiffractiveDesign.h"
#include "HybridBench.h"
#include "compute/ThreadPool.h"
#include "optics/BroadbandWave.h"
#include "optics/DiffractiveStructure.h"
#include "optics/HybridOptics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/SpectralColour.h"
#include "optics/VectorRaster.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;

std::string format(const char* pattern, double a, double b = 0.0, double c = 0.0)
{
    char text[300];
    std::snprintf(text, sizeof text, pattern, a, b, c);
    return text;
}

optics::DiffractiveStructure structureOf(const PlaygroundSettings& s)
{
    optics::DiffractiveStructure d;
    d.designWavelength = s.designWavelength;
    d.period = s.period;
    d.orientation = s.orientation;
    d.phaseDepth = s.phaseDepth;
    if (s.element == "grating") {
        d.primitive = "linear-grating";
        d.profile = "binary";
    } else if (s.element == "blazed") {
        d.primitive = "blazed-grating";
    } else if (s.element == "crossed") {
        d.primitive = "crossed-grating";
        d.profile = "binary";
        d.period2 = s.period;
        d.orientation2 = s.orientation + kPi / 2.0;
    } else if (s.element == "radial") {
        d.primitive = "radial-grating";
        d.profile = "binary";
        // The period at the rim of the lit area.
        d.spokes = std::max(8, static_cast<int>(std::lround(kPi * s.aperture / s.period)));
    } else {
        d.primitive = "zone-plate";
        d.zonePlate.wavelength = s.designWavelength;
        d.zonePlate.focalLength = s.focalLength;
        d.zonePlate.aperture = s.aperture;
        d.zonePlate.zoneCount = 0;
        d.zonePlate.type = optics::ZonePlateType::BinaryPhase;
    }
    return d;
}

DiffractiveDesign designOf(const PlaygroundSettings& s)
{
    DiffractiveDesign d;
    d.goal = s.element == "zone-plate" ? "focus" : "custom";
    d.customStructure = true;
    d.structure = structureOf(s);
    d.wavelength = s.wavelength;
    d.incidence = s.incidence;
    d.material = s.material;
    d.aperture = s.aperture;
    d.focalLength = s.focalLength;
    d.levels = 0;
    return d;
}

// The view's columns from x = lo to hi (the observation direction's window).
void cropColumns(DemoView& v, double lo, double hi)
{
    if (v.nx == 0 || v.ny == 0)
        return;
    std::size_t i0 = 0, i1 = v.nx;
    while (i0 < v.nx && v.x0 + static_cast<double>(i0) * v.dx < lo) ++i0;
    while (i1 > i0 && v.x0 + static_cast<double>(i1 - 1) * v.dx > hi) --i1;
    if (i1 - i0 < 4)
        return;
    std::vector<double> values;
    values.reserve((i1 - i0) * v.ny);
    for (std::size_t j = 0; j < v.ny; ++j)
        for (std::size_t i = i0; i < i1; ++i)
            values.push_back(v.values[j * v.nx + i]);
    v.x0 += static_cast<double>(i0) * v.dx;
    v.nx = i1 - i0;
    v.values = std::move(values);
    finishView(v);
}

// The light on the lit area carried to the screen.
Result<PlaygroundResult> wave(const PlaygroundSettings& s, bool preview, resonant::compute::ThreadPool* pool, PlaygroundResult r)
{
    using R = Result<PlaygroundResult>;
    const DiffractiveDesign design = designOf(s);
    auto sim = simulateDiffractive(design, preview, pool);
    if (!sim)
        return R::failure(sim.message());
    const DiffractiveSimulation& d = sim.value();
    // The lit area on a grid fine enough for the structure: four samples across its finest
    // period (two and a half for the preview), at most 1024 a side (the lit area is then
    // narrowed, and the view says so).
    const optics::StructurePeriods periods = optics::structurePeriods(design.structure, 0.5 * s.aperture, 0.5 * s.aperture);
    double pitch = periods.periodic && periods.minPeriod > 0.0 ? periods.minPeriod / (preview ? 2.5 : 4.0) : s.aperture / 256.0;
    const std::size_t limit = preview ? 384 : 1024;
    double lit = s.aperture;
    std::size_t n = static_cast<std::size_t>(std::ceil(1.1 * lit / pitch / 2.0)) * 2;
    if (n > limit) {
        n = limit;
        lit = static_cast<double>(n) * pitch / 1.1;
    }
    optics::WaveGrid g;
    g.nx = g.ny = n;
    g.dx = g.dy = pitch;
    g.wavelength = s.wavelength;
    auto light = optics::planeWave(g, 1.0, std::sin(s.incidence), 0.0);
    if (!light)
        return R::failure(light.message());
    optics::Aperture disc;
    disc.width = lit;
    optics::applyAperture(light.value(), disc);
    const optics::ReferenceOpticalMaterial* material = optics::findReferenceOpticalMaterial(s.material);
    const double scale = optics::reliefPhaseScale(s.designWavelength, s.wavelength, optics::GratingMode::Transmission,
                                                  material ? material->model.index(s.designWavelength).real() : 1.5,
                                                  material ? material->model.index(s.wavelength).real() : 1.5, 1.0);
    auto after = optics::applyStructure(light.value(), design.structure, scale, 2);
    if (!after)
        return R::failure(after.message());
    r.views.push_back(intensityView("incident", "The incident light on the lit area", light.value(), "a plane wave through a disc"));
    // The screen: the single-transform Fresnel propagation when its output window (λz/dx) holds
    // the spreading light, the angular spectrum otherwise.
    optics::PropagationRequest request;
    request.distance = s.distance;
    request.pool = pool;
    request.acceptUnreliable = true;
    request.maxSamples = std::size_t(1) << 22;
    const double singleWindow = s.wavelength * s.distance / pitch;
    request.method = singleWindow >= 2.0 * 1.1 * lit ? optics::PropagationMethod::FresnelSingleTransform
                                                      : optics::PropagationMethod::AngularSpectrum;
    auto screen = optics::propagate(after.value(), request);
    if (!screen)
        return R::failure(screen.message());
    DemoView screenView = intensityView("screen", format("The screen at %.0f mm", s.distance * 1e3), screen.value().field,
                                        screen.value().model.method);
    if (s.coherence == "partial") {
        // The broadband, extended light: the incoherent sum over its spectrum and its disc, each
        // plane wave propagated by the same method and resampled onto the coherent screen's grid.
        auto spectrum = illuminantSpectrum(s.light);
        if (!spectrum)
            return R::failure(spectrum.message());
        auto samples = optics::partiallyCoherentSamples(spectrum.value(), preview ? 5 : 9, s.sourceSize, s.sourceSize > 0.0 ? 1 : 0);
        if (!samples)
            return R::failure(samples.message());
        const optics::WaveField& common = screen.value().field;
        const std::size_t cells = common.nx * common.ny;
        std::vector<double> wavelengths;
        std::vector<optics::Raster> rasters;
        std::vector<double> total(cells, 0.0);
        for (const optics::IncoherentSample& q : samples.value()) {
            optics::WaveGrid gq = g;
            gq.wavelength = q.wavelength;
            auto wave = optics::planeWave(gq, 1.0, std::sin(s.incidence) + q.alpha, q.beta);
            if (!wave)
                return R::failure(wave.message());
            optics::applyAperture(wave.value(), disc);
            const double sq = optics::reliefPhaseScale(s.designWavelength, q.wavelength, optics::GratingMode::Transmission,
                                                       material ? material->model.index(s.designWavelength).real() : 1.5,
                                                       material ? material->model.index(q.wavelength).real() : 1.5, 1.0);
            auto through = optics::applyStructure(wave.value(), design.structure, sq, 2);
            if (!through)
                return R::failure(through.message());
            optics::PropagationRequest rq = request;
            rq.method = request.method;
            auto out = optics::propagate(through.value(), rq);
            if (!out)
                return R::failure(out.message());
            const optics::WaveField& f = out.value().field;
            // Bilinear resampling of the irradiance onto the common screen.
            std::size_t slot = 0;
            while (slot < wavelengths.size() && std::abs(wavelengths[slot] - q.wavelength) > 1e-15)
                ++slot;
            if (slot == wavelengths.size()) {
                wavelengths.push_back(q.wavelength);
                rasters.emplace_back(static_cast<int>(common.nx), static_cast<int>(common.ny), 0.0);
            }
            for (std::size_t j = 0; j < common.ny; ++j)
                for (std::size_t i = 0; i < common.nx; ++i) {
                    const double fx = (common.x(i) - f.x(0)) / f.dx, fy = (common.y(j) - f.y(0)) / f.dy;
                    if (fx < 0.0 || fy < 0.0 || fx > static_cast<double>(f.nx - 1) || fy > static_cast<double>(f.ny - 1))
                        continue;
                    const std::size_t i0 = std::min(f.nx - 2, static_cast<std::size_t>(fx)), j0 = std::min(f.ny - 2, static_cast<std::size_t>(fy));
                    const double u = fx - static_cast<double>(i0), v = fy - static_cast<double>(j0);
                    const double value = (1 - u) * (1 - v) * std::norm(f.at(i0, j0)) + u * (1 - v) * std::norm(f.at(i0 + 1, j0)) +
                                         (1 - u) * v * std::norm(f.at(i0, j0 + 1)) + u * v * std::norm(f.at(i0 + 1, j0 + 1));
                    total[j * common.nx + i] += q.weight * value;
                    rasters[slot].at(static_cast<int>(i), static_cast<int>(j)) += q.weight * value;
                }
        }
        optics::WaveField summed = common;
        for (std::size_t k = 0; k < cells; ++k)
            summed.u[k] = std::sqrt(total[k]);
        screenView = intensityView("screen", format("The screen at %.0f mm in ", s.distance * 1e3) + s.light +
                                                 format(" (%.2f° across), the irradiances summed", 2.0 * s.sourceSize * 180.0 / kPi),
                                   summed, screen.value().model.method + ", summed incoherently over the light's spectrum and disc");
        const optics::ColorImage picture = optics::colourPicture(rasters, wavelengths, optics::spectrumXyz(spectrum.value()));
        DemoView colour = screenView;
        colour.id = "screen-colour";
        colour.title = "The colours on the screen";
        colour.kind = "colour";
        colour.quantity = "colour";
        colour.unit = "sRGB";
        colour.normalization = "white-balanced to the light; the brightest cell's largest component at 1";
        colour.values.clear();
        colour.rgb.clear();
        // The intensity view may be cropped: the colour view follows its grid.
        const std::size_t cx = (common.nx - screenView.nx) / 2, cy = (common.ny - screenView.ny) / 2;
        auto encode = [](double v) {
            v = std::clamp(v, 0.0, 1.0);
            return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
        };
        for (std::size_t j = 0; j < screenView.ny; ++j)
            for (std::size_t i = 0; i < screenView.nx; ++i) {
                const int pi = static_cast<int>(i + cx), pj = static_cast<int>(j + cy);
                colour.rgb.push_back({encode(picture.channel(pi, pj, 0)), encode(picture.channel(pi, pj, 1)), encode(picture.channel(pi, pj, 2))});
                colour.values.push_back(picture.luminance(pi, pj));
            }
        finishView(colour);
        r.views.push_back(screenView);
        r.views.push_back(colour);
        const optics::CoherenceEstimate coherence = optics::coherenceOf(spectrum.value(), s.sourceSize);
        r.statements.push_back(coherence.statement);
        r.statements.push_back(format("The partially coherent screen: %.0f plane waves (%.0f wavelengths × the source's disc), each "
                                      "propagated coherently, their irradiances summed with their shares of the power; no phase is kept "
                                      "or claimed.",
                                      static_cast<double>(samples.value().size()), static_cast<double>(wavelengths.size())));
        r.values["coherenceLength"] = coherence.coherenceLength;
        r.values["coherenceWidth"] = coherence.coherenceWidth;
        r.values["samples"] = samples.value().size();
    } else {
        r.views.push_back(screenView);
    }
    for (DemoView v : d.views) {
        if (v.id == "far-field" && std::abs(s.observation) > 1e-9) {
            // Centred on the observation direction, ±0.4 in sin θ around it.
            const double c = std::sin(s.observation);
            cropColumns(v, c - 0.4, c + 0.4);
            v.title += format(" (around %.1f°, the observation direction)", s.observation * 180.0 / kPi);
        }
        r.views.push_back(v);
    }
    r.statements.insert(r.statements.begin(), d.statements.begin(), d.statements.end());
    r.statements.push_back("The screen: " + screen.value().model.method + "; " + screen.value().model.validity);
    if (!screen.value().diagnostics.reliable)
        for (const optics::PropagationCheck& c : screen.value().diagnostics.checks)
            if (!c.passed)
                r.statements.push_back("Screen check not met (" + c.id + "): " + c.detail);
    if (lit < s.aperture)
        r.statements.push_back(format("The screen view lights %.3g mm of the %.3g mm area: the structure's finest period needs more "
                                      "samples than the bench computes over the whole area.",
                                      lit * 1e3, s.aperture * 1e3));
    if (s.element == "zone-plate")
        r.statements.push_back("The zone plate is a binary phase plate: its depth is π at its design wavelength.");
    r.values.update(json{{"figure", {{"name", d.figureName}, {"value", d.figure}}},
                         {"phaseScale", scale},
                         {"screenMethod", screen.value().model.method},
                         {"screenPitch", screen.value().field.dx}});
    r.values["figure"]["reference"] = d.figureReference >= 0.0 ? json(d.figureReference) : json(nullptr);
    json orders = json::array();
    for (const DiffractiveOrder& o : d.orders) {
        json j = {{"mx", o.mx}, {"my", o.my}, {"efficiency", o.efficiency}, {"propagating", o.propagating}};
        if (o.propagating)
            j["angleX"] = o.angleX;
        orders.push_back(j);
    }
    r.values["orders"] = orders;
    if (d.goal == "focus")
        r.values["focus"] = {{"focalLength", d.focalLength}, {"spotRadius", d.spotRadius}};
    r.summary = d.summary;
    return r;
}

// Rays bent by the local grating equation.
Result<PlaygroundResult> geometric(const PlaygroundSettings& s, bool preview, PlaygroundResult r)
{
    const optics::DiffractiveStructure structure = structureOf(s);
    const int side = preview ? 25 : 51;
    struct Hit {
        double x, y;
        int m;
    };
    std::vector<Hit> hits;
    std::size_t rays = 0;
    const double alphaIn = std::sin(s.incidence);
    for (int j = 0; j < side; ++j)
        for (int i = 0; i < side; ++i) {
            const double x = (static_cast<double>(i) / (side - 1) - 0.5) * s.aperture;
            const double y = (static_cast<double>(j) / (side - 1) - 0.5) * s.aperture;
            if (std::hypot(x, y) > 0.5 * s.aperture)
                continue;
            ++rays;
            const optics::StructurePoint p = optics::evaluateStructure(structure, x, y);
            for (int m = -1; m <= 1; ++m) {
                if (m != 0 && !(p.localPeriod > 0.0))
                    continue;
                const double f = m == 0 ? 0.0 : static_cast<double>(m) * s.wavelength / p.localPeriod;
                const double a = alphaIn + f * std::cos(p.localOrientation), b = f * std::sin(p.localOrientation);
                if (a * a + b * b >= 1.0)
                    continue;
                const double c = std::sqrt(1.0 - a * a - b * b);
                hits.push_back({x + s.distance * a / c, y + s.distance * b / c, m});
            }
        }
    // The screen centred on the observation direction; it holds every ray when that is the axis,
    // and ±0.4 rad around the direction otherwise.
    const double centre = s.distance * std::tan(s.observation);
    double half = 0.55 * s.aperture;
    for (const Hit& h : hits)
        half = std::max(half, 1.05 * std::max(std::abs(h.x - centre), std::abs(h.y)));
    if (std::abs(s.observation) > 1e-9)
        half = std::min(half, std::max(0.55 * s.aperture, s.distance * std::tan(0.4)));
    const std::size_t cells = preview ? 120 : 240;
    DemoView v;
    v.id = "screen";
    v.title = format("The screen at %.0f mm: where the rays land", s.distance * 1e3);
    v.kind = "intensity";
    v.method = "geometric rays: the local grating equation sends each ray into the orders −1, 0 and +1";
    v.quantity = "ray density";
    v.unit = "relative";
    v.normalization = "rays per cell relative to the densest; each ray one unit (geometric optics gives no efficiencies)";
    v.nx = v.ny = cells;
    v.dx = v.dy = 2.0 * half / static_cast<double>(cells) * 1e3;
    v.x0 = (centre - half + 0.5 * 2.0 * half / static_cast<double>(cells)) * 1e3;
    v.y0 = (-half + 0.5 * 2.0 * half / static_cast<double>(cells)) * 1e3;
    v.xLabel = "x [mm]";
    v.yLabel = "y [mm]";
    v.values.assign(cells * cells, 0.0);
    for (const Hit& h : hits) {
        const long i = static_cast<long>(std::floor((h.x - centre + half) / (2.0 * half) * static_cast<double>(cells)));
        const long j = static_cast<long>(std::floor((h.y + half) / (2.0 * half) * static_cast<double>(cells)));
        if (i >= 0 && j >= 0 && i < static_cast<long>(cells) && j < static_cast<long>(cells))
            v.values[static_cast<std::size_t>(j) * cells + static_cast<std::size_t>(i)] += 1.0;
    }
    const double peak = *std::max_element(v.values.begin(), v.values.end());
    for (double& x : v.values)
        x /= std::max(peak, 1.0);
    finishView(v);
    r.views.push_back(v);
    r.values = {{"rays", rays}, {"landed", hits.size()}};
    const optics::StructurePoint probe = optics::evaluateStructure(structure, 0.25 * s.aperture, 0.0);
    if (probe.localPeriod > 0.0) {
        const double a = alphaIn + s.wavelength / probe.localPeriod * std::cos(probe.localOrientation);
        r.values["firstOrderAngle"] = std::abs(a) < 1.0 ? json(std::asin(a)) : json(nullptr);
    }
    r.statements.push_back("Geometric optics: each ray leaves along the local grating equation, sin θ = sin θi + mλ/Λ, for the "
                           "orders −1, 0 and +1. It gives the directions, not how much light each order carries nor the interference "
                           "that shapes each spot: switch to wave optics for those.");
    r.summary = format("%.0f rays traced; each lands in up to three places (the orders −1, 0, +1).", static_cast<double>(rays));
    return r;
}

// Rays and waves coupled by the engine's hybrid coordinator.
Result<PlaygroundResult> hybrid(const PlaygroundSettings& s, bool preview, resonant::compute::ThreadPool* pool, PlaygroundResult r)
{
    using R = Result<PlaygroundResult>;
    if (s.element == "grating" || s.element == "blazed") {
        // Coupling 1: the grating's orders as the engine's sources, traced to the screen.
        HybridAssembly a;
        a.name = "Playground";
        a.model = "rays";
        a.light.kind = s.coherence == "partial" ? s.light : "laser";
        a.light.wavelength = s.wavelength;
        a.light.waist = std::max(20e-6, 0.5 * s.aperture);
        a.light.diameter = std::max(0.1e-3, s.aperture);
        a.light.angle = s.incidence;
        HybridComponent plate;
        plate.id = "plate";
        plate.name = "The grating";
        plate.distance = 0.01;
        plate.diameter = std::max(0.5e-3, 4.0 * s.aperture);
        plate.material = s.material;
        plate.period = s.period;
        plate.orientation = s.orientation;
        plate.profile = s.element == "blazed" ? "blazed" : "binary";
        plate.phaseDepth = std::max(1e-6, s.phaseDepth);
        plate.designWavelength = s.designWavelength;
        a.components = {plate};
        a.screen.distance = 0.01 + s.distance;
        // The screen holds the first orders at the design wavelength, at least.
        const double reach = s.distance * std::tan(std::asin(std::min(0.95, s.wavelength / s.period + std::abs(std::sin(s.incidence)))));
        a.screen.size = std::clamp(2.6 * reach + 2.0 * s.aperture, 1e-3, 0.5);
        a.screen.cells = preview ? 128 : 256;
        auto sim = simulateHybrid(a, preview, pool);
        if (!sim)
            return R::failure(sim.message());
        r.views = sim.value().views;
        r.statements = sim.value().statements;
        r.statements.insert(r.statements.end(), sim.value().limitations.begin(), sim.value().limitations.end());
        r.values = sim.value().values;
        r.values["spots"] = sim.value().toJson().at("spots");
        r.summary = sim.value().summary;
        return r;
    }
    // Coupling 2: the laser's field through the structure, returned as a field and as rays.
    if (s.coherence == "partial")
        return R::failure("the coherent coupling takes a laser: for this structure choose coherent light (an LED or the sun carries no "
                          "phase to keep), or a linear or blazed grating, whose orders the ray coupling carries in any light");
    if (std::abs(s.incidence) > 1e-12)
        return R::failure("the coherent coupling takes the laser along the axis: set the illumination angle to 0");
    optics::CoherentBeamInput in;
    in.wavelength = s.wavelength;
    in.waist = std::max(20e-6, 0.35 * s.aperture);
    in.before = {{"space", 0.0, 0.0, 0.0}};
    in.element = structureOf(s);
    in.material = s.material;
    const optics::StructurePeriods periods = optics::structurePeriods(in.element, 0.5 * s.aperture, 0.5 * s.aperture);
    const double pitch = periods.periodic && periods.minPeriod > 0.0 ? periods.minPeriod / 4.0 : s.aperture / 256.0;
    std::size_t n = static_cast<std::size_t>(std::ceil(1.3 * s.aperture / pitch / 2.0)) * 2;
    n = std::clamp<std::size_t>(n, 128, preview ? 512 : 1024);
    in.samples = n;
    in.pitch = std::max(pitch, 1.3 * s.aperture / static_cast<double>(n));
    in.observation = s.distance;
    in.rays = true;
    in.rayStride = std::max<std::size_t>(2, n / 64);
    auto c = optics::coherentBeamThroughElement(in, pool);
    if (!c)
        return R::failure(c.message());
    const optics::CoherentCoupling& cc = c.value();
    r.views.push_back(intensityView("incident", "The laser's beam at the structure", cc.incident, "a Gaussian beam"));
    r.views.push_back(intensityView("screen", format("The field at %.0f mm", s.distance * 1e3), cc.observed,
                                    cc.methods.empty() ? std::string() : cc.methods.back()));
    // The rays drawn from the field: where each lands on a screen as far again behind.
    DemoView rays;
    rays.id = "rays";
    rays.title = format("The field as rays: where they reach a screen %.0f mm further", s.distance * 1e3);
    rays.kind = "map";
    rays.method = "coupling 2: rays from the field's local spatial frequencies (the local plane-wave decomposition)";
    rays.quantity = "power";
    rays.unit = "relative";
    rays.normalization = "relative to the brightest cell";
    const std::size_t m = 128;
    double half = 0.0;
    for (const optics::FieldRay& ray : cc.rays)
        half = std::max({half, std::abs(ray.origin.x() + s.distance * ray.direction.x() / ray.direction.z()),
                         std::abs(ray.origin.y() + s.distance * ray.direction.y() / ray.direction.z())});
    half = std::max(half * 1.05, 1e-4);
    rays.nx = rays.ny = m;
    rays.dx = rays.dy = 2.0 * half / static_cast<double>(m) * 1e3;
    rays.x0 = rays.y0 = (-half + 0.5 * rays.dx * 1e-3) * 1e3;
    rays.xLabel = "x [mm]";
    rays.yLabel = "y [mm]";
    rays.values.assign(m * m, 0.0);
    for (const optics::FieldRay& ray : cc.rays) {
        const double x = ray.origin.x() + s.distance * ray.direction.x() / ray.direction.z();
        const double y = ray.origin.y() + s.distance * ray.direction.y() / ray.direction.z();
        const long i = static_cast<long>((x + half) / (2.0 * half) * m), j = static_cast<long>((y + half) / (2.0 * half) * m);
        if (i >= 0 && j >= 0 && i < static_cast<long>(m) && j < static_cast<long>(m))
            rays.values[static_cast<std::size_t>(j) * m + static_cast<std::size_t>(i)] += ray.power;
    }
    const double top = *std::max_element(rays.values.begin(), rays.values.end());
    for (double& v : rays.values)
        v /= std::max(top, 1e-300);
    finishView(rays);
    r.views.push_back(rays);
    r.statements = cc.statements;
    r.statements.push_back("The rays carry power and direction only: where the field's light crosses (speckle, a focus, a dark core) "
                           "they are left out, and they do not interfere where they meet again.");
    r.values = {{"rays", cc.rays.size()},
                {"raysLeftOut", cc.raysLeftOut},
                {"incident", cc.incidentPower},
                {"transmitted", cc.transmittedPower},
                {"observed", cc.observedPower}};
    r.summary = format("The laser's field through the structure, returned as %.0f rays (%.0f samples where the field varies too fast "
                       "for a local plane wave are left out).",
                       static_cast<double>(cc.rays.size()), static_cast<double>(cc.raysLeftOut));
    return r;
}

}  // namespace

json PlaygroundSettings::toJson() const
{
    return {{"element", element},   {"optics", optics},         {"period", period},
            {"orientation", orientation}, {"focalLength", focalLength}, {"wavelength", wavelength},
            {"designWavelength", designWavelength}, {"incidence", incidence}, {"observation", observation},
            {"phaseDepth", phaseDepth}, {"material", material},   {"distance", distance},
            {"aperture", aperture},  {"coherence", coherence}, {"light", light}, {"sourceSize", sourceSize}};
}

Result<PlaygroundSettings> playgroundSettingsFromJson(const json& j, const PlaygroundSettings& base)
{
    using R = Result<PlaygroundSettings>;
    if (!j.is_object())
        return R::failure("the Playground's settings are a JSON object");
    PlaygroundSettings s = base;
    for (auto [key, target] : std::initializer_list<std::pair<const char*, std::string*>>{
             {"element", &s.element}, {"optics", &s.optics}, {"material", &s.material}, {"coherence", &s.coherence},
             {"light", &s.light}}) {
        if (!j.contains(key))
            continue;
        if (!j[key].is_string())
            return R::failure(std::string("'") + key + "' must be a string");
        *target = j[key].get<std::string>();
    }
    for (auto [key, target] : std::initializer_list<std::pair<const char*, double*>>{
             {"period", &s.period},
             {"orientation", &s.orientation},
             {"focalLength", &s.focalLength},
             {"wavelength", &s.wavelength},
             {"designWavelength", &s.designWavelength},
             {"incidence", &s.incidence},
             {"observation", &s.observation},
             {"phaseDepth", &s.phaseDepth},
             {"distance", &s.distance},
             {"aperture", &s.aperture},
             {"sourceSize", &s.sourceSize}}) {
        if (!j.contains(key))
            continue;
        if (!j[key].is_number())
            return R::failure(std::string("'") + key + "' must be a number");
        *target = j[key].get<double>();
    }
    const std::vector<std::string> elements = {"grating", "blazed", "crossed", "radial", "zone-plate"};
    if (std::find(elements.begin(), elements.end(), s.element) == elements.end())
        return R::failure("the element is grating, blazed, crossed, radial or zone-plate");
    if (s.optics != "wave" && s.optics != "geometric" && s.optics != "hybrid")
        return R::failure("the optics are wave, geometric or hybrid");
    if (s.coherence != "coherent" && s.coherence != "partial")
        return R::failure("the light is coherent (a laser) or partial (an LED, a lamp or the sun)");
    if (s.coherence == "partial" && s.light != "white-led" && s.light != "sunlight" && s.light != "halogen-lamp")
        return R::failure("partially coherent light is a white LED, sunlight or a halogen lamp");
    if (!(s.sourceSize >= 0.0 && s.sourceSize <= 0.05))
        return R::failure("the source's angular radius is between 0 and 0.05 rad (2.9°)");
    if (!optics::findReferenceOpticalMaterial(s.material))
        return R::failure("unknown material '" + s.material + "'");
    if (!(s.period >= 0.5e-6 && s.period <= 1e-3))
        return R::failure("the period must be between 0.5 µm and 1 mm");
    if (!(s.wavelength >= 380e-9 && s.wavelength <= 2e-6) || !(s.designWavelength >= 380e-9 && s.designWavelength <= 2e-6))
        return R::failure("the wavelengths must be between 380 nm and 2 µm");
    if (!(std::abs(s.incidence) <= 1.0) || !(std::abs(s.observation) <= 1.4))
        return R::failure("the illumination angle must be within ±57° and the observation within ±80°");
    if (!(s.phaseDepth >= 0.0 && s.phaseDepth <= 4.0 * kPi))
        return R::failure("the phase depth must be between 0 and 4π");
    if (!(s.distance >= 1e-4 && s.distance <= 10.0))
        return R::failure("the screen's distance must be between 0.1 mm and 10 m");
    if (!(s.aperture >= 20e-6 && s.aperture <= 5e-3))
        return R::failure("the lit area must be between 20 µm and 5 mm across");
    if (!(s.focalLength >= 1e-3 && s.focalLength <= 2.0))
        return R::failure("the focal length must be between 1 mm and 2 m");
    return s;
}

const std::vector<PlaygroundPreset>& playgroundPresets()
{
    static const std::vector<PlaygroundPreset> list = [] {
        std::vector<PlaygroundPreset> l;
        PlaygroundSettings s;
        s.element = "grating";
        s.period = 8e-6;
        l.push_back({"splitter", "Split a laser beam",
                     "A binary grating of depth π: the straight-through beam vanishes and two equal beams appear. Change the phase depth "
                     "and watch the centre spot return.",
                     s});
        s = PlaygroundSettings{};
        s.element = "grating";
        s.period = 2e-6;
        s.phaseDepth = 2.0;
        l.push_back({"colours", "Colours bend differently",
                     "A fine grating bends red light more than blue. Change the wavelength and watch the first orders move outwards.", s});
        s = PlaygroundSettings{};
        s.element = "blazed";
        s.period = 5e-6;
        s.phaseDepth = 2.0 * kPi;
        l.push_back({"blazed", "All the light into one order",
                     "A sawtooth (blazed) relief sends the light into its first order. Move the wavelength away from 633 nm and the other "
                     "orders return.",
                     s});
        s = PlaygroundSettings{};
        s.element = "zone-plate";
        s.focalLength = 0.05;
        s.distance = 0.05;
        s.aperture = 1.2e-3;  // eleven zones at 633 nm
        l.push_back({"flat-lens", "A flat lens",
                     "Rings of a zone plate bring the light to a focus. Move the screen nearer or farther and watch the spot grow.", s});
        s = PlaygroundSettings{};
        s.element = "crossed";
        s.period = 6e-6;
        l.push_back({"grid", "A grid of spots", "Two gratings at right angles divide the light into a grid of beams.", s});
        return l;
    }();
    return list;
}

json PlaygroundResult::toJson(bool withValues) const
{
    json list = json::array();
    for (const DemoView& v : views)
        list.push_back(v.toJson(withValues));
    return {{"optics", optics}, {"preview", preview}, {"views", list}, {"values", values}, {"statements", statements},
            {"summary", summary}, {"seconds", seconds}};
}

Result<PlaygroundResult> computePlayground(const PlaygroundSettings& input, bool preview, resonant::compute::ThreadPool* pool)
{
    using R = Result<PlaygroundResult>;
    auto checked = playgroundSettingsFromJson(json::object(), input);
    if (!checked)
        return R::failure(checked.message());
    const PlaygroundSettings& s = checked.value();
    const auto start = std::chrono::steady_clock::now();
    PlaygroundResult r;
    r.optics = s.optics;
    r.preview = preview;
    Result<PlaygroundResult> out = R::failure("");
    if (s.optics == "hybrid")
        out = hybrid(s, preview, pool, r);
    else if (s.optics == "geometric")
        out = geometric(s, preview, r);
    else
        out = wave(s, preview, pool, r);
    if (out)
        out.value().seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return out;
}

}  // namespace lumaforge
