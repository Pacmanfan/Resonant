#include "DiffractiveDesign.h"

#include "ColourDesign.h"
#include "ConditionDesign.h"

#include "HologramPictures.h"

#include "compute/ThreadPool.h"
#include "dsp/FourierTransform.h"
#include "optics/GratingOptics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/WaveFieldAnalysis.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"
#include "optics/ZonePlate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace optics = resonant::optics;
namespace fab = resonant::fabrication;
namespace dsp = resonant::dsp;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kDegree = kPi / 180.0;

std::string format(const char* pattern, double a, double b = 0.0, double c = 0.0, double d = 0.0)
{
    char text[400];
    std::snprintf(text, sizeof text, pattern, a, b, c, d);
    return text;
}

bool near(double a, double b, double tolerance = 1e-9) { return std::abs(a - b) <= tolerance * std::max(1.0, std::abs(b)); }

bool axisAligned(double angle, double target) { return std::abs(std::remainder(angle - target, kPi)) < 1e-9; }

// An amplitude structure (or an amplitude zone plate) is a mask, not a relief.
bool isMask(const optics::DiffractiveStructure& s)
{
    if (s.modulation == "amplitude")
        return true;
    if (s.primitive == "zone-plate" && s.zonePlate.type == optics::ZonePlateType::BinaryAmplitude)
        return true;
    if (s.primitive == "phase-map" && !s.amplitudeMap.empty())  // a complex or an amplitude hologram
        return true;
    for (const optics::DiffractiveStructure& c : s.children)
        if (isMask(c))
            return true;
    return false;
}

// The discrete levels the design has (0: continuous): what its relief is made of.
int designLevels(const optics::DiffractiveStructure& s)
{
    if (s.primitive == "binary-relief")
        return 2;
    if (s.primitive == "multilevel-relief")
        return s.levels;
    if (s.primitive == "continuous-relief" || s.primitive == "phase-map" || s.primitive == "composite")
        return 0;
    if (s.primitive == "zone-plate")
        return s.zonePlate.type == optics::ZonePlateType::BinaryPhase  ? 2
               : s.zonePlate.type == optics::ZonePlateType::Multilevel ? s.zonePlate.levels
                                                                        : 0;
    if (s.primitive == "blazed-grating")
        return 0;
    return s.profile == "binary" ? 2 : s.profile == "multilevel" ? s.levels : 0;
}

// The finest local period over the aperture that more than 0.5 % of it has (the grid may leave
// the rest, such as a radial grating's converging centre, undersampled: sampleStructure allows 1 %).
double robustMinPeriod(const optics::DiffractiveStructure& s, double halfWidth, double halfHeight)
{
    std::vector<double> periods;
    const int n = 129;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const double x = s.centreX + halfWidth * (2.0 * i / (n - 1) - 1.0), y = s.centreY + halfHeight * (2.0 * j / (n - 1) - 1.0);
            const optics::StructurePoint p = optics::evaluateStructure(s, x, y);
            if (p.inside && p.localPeriod > 0.0)
                periods.push_back(p.localPeriod);
        }
    if (periods.empty())
        return 0.0;
    std::sort(periods.begin(), periods.end());
    return periods[std::min(periods.size() - 1, static_cast<std::size_t>(0.005 * static_cast<double>(n * n)))];
}

optics::GratingMode gratingMode(const DiffractiveDesign& d)
{
    return d.mode == "reflection" ? optics::GratingMode::Reflection : optics::GratingMode::Transmission;
}

// ---------------------------------------------------------------------------------------------
// Periodicity: a structure periodic along x (and along y, or uniform in y) is simulated on a tile
// of whole periods, its orders read from the Fourier coefficients of the sampled transmission.

struct Periodicity {
    double px = 0.0, py = 0.0;  // px > 0: periodic along x; py: along y (0: uniform in y)
    int levels = 0;             // the staircase steps a period (0: none)
    bool periodic() const { return px > 0.0; }
};

Periodicity periodicity(const optics::DiffractiveStructure& s)
{
    Periodicity p;
    if (s.region != "all")
        return p;
    if (s.primitive == "linear-grating" || s.primitive == "blazed-grating") {
        if (axisAligned(s.orientation, 0.0))
            p.px = s.period;
        if (s.profile == "multilevel")
            p.levels = s.levels;
    } else if (s.primitive == "crossed-grating" || s.primitive == "periodic-2d") {
        if (axisAligned(s.orientation, 0.0) && axisAligned(s.orientation2, kPi / 2.0)) {
            p.px = s.period;
            p.py = s.period2;
        }
        if (s.profile == "multilevel")
            p.levels = s.levels;
    } else if ((s.primitive == "binary-relief" || s.primitive == "multilevel-relief" || s.primitive == "continuous-relief") &&
               s.children.size() == 1) {
        p = periodicity(s.children[0]);
        if (s.primitive == "binary-relief")
            p.levels = 2;
        else if (s.primitive == "multilevel-relief")
            p.levels = s.levels;
    }
    return p;
}

// The closed-form scalar efficiencies of a simple linear profile (GratingOptics), or none.
std::optional<std::vector<double>> closedForm1D(const optics::DiffractiveStructure& s, double scale, double wavelength, int maxOrder)
{
    using optics::GratingProfile;
    optics::LinearGrating g;
    g.period = s.period;
    g.dutyCycle = s.dutyCycle;
    g.levels = s.levels;
    const double phase = s.phaseDepth * scale;
    if (s.primitive == "blazed-grating" || s.profile == "blazed") {
        if (s.modulation != "phase")
            return std::nullopt;
        g.profile = GratingProfile::Blazed;
    } else if (s.profile == "binary") {
        g.profile = s.modulation == "phase" ? GratingProfile::BinaryPhase : GratingProfile::BinaryAmplitude;
    } else if (s.profile == "sinusoidal" && s.modulation == "phase") {
        g.profile = GratingProfile::SinusoidalPhase;
    } else if (s.profile == "multilevel" && s.modulation == "phase" && near(phase, kTwoPi)) {
        g.profile = GratingProfile::Multilevel;
    } else {
        return std::nullopt;
    }
    optics::GratingConditions c;
    c.wavelength = wavelength;
    c.nStructure = 1.5;
    c.nIncident = c.nExit = 1.0;
    g.depth = optics::depthForPhase(phase, wavelength, optics::GratingMode::Transmission, c.nStructure, c.nExit);
    std::vector<double> out(static_cast<std::size_t>(2 * maxOrder + 1), 0.0);
    for (const optics::GratingOrder& o : optics::gratingOrders(g, c, maxOrder))
        out[static_cast<std::size_t>(o.m + maxOrder)] = o.efficiency;
    return out;
}

// The reference of a periodic structure's order (mx, my), or < 0 when no closed form applies.
double orderReference(const optics::DiffractiveStructure& s, double scale, double wavelength, int mx, int my)
{
    const int maxOrder = std::max(std::abs(mx), std::abs(my));
    if (s.primitive == "linear-grating" || s.primitive == "blazed-grating") {
        if (my != 0)
            return 0.0;
        const auto eta = closedForm1D(s, scale, wavelength, maxOrder);
        return eta ? (*eta)[static_cast<std::size_t>(mx + maxOrder)] : -1.0;
    }
    if (s.primitive == "crossed-grating") {
        // The transmissions multiply: each order is the product of the two gratings' orders.
        optics::DiffractiveStructure second = s;
        second.period = s.period2;
        const auto a = closedForm1D(s, scale, wavelength, maxOrder), b = closedForm1D(second, scale, wavelength, maxOrder);
        if (!a || !b)
            return -1.0;
        return (*a)[static_cast<std::size_t>(mx + maxOrder)] * (*b)[static_cast<std::size_t>(my + maxOrder)];
    }
    if ((s.primitive == "binary-relief" || s.primitive == "multilevel-relief") && s.children.size() == 1) {
        // An L-step staircase of a 2π blaze: sinc²(m/L) for m ≡ 1 (mod L), 0 otherwise.
        const optics::DiffractiveStructure& child = s.children[0];
        const int levels = s.primitive == "binary-relief" ? 2 : s.levels;
        const bool blaze = child.primitive == "blazed-grating" || child.profile == "blazed";
        if (!blaze || !near(child.phaseDepth * scale, kTwoPi) || my != 0 || child.modulation != "phase")
            return -1.0;
        if (((mx - 1) % levels + levels) % levels != 0)
            return 0.0;
        const double x = static_cast<double>(mx) / levels;
        return std::pow(std::sin(kPi * x) / (kPi * x), 2.0);
    }
    if (s.primitive == "continuous-relief" && s.children.size() == 1)
        return orderReference(s.children[0], scale, wavelength, mx, my);  // wrapping does not change e^{iφ}
    return -1.0;
}

// ---------------------------------------------------------------------------------------------
// The grid of a simulation.

struct Plan {
    bool periodic = false;
    Periodicity period;
    std::size_t nx = 0, ny = 0;
    double dx = 0.0, dy = 0.0;
    std::size_t tilesX = 0, tilesY = 0;  // whole periods across the tile
    optics::DiffractiveStructure structure;  // as sampled (shifted half a pitch on a tile)
    double phaseScale = 1.0;
    int levels = 0;  // the design's discrete levels (0: continuous)
    bool focus = false;
    bool vortex = false;   // a spiral phase plate seen in a lens's focal plane
    bool shaper = false;   // an inverse-designed phase map: cells of upsample × upsample samples
    std::size_t upsample = 1;
    bool preview = false;  // a coarse grid: its sampling checks are relaxed and said to be
    std::size_t padding = 4;
};

double materialIndexAt(const DiffractiveDesign& d, double wavelength)
{
    const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(d.material);
    return m ? m->model.index(wavelength).real() : 1.5;
}

Result<Plan> planGrid(const DiffractiveDesign& d, bool preview)
{
    Plan plan;
    plan.structure = d.structure;
    plan.focus = d.goal == "focus";
    plan.preview = preview;
    const optics::GratingMode mode = gratingMode(d);
    if (d.structure.modulation == "phase")
        plan.phaseScale = optics::reliefPhaseScale(d.structure.designWavelength, d.wavelength, mode,
                                                   materialIndexAt(d, d.structure.designWavelength), materialIndexAt(d, d.wavelength),
                                                   d.environmentIndex);
    plan.period = periodicity(d.structure);
    plan.levels = designLevels(d.structure);
    plan.vortex = d.goal == "vortex";
    plan.shaper = d.goal == "beam-shape" || isHologramGoal(d.goal);
    if (plan.shaper) {
        // Each of the phase map's cells a flat pixel of 7 × 7 samples (5 × 5 above 160 cells; odd:
        // the independent validation's convention, optics/WaveDesign.h): the pixels' sharp edges
        // send light towards the grid's Nyquist angle, and the engine's sampling check needs this
        // many samples a cell to accept a continuous design's relief. The levels are the design's.
        const std::size_t cells = d.structure.primitive == "phase-map" && d.structure.mapNx > 0 ? d.structure.mapNx
                                                                                               : static_cast<std::size_t>(d.samples);
        plan.upsample = cells > 160 ? 5 : 7;
        plan.levels = d.levels;
        plan.nx = plan.ny = cells * plan.upsample;
        plan.dx = plan.dy = d.aperture / static_cast<double>(plan.nx);
        plan.padding = 3;
        return plan;
    }
    if (plan.vortex) {
        // The plate's sectors narrow towards the centre (local period 2πr/|l|): the grid carries
        // them down to a radius of |l| pitches/π, a few millionths of the beam's power.
        const std::size_t n = preview ? 128 : 256;
        plan.nx = plan.ny = n;
        plan.dx = plan.dy = d.aperture / static_cast<double>(n);
        plan.padding = 2;
        return plan;
    }
    if (plan.period.periodic() && !plan.focus) {
        plan.periodic = true;
        const int base = preview ? 16 : 32;
        auto samples = [&](int levels) {
            int s = base;
            if (levels > 0)
                s = levels * ((std::max(base, 2 * levels) + levels - 1) / levels);
            return static_cast<std::size_t>(s);
        };
        const std::size_t sx = samples(plan.period.levels), tiles = preview ? 4 : 8;
        plan.tilesX = tiles;
        plan.nx = sx * tiles;
        plan.dx = plan.period.px / static_cast<double>(sx);
        if (plan.period.py > 0.0) {
            const std::size_t sy = samples(plan.period.levels);
            plan.tilesY = tiles;
            plan.ny = sy * tiles;
            plan.dy = plan.period.py / static_cast<double>(sy);
        } else {
            plan.tilesY = 0;
            plan.ny = plan.nx;
            plan.dy = plan.dx;
        }
        // The fringes start between samples: every sample lies wholly on one side of an edge.
        plan.structure.centreX -= 0.5 * plan.dx;
        plan.structure.centreY -= 0.5 * plan.dy;
        return plan;
    }
    // The element over its aperture: four samples across the finest period (eight for a focus)
    // and two a level of a staircase, each sample the mean of the transmission over its area. A
    // focus is propagated, and a binary plate's sharp steps carry light up to the grid's Nyquist
    // angle: at fewer samples the engine's sampling check refuses the propagation. A far field is
    // the angular spectrum itself, with no propagation to check.
    const double finest = robustMinPeriod(d.structure, 0.5 * d.aperture, 0.5 * d.aperture);
    const int levels = designLevels(d.structure);
    plan.levels = levels;
    double pitch = finest > 0.0 ? finest / std::max(plan.focus ? 8 : 4, 2 * levels) : d.aperture / 256.0;
    if (d.structure.primitive == "phase-map" && d.structure.mapDx > 0.0)
        pitch = std::min(pitch, std::min(d.structure.mapDx, d.structure.mapDy));
    if (preview && finest > 0.0)
        pitch = std::max(pitch, std::min(2.0 * pitch, finest / 2.5));
    const double window = (plan.focus ? 1.15 : 1.0) * d.aperture;
    std::size_t n = static_cast<std::size_t>(std::ceil(window / pitch / 2.0)) * 2;
    n = std::max<std::size_t>(n, 64);
    const std::size_t limit = plan.focus ? (preview ? 512 : 720) : (preview ? 512 : 1024);
    if (n > limit)
        return Result<Plan>::failure(format("the element needs %.0f samples a side to carry its finest period (%.3g µm) over its "
                                            "%.3g mm aperture; this version computes at most %.0f: reduce the aperture",
                                            static_cast<double>(n), finest * 1e6, d.aperture * 1e3,
                                            static_cast<double>(limit)));
    plan.nx = plan.ny = n;
    plan.dx = plan.dy = window / static_cast<double>(n);
    // A focusing element's padding follows its light (paddingFor); the far field needs two.
    plan.padding = 2;
    return plan;
}

optics::WaveGrid gridOf(const Plan& plan, const DiffractiveDesign& d)
{
    optics::WaveGrid g;
    g.nx = plan.nx;
    g.ny = plan.ny;
    g.dx = plan.dx;
    g.dy = plan.dy;
    g.wavelength = d.wavelength;
    g.index = d.environmentIndex;
    return g;
}

// The incident light on an aperture-layout grid: a plane wave or a Gaussian beam of unit peak
// irradiance, tilted by the incidence.
Result<optics::WaveField> incident(const Plan& plan, const DiffractiveDesign& d)
{
    const optics::WaveGrid g = gridOf(plan, d);
    const double alpha = d.environmentIndex * std::sin(d.incidence);
    if (d.beam == "gaussian") {
        optics::GaussianBeam b;
        b.waist = d.beamWaist;
        b.power = 0.5 * kPi * d.beamWaist * d.beamWaist;  // peak irradiance 1
        auto field = optics::gaussianBeam(g, b);
        if (!field)
            return field;
        const double k = kTwoPi / d.wavelength;
        for (std::size_t j = 0; j < field.value().ny; ++j)
            for (std::size_t i = 0; i < field.value().nx; ++i)
                field.value().u[i + field.value().nx * j] *= std::polar(1.0, k * alpha * field.value().x(i));
        return field;
    }
    return optics::planeWave(g, 1.0, alpha / d.environmentIndex, 0.0);
}

// ---------------------------------------------------------------------------------------------
// Figures of merit, computed the same way for the simulation and for the feasibility.

struct Figure {
    std::vector<DiffractiveOrder> orders;
    double figure = 0.0, reference = -1.0, uniformity = -1.0;
    std::string name;
    double focalLength = 0.0, spotRadius = 0.0, airyRadius = 0.0, transmittance = 1.0;
    std::vector<DemoView> views;
    std::vector<std::string> statements;
    json metrics = json::object();
    std::vector<std::string> results;
};

std::string orderLabel(int mx, int my, bool twoD)
{
    auto sign = [](int m) { return m > 0 ? "+" + std::to_string(m) : std::to_string(m); };
    return twoD ? "(" + sign(mx) + ", " + sign(my) + ")" : "m = " + sign(mx);
}

DemoView farFieldView(const optics::DirectionSpectrum& spectrum, const std::string& title)
{
    // The propagating directions only (|α|, |β| ≤ 1), at most 360 cells a side.
    std::size_t i0 = 0, i1 = spectrum.nx, j0 = 0, j1 = spectrum.ny;
    while (i0 < spectrum.nx && std::abs(spectrum.alpha(i0)) > 1.0) ++i0;
    while (i1 > i0 && std::abs(spectrum.alpha(i1 - 1)) > 1.0) --i1;
    while (j0 < spectrum.ny && std::abs(spectrum.beta(j0)) > 1.0) ++j0;
    while (j1 > j0 && std::abs(spectrum.beta(j1 - 1)) > 1.0) --j1;
    const std::size_t w = i1 - i0, h = j1 - j0, step = std::max<std::size_t>(1, (std::max(w, h) + 359) / 360);
    DemoView v;
    v.id = "far-field";
    v.title = title;
    v.kind = "intensity";
    v.method = spectrum.model.method;
    v.quantity = "radiant intensity";
    v.unit = "relative";
    v.normalization = "relative to the brightest direction, logarithmic over four decades";
    v.logDecades = 4;
    v.nx = w / step;
    v.ny = h / step;
    v.dx = spectrum.dAlpha * static_cast<double>(step);
    v.dy = spectrum.dBeta * static_cast<double>(step);
    v.x0 = spectrum.alpha(i0) + 0.5 * spectrum.dAlpha * static_cast<double>(step - 1);
    v.y0 = spectrum.beta(j0) + 0.5 * spectrum.dBeta * static_cast<double>(step - 1);
    v.xLabel = "sin θx";
    v.yLabel = "sin θy";
    v.values.assign(v.nx * v.ny, 0.0);
    for (std::size_t j = 0; j < v.ny * step; ++j)
        for (std::size_t i = 0; i < v.nx * step; ++i)
            v.values[(j / step) * v.nx + i / step] =
                std::max(v.values[(j / step) * v.nx + i / step], spectrum.power[(i + i0) + spectrum.nx * (j + j0)]);
    double peak = 0.0;
    for (double x : v.values)
        peak = std::max(peak, x);
    for (double& x : v.values)
        x /= std::max(peak, 1e-300);
    finishView(v);
    return v;
}

// The orders of a tile of whole periods: the Fourier coefficients of the transmission over the
// tile, |T(mK)|²/N² of the incident power.
Result<Figure> periodicFigure(const DiffractiveDesign& d, const Plan& plan, const optics::WaveField& t, bool views,
                              resonant::compute::ThreadPool* pool)
{
    Figure f;
    std::vector<dsp::Complex> data = t.u;
    dsp::FftPlan2D(plan.nx, plan.ny).forward(data, pool);
    const double n = static_cast<double>(plan.nx * plan.ny);
    const bool twoD = plan.period.py > 0.0;
    const int maxX = 3, maxY = twoD ? 2 : 0;
    optics::GratingConditions c;
    c.wavelength = d.wavelength;
    c.incidence = d.incidence;
    c.nIncident = c.nExit = d.environmentIndex;
    double transmitted = 0.0;
    for (const dsp::Complex& v : data)
        transmitted += std::norm(v);
    f.transmittance = transmitted / (n * n);
    for (int my = -maxY; my <= maxY; ++my)
        for (int mx = -maxX; mx <= maxX; ++mx) {
            const long kx = (static_cast<long>(mx) * static_cast<long>(plan.tilesX) % static_cast<long>(plan.nx) +
                             static_cast<long>(plan.nx)) % static_cast<long>(plan.nx);
            const long ky = twoD ? (static_cast<long>(my) * static_cast<long>(plan.tilesY) % static_cast<long>(plan.ny) +
                                    static_cast<long>(plan.ny)) % static_cast<long>(plan.ny)
                                 : 0;
            DiffractiveOrder o;
            o.mx = mx;
            o.my = my;
            o.efficiency = std::norm(data[static_cast<std::size_t>(kx) + plan.nx * static_cast<std::size_t>(ky)]) / (n * n);
            const double sx = optics::orderSine(mx, plan.period.px, c, gratingMode(d));
            const double sy = twoD ? static_cast<double>(my) * d.wavelength / (d.environmentIndex * plan.period.py) : 0.0;
            o.propagating = sx * sx + sy * sy < 1.0;
            if (o.propagating) {
                o.angleX = std::asin(sx);
                o.angleY = std::asin(sy);
            }
            o.reference = orderReference(d.structure, plan.phaseScale, d.wavelength, mx, my);
            f.orders.push_back(o);
        }
    auto order = [&](int mx, int my) -> const DiffractiveOrder* {
        for (const DiffractiveOrder& o : f.orders)
            if (o.mx == mx && o.my == my)
                return &o;
        return nullptr;
    };
    if (d.goal == "split") {
        std::vector<const DiffractiveOrder*> beams;
        if (d.beams == 3)
            beams = {order(-1, 0), order(0, 0), order(1, 0)};
        else
            beams = {order(-1, 0), order(1, 0)};
        double lo = 1.0, hi = 0.0, ref = 0.0;
        bool hasRef = true;
        for (const DiffractiveOrder* b : beams) {
            f.figure += b->efficiency;
            lo = std::min(lo, b->efficiency);
            hi = std::max(hi, b->efficiency);
            hasRef = hasRef && b->reference >= 0.0;
            ref += b->reference;
        }
        f.uniformity = hi > 0.0 ? lo / hi : 0.0;
        f.reference = hasRef ? ref : -1.0;
        f.name = "share of the light in the " + std::to_string(beams.size()) + " beams";
    } else if (d.goal == "grating") {
        f.figure = order(1, 0)->efficiency;
        f.reference = order(1, 0)->reference;
        f.name = "first-order efficiency";
    } else {
        const DiffractiveOrder* best = nullptr;
        for (const DiffractiveOrder& o : f.orders)
            if ((o.mx != 0 || o.my != 0) && o.propagating && (!best || o.efficiency > best->efficiency))
                best = &o;
        if (best) {
            f.figure = best->efficiency;
            f.reference = best->reference;
            f.name = "the strongest diffracted order, " + orderLabel(best->mx, best->my, twoD);
        } else {
            f.name = "no diffracted order propagates";
        }
    }
    char text[400];
    std::snprintf(text, sizeof text,
                  "Orders from the Fourier coefficients of the sampled transmission over %zu × %zu whole periods (%zu samples a "
                  "period): the scalar thin-element orders under plane-wave illumination; directions from the grating equation.",
                  plan.tilesX, twoD ? plan.tilesY : std::size_t(1), static_cast<std::size_t>(std::lround(plan.period.px / plan.dx)));
    f.statements.push_back(text);
    if (!views)
        return f;
    DemoView bars;
    bars.id = "orders";
    bars.title = "The orders: computed (bars), scalar theory (lines)";
    bars.kind = "bars";
    bars.method = "Fourier coefficients of the sampled transmission";
    bars.quantity = "efficiency";
    bars.unit = "fraction of the incident power";
    bars.normalization = "absolute";
    bars.referenceLabel = "closed form";
    bool anyReference = false;
    for (const DiffractiveOrder& o : f.orders) {
        if (twoD && (std::abs(o.mx) > 1 || std::abs(o.my) > 1))
            continue;
        bars.labels.push_back(orderLabel(o.mx, o.my, twoD) + (o.propagating ? "" : " (evanescent)"));
        bars.values.push_back(o.efficiency);
        bars.reference.push_back(std::max(0.0, o.reference));
        anyReference = anyReference || o.reference >= 0.0;
    }
    if (!anyReference)
        bars.reference.clear();
    bars.nx = bars.values.size();
    bars.ny = 1;
    finishView(bars);
    f.views.push_back(bars);
    auto spectrum = optics::directionSpectrum(t, 2, pool);
    if (spectrum)
        f.views.push_back(farFieldView(spectrum.value(), "The far field: where the light goes"));
    return f;
}

// A lens-like element: the focus found along the axis and the light inside its spot.
// `tolerant`: the comparison of two reliefs on the same grid (the feasibility) computes the focus
// even where a picture's sampling checks would refuse it (a relief's hard steps reach the grid's
// Nyquist frequency); both reliefs see the same grid and the same model.
// The padding a focusing element's field needs over `distance`: its light, up to the direction
// that holds all but 0.02 % of the power (a lens's other orders diverge from it: a staircase's
// −3rd, a binary plate's −1st, the sampling's own up to the Nyquist angle), must stay within the
// inner 90 % of the window (the engine's wrap-around check) and within the angular spectrum's
// band limit at that distance. Two to eight times the field's own window.
std::size_t paddingFor(const optics::WaveField& field, double distance, resonant::compute::ThreadPool* pool)
{
    auto spectrum = optics::directionSpectrum(field, 1, pool);
    if (!spectrum)
        return 8;
    const optics::DirectionSpectrum& sp = spectrum.value();
    std::vector<std::pair<double, double>> byRadius;
    byRadius.reserve(sp.power.size());
    double total = 0.0;
    for (std::size_t j = 0; j < sp.ny; ++j)
        for (std::size_t i = 0; i < sp.nx; ++i) {
            const double p = sp.power[i + sp.nx * j];
            byRadius.emplace_back(std::hypot(sp.alpha(i), sp.beta(j)), p);
            total += p;
        }
    std::sort(byRadius.begin(), byRadius.end());
    double rho = 0.0, sum = 0.0;
    for (const auto& [r, p] : byRadius) {
        sum += p;
        rho = r;
        if (sum >= (1.0 - 2e-4) * total)
            break;
    }
    rho = std::min(rho, 0.95);
    const double window = static_cast<double>(field.nx) * field.dx;
    const double spread = 2.0 * distance * rho / std::sqrt(1.0 - rho * rho);
    const double needed = std::max((window + spread) / 0.9, 1.05 * 2.0 * distance * rho);
    return std::clamp<std::size_t>(static_cast<std::size_t>(std::ceil(needed / window)), 2, 8);
}

Result<Figure> focusFigure(const DiffractiveDesign& d, const Plan& plan, const optics::WaveField& field, bool views,
                           resonant::compute::ThreadPool* pool, bool tolerant)
{
    using R = Result<Figure>;
    (void)plan;
    Figure f;
    const double focal = d.focalLength;
    const std::size_t padding = paddingFor(field, 1.4 * focal, pool);
    auto scan = optics::axialScan(field, 0.15 * focal, 1.5 * focal, views ? 271 : 135, padding, pool);
    if (!scan)
        return R::failure(scan.message());
    std::size_t best = 0;
    bool found = false;
    for (std::size_t q = 0; q < scan.value().z.size(); ++q) {
        const double z = scan.value().z[q];
        if (z < 0.6 * focal || z > 1.4 * focal)
            continue;
        if (!found || scan.value().irradiance[q] > scan.value().irradiance[best]) {
            best = q;
            found = true;
        }
    }
    double focus = scan.value().z[best];
    if (best > 0 && best + 1 < scan.value().z.size()) {
        const double a = scan.value().irradiance[best - 1], b = scan.value().irradiance[best], c = scan.value().irradiance[best + 1];
        const double den = a - 2.0 * b + c;
        if (den < 0.0)
            focus += 0.5 * (a - c) / den * (scan.value().z[1] - scan.value().z[0]);
    }
    optics::PropagationRequest request;
    request.distance = focus;
    request.method = optics::PropagationMethod::AngularSpectrum;
    request.padding = padding;
    request.keepPadding = true;
    request.pool = pool;
    request.acceptUnreliable = tolerant;
    auto focal_ = optics::propagate(field, request);
    // A staircase's higher orders (an eight-level plate's −7th and 9th) leave the window at steep
    // angles, and the angular spectrum's band limit at the focus can then remove a fraction of a
    // per cent of the light, which the engine refuses at the padding chosen for the axial scan. The
    // focal plane is then computed as the engine recommends (its method, its padding, its checks)
    // (REQ-CHAT-20261206-029, found in the performance review: the full calculation of the
    // default eight-level lens was refused).
    std::string focalMethod = "the angular spectrum";
    if (!focal_ && !tolerant) {
        optics::PropagationRequest recommended = request;
        recommended.method = optics::PropagationMethod::Recommended;
        recommended.padding = 0;
        auto retry = optics::propagate(field, recommended);
        if (retry) {
            focalMethod = "the " + optics::propagationMethodName(retry.value().method) + " the engine recommends";
            f.statements.push_back(format("At the padding of the axial scan (%.0f) the engine refused the focal plane (", static_cast<double>(padding)) +
                                   focal_.message() + "): it was computed as the engine recommends, by the " +
                                   optics::propagationMethodName(retry.value().method) +
                                   format(" on %.0f × %.0f samples.", static_cast<double>(retry.value().diagnostics.gridNx),
                                          static_cast<double>(retry.value().diagnostics.gridNy)));
            focal_ = std::move(retry);
        }
    }
    if (!focal_)
        return R::failure(focal_.message());
    const optics::WaveField& spot = focal_.value().field;
    const double diameter = d.aperture;
    const double lambda = d.wavelength / d.environmentIndex;
    f.airyRadius = 1.22 * lambda * focus / diameter;
    double inSpot = 0.0;
    for (std::size_t j = 0; j < spot.ny; ++j)
        for (std::size_t i = 0; i < spot.nx; ++i)
            if (std::hypot(spot.x(i), spot.y(j)) <= 2.233 * lambda * focus / diameter)
                inSpot += std::norm(spot.at(i, j));
    inSpot *= spot.dx * spot.dy;
    // The spot's radius: the first minimum along x from the centre.
    std::size_t i = spot.nx / 2;
    while (i + 1 < spot.nx && std::norm(spot.at(i + 1, spot.ny / 2)) < std::norm(spot.at(i, spot.ny / 2)))
        ++i;
    f.spotRadius = spot.x(i);
    f.focalLength = focus;
    const double transmitted = field.power();
    f.transmittance = 1.0;
    f.figure = transmitted > 0.0 ? inSpot / transmitted : 0.0;
    f.name = "share of the transmitted light focused into the spot (inside its second dark ring)";
    if (d.structure.primitive == "zone-plate") {
        optics::ZonePlateDesign zp = d.structure.zonePlate;
        double first = 0.0;
        for (const optics::ZonePlateFocus& z : optics::zonePlateFoci(zp, 1))
            if (z.order == 1)
                first = z.efficiency;
        const double open = zp.type == optics::ZonePlateType::BinaryAmplitude ? 0.5 : 1.0;
        // The closed form is that of a plate of many zones (each order's light a clean spherical
        // wave): with a few zones the orders overlap at the focus and no reference is given.
        const double zones = 0.25 * diameter * diameter / (zp.wavelength * zp.focalLength);
        if (zones >= 5.0)
            f.reference = first / open * 0.910;
        else
            f.statements.push_back(format("The element holds %.1f zones: the closed form of a plate of many zones does not apply, "
                                          "so no scalar-theory reference is given.",
                                          zones));
    }
    f.statements.push_back(scan.value().model.method + "; the focus found between 0.6 f and 1.4 f and the field propagated "
                                                       "to it by " + focalMethod + ".");
    if (!views)
        return f;
    DemoView axial;
    axial.id = "axial";
    axial.title = "Irradiance along the axis";
    axial.kind = "plot";
    axial.method = scan.value().model.method;
    axial.quantity = "irradiance";
    axial.unit = "relative";
    axial.normalization = "relative to the peak";
    axial.nx = scan.value().z.size();
    axial.ny = 1;
    axial.x0 = scan.value().z.front() * 1e3;
    axial.dx = (scan.value().z[1] - scan.value().z[0]) * 1e3;
    axial.xLabel = "distance from the element [mm]";
    axial.yLabel = "on-axis irradiance";
    const double peak = *std::max_element(scan.value().irradiance.begin(), scan.value().irradiance.end());
    for (double v : scan.value().irradiance)
        axial.values.push_back(v / std::max(peak, 1e-300));
    finishView(axial);
    f.views.push_back(axial);
    // The focal plane, ±8 Airy radii around the axis.
    const std::size_t crop = std::min<std::size_t>(spot.nx, std::max<std::size_t>(32, static_cast<std::size_t>(
                                                                                          16.0 * f.airyRadius / spot.dx)));
    f.views.push_back(intensityView("focal-plane", "The focal plane: the computed spot", spot, focal_.value().model.method, crop,
                                    1e6, "µm"));
    return f;
}

// Any other element: the far field and the light it diffracts out of the straight-through direction.
Result<Figure> apertureFigure(const DiffractiveDesign& d, const optics::WaveField& field, bool views,
                              resonant::compute::ThreadPool* pool)
{
    using R = Result<Figure>;
    Figure f;
    auto spectrum = optics::directionSpectrum(field, 2, pool);
    if (!spectrum)
        return R::failure(spectrum.message());
    const optics::DirectionSpectrum& s = spectrum.value();
    double total = s.evanescentPower;
    for (double p : s.power)
        total += p;
    const double straight = s.powerNear(d.environmentIndex * std::sin(d.incidence), 0.0, 3.0 * d.wavelength / (d.environmentIndex * d.aperture));
    f.figure = total > 0.0 ? 1.0 - straight / total : 0.0;
    f.name = "share of the light diffracted out of the straight-through direction";
    f.statements.push_back(s.model.method);
    if (views)
        f.views.push_back(farFieldView(s, "The far field: where the light goes"));
    return f;
}

// The irradiance of a Gaussian beam of waist w through a spiral plate of charge l (clipped at
// radius R) in the focal plane of a lens f, up to a constant: |∫₀^R e^{−r²/w²} J_|l|(kρr/f) r dr|²
// (the Hankel transform of order |l|; the e^{ilθ} integrates to 2π i^{−l} J_l), by Simpson's rule
// over 600 intervals (the integrand turns a few times at most): independent of the FFT that
// computes the field.
double hankelVortex(double rho, int l, double w, double R, double k, double f)
{
    const int m = 600;
    const double h = R / m;
    double sum = 0.0;
    for (int i = 0; i <= m; ++i) {
        const double r = i * h;
        const double v = std::exp(-r * r / (w * w)) * std::cyl_bessel_j(static_cast<double>(std::abs(l)), k * rho * r / f) * r;
        sum += (i == 0 || i == m ? 1.0 : (i % 2 ? 4.0 : 2.0)) * v;
    }
    return std::pow(sum * h / 3.0, 2);
}

// The ring's profile (the irradiance averaged around the axis) of an ideal plate: a continuous one
// carries the charge l alone; a sharp-stepped staircase of L levels carries the charges
// l (1 + qL) with the shares sinc²(q + 1/L), and around the axis their rings add without
// interfering: Σ_q sinc²(q + 1/L) |H_{l(1+qL)}(ρ)|², q = −3..3.
double vortexProfile(double rho, int l, int levels, double w, double R, double k, double f)
{
    if (levels < 2)
        return hankelVortex(rho, l, w, R, k, f);
    double sum = 0.0;
    for (int q = -3; q <= 3; ++q) {
        const double x = q + 1.0 / levels;
        const double sinc = std::sin(kPi * x) / (kPi * x);
        sum += sinc * sinc * hankelVortex(rho, l * (1 + q * levels), w, R, k, f);
    }
    return sum;
}

// A plot of values against x (the reference beside them).
DemoView plotView(const std::string& id, const std::string& title, const std::string& method, const std::string& quantity,
                  double x0, double dx, const std::vector<double>& values, const std::string& xLabel, const std::string& yLabel)
{
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = "plot";
    v.method = method;
    v.quantity = quantity;
    v.unit = "relative";
    v.nx = values.size();
    v.ny = 1;
    v.x0 = x0;
    v.dx = dx;
    v.xLabel = xLabel;
    v.yLabel = yLabel;
    v.values = values;
    finishView(v);
    return v;
}

// The spiral plate's figure: the share of the transmitted light in the charge l (the azimuthal
// spectrum of the field behind the plate, which propagation keeps); with views, the light in the
// focal plane of the lens: its phase winding, its dark core and its ring against the Hankel
// transform of the incident Gaussian.
Result<Figure> vortexFigure(const DiffractiveDesign& d, const Plan& plan, const optics::WaveField& field, bool views,
                            resonant::compute::ThreadPool* pool)
{
    using R = Result<Figure>;
    Figure f;
    const int l = d.charge;
    const bool gaussian = d.beam == "gaussian";
    const double half = 0.5 * d.aperture;
    const double reach = gaussian ? std::min(half, 3.0 * d.beamWaist) : half;
    auto spectrum = optics::azimuthalSpectrum(field, 0.0, 0.0, reach, 64, 256);
    if (!spectrum)
        return R::failure(spectrum.message());
    const int levels = plan.levels;
    f.figure = spectrum.value().share(l);
    f.reference = optics::quantizationEfficiency(levels);
    f.name = "share of the light in charge " + std::to_string(l) + " (the azimuthal spectrum of the light behind the plate)";
    f.metrics["charge"] = l;
    f.metrics["purity"] = f.figure;
    f.metrics["purityReference"] = f.reference;
    if (!views)
        return f;
    // The focal plane: the window padded so that the focused beam's radius λf/(πw) spans at least
    // six of the lens transform's cells λf/(P N dx).
    const double lambda = d.wavelength / d.environmentIndex;
    const double focal = d.focalLength;
    const double scale = gaussian ? lambda * focal / (kPi * d.beamWaist) : lambda * focal / d.aperture;
    const std::size_t n = field.nx;
    std::size_t padding = gaussian ? static_cast<std::size_t>(std::ceil(6.0 * kPi * d.beamWaist / d.aperture)) : 6;
    padding = std::clamp<std::size_t>(padding, 2, std::max<std::size_t>(2, 4096 / n));
    auto padded = field.padded(n * padding, n * padding);
    if (!padded)
        return R::failure(padded.message());
    auto lens = optics::lensFourierTransform(padded.value(), focal, pool);
    if (!lens)
        return R::failure("the focal plane: " + lens.message());
    const optics::WaveField& out = lens.value().field;
    const double extent = scale * (3.0 + 1.5 * std::sqrt(static_cast<double>(std::abs(l))));
    // Rings about as wide as the focal plane's cells (each holds samples of the computed light).
    const std::size_t bins = std::clamp<std::size_t>(static_cast<std::size_t>(extent / out.dx), 24, 160);
    auto profile = optics::radialProfile(out, 0.0, 0.0, extent, bins);
    if (!profile)
        return R::failure(profile.message());
    const optics::RadialProfile& rp = profile.value();
    auto winding = optics::phaseWinding(out, 0.0, 0.0, rp.peakRadius);
    if (!winding)
        return R::failure(winding.message());
    const optics::PhaseWinding& wind = winding.value();
    const double core = rp.peakIrradiance > 0.0 ? rp.centreIrradiance / rp.peakIrradiance : 1.0;
    f.metrics["measuredCharge"] = wind.charge;
    f.metrics["winding"] = wind.winding;
    f.metrics["windingError"] = std::abs(wind.winding - l);
    f.metrics["coreRatio"] = core;
    f.metrics["ringRadius"] = rp.peakRadius;
    f.metrics["focalPitch"] = out.dx;
    f.metrics["padding"] = padding;
    // The Hankel transform's ring, where the window holds the beam (its edge beyond 2 w).
    std::vector<double> theory;
    double ringReference = -1.0, profileError = -1.0;
    const double k = kTwoPi / lambda;
    if (gaussian && half >= 2.0 * d.beamWaist) {
        double best = 0.0, bestRho = 0.0;
        const int steps = 240;
        std::vector<double> scan(steps + 1);
        for (int i = 0; i <= steps; ++i) {
            scan[static_cast<std::size_t>(i)] = vortexProfile(extent * i / steps, l, levels, d.beamWaist, half, k, focal);
            if (scan[static_cast<std::size_t>(i)] > best) {
                best = scan[static_cast<std::size_t>(i)];
                bestRho = extent * i / steps;
            }
        }
        const int b = static_cast<int>(std::lround(bestRho / extent * steps));
        if (b > 0 && b < steps) {
            const double a0 = scan[static_cast<std::size_t>(b - 1)], b0 = scan[static_cast<std::size_t>(b)], c0 = scan[static_cast<std::size_t>(b + 1)];
            const double den = a0 - 2.0 * b0 + c0;
            if (den < 0.0)
                bestRho += 0.5 * (a0 - c0) / den * extent / steps;
        }
        ringReference = bestRho;
        profileError = 0.0;
        for (std::size_t q = 0; q < rp.radius.size(); ++q) {
            const double t = vortexProfile(rp.radius[q], l, levels, d.beamWaist, half, k, focal) / std::max(best, 1e-300);
            theory.push_back(t);
            if (t > 0.2)
                profileError = std::max(profileError, std::abs(rp.irradiance[q] / std::max(rp.peakIrradiance, 1e-300) - t));
        }
        f.metrics["ringReference"] = ringReference;
        f.metrics["ringRadiusError"] = std::abs(rp.peakRadius - ringReference) / ringReference;
        f.metrics["profileError"] = profileError;
    } else {
        f.metrics["ringReference"] = nullptr;
        f.metrics["ringRadiusError"] = nullptr;
        f.statements.push_back(gaussian ? "The beam is clipped by the element's edge (within two waists of the centre): the Hankel transform of "
                                          "the free Gaussian is no reference, and none is given."
                                        : "A plane wave over a square element has no closed-form vortex profile: no reference is given.");
    }
    f.focalLength = focal;
    f.statements.push_back(lens.value().model.method + format("; the window padded %.0f times (cells of %.3g µm in the focal plane).",
                                                              static_cast<double>(padding), out.dx * 1e6));
    f.statements.push_back(format("The winding is read off the computed phase on the brightest ring (radius %.4g µm), each step "
                                  "wrapped to (−π, π]: %.4f turns.",
                                  rp.peakRadius * 1e6, wind.winding));
    f.results.push_back(format("Topological charge read from the computed light: %.0f (the phase winds %.4f times around the axis; "
                               "designed %.0f).",
                               static_cast<double>(wind.charge), wind.winding, static_cast<double>(l)));
    f.results.push_back(format("Dark core: the irradiance on the axis is %.2g of the ring's.", core));
    if (ringReference > 0.0)
        f.results.push_back(format("Ring radius %.4g µm; the Hankel transform of the Gaussian through the ideal plate gives %.4g µm "
                                   "(%.2f %% apart).",
                                   rp.peakRadius * 1e6, ringReference * 1e6, 100.0 * std::abs(rp.peakRadius - ringReference) / ringReference));
    else
        f.results.push_back(format("Ring radius %.4g µm.", rp.peakRadius * 1e6));
    f.results.push_back(format("%.1f %% of the light carries charge %.0f", 100.0 * f.figure, static_cast<double>(l)) +
                        (levels >= 2 ? format("; a staircase of %.0f levels with sharp steps keeps sinc²(1/L) = %.1f %%.", levels,
                                              100.0 * f.reference)
                                     : std::string(" (a continuous plate: all of it, ideally).")));
    // The views: the focal plane's irradiance and phase, the profile, the phase around the ring and
    // the azimuthal spectrum.
    const std::size_t crop = std::min<std::size_t>(out.nx, static_cast<std::size_t>(std::ceil(2.0 * extent / out.dx)) + 2);
    f.views.push_back(intensityView("focal-plane", "The focal plane: the vortex's ring", out, lens.value().model.method, crop, 1e6, "µm"));
    {
        DemoView ph = phaseView("focal-phase", "The phase in the focal plane (winding around the dark core)", out, crop);
        ph.method = lens.value().model.method;
        ph.x0 *= 1e3;
        ph.dx *= 1e3;
        ph.y0 *= 1e3;
        ph.dy *= 1e3;
        ph.xLabel = "x [µm]";
        ph.yLabel = "y [µm]";
        // Where there is (almost) no light the phase means nothing: shown as zero.
        const double peak = out.peakIrradiance();
        const std::size_t ox = out.nx / 2 - ph.nx / 2, oy = out.ny / 2 - ph.ny / 2;
        for (std::size_t j = 0; j < ph.ny; ++j)
            for (std::size_t i = 0; i < ph.nx; ++i)
                if (std::norm(out.at(i + ox, j + oy)) < 1e-3 * peak)
                    ph.values[j * ph.nx + i] = 0.0;
        ph.normalization += "; zero where the irradiance is below 10⁻³ of its peak";
        f.views.push_back(ph);
    }
    {
        std::vector<double> rel;
        for (double v : rp.irradiance)
            rel.push_back(v / std::max(rp.peakIrradiance, 1e-300));
        DemoView prof = plotView("radial-profile", "The ring: irradiance against the distance from the axis", lens.value().model.method,
                                 "irradiance", rp.radius.front() * 1e6, (rp.radius[1] - rp.radius[0]) * 1e6, rel,
                                 "distance from the axis [µm]", "irradiance (relative to the ring)");
        if (!theory.empty()) {
            prof.reference = theory;
            prof.referenceLabel = levels >= 2 ? "Hankel transforms of the staircase's charges, weighted sinc²(q + 1/L) (independent quadrature)"
                                              : "Hankel transform of the Gaussian (independent quadrature)";
        }
        f.views.push_back(prof);
    }
    {
        std::vector<double> phase, ideal;
        const std::size_t step = std::max<std::size_t>(1, wind.phase.size() / 360);
        for (std::size_t q = 0; q < wind.phase.size(); q += step) {
            phase.push_back(wind.phase[q]);
            ideal.push_back(static_cast<double>(l) * wind.angle[q]);
        }
        DemoView around = plotView("winding", "The phase around the ring (unwrapped)", "the computed field on the brightest ring", "phase",
                                   0.0, wind.angle[step] * 180.0 / kPi, phase, "angle around the axis [°]", "phase [rad]");
        around.unit = "rad";
        around.reference = ideal;
        around.referenceLabel = "l θ";
        f.views.push_back(around);
    }
    {
        DemoView bars;
        bars.id = "azimuthal-spectrum";
        bars.title = "Where the light's charge goes (the azimuthal spectrum)";
        bars.kind = "bars";
        bars.method = "the light behind the plate decomposed into the harmonics e^{imθ} on rings";
        bars.quantity = "share of the light";
        std::vector<int> charges = {l};
        if (levels >= 2) {
            charges.push_back(l * (1 - levels));
            charges.push_back(l * (1 + levels));
        }
        double shown = 0.0;
        for (int m : charges) {
            bars.labels.push_back("m = " + std::to_string(m));
            bars.values.push_back(spectrum.value().share(m));
            shown += bars.values.back();
            const double x = levels >= 2 ? (static_cast<double>(m) / l - 1.0) / levels + 1.0 / levels : 1.0;
            const double sinc = std::abs(x) < 1e-12 ? 1.0 : std::sin(kPi * x) / (kPi * x);
            bars.reference.push_back(levels >= 2 ? sinc * sinc : (m == l ? 1.0 : 0.0));
        }
        bars.labels.push_back("other");
        bars.values.push_back(std::max(0.0, 1.0 - shown));
        double refShown = 0.0;
        for (double r : bars.reference)
            refShown += r;
        bars.reference.push_back(std::max(0.0, 1.0 - refShown));
        bars.referenceLabel = levels >= 2 ? "the sharp-stepped staircase: sinc²(k + 1/L)" : "a perfect vortex";
        finishView(bars);
        f.views.push_back(bars);
    }
    return f;
}

// The beam shaper's figure: the share of the incident light in the target shape, by the engine's
// independent propagation of the element's transmitted field (optics/WaveDesign
// validateTransmitted) - the same for the ideal and the as-made relief.
Result<Figure> shaperFigure(const DiffractiveDesign& d, const Plan& plan, const optics::WaveField& field,
                            resonant::compute::ThreadPool* pool, bool tolerant)
{
    using R = Result<Figure>;
    const bool hologram = isHologramGoal(d.goal);
    auto problem = hologram ? hologramProblem(d, plan.nx / plan.upsample) : beamShapeProblem(d, plan.nx / plan.upsample);
    if (!problem)
        return R::failure(problem.message());
    auto v = optics::validateTransmitted(problem.value(), field, 3, pool, tolerant);
    if (!v)
        return R::failure(v.message());
    Figure f;
    f.metrics["reliable"] = v.value().reliable;
    if (!v.value().reliable && !v.value().checks.empty())
        f.statements.push_back("The propagation flagged a check: " + v.value().checks.front());
    f.figure = v.value().metrics.efficiency;
    f.name = hologram ? "share of the incident light in the picture (independently propagated)"
                      : "share of the incident light in the target shape (independently propagated)";
    f.metrics["efficiency"] = v.value().metrics.efficiency;
    f.metrics["rmsError"] = v.value().metrics.rmsError;
    f.metrics["correlation"] = v.value().metrics.correlation;
    return f;
}

// tolerant: a failed sampling check marks the figure approximate instead of refusing it (the
// relief as a process would make it can carry steps the grid cannot follow).
Result<Figure> figureOf(const DiffractiveDesign& d, const Plan& plan, const optics::WaveField& transmission, bool views,
                        resonant::compute::ThreadPool* pool, bool tolerant = false)
{
    if (plan.periodic)
        return periodicFigure(d, plan, transmission, views, pool);
    auto light = incident(plan, d);
    if (!light)
        return Result<Figure>::failure(light.message());
    optics::WaveField field = light.value();
    for (std::size_t k = 0; k < field.u.size(); ++k)
        field.u[k] *= transmission.u[k];
    if (plan.vortex)
        return vortexFigure(d, plan, field, views, pool);
    if (plan.shaper)
        return shaperFigure(d, plan, field, pool, tolerant);
    if (plan.focus)
        return focusFigure(d, plan, field, views, pool, !views || plan.preview);
    return apertureFigure(d, field, views, pool);
}

// The transmission of a relief (heights [m] at the design wavelength's conversion) at the
// simulation's wavelength, the samples outside the element (zero ideal transmission) dark.
optics::WaveField reliefTransmission(const DiffractiveDesign& d, const optics::WaveField& ideal, const std::vector<double>& heights)
{
    optics::WaveField t = ideal;
    const double n = materialIndexAt(d, d.wavelength);
    for (std::size_t k = 0; k < t.u.size(); ++k) {
        const double phase = optics::reliefPhase(heights[k], d.wavelength, gratingMode(d), n, d.environmentIndex, d.incidence);
        t.u[k] = std::abs(ideal.u[k]) > 0.5 ? std::polar(1.0, phase) : std::complex<double>(0.0, 0.0);
    }
    return t;
}

json orderJson(const DiffractiveOrder& o)
{
    json j = {{"mx", o.mx}, {"my", o.my}, {"propagating", o.propagating}, {"efficiency", o.efficiency}};
    if (o.propagating) {
        j["angleX"] = o.angleX;
        j["angleY"] = o.angleY;
    }
    j["reference"] = o.reference >= 0.0 ? json(o.reference) : json(nullptr);
    return j;
}

Result<std::vector<double>> heightsOf(const DiffractiveDesign& d, const Plan& plan)
{
    optics::ReliefConversion conv;
    conv.mode = gratingMode(d);
    conv.nStructure = materialIndexAt(d, d.structure.designWavelength);
    conv.nEnvironment = d.environmentIndex;
    conv.incidence = d.incidence;
    optics::WaveGrid g = gridOf(plan, d);
    g.wavelength = d.structure.designWavelength;
    return optics::structureHeights(plan.structure, g, conv);
}

fab::MicroRelief reliefFrom(const Plan& plan, std::vector<double> heights, const std::string& name)
{
    // A continuous design's relief is continuous, however few heights its samples happen to have.
    fab::MicroRelief r;
    r.nx = plan.nx;
    r.ny = plan.ny;
    r.dx = plan.dx;
    r.dy = plan.dy;
    r.name = name;
    // Levels: the distinct heights, when there are at most 64 of them (to 0.01 nm).
    std::set<long long> distinct;
    for (double h : heights) {
        distinct.insert(std::llround(h * 1e11));
        if (distinct.size() > 64)
            break;
    }
    if (plan.levels >= 2 && distinct.size() <= 64)
        for (long long q : distinct)
            r.levels.push_back(static_cast<double>(q) * 1e-11);
    if (!r.levels.empty())
        for (double& h : heights)
            h = static_cast<double>(std::llround(h * 1e11)) * 1e-11;
    r.height = std::move(heights);
    return r;
}

}  // namespace

// ---------------------------------------------------------------------------------------------

const std::vector<DiffractiveGoal>& diffractiveGoals()
{
    static const std::vector<DiffractiveGoal> list = {
        {"grating", "Bend light into one direction",
         "A grating that sends the light into its first order at the angle you choose: a blazed relief, or its staircase.", 2, true},
        {"focus", "Focus light (a flat lens)", "A zone plate that brings parallel light to a focus at the distance you choose.", 2,
         true},
        {"split", "Split a beam into equal beams", "A binary phase grating that divides the light into two or three equal beams.",
         2, true},
        {"custom", "My own structure",
         "Any structure of the engine, built from its primitives (gratings, reliefs, zone plates, phase maps, composites).", 2, true},
        {"vortex", "Make a vortex beam",
         "A spiral phase plate: its thickness winds around the centre, so the light leaves with a phase that turns around the axis "
         "the number of times you choose (its topological charge), a dark core and a bright ring.",
         3, true},
        {"beam-shape", "Shape a beam",
         "Inverse design computes a phase element that turns the beam into a ring, a top hat, a line, a rectangle or a grid of spots "
         "in a lens's focal plane; an independent propagation checks the result.",
         3, true},
        {"image", "Project an image",
         "A phase hologram whose far field is a picture: lit by a laser, the element draws the picture, a message or a symbol in "
         "a lens's focal plane (or on a distant wall), while the element itself looks like noise.",
         4, true},
        {"hologram", "Computer-generated hologram",
         "A hologram of a picture reconstructed in a chosen plane: a lens's focal plane or a plane at a distance without a lens, "
         "encoded as a phase relief, a complex modulator or an amplitude mask.",
         4, true},
        {"two-images", "Two pictures, one surface",
         "One phase relief that shows one picture under one condition and another under a second: the light at two angles, at two "
         "wavelengths, or two distances. The same element is propagated under each condition and both pictures are measured, "
         "with what sharing the surface costs.",
         5, true},
        {"structural-colour", "Colour from structure",
         "Colour made by a microscopic grating (or a thin film) instead of a pigment: computed from its spectral response under "
         "sunlight, an LED or a lamp, and changing with the angles where a pigment's does not.",
         5, true},
    };
    return list;
}

const DiffractiveGoal* findDiffractiveGoal(const std::string& id)
{
    for (const DiffractiveGoal& g : diffractiveGoals())
        if (g.id == id)
            return &g;
    return nullptr;
}

double diffractiveMaterialIndex(const DiffractiveDesign& design, double wavelength) { return materialIndexAt(design, wavelength); }

json DiffractiveDesign::toJson() const
{
    json j = {{"goal", goal},
            {"source", {{"wavelength", wavelength}, {"beam", beam}, {"beamWaist", beamWaist}, {"incidence", incidence}}},
            {"conditions", {{"mode", mode}, {"material", material}, {"environmentIndex", environmentIndex}, {"aperture", aperture}}},
            {"target",
             {{"deflection", deflection},
              {"focalLength", focalLength},
              {"beams", beams},
              {"separation", separation},
              {"charge", charge},
              {"shape",
               {{"kind", shape.kind},
                {"radius", shape.radius},
                {"width", shape.width},
                {"height", shape.height},
                {"length", shape.length},
                {"thickness", shape.thickness},
                {"angle", shape.angle},
                {"count", shape.count},
                {"spacing", shape.spacing}}},
              {"algorithm", algorithm},
              {"samples", samples},
              {"hologram",
               {{"picture", hologram.picture},
                {"width", hologram.width},
                {"height", hologram.height},
                {"centreX", hologram.centreX},
                {"centreY", hologram.centreY},
                {"encoding", hologram.encoding},
                {"plane", hologram.plane},
                {"distance", hologram.distance},
                {"initial", hologram.initial},
                {"seed", hologram.seed}}},
              {"twoImages",
               {{"condition", twoImages.condition},
                {"picture", twoImages.picture},
                {"angle", twoImages.angle},
                {"wavelength", twoImages.wavelength},
                {"distance", twoImages.distance},
                {"depth", twoImages.depth}}}}},
            {"colour",
             {{"kind", colour.kind},
              {"period", colour.period},
              {"orientation", colour.orientation},
              {"profile", colour.profile},
              {"depth", colour.depth},
              {"coating", colour.coating},
              {"illuminant", colour.illuminant},
              {"lightAngle", colour.lightAngle},
              {"viewAngle", colour.viewAngle},
              {"sourceSize", colour.sourceSize}}},
            {"levels", levels},
            {"customStructure", customStructure},
            {"structure", optics::toJson(structure)},
            {"designKey", designKey},
            {"process", process}};
    // Written only when set, so that a design without it keeps its text and its fingerprint.
    if (iterations > 0)
        j["target"]["iterations"] = iterations;
    return j;
}

Result<DiffractiveDesign> diffractiveDesignFromJson(const json& j, const DiffractiveDesign& base)
{
    using R = Result<DiffractiveDesign>;
    if (!j.is_object())
        return R::failure("a diffractive design is a JSON object");
    DiffractiveDesign d = base;
    auto num = [](const json& o, const char* key, double& out) -> Status {
        if (!o.contains(key) || o[key].is_null())
            return Status::success();
        if (!o[key].is_number())
            return Status::failure(std::string("'") + key + "' must be a number");
        out = o[key].get<double>();
        return Status::success();
    };
    auto str = [](const json& o, const char* key, std::string& out) -> Status {
        if (!o.contains(key) || o[key].is_null())
            return Status::success();
        if (!o[key].is_string())
            return Status::failure(std::string("'") + key + "' must be a string");
        out = o[key].get<std::string>();
        return Status::success();
    };
    auto integer = [](const json& o, const char* key, int& out) -> Status {
        if (!o.contains(key) || o[key].is_null())
            return Status::success();
        if (!o[key].is_number_integer())
            return Status::failure(std::string("'") + key + "' must be a whole number");
        out = o[key].get<int>();
        return Status::success();
    };
    std::vector<Status> s;
    s.push_back(str(j, "goal", d.goal));
    s.push_back(integer(j, "levels", d.levels));
    s.push_back(str(j, "process", d.process));
    if (j.contains("customStructure")) {
        if (!j["customStructure"].is_boolean())
            return R::failure("'customStructure' must be true or false");
        d.customStructure = j["customStructure"].get<bool>();
    }
    for (const char* section : {"source", "conditions", "target"})
        if (j.contains(section) && !j[section].is_object())
            return R::failure(std::string("'") + section + "' must be an object");
    const json source = j.value("source", json::object()), conditions = j.value("conditions", json::object()),
               target = j.value("target", json::object());
    s.push_back(num(source, "wavelength", d.wavelength));
    s.push_back(str(source, "beam", d.beam));
    s.push_back(num(source, "beamWaist", d.beamWaist));
    s.push_back(num(source, "incidence", d.incidence));
    s.push_back(str(conditions, "mode", d.mode));
    s.push_back(str(conditions, "material", d.material));
    s.push_back(num(conditions, "environmentIndex", d.environmentIndex));
    s.push_back(num(conditions, "aperture", d.aperture));
    s.push_back(num(target, "deflection", d.deflection));
    s.push_back(num(target, "focalLength", d.focalLength));
    s.push_back(integer(target, "beams", d.beams));
    s.push_back(num(target, "separation", d.separation));
    s.push_back(integer(target, "charge", d.charge));
    s.push_back(str(target, "algorithm", d.algorithm));
    s.push_back(integer(target, "samples", d.samples));
    s.push_back(integer(target, "iterations", d.iterations));
    s.push_back(str(j, "designKey", d.designKey));
    if (target.contains("shape") && !target["shape"].is_null()) {
        const json& shape = target["shape"];
        if (!shape.is_object())
            return R::failure("'shape' must be an object");
        s.push_back(str(shape, "kind", d.shape.kind));
        for (const auto& [key, out] : std::vector<std::pair<const char*, double*>>{{"radius", &d.shape.radius},
                                                                                   {"width", &d.shape.width},
                                                                                   {"height", &d.shape.height},
                                                                                   {"length", &d.shape.length},
                                                                                   {"thickness", &d.shape.thickness},
                                                                                   {"angle", &d.shape.angle},
                                                                                   {"spacing", &d.shape.spacing}})
            s.push_back(num(shape, key, *out));
        int count = static_cast<int>(d.shape.count);
        s.push_back(integer(shape, "count", count));
        if (count < 1 || count > 64)
            return R::failure("the shape's spots number 1 to 64");
        d.shape.count = static_cast<std::size_t>(count);
    }
    if (target.contains("hologram") && !target["hologram"].is_null()) {
        const json& h = target["hologram"];
        if (!h.is_object())
            return R::failure("'hologram' must be an object");
        if (h.contains("picture") && !h["picture"].is_null()) {
            if (!h["picture"].is_object())
                return R::failure("the hologram's picture must be an object (its kind and what it needs)");
            d.hologram.picture = h["picture"];
        }
        for (const auto& [key, out] : std::vector<std::pair<const char*, double*>>{{"width", &d.hologram.width},
                                                                                   {"height", &d.hologram.height},
                                                                                   {"centreX", &d.hologram.centreX},
                                                                                   {"centreY", &d.hologram.centreY},
                                                                                   {"distance", &d.hologram.distance}})
            s.push_back(num(h, key, *out));
        s.push_back(str(h, "encoding", d.hologram.encoding));
        s.push_back(str(h, "plane", d.hologram.plane));
        s.push_back(str(h, "initial", d.hologram.initial));
        s.push_back(integer(h, "seed", d.hologram.seed));
    }
    if (target.contains("twoImages") && !target["twoImages"].is_null()) {
        const json& t = target["twoImages"];
        if (!t.is_object())
            return R::failure("'twoImages' must be an object");
        s.push_back(str(t, "condition", d.twoImages.condition));
        if (t.contains("picture") && !t["picture"].is_null()) {
            if (!t["picture"].is_object())
                return R::failure("the second picture must be an object (its kind and what it needs)");
            d.twoImages.picture = t["picture"];
        }
        for (const auto& [key, out] : std::vector<std::pair<const char*, double*>>{{"angle", &d.twoImages.angle},
                                                                                   {"wavelength", &d.twoImages.wavelength},
                                                                                   {"distance", &d.twoImages.distance},
                                                                                   {"depth", &d.twoImages.depth}})
            s.push_back(num(t, key, *out));
    }
    if (j.contains("colour") && !j["colour"].is_null()) {
        const json& c = j["colour"];
        if (!c.is_object())
            return R::failure("'colour' must be an object");
        for (const auto& [key, out] : std::vector<std::pair<const char*, std::string*>>{{"kind", &d.colour.kind},
                                                                                        {"profile", &d.colour.profile},
                                                                                        {"coating", &d.colour.coating},
                                                                                        {"illuminant", &d.colour.illuminant}})
            s.push_back(str(c, key, *out));
        for (const auto& [key, out] : std::vector<std::pair<const char*, double*>>{{"period", &d.colour.period},
                                                                                   {"orientation", &d.colour.orientation},
                                                                                   {"depth", &d.colour.depth},
                                                                                   {"lightAngle", &d.colour.lightAngle},
                                                                                   {"viewAngle", &d.colour.viewAngle},
                                                                                   {"sourceSize", &d.colour.sourceSize}})
            s.push_back(num(c, key, *out));
    }
    for (const Status& st : s)
        if (!st)
            return R::failure(st.message());
    if (j.contains("structure") && !j["structure"].is_null()) {
        auto structure = optics::structureFromJson(j["structure"]);
        if (!structure)
            return R::failure("structure: " + structure.message());
        d.structure = structure.value();
    }
    if (Status v = validateDiffractiveDesign(d); !v)
        return R::failure(v.message());
    return d;
}

Status validateDiffractiveDesign(const DiffractiveDesign& d)
{
    const DiffractiveGoal* goal = findDiffractiveGoal(d.goal);
    if (!goal)
        return Status::failure("unknown goal '" + d.goal + "' (grating, focus, split, custom, vortex, beam-shape, image, hologram, "
                               "two-images, structural-colour)");
    if (!goal->available)
        return Status::failure("the goal '" + goal->label + "' arrives with phase " + std::to_string(goal->phase) +
                               " of the diffractive designer");
    if (!(d.wavelength >= 200e-9 && d.wavelength <= 20e-6))
        return Status::failure("the wavelength must be between 200 nm and 20 µm");
    if (d.iterations != 0 && (d.iterations < 5 || d.iterations > 2000))
        return Status::failure("the inverse design's iterations are 5 to 2000 (0: each design's default)");
    if (d.beam != "plane" && d.beam != "gaussian")
        return Status::failure("the beam is plane or gaussian");
    if (d.beam == "gaussian" && !(d.beamWaist > 0.0))
        return Status::failure("a Gaussian beam needs a waist");
    if (!(std::abs(d.incidence) < 1.4))
        return Status::failure("the incidence must be below 80°");
    if (d.mode != "transmission" && d.mode != "reflection")
        return Status::failure("the mode is transmission or reflection");
    if (d.mode == "transmission" && !optics::findReferenceOpticalMaterial(d.material))
        return Status::failure("unknown material '" + d.material + "' (the engine's reference materials)");
    if (!(d.environmentIndex >= 1.0 && d.environmentIndex < 3.0))
        return Status::failure("the environment's index must be between 1 and 3");
    if (!(d.aperture >= 10e-6 && d.aperture <= 0.1))
        return Status::failure("the aperture must be between 10 µm and 100 mm");
    if (d.levels != 0 && (d.levels < 2 || d.levels > 64))
        return Status::failure("the levels are 0 (continuous) or 2 to 64");
    if (isColourGoal(d.goal))
        return validateColour(d);
    if (isTwoImagesGoal(d.goal)) {
        if (Status t = validateTwoImages(d); !t)
            return t;
        if (!twoImagesDesigned(d))
            return Status::success();
        return optics::validateStructure(d.structure);
    }
    if (d.goal == "grating" && !(std::abs(d.deflection) > 1e-4 && std::abs(d.deflection) < 1.4))
        return Status::failure("the deflection must be between 0.01° and 80°");
    if (d.goal == "focus") {
        if (!(d.focalLength >= 1e-3 && d.focalLength <= 10.0))
            return Status::failure("the focal length must be between 1 mm and 10 m");
        if (std::abs(d.incidence) > 1e-12)
            return Status::failure("the focus goal is computed at normal incidence in this version");
    }
    if (d.goal == "split") {
        if (d.beams != 2 && d.beams != 3)
            return Status::failure("the light splits into 2 or 3 beams");
        if (!(d.separation > 1e-4 && d.separation < 1.0))
            return Status::failure("the beams' separation must be between 0.01° and 57°");
    }
    if (d.goal == "vortex" || d.goal == "beam-shape") {
        if (!(d.focalLength >= 1e-3 && d.focalLength <= 10.0))
            return Status::failure("the lens's focal length must be between 1 mm and 10 m");
        if (std::abs(d.incidence) > 1e-12)
            return Status::failure("the " + d.goal + " goal is computed at normal incidence in this version");
    }
    if (d.goal == "vortex" && (d.charge == 0 || std::abs(d.charge) > 20))
        return Status::failure("the topological charge is a whole number from −20 to 20, not 0");
    if (d.goal == "vortex" && d.levels == 2)
        return Status::failure("a binary spiral plate sends equal light into the charges l and −l and makes no single vortex: use 3 "
                               "or more levels, or a continuous plate");
    if (d.goal == "beam-shape") {
        if (d.samples < 32 || d.samples > 256 || d.samples % 2)
            return Status::failure("the element's cells number 32 to 256 a side, an even number");
        if (d.algorithm != "auto" && !optics::findWaveDesignAlgorithm(d.algorithm))
            return Status::failure("unknown algorithm '" + d.algorithm + "' (auto, gerchberg-saxton, adjoint-gradient)");
        if (std::find(optics::beamShapeKinds().begin(), optics::beamShapeKinds().end(), d.shape.kind) == optics::beamShapeKinds().end())
            return Status::failure("unknown shape '" + d.shape.kind + "' (ring, rectangle, line, spots, top-hat)");
        optics::WaveDesignProblem probe;
        probe.input.nx = probe.input.ny = static_cast<std::size_t>(d.samples);
        probe.input.dx = probe.input.dy = d.aperture / d.samples;
        probe.input.wavelength = d.wavelength;
        probe.input.index = d.environmentIndex;
        probe.distance = d.focalLength;
        if (auto t = optics::beamShapeTarget(d.shape, optics::waveOutputGrid(probe)); !t)
            return Status::failure("the shape: " + t.message());
        // The structure is the phase map once it is designed; until then it is not used.
        if (!beamShapeDesigned(d))
            return Status::success();
    }
    if (isHologramGoal(d.goal)) {
        const DiffractiveHologram& h = d.hologram;
        if (d.samples < 32 || d.samples > 256 || d.samples % 2)
            return Status::failure("the hologram's cells number 32 to 256 a side, an even number");
        if (std::abs(d.incidence) > 1e-12)
            return Status::failure("a hologram is designed for light at normal incidence in this version");
        if (h.encoding != "phase" && h.encoding != "complex" && h.encoding != "amplitude")
            return Status::failure("the hologram's encoding is phase, complex or amplitude");
        if (h.plane != "lens" && h.plane != "fresnel")
            return Status::failure("the hologram's reconstruction plane is lens (a lens's focal plane) or fresnel (at a distance)");
        if (d.goal == "image" && (h.encoding != "phase" || h.plane != "lens"))
            return Status::failure("the image goal is a phase hologram reconstructed in a lens's focal plane (the hologram goal offers "
                                   "the others)");
        if (h.encoding == "phase" && d.algorithm != "auto" && !optics::findWaveDesignAlgorithm(d.algorithm))
            return Status::failure("unknown algorithm '" + d.algorithm + "' (auto, gerchberg-saxton, adjoint-gradient)");
        if (h.initial != "quadratic" && h.initial != "random")
            return Status::failure("the hologram's starting phase is quadratic or random");
        if (h.seed < 1)
            return Status::failure("the random seed is a whole number from 1");
        if (!h.picture.is_object() || !h.picture.contains("kind"))
            return Status::failure("the hologram needs a picture (its kind and what it needs)");
        if (!(h.width > 0.0 && h.width <= 1.0 && h.height > 0.0 && h.height <= 1.0))
            return Status::failure("the picture's width and height are shares of the window, above 0 and at most 1");
        if (std::abs(h.centreX) + 0.5 * h.width > 0.5 + 1e-9 || std::abs(h.centreY) + 0.5 * h.height > 0.5 + 1e-9)
            return Status::failure("the picture must lie inside the reconstruction window");
        if (h.encoding == "amplitude" && !(std::abs(h.centreX) > 1.5 * h.width || std::abs(h.centreY) > 1.5 * h.height))
            return Status::failure("an amplitude hologram shows the picture's twin mirrored through the axis and a halo about the axis "
                                   "as wide as twice the picture: place the picture in one quadrant, its centre more than one and a "
                                   "half times its size from an axis");
        if (h.plane == "lens" && !(d.focalLength >= 1e-3 && d.focalLength <= 10.0))
            return Status::failure("the lens's focal length must be between 1 mm and 10 m");
        if (h.plane == "fresnel") {
            if (!(h.distance > 0.0 && h.distance <= 100.0))
                return Status::failure("the reconstruction distance must be above 0 and at most 100 m");
            const double dx = d.aperture / d.samples;
            const double reach = std::max(std::abs(h.centreX) + 0.5 * h.width, std::abs(h.centreY) + 0.5 * h.height);
            const double nearest = hologramNearestDistance(d);
            if (!std::isfinite(nearest))
                return Status::failure("a Fresnel hologram's picture must stay clear of its window's edge: move it nearer the axis or "
                                       "make it smaller");
            if (!(h.distance >= nearest))
                return Status::failure(format("a Fresnel hologram of %.0f cells of %.3g µm, its picture reaching %.0f %% of the window "
                                              "from the axis, forms it no nearer than %.3g m: choose a longer distance, or keep the "
                                              "picture nearer the axis",
                                              static_cast<double>(d.samples), dx * 1e6, 100.0 * reach, nearest));
        }
        if (!hologramDesigned(d))
            return Status::success();
    }
    return optics::validateStructure(d.structure);
}

json StructureRecommendation::toJson() const
{
    return {{"structure", optics::toJson(structure)},
            {"title", title},
            {"reason", reason},
            {"expectedEfficiency", expectedEfficiency},
            {"notes", notes},
            {"pending", pending}};
}

// ---------------------------------------------------------------------------------------------
// The beam shaper (REQ-CHAT-20261206-024).

double beamShapeWindow(const DiffractiveDesign& d)
{
    if (!(d.aperture > 0.0) || !(d.environmentIndex > 0.0))
        return 0.0;
    return static_cast<double>(d.samples) * (d.wavelength / d.environmentIndex) * d.focalLength / d.aperture;
}

optics::BeamShape fittedBeamShape(const DiffractiveDesign& d, const std::string& kind)
{
    const double w = beamShapeWindow(d);
    auto round2 = [](double v) {
        if (!(v > 0.0))
            return v;
        const double unit = std::pow(10.0, std::floor(std::log10(v)) - 1.0);
        return std::round(v / unit) * unit;
    };
    optics::BeamShape s;
    s.kind = kind;
    s.radius = round2((kind == "top-hat" ? 0.2 : 0.22) * w);
    s.thickness = round2(0.04 * w);
    s.width = round2(0.4 * w);
    s.height = round2(0.25 * w);
    s.length = round2(0.6 * w);
    s.spacing = round2(0.2 * w);
    s.count = d.shape.count > 0 ? d.shape.count : 9;
    s.centreX = d.shape.centreX;
    s.centreY = d.shape.centreY;
    return s;
}

std::string beamShapeKey(const DiffractiveDesign& d)
{
    const json problem = {{"wavelength", d.wavelength}, {"beam", d.beam},
                          {"beamWaist", d.beam == "gaussian" ? d.beamWaist : 0.0},
                          {"aperture", d.aperture}, {"environmentIndex", d.environmentIndex},
                          {"focalLength", d.focalLength}, {"shape", d.toJson()["target"]["shape"]},
                          {"levels", d.levels}, {"samples", d.samples}, {"algorithm", d.algorithm}};
    json keyed = problem;
    if (d.iterations > 0)
        keyed["iterations"] = d.iterations;
    // FNV-1a over the problem's text: stable across runs and machines.
    std::uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : keyed.dump()) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

bool beamShapeDesigned(const DiffractiveDesign& d)
{
    return d.goal == "beam-shape" && !d.designKey.empty() && d.structure.primitive == "phase-map" && d.structure.mapNx > 0 &&
           d.designKey == beamShapeKey(d);
}

Result<optics::WaveDesignProblem> beamShapeProblem(const DiffractiveDesign& d, std::size_t cells)
{
    using R = Result<optics::WaveDesignProblem>;
    optics::WaveGrid g;
    g.nx = g.ny = cells;
    g.dx = g.dy = d.aperture / static_cast<double>(cells);
    g.wavelength = d.wavelength;
    g.index = d.environmentIndex;
    optics::WaveDesignProblem p;
    if (d.beam == "gaussian") {
        optics::GaussianBeam b;
        b.waist = d.beamWaist;
        b.power = 0.5 * kPi * d.beamWaist * d.beamWaist;  // peak irradiance 1, as on the simulation's grids
        auto field = optics::gaussianBeam(g, b);
        if (!field)
            return R::failure(field.message());
        p.input = field.take();
    } else {
        auto field = optics::planeWave(g, 1.0, 0.0, 0.0);
        if (!field)
            return R::failure(field.message());
        p.input = field.take();
    }
    p.geometry = optics::WaveDesignGeometry::FourierLens;
    p.distance = d.focalLength;
    p.levels = d.levels;
    auto target = optics::beamShapeTarget(d.shape, optics::waveOutputGrid(p));
    if (!target)
        return R::failure("the shape: " + target.message());
    p.target = target.take();
    return p;
}

Result<BeamShapeDesign> designBeamShaper(const DiffractiveDesign& d, bool preview, resonant::compute::ThreadPool* pool,
                                         const optics::WaveDesignProgress* progress)
{
    using R = Result<BeamShapeDesign>;
    if (d.goal != "beam-shape")
        return R::failure("only a beam-shape design is inverse-designed");
    if (Status v = validateDiffractiveDesign(d); !v)
        return R::failure(v.message());
    const std::size_t cells = preview ? std::min<std::size_t>(64, static_cast<std::size_t>(d.samples))
                                      : static_cast<std::size_t>(d.samples);
    auto problem = beamShapeProblem(d, cells);
    if (!problem)
        return R::failure(problem.message());
    optics::WaveDesignSettings settings;
    settings.algorithm = d.algorithm;
    settings.iterations = d.iterations > 0 ? static_cast<std::size_t>(preview ? std::min(d.iterations, 40) : d.iterations)
                                            : (preview ? 40 : 80);
    settings.levelIterations = preview ? 15 : 30;
    auto result = optics::designPhase(problem.value(), settings, pool, progress);
    if (!result)
        return R::failure(result.message());
    BeamShapeDesign out;
    out.problem = problem.take();
    out.result = result.take();
    out.design = d;
    optics::DiffractiveStructure& s = out.design.structure;
    s = optics::DiffractiveStructure{};
    s.primitive = "phase-map";
    s.modulation = "phase";
    s.designWavelength = d.wavelength;
    s.mapNx = s.mapNy = cells;
    s.mapDx = s.mapDy = d.aperture / static_cast<double>(cells);
    // The map's cell i spans [i, i + 1) pitches from its corner; shifted half a cell, each cell is
    // centred on the design's sample (WaveField's convention: sample n/2 at the centre).
    s.centreX = s.centreY = -0.5 * s.mapDx;
    s.phaseMap = out.result.phase;
    for (double& v : s.phaseMap) {
        v = std::fmod(v, kTwoPi);
        if (v < 0.0)
            v += kTwoPi;
    }
    out.design.customStructure = false;
    out.design.designKey = preview ? std::string() : beamShapeKey(out.design);
    return out;
}

// ---------------------------------------------------------------------------------------------
// The picture and the computer-generated hologram (REQ-CHAT-20261206-025).

bool isHologramGoal(const std::string& goal) { return goal == "image" || goal == "hologram"; }

DiffractiveDesign defaultHologramDesign()
{
    DiffractiveDesign d;
    d.goal = "image";
    d.wavelength = 633e-9;
    d.aperture = 6e-3;
    d.focalLength = 0.2;
    d.material = "fused-silica";
    d.levels = 8;
    d.algorithm = "gerchberg-saxton";
    d.samples = 128;
    return d;
}

namespace {

// The incident light on cells × cells cells over the aperture (a beam shaper's and a hologram's).
Result<optics::WaveField> incidentCells(const DiffractiveDesign& d, std::size_t cells)
{
    optics::WaveGrid g;
    g.nx = g.ny = cells;
    g.dx = g.dy = d.aperture / static_cast<double>(cells);
    g.wavelength = d.wavelength;
    g.index = d.environmentIndex;
    if (d.beam == "gaussian") {
        optics::GaussianBeam b;
        b.waist = d.beamWaist;
        b.power = 0.5 * kPi * d.beamWaist * d.beamWaist;  // peak irradiance 1, as on the simulation's grids
        return optics::gaussianBeam(g, b);
    }
    return optics::planeWave(g, 1.0, 0.0, 0.0);
}

// The problem's geometry without its light or target (enough for its output grid).
optics::WaveDesignProblem hologramGeometry(const DiffractiveDesign& d, std::size_t cells)
{
    optics::WaveDesignProblem p;
    p.input.nx = p.input.ny = cells;
    p.input.dx = p.input.dy = d.aperture / static_cast<double>(cells);
    p.input.wavelength = d.wavelength;
    p.input.index = d.environmentIndex;
    p.geometry = d.hologram.plane == "fresnel" ? optics::WaveDesignGeometry::Fresnel : optics::WaveDesignGeometry::FourierLens;
    p.distance = d.hologram.plane == "fresnel" ? d.hologram.distance : d.focalLength;
    p.levels = d.hologram.encoding == "phase" ? d.levels : 0;
    return p;
}

}  // namespace

double hologramNearestDistance(const DiffractiveDesign& d)
{
    const DiffractiveHologram& h = d.hologram;
    const double dx = d.aperture / std::max(2, d.samples), lambda = d.wavelength / d.environmentIndex;
    const double reach = std::max(std::abs(h.centreX) + 0.5 * h.width, std::abs(h.centreY) + 0.5 * h.height);
    // The lit element's half-width: all of a plane wave's; a Gaussian's holding all but 10⁻³ of
    // its power along an axis (1.65 w).
    const double lit = d.beam == "gaussian" ? std::min(0.5 * d.aperture, 1.65 * d.beamWaist) : 0.5 * d.aperture;
    if (!(reach < 0.49))
        return std::numeric_limits<double>::infinity();
    return std::max(d.samples * dx * dx / lambda, 2.0 * dx * lit / (lambda * (1.0 - 2.0 * reach)));
}

double hologramWindow(const DiffractiveDesign& d)
{
    const optics::WaveOutputGrid g = optics::waveOutputGrid(hologramGeometry(d, static_cast<std::size_t>(std::max(2, d.samples))));
    return g.dx * static_cast<double>(g.nx);
}

std::string hologramKey(const DiffractiveDesign& d)
{
    const json problem = {{"wavelength", d.wavelength}, {"beam", d.beam},
                          {"beamWaist", d.beam == "gaussian" ? d.beamWaist : 0.0},
                          {"aperture", d.aperture}, {"environmentIndex", d.environmentIndex},
                          {"focalLength", d.hologram.plane == "lens" ? d.focalLength : 0.0},
                          {"hologram", d.toJson()["target"]["hologram"]}, {"goal", d.goal},
                          {"levels", d.hologram.encoding == "phase" ? d.levels : 0}, {"samples", d.samples},
                          {"algorithm", d.hologram.encoding == "phase" ? d.algorithm : std::string("direct")}};
    json keyed = problem;
    if (d.iterations > 0)
        keyed["iterations"] = d.iterations;
    std::uint64_t h = 1469598103934665603ULL;  // FNV-1a, as beamShapeKey
    for (unsigned char c : keyed.dump()) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(h));
    return text;
}

bool hologramDesigned(const DiffractiveDesign& d)
{
    return isHologramGoal(d.goal) && !d.designKey.empty() && d.structure.primitive == "phase-map" && d.structure.mapNx > 0 &&
           d.designKey == hologramKey(d);
}

Result<optics::WaveDesignProblem> hologramProblem(const DiffractiveDesign& d, std::size_t cells)
{
    using R = Result<optics::WaveDesignProblem>;
    optics::WaveDesignProblem p = hologramGeometry(d, cells);
    auto light = incidentCells(d, cells);
    if (!light)
        return R::failure(light.message());
    p.input = light.take();
    const optics::WaveOutputGrid out = optics::waveOutputGrid(p);
    const double window = out.dx * static_cast<double>(out.nx);
    const DiffractiveHologram& h = d.hologram;
    // The picture drawn with about four of its pixels to each of the window's cells it covers.
    const auto pixels = [&](double share) {
        return static_cast<std::size_t>(std::clamp(std::ceil(4.0 * share * static_cast<double>(cells)), 16.0, 512.0));
    };
    auto picture = hologramPicture(h.picture, pixels(h.width), pixels(h.height));
    if (!picture)
        return R::failure("the picture: " + picture.message());
    optics::HologramPlacement place;
    place.width = h.width * window;
    place.height = h.height * window;
    place.centreX = h.centreX * window;
    place.centreY = h.centreY * window;
    auto target = optics::hologramTarget(picture.value(), place, out);
    if (!target)
        return R::failure("the picture: " + target.message());
    p.target = target.take();
    return p;
}

optics::HologramSettings hologramSettings(const DiffractiveDesign& d, bool preview)
{
    optics::HologramSettings s;
    auto encoding = optics::hologramEncodingFromId(d.hologram.encoding);
    s.encoding = encoding ? encoding.value() : optics::HologramEncoding::Phase;
    s.design.algorithm = s.encoding == optics::HologramEncoding::Phase ? d.algorithm : std::string("direct");
    s.design.initial = d.hologram.initial;
    s.design.seed = static_cast<unsigned>(std::max(1, d.hologram.seed));
    s.design.iterations = d.iterations > 0 ? static_cast<std::size_t>(preview ? std::min(d.iterations, 30) : d.iterations)
                                           : (preview ? 30 : 60);
    s.design.levelIterations = preview ? 15 : 30;
    return s;
}

double hologramPhaseScale(const DiffractiveDesign& d, double wavelength)
{
    return optics::reliefPhaseScale(d.wavelength, wavelength, gratingMode(d), materialIndexAt(d, d.wavelength), materialIndexAt(d, wavelength),
                                    d.environmentIndex);
}

Result<HologramElementDesign> designHologramElement(const DiffractiveDesign& d, bool preview, resonant::compute::ThreadPool* pool,
                                                    const optics::WaveDesignProgress* progress)
{
    using R = Result<HologramElementDesign>;
    if (!isHologramGoal(d.goal))
        return R::failure("only an image or a hologram design is designed as a hologram");
    if (Status v = validateDiffractiveDesign(d); !v)
        return R::failure(v.message());
    // A preview has fewer cells, except a Fresnel hologram's: coarser cells would need a longer
    // distance (N dx²/λ grows with the pitch).
    const std::size_t cells = preview && d.hologram.plane != "fresnel" ? std::min<std::size_t>(64, static_cast<std::size_t>(d.samples))
                                                                        : static_cast<std::size_t>(d.samples);
    auto problem = hologramProblem(d, cells);
    if (!problem)
        return R::failure(problem.message());
    auto result = optics::designHologram(problem.value(), hologramSettings(d, preview), pool, progress);
    if (!result) {
        if (d.hologram.plane == "fresnel" && result.message().find("paraxial") != std::string::npos)
            return R::failure(result.message() + " (the light from fine cells to the picture's far side is too steep for the Fresnel "
                                                 "transform at any distance: use coarser cells, keep the picture nearer the axis, or "
                                                 "reconstruct it in a lens's focal plane)");
        return R::failure(result.message());
    }
    HologramElementDesign out;
    out.problem = problem.take();
    out.result = result.take();
    out.design = d;
    optics::DiffractiveStructure& s = out.design.structure;
    s = optics::DiffractiveStructure{};
    s.primitive = "phase-map";
    s.modulation = "phase";
    s.designWavelength = d.wavelength;
    s.mapNx = s.mapNy = cells;
    s.mapDx = s.mapDy = d.aperture / static_cast<double>(cells);
    s.centreX = s.centreY = -0.5 * s.mapDx;  // each cell centred on the design's sample (as a beam shaper's)
    s.phaseMap = out.result.phase;
    if (out.result.encoding != optics::HologramEncoding::Phase) {
        s.amplitudeMap.resize(out.result.transmission.size());
        for (std::size_t k = 0; k < s.amplitudeMap.size(); ++k)
            s.amplitudeMap[k] = std::min(1.0, std::abs(out.result.transmission[k]));
    }
    out.design.customStructure = false;
    out.design.designKey = preview ? std::string() : hologramKey(out.design);
    return out;
}

Result<StructureRecommendation> recommendStructure(const DiffractiveDesign& d)
{
    using R = Result<StructureRecommendation>;
    if (Status v = validateDiffractiveDesign(d); !v)
        return R::failure(v.message());
    StructureRecommendation rec;
    optics::DiffractiveStructure& s = rec.structure;
    s.designWavelength = d.wavelength;
    const double nOut = d.environmentIndex, lambda = d.wavelength;
    const double nIn = d.environmentIndex;
    const int levels = d.levels;
    auto levelsText = [](int l) { return l == 0 ? std::string("continuous") : std::to_string(l) + " levels"; };
    if (d.customStructure || d.goal == "custom") {
        rec.structure = d.structure;
        rec.title = "Your structure: " + d.structure.primitive;
        rec.reason = "You build the structure from the engine's primitives; " + optics::structurePrimitiveSummary(d.structure.primitive);
        rec.expectedEfficiency = -1.0;
    } else if (d.goal == "grating") {
        // The grating equation: d (n_out sin θ₁ − n_in sin θ_i) = λ.
        const double period = lambda / (nOut * std::sin(d.deflection) - nIn * std::sin(d.incidence));
        if (!(std::abs(period) > 0.0) || !std::isfinite(period))
            return R::failure("no grating sends the first order to that angle from this incidence");
        optics::DiffractiveStructure blaze;
        blaze.primitive = "blazed-grating";
        blaze.period = std::abs(period);
        blaze.orientation = period > 0.0 ? 0.0 : kPi;
        blaze.phaseDepth = kTwoPi;
        blaze.designWavelength = lambda;
        if (levels == 0) {
            s = blaze;
        } else {
            s.primitive = levels == 2 ? "binary-relief" : "multilevel-relief";
            s.levels = levels;
            s.designWavelength = lambda;
            s.children = {blaze};
        }
        rec.expectedEfficiency = optics::quantizationEfficiency(levels);
        rec.title = "Blazed grating, " + levelsText(levels);
        rec.reason = format("A blazed relief puts the light into one order: its sawtooth adds a phase that rises by 2π across each "
                            "%.3g µm period, which tilts the wave by the first order's angle. ",
                            std::abs(period) * 1e6) +
                     (levels == 0 ? std::string("Continuous, scalar theory sends all of it (100 %) into the first order.")
                                  : format("As a staircase of %.0f levels it keeps sinc²(1/L) = %.1f %% of the light in the first "
                                           "order; more levels keep more, at the cost of finer steps.",
                                           levels, 100.0 * rec.expectedEfficiency));
    } else if (d.goal == "split") {
        s.primitive = "linear-grating";
        s.profile = "binary";
        s.dutyCycle = 0.5;
        s.designWavelength = lambda;
        if (d.beams == 2) {
            // Orders ±1, each at ±separation/2.
            s.period = lambda / (nOut * std::sin(0.5 * d.separation));
            s.phaseDepth = kPi;
            rec.expectedEfficiency = 8.0 / (kPi * kPi);
            rec.reason = format("A binary phase grating of depth π cancels the straight-through light and sends 40.5 %% into each "
                                "of the orders ±1, %.3g° apart; together %.1f %%, the rest into the weaker odd orders.",
                                d.separation * 180.0 / kPi, 100.0 * rec.expectedEfficiency);
        } else {
            // Orders −1, 0, +1 equal: cos²(φ/2) = 4 sin²(φ/2)/π², φ = 2 atan(π/2).
            s.period = lambda / (nOut * std::sin(d.separation));
            s.phaseDepth = 2.0 * std::atan(kPi / 2.0);
            const double eta0 = std::pow(std::cos(0.5 * s.phaseDepth), 2.0);
            rec.expectedEfficiency = 3.0 * eta0;
            rec.reason = format("A binary phase grating of depth %.3f rad (2 atan(π/2)) makes the orders −1, 0 and +1 equal: "
                                "%.1f %% each, %.1f %% together, the neighbours %.3g° apart.",
                                s.phaseDepth, 100.0 * eta0, 100.0 * rec.expectedEfficiency, d.separation * 180.0 / kPi);
        }
        rec.title = "Binary phase grating for " + std::to_string(d.beams) + " beams";
    } else if (d.goal == "focus") {
        s.primitive = "zone-plate";
        s.region = "all";
        optics::ZonePlateDesign& zp = s.zonePlate;
        zp.wavelength = lambda;
        zp.focalLength = d.focalLength;
        zp.aperture = d.aperture;
        zp.zoneCount = 0;
        zp.index = nOut;
        zp.type = levels == 0 ? optics::ZonePlateType::Kinoform
                  : levels == 2 ? optics::ZonePlateType::BinaryPhase
                                : optics::ZonePlateType::Multilevel;
        zp.levels = std::max(levels, 2);
        double first = 0.0;
        for (const optics::ZonePlateFocus& f : optics::zonePlateFoci(zp, 1))
            if (f.order == 1)
                first = f.efficiency;
        rec.expectedEfficiency = first;
        rec.title = "Fresnel zone plate, " + levelsText(levels);
        rec.reason = format("Rings whose phase delays make the light from every ring arrive in step at %.3g mm: a flat lens. %d "
                            "zones over the %.3g mm aperture, the outermost %.3g µm wide. ",
                            d.focalLength * 1e3, optics::zoneCount(zp), d.aperture * 1e3, optics::outermostZoneWidth(zp) * 1e6) +
                     format("Scalar theory focuses %.1f %% of the light into the first-order focus.", 100.0 * first);
    } else if (d.goal == "vortex") {
        const int l = d.charge, turns = std::abs(l);
        s.primitive = "radial-grating";
        s.spokes = l;
        s.profile = levels == 0 ? "blazed" : "multilevel";
        s.levels = std::max(levels, 2);
        s.phaseDepth = kTwoPi;
        s.designWavelength = lambda;
        rec.expectedEfficiency = optics::quantizationEfficiency(levels);
        rec.title = "Spiral phase plate, charge " + std::to_string(l) + ", " + levelsText(levels);
        const std::string times = turns == 1 ? std::string("once") : std::to_string(turns) + " times";
        rec.reason = "A spiral phase plate: its thickness climbs by one wave and drops back " + times +
                     " around the centre, so the light leaves with the phase l θ = " + std::to_string(l) +
                     " θ, a wavefront that winds around the axis like a helix. On the axis the light from opposite sides arrives out "
                     "of step and cancels: the beam keeps a dark core, and in the focal plane of the " +
                     format("%.4g mm lens it becomes a bright ring. ", d.focalLength * 1e3);
        rec.reason += levels == 0 ? std::string("Continuous, all of the light carries the charge.")
                                  : format("As a staircase of %.0f levels around each turn it keeps sinc²(1/L) = %.1f %% of the light in "
                                           "that charge; the rest goes into the charges l (1 ± L) and beyond.",
                                           levels, 100.0 * rec.expectedEfficiency);
        // The sectors narrow to nothing at the centre: finer than a wavelength within |l| λ/π.
        const double r0 = turns * lambda / kPi;
        const double w = d.beam == "gaussian" ? d.beamWaist : 0.5 * d.aperture;
        const double share = d.beam == "gaussian" ? 1.0 - std::exp(-2.0 * r0 * r0 / (w * w)) : kPi * r0 * r0 / (d.aperture * d.aperture);
        rec.notes.push_back(format("The sectors narrow towards the centre (local period 2πr/|l|): within %.2g µm of it they are finer "
                                   "than the wavelength and scalar theory does not describe them; that disc receives %.1e of the "
                                   "light.",
                                   r0 * 1e6, share));
    } else if (d.goal == "beam-shape") {
        const bool designed = beamShapeDesigned(d);
        rec.structure = d.structure;
        rec.pending = !designed;
        rec.expectedEfficiency = -1.0;
        const std::string kind = d.shape.kind == "top-hat" ? "top hat" : d.shape.kind == "spots" ? "grid of spots" : d.shape.kind;
        rec.title = designed ? format("Inverse-designed phase element, %.0f × %.0f cells", static_cast<double>(d.structure.mapNx),
                                      static_cast<double>(d.structure.mapNy)) +
                                   ", " + levelsText(levels)
                             : "Inverse-designed phase element (computed when you calculate)";
        rec.reason = "No closed form gives the phase that makes a " + kind +
                     ": an optimizer searches for it. It starts from a phase suited to the shape (a cone for a ring, a lens-like "
                     "curvature for a filled shape), then improves it by the iterative Fourier transform (Gerchberg-Saxton) and the "
                     "adjoint gradient, judging each step by the light its fast model predicts in the lens's focal plane. " +
                     (levels == 0 ? std::string("The phase is continuous.")
                                  : format("The phase is then put onto %.0f levels and refined there; the cost of the levels is stated.",
                                           levels)) +
                     " Every figure LumaForge reports comes from an independent propagation of the finished element, never from the "
                     "optimizer.";
        const double cell = d.aperture / d.samples;
        rec.notes.push_back(format("%.0f × %.0f cells of %.3g µm, %.0f wavelengths wide: the thin-element (scalar) model holds for "
                                   "features this coarse.",
                                   static_cast<double>(d.samples), static_cast<double>(d.samples), cell * 1e6, cell / lambda));
        rec.notes.push_back(format("In the focal plane each cell of the output is λf/D = %.3g µm: the finest detail of the shape "
                                   "the element can make.",
                                   lambda * d.focalLength / d.aperture * 1e6));
        if (d.mode == "transmission")
            rec.notes.push_back(format("A 2π phase needs a relief %.3g µm deep in the material.",
                                       optics::depthForPhase(kTwoPi, lambda, optics::GratingMode::Transmission, materialIndexAt(d, lambda),
                                                             d.environmentIndex) *
                                           1e6));
        return rec;
    } else if (isHologramGoal(d.goal)) {
        const DiffractiveHologram& h = d.hologram;
        const bool designed = hologramDesigned(d);
        rec.structure = d.structure;
        rec.pending = !designed;
        rec.expectedEfficiency = -1.0;
        const std::string what = h.encoding == "phase"     ? "Phase hologram"
                                 : h.encoding == "complex" ? "Complex hologram (amplitude and phase)"
                                                           : "Amplitude hologram (a mask)";
        rec.title = designed ? what + format(", %.0f × %.0f cells", static_cast<double>(d.structure.mapNx),
                                             static_cast<double>(d.structure.mapNy)) +
                                   (h.encoding == "phase" ? ", " + levelsText(levels) : std::string())
                             : what + " (computed when you calculate)";
        const std::string plane = h.plane == "lens" ? format("the focal plane of a %.4g mm lens", d.focalLength * 1e3)
                                                    : format("a plane %.4g m away, without a lens", h.distance);
        rec.reason = "A computer-generated hologram of " + pictureDescription(h.picture) + ", reconstructed in " + plane + ". ";
        if (h.encoding == "phase")
            rec.reason += "The element only delays the light (a relief), so all of the light passes it; no closed form gives the delays "
                          "that draw a picture, so an algorithm finds them: Gerchberg-Saxton (the iterative Fourier transform) goes back "
                          "and forth between the element and the picture, keeping the picture's brightness in one plane and the "
                          "element's phase-only light in the other, from a " +
                          std::string(h.initial == "quadratic" ? "smooth curved start that spreads the light over the picture."
                                                               : "random start (a diffuse hologram).");
        else if (h.encoding == "complex")
            rec.reason += "The element changes the light's amplitude and phase: the picture's field, with a random phase, is carried "
                          "back to the element once, and the element absorbs what the picture does not need. It needs a modulator "
                          "(or a two-layer element): no single relief makes it.";
        else
            rec.reason += "The element is a mask of grey levels: it makes the picture off the axis, its twin mirrored through the "
                          "axis, and the undiffracted light between them; at most a sixteenth of the light reaches the picture.";
        rec.reason += " Every figure LumaForge reports comes from an independent propagation of the finished element, never from the "
                      "algorithm's own estimate.";
        const double cell = d.aperture / d.samples;
        rec.notes.push_back(format("%.0f × %.0f cells of %.3g µm, %.0f wavelengths wide: the thin-element (scalar) model holds for "
                                   "features this coarse.",
                                   static_cast<double>(d.samples), static_cast<double>(d.samples), cell * 1e6, cell / lambda));
        const double window = hologramWindow(d);
        rec.notes.push_back(format("The reconstruction window is %.3g mm wide; each of its %.0f cells is %.3g µm, the finest detail of "
                                   "the picture.",
                                   window * 1e3, static_cast<double>(d.samples), window / d.samples * 1e6));
        if (h.encoding == "phase" && d.mode == "transmission")
            rec.notes.push_back(format("A 2π phase needs a relief %.3g µm deep in the material.",
                                       optics::depthForPhase(kTwoPi, lambda, optics::GratingMode::Transmission, materialIndexAt(d, lambda),
                                                             d.environmentIndex) *
                                           1e6));
        rec.notes.push_back("Coherent light makes a hologram's picture grainy (speckle); its contrast is measured and reported.");
        return rec;
    } else if (isTwoImagesGoal(d.goal)) {
        const DiffractiveHologram& h = d.hologram;
        const DiffractiveTwoImages& t = d.twoImages;
        const bool designed = twoImagesDesigned(d);
        rec.structure = d.structure;
        rec.pending = !designed;
        rec.expectedEfficiency = -1.0;
        rec.title = designed ? format("One phase relief for two pictures, %.0f × %.0f cells", static_cast<double>(d.structure.mapNx),
                                      static_cast<double>(d.structure.mapNy)) +
                                   ", " + levelsText(levels)
                             : std::string("One phase relief for two pictures (computed when you calculate)");
        const std::vector<std::string> names = twoImagesConditionNames(d);
        rec.reason = "One element that shows " + pictureDescription(h.picture) + " " + names[0] + " and " +
                     pictureDescription(t.picture) + " " + names[1] + ". ";
        if (t.condition == "angle") {
            const AngleRange range = twoImagesAngleRange(d);
            rec.reason += format("Light tilted by θ leaves a thin element with the same pattern turned by θ: in the lens's focal plane "
                                 "each picture moves by f sin θ. The element's far field holds both pictures side by side, and each "
                                 "light angle brings its own to the centre; the angle between the lights must separate them (%.2f° to "
                                 "%.2f° for these pictures and cells).",
                                 range.minimum / kDegree, range.maximum / kDegree);
        } else if (t.condition == "wavelength") {
            rec.reason += "A relief one wave deep gives two colours nearly the same phase pattern: their pictures would be alike. A relief "
                          "several waves deep gives each wavelength its own phase (its optical path over the wavelength, with the "
                          "material's dispersion), and the design uses that freedom.";
        } else {
            rec.reason += "The element's light reaches both planes: each picture is focused in its own plane and spread out in the other. "
                          "Planes closer than the element's depth of focus cannot be told apart.";
        }
        rec.reason += " Both conditions are designed together (a joint iterative Fourier transform, then a joint gradient descent), and "
                      "every figure LumaForge reports is an independent propagation of the one element under each condition, with "
                      "what each would reach alone.";
        const double cell = d.aperture / d.samples;
        rec.notes.push_back(format("%.0f × %.0f cells of %.3g µm, %.0f wavelengths wide: the thin-element (scalar) model holds for "
                                   "features this coarse.",
                                   static_cast<double>(d.samples), static_cast<double>(d.samples), cell * 1e6, cell / lambda));
        if (t.condition == "wavelength" && d.mode == "transmission")
            rec.notes.push_back(format("The relief is about %.1f waves deep: %.3g µm in the material.",
                                       t.depth > 0.0 ? t.depth : 4.0,
                                       (t.depth > 0.0 ? t.depth : 4.0) *
                                           optics::depthForPhase(kTwoPi, lambda, optics::GratingMode::Transmission, materialIndexAt(d, lambda),
                                                                 d.environmentIndex) *
                                           1e6));
        rec.notes.push_back("Polarization cannot tell the conditions apart for a scalar thin element; it is not offered.");
        return rec;
    } else if (isColourGoal(d.goal)) {
        const DiffractiveColour& c = d.colour;
        rec.expectedEfficiency = -1.0;
        if (c.kind == "grating") {
            auto proxy = colourGratingDesign(d);
            if (proxy)
                rec.structure = proxy.value().structure;
            rec.title = "A " + c.profile + format(" grating of %.3g µm, %.0f nm deep", c.period * 1e6, c.depth * 1e9) +
                        (d.mode == "reflection" ? ", " + c.coating + "-coated" : ", in " + d.material);
            rec.reason = format("The grating equation sends each wavelength to its own angle: λ = Λ (sin θ_V − sin θ_L)/m. Seen from one "
                                "place, the surface shows the wavelengths its orders send there, the source's image in each: a %.3g µm "
                                "period puts the first order's colours a few degrees from the mirror direction. The colour is integrated "
                                "from that response, never chosen from a palette.",
                                c.period * 1e6);
            rec.notes.push_back(optics::scalarValidity(c.period, 550e-9).statement);
        } else {
            rec.title = "A free-standing film of " + c.coating + format(", %.0f nm thick", c.depth * 1e9);
            rec.reason = "Light reflected by the film's two faces interferes: the wavelengths whose round trip through the film is a whole "
                         "number of waves (with the reflections' phases) are reflected strongly, the others weakly, and the balance "
                         "moves with the angle. The film's reflectance comes from the layered-media solution of Maxwell's equations.";
        }
        rec.notes.push_back("Structural colour changes with the angles of the light and of the viewer; a pigment's does not.");
        return rec;
    } else {
        return R::failure("the goal '" + d.goal + "' has no recommendation in this version");
    }
    if (d.goal != "vortex") {
        const optics::ScalarValidity validity = optics::structureValidity(s, 0.5 * d.aperture, 0.5 * d.aperture, lambda);
        rec.notes.push_back(validity.statement);
    }
    if (d.mode == "transmission" && s.modulation == "phase") {
        const double n = materialIndexAt(d, lambda);
        rec.notes.push_back(format("A 2π phase needs a relief %.3g µm deep in the material (n = %.4f at %.0f nm).",
                                   optics::depthForPhase(kTwoPi, lambda, optics::GratingMode::Transmission, n, d.environmentIndex) * 1e6,
                                   n, lambda * 1e9));
    } else if (d.mode == "reflection") {
        rec.notes.push_back(format("In reflection a 2π phase needs a relief %.3g µm deep (λ/2 at normal incidence).",
                                   optics::depthForPhase(kTwoPi, lambda, optics::GratingMode::Reflection, 1.5, d.environmentIndex,
                                                         d.incidence) *
                                       1e6));
    }
    return rec;
}

Result<DiffractiveDesign> withRecommendedStructure(const DiffractiveDesign& design, resonant::compute::ThreadPool* pool)
{
    if (design.goal == "beam-shape") {
        if (Status v = validateDiffractiveDesign(design); !v)
            return Result<DiffractiveDesign>::failure(v.message());
        if (beamShapeDesigned(design))
            return design;
        auto designed = designBeamShaper(design, false, pool);
        if (!designed)
            return Result<DiffractiveDesign>::failure(designed.message());
        return designed.value().design;
    }
    if (isHologramGoal(design.goal)) {
        if (Status v = validateDiffractiveDesign(design); !v)
            return Result<DiffractiveDesign>::failure(v.message());
        if (hologramDesigned(design))
            return design;
        auto designed = designHologramElement(design, false, pool);
        if (!designed)
            return Result<DiffractiveDesign>::failure(designed.message());
        return designed.value().design;
    }
    if (isTwoImagesGoal(design.goal)) {
        if (Status v = validateDiffractiveDesign(design); !v)
            return Result<DiffractiveDesign>::failure(v.message());
        if (twoImagesDesigned(design))
            return design;
        auto designed = designTwoImages(design, false, pool);
        if (!designed)
            return Result<DiffractiveDesign>::failure(designed.message());
        return designed.value().design;
    }
    if (isColourGoal(design.goal)) {
        if (Status v = validateDiffractiveDesign(design); !v)
            return Result<DiffractiveDesign>::failure(v.message());
        return design;
    }
    if (design.customStructure || design.goal == "custom") {
        if (Status v = validateDiffractiveDesign(design); !v)
            return Result<DiffractiveDesign>::failure(v.message());
        return design;
    }
    auto rec = recommendStructure(design);
    if (!rec)
        return Result<DiffractiveDesign>::failure(rec.message());
    DiffractiveDesign d = design;
    d.structure = rec.value().structure;
    return d;
}

json DiffractiveSimulation::toJson(bool withValues) const
{
    json orderList = json::array();
    for (const DiffractiveOrder& o : orders)
        orderList.push_back(orderJson(o));
    json viewList = json::array();
    for (const DemoView& v : views)
        viewList.push_back(v.toJson(withValues));
    json j = {{"goal", goal},
              {"layout", layout},
              {"preview", preview},
              {"grid", {{"nx", nx}, {"ny", ny}, {"pitch", pitch}}},
              {"orders", orderList},
              {"figure", {{"name", figureName}, {"value", figure}}},
              {"transmittance", transmittance},
              {"views", viewList},
              {"statements", statements},
              {"limitations", limitations},
              {"summary", summary},
              {"seconds", seconds}};
    j["figure"]["reference"] = figureReference >= 0.0 ? json(figureReference) : json(nullptr);
    if (uniformity >= 0.0)
        j["uniformity"] = uniformity;
    if (goal == "focus")
        j["focus"] = {{"focalLength", focalLength}, {"spotRadius", spotRadius}, {"airyRadius", airyRadius}};
    j["metrics"] = metrics;
    j["results"] = results;
    j["designed"] = designed.has_value();
    return j;
}

namespace {

// A grid of values on the beam shaper's output plane (N × N cells of `pitch`) as a view.
DemoView outputView(const std::string& id, const std::string& title, const std::string& kind, const std::string& method,
                    const std::vector<double>& values, std::size_t n, double pitch, double top, const std::string& normalization)
{
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = kind;
    v.method = method;
    v.quantity = kind == "difference" ? "irradiance difference" : "irradiance";
    v.unit = "relative";
    v.normalization = normalization;
    const bool micro = static_cast<double>(n) * pitch < 3e-3;
    const double scale = micro ? 1e6 : 1e3;
    v.nx = v.ny = n;
    v.dx = v.dy = pitch * scale;
    v.x0 = v.y0 = -static_cast<double>(n / 2) * pitch * scale;
    v.xLabel = micro ? "x [µm]" : "x [mm]";
    v.yLabel = micro ? "y [µm]" : "y [mm]";
    v.values.resize(values.size());
    for (std::size_t k = 0; k < values.size(); ++k)
        v.values[k] = values[k] / std::max(top, 1e-300);
    finishView(v);
    if (kind == "difference") {
        const double range = std::max(std::abs(v.minimum), std::abs(v.maximum));
        v.minimum = -range;
        v.maximum = range;
    }
    return v;
}

Result<DiffractiveSimulation> simulateBeamShaper(const DiffractiveDesign& input, bool preview, resonant::compute::ThreadPool* pool,
                                                 const optics::WaveDesignProgress* progress)
{
    using R = Result<DiffractiveSimulation>;
    const auto start = std::chrono::steady_clock::now();
    auto designed = designBeamShaper(input, preview, pool, progress);
    if (!designed)
        return R::failure(designed.message());
    const BeamShapeDesign& b = designed.value();
    const optics::WaveDesignResult& r = b.result;
    const optics::WaveDesignValidation& v = r.validation;
    const optics::WaveDesignMetrics& m = v.metrics;
    const DiffractiveDesign& d = b.design;
    const std::size_t n = b.problem.input.nx;
    DiffractiveSimulation sim;
    sim.goal = d.goal;
    sim.layout = "inverse-design";
    sim.preview = preview;
    sim.nx = sim.ny = n;
    sim.pitch = b.problem.input.dx;
    sim.figure = m.efficiency;
    sim.figureName = "share of the incident light in the target shape (independently propagated)";
    sim.figureReference = -1.0;
    sim.focalLength = d.focalLength;
    const optics::WaveEnergyLedger& e = v.energy;
    const double incident = std::max(e.incident, 1e-300);
    sim.metrics = {{"efficiency", m.efficiency},
                   {"windowShare", m.windowShare},
                   {"rmsError", m.rmsError},
                   {"correlation", m.correlation},
                   {"uniformity", m.uniformity},
                   {"speckleContrast", m.speckleContrast},
                   {"outsideShare", m.outsideShare},
                   {"algorithm", r.algorithm},
                   {"initial", r.initial},
                   {"iterations", r.history.size()},
                   {"designSeconds", r.seconds},
                   {"cells", n},
                   {"outputPitch", v.grid.dx},
                   {"upsample", v.upsample},
                   {"padding", v.padding},
                   {"validationGrid", v.gridNx},
                   {"method", v.method},
                   {"reliable", v.reliable},
                   {"energy",
                    {{"incident", e.incident},
                     {"transmitted", e.transmitted},
                     {"window", e.window},
                     {"signal", e.signal},
                     {"outsideWindow", e.outsideWindow},
                     {"unaccounted", e.unaccounted},
                     {"unaccountedShare", std::abs(e.unaccounted) / incident}}}};
    if (r.initialValidated) {
        const optics::WaveDesignMetrics& a = r.initialValidation.metrics;
        sim.metrics["initialMetrics"] = {{"efficiency", a.efficiency}, {"rmsError", a.rmsError}, {"correlation", a.correlation}};
        sim.metrics["improvement"] = m.rmsError > 0.0 ? a.rmsError / m.rmsError : 0.0;
    } else {
        sim.metrics["initialMetrics"] = nullptr;
        sim.metrics["improvement"] = nullptr;
    }
    if (d.levels >= 2) {
        const optics::WaveDesignMetrics& c = r.continuousValidation.metrics;
        sim.metrics["continuousMetrics"] = {{"efficiency", c.efficiency}, {"rmsError", c.rmsError}, {"correlation", c.correlation}};
    }
    // The views: the light in, the designed phase and its relief; the requested and the computed
    // light in the focal plane on one scale, their difference; the convergence; the energy.
    sim.views.push_back(intensityView("input", "The light meeting the element", b.problem.input, "the incident beam", 0, 1e3, "mm"));
    {
        optics::WaveField phase = b.problem.input;
        for (std::size_t k = 0; k < phase.u.size(); ++k)
            phase.u[k] = std::polar(1.0, d.structure.phaseMap[k]);
        DemoView ph = phaseView("phase", "The designed phase", phase, 0);
        ph.method = "inverse design (" + r.algorithm + ")";
        sim.views.push_back(ph);
    }
    if (!isMask(d.structure)) {
        auto plan = planGrid(d, preview);
        if (plan) {
            auto heights = heightsOf(d, plan.value());
            if (heights)
                sim.views.push_back(reliefView(reliefFrom(plan.value(), heights.value(), "relief"), "relief",
                                               "The relief that makes this phase"));
        }
    }
    double top = 0.0;
    for (double t : v.target)
        top = std::max(top, t);
    const std::string scaleText = "relative to the peak of the requested light (the target scaled to the computed light)";
    sim.views.push_back(outputView("target", "The requested light", "intensity", "the target, scaled to the light", v.target, n, v.grid.dx,
                                   top, scaleText));
    sim.views.push_back(outputView("output", "The calculated light (independent propagation)", "intensity", v.method, v.intensity, n,
                                   v.grid.dx, top, scaleText));
    sim.views.push_back(outputView("error", "Calculated minus requested", "difference", v.method, v.error, n, v.grid.dx, top, scaleText));
    if (!r.history.empty()) {
        std::vector<double> values;
        const double first = std::max(r.history.front().error, 1e-300);
        for (const optics::WaveDesignIterate& it : r.history)
            values.push_back(std::log10(std::max(it.error, 1e-300) / first));
        DemoView conv = plotView("convergence", "Convergence: the optimizer's own error", "the optimizer's fast model (not the validation)",
                                 "error", 0.0, 1.0, values, "iteration (all stages in turn)", "log₁₀ of the error, relative to the start");
        conv.unit = "log10";
        sim.views.push_back(conv);
    }
    {
        DemoView bars;
        bars.id = "energy";
        bars.title = "Where the light went";
        bars.kind = "bars";
        bars.method = v.method;
        bars.quantity = "share of the incident light";
        bars.labels = {"in the shape", "rest of window", "beyond window", "unaccounted"};
        bars.values = {e.signal / incident, (e.window - e.signal) / incident, e.outsideWindow / incident, std::abs(e.unaccounted) / incident};
        finishView(bars);
        sim.views.push_back(bars);
    }
    sim.statements = r.statements;
    for (const std::string& c : v.checks)
        sim.statements.push_back("Check " + c);
    sim.limitations.push_back("Scalar thin-element model: the element multiplies the light by e^{iφ} in one plane; each cell is a flat "
                              "pixel, polarization and the walls between cells are not included.");
    sim.limitations.push_back("The lens is an ideal thin lens: the focal plane is the Fourier transform of the element's light "
                              "(paraxial); a real lens's aberrations are not included.");
    sim.limitations.push_back("A phase-only element made of coherent light carries speckle: the irradiance inside the shape fluctuates "
                              "(the speckle contrast is reported).");
    if (preview)
        sim.limitations.push_back(format("A preview: designed on %.0f × %.0f cells with fewer iterations; the full design follows and is "
                                         "the one kept.",
                                         static_cast<double>(n), static_cast<double>(n)));
    if (!v.reliable)
        sim.limitations.push_back("The independent propagation flagged a check (see the model): its numbers are approximate.");
    sim.results.push_back(format("%.1f %% of the incident light lands in the shape; the light there follows the requested shape with an "
                                 "RMS error of %.3f and a correlation of %.4f.",
                                 100.0 * m.efficiency, m.rmsError, m.correlation));
    if (r.initialValidated)
        sim.results.push_back(format("The starting phase gave an RMS error of %.3f: the design improved it %.1f times.",
                                     r.initialValidation.metrics.rmsError,
                                     m.rmsError > 0.0 ? r.initialValidation.metrics.rmsError / m.rmsError : 0.0));
    sim.results.push_back(format("Uniformity inside the shape %.3f, speckle contrast %.3f.", m.uniformity, m.speckleContrast));
    sim.results.push_back(format("Energy: %.2f %% in the shape, %.2f %% elsewhere in the window, %.2f %% beyond it; unaccounted %.1e of the "
                                 "incident light.",
                                 100.0 * e.signal / incident, 100.0 * (e.window - e.signal) / incident, 100.0 * e.outsideWindow / incident,
                                 std::abs(e.unaccounted) / incident));
    if (d.levels >= 2)
        sim.results.push_back(format("On %.0f levels: %.1f %% in the shape, against %.1f %% for the continuous phase.", d.levels,
                                     100.0 * m.efficiency, 100.0 * r.continuousValidation.metrics.efficiency));
    sim.results.push_back("Designed by " + r.algorithm + " from a " + r.initial + format(" start in %.2f s.", r.seconds));
    sim.summary = format("%.1f %% of the light in the shape; RMS error %.3f, correlation %.4f (an independent propagation of the designed "
                         "element).",
                         100.0 * m.efficiency, m.rmsError, m.correlation);
    if (!preview)
        sim.designed = d;
    sim.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return sim;
}

// A sensitivity as a plot: the correlation with the picture against the parameter, the efficiency
// beside it.
DemoView sensitivityView(const std::string& id, const std::string& title, const optics::HologramSensitivity& s, double scale,
                         const std::string& xLabel, const std::string& method)
{
    std::vector<double> correlation, efficiency;
    for (const optics::HologramSensitivityPoint& p : s.points) {
        correlation.push_back(p.correlation);
        efficiency.push_back(p.efficiency);
    }
    const double x0 = s.points.front().value * scale;
    const double dx = s.points.size() > 1 ? (s.points[1].value - s.points[0].value) * scale : 1.0;
    DemoView v = plotView(id, title, method, "correlation with the picture", x0, dx, correlation, xLabel,
                          "correlation with the picture (line); share of the light in it (reference)");
    v.reference = efficiency;
    v.referenceLabel = "share of the incident light in the picture";
    v.minimum = 0.0;
    v.maximum = 1.0;
    return v;
}

Result<DiffractiveSimulation> simulateHologram(const DiffractiveDesign& input, bool preview, resonant::compute::ThreadPool* pool,
                                               const optics::WaveDesignProgress* progress)
{
    using R = Result<DiffractiveSimulation>;
    const auto start = std::chrono::steady_clock::now();
    auto designed = designHologramElement(input, preview, pool, progress);
    if (!designed)
        return R::failure(designed.message());
    const HologramElementDesign& h = designed.value();
    const optics::HologramResult& r = h.result;
    const optics::WaveDesignValidation& v = r.reconstruction;
    const optics::WaveDesignMetrics& m = v.metrics;
    const DiffractiveDesign& d = h.design;
    const DiffractiveHologram& hd = d.hologram;
    const bool phaseOnly = r.encoding == optics::HologramEncoding::Phase;
    const std::size_t n = h.problem.input.nx;
    const double window = v.grid.dx * static_cast<double>(v.grid.nx);
    const double distance = hd.plane == "lens" ? d.focalLength : hd.distance;
    DiffractiveSimulation sim;
    sim.goal = d.goal;
    sim.layout = "inverse-design";
    sim.preview = preview;
    sim.nx = sim.ny = n;
    sim.pitch = h.problem.input.dx;
    sim.figure = m.efficiency;
    sim.figureName = "share of the incident light in the picture (independently propagated)";
    sim.figureReference = -1.0;
    sim.focalLength = hd.plane == "lens" ? d.focalLength : 0.0;
    const optics::WaveEnergyLedger& e = v.energy;
    const double incident = std::max(e.incident, 1e-300);
    sim.transmittance = e.transmitted / incident;
    sim.metrics = {{"efficiency", m.efficiency},
                   {"windowShare", m.windowShare},
                   {"rmsError", m.rmsError},
                   {"correlation", m.correlation},
                   {"uniformity", m.uniformity},
                   {"speckleContrast", m.speckleContrast},
                   {"outsideShare", m.outsideShare},
                   {"encoding", optics::hologramEncodingId(r.encoding)},
                   {"algorithm", r.algorithm},
                   {"initial", phaseOnly ? r.design.initial : std::string("random phase")},
                   {"iterations", r.design.history.size()},
                   {"designSeconds", r.seconds},
                   {"cells", n},
                   {"picture", pictureDescription(hd.picture)},
                   {"plane", hd.plane},
                   {"distance", distance},
                   {"window", window},
                   {"outputPitch", v.grid.dx},
                   {"upsample", v.upsample},
                   {"padding", v.padding},
                   {"validationGrid", v.gridNx},
                   {"method", v.method},
                   {"reliable", v.reliable},
                   {"energy",
                    {{"incident", e.incident},
                     {"absorbed", e.absorbed},
                     {"transmitted", e.transmitted},
                     {"window", e.window},
                     {"signal", e.signal},
                     {"outsideWindow", e.outsideWindow},
                     {"unaccounted", e.unaccounted},
                     {"unaccountedShare", std::abs(e.unaccounted) / incident}}}};
    if (phaseOnly && r.design.initialValidated) {
        const optics::WaveDesignMetrics& a = r.design.initialValidation.metrics;
        sim.metrics["initialMetrics"] = {{"efficiency", a.efficiency}, {"rmsError", a.rmsError}, {"correlation", a.correlation}};
    } else {
        sim.metrics["initialMetrics"] = nullptr;
    }
    if (phaseOnly && d.levels >= 2) {
        const optics::WaveDesignMetrics& c = r.design.continuousValidation.metrics;
        sim.metrics["continuousMetrics"] = {{"efficiency", c.efficiency}, {"rmsError", c.rmsError}, {"correlation", c.correlation}};
    }
    // The views: the picture asked for; the hologram (its phase, its amplitude, its relief); the
    // reconstruction computed from it, its error, the convergence and the energy.
    double top = 0.0;
    for (double t : v.target)
        top = std::max(top, t);
    const std::string scaleText = "relative to the peak of the picture (the picture scaled to the computed light)";
    sim.views.push_back(outputView("target", "The picture asked for", "intensity", "the target, scaled to the light", v.target, n, v.grid.dx,
                                   top, scaleText));
    {
        optics::WaveField phase = h.problem.input;
        for (std::size_t k = 0; k < phase.u.size(); ++k)
            phase.u[k] = std::polar(1.0, d.structure.phaseMap[k]);
        DemoView ph = phaseView("phase", "The hologram's phase", phase, 0);
        ph.method = phaseOnly ? "computer-generated hologram (" + r.algorithm + ")" : "the complex hologram's phase (direct)";
        sim.views.push_back(ph);
    }
    if (!phaseOnly) {
        std::vector<double> modulus(n * n);
        for (std::size_t k = 0; k < modulus.size(); ++k)
            modulus[k] = std::abs(r.transmission[k]);
        DemoView a = outputView("amplitude", "The hologram's transmission |t|", "intensity", "the element's amplitude (direct)", modulus, n,
                                h.problem.input.dx, 1.0, "0: opaque, 1: clear");
        a.quantity = "amplitude transmission";
        a.minimum = 0.0;
        a.maximum = 1.0;
        sim.views.push_back(a);
    } else {
        auto plan = planGrid(d, preview);
        if (plan) {
            auto heights = heightsOf(d, plan.value());
            if (heights)
                sim.views.push_back(reliefView(reliefFrom(plan.value(), heights.value(), "relief"), "relief",
                                               "The microstructure: the relief that makes this phase"));
        }
    }
    sim.views.push_back(outputView("output", "The reconstruction (independent propagation)", "intensity", v.method, v.intensity, n,
                                   v.grid.dx, top, scaleText));
    sim.views.push_back(outputView("error", "Reconstruction minus picture", "difference", v.method, v.error, n, v.grid.dx, top, scaleText));
    if (phaseOnly && !r.design.history.empty()) {
        std::vector<double> values;
        const double first = std::max(r.design.history.front().error, 1e-300);
        for (const optics::WaveDesignIterate& it : r.design.history)
            values.push_back(std::log10(std::max(it.error, 1e-300) / first));
        DemoView conv = plotView("convergence", "Convergence: the algorithm's own error", "the algorithm's fast model (not the validation)",
                                 "error", 0.0, 1.0, values, "iteration (all stages in turn)", "log₁₀ of the error, relative to the start");
        conv.unit = "log10";
        sim.views.push_back(conv);
    }
    {
        DemoView bars;
        bars.id = "energy";
        bars.title = "Where the light went";
        bars.kind = "bars";
        bars.method = v.method;
        bars.quantity = "share of the incident light";
        bars.labels = {"in the picture", "rest of window", "beyond window"};
        bars.values = {e.signal / incident, (e.window - e.signal) / incident, e.outsideWindow / incident};
        if (e.absorbed > 0.0) {
            bars.labels.push_back("absorbed");
            bars.values.push_back(e.absorbed / incident);
        }
        bars.labels.push_back("unaccounted");
        bars.values.push_back(std::abs(e.unaccounted) / incident);
        finishView(bars);
        sim.views.push_back(bars);
    }
    // The sensitivities (the full calculation): the same element reconstructed at other
    // wavelengths, in other planes and with a relief deeper or shallower than designed.
    if (!preview) {
        const std::size_t u = v.upsample;
        const double lambda = d.wavelength;
        std::vector<double> wavelengths, distances, depths;
        for (int k = -3; k <= 3; ++k)
            wavelengths.push_back(lambda * (1.0 + 0.03 * k));
        // The depth of focus: 4 λ z² / D² about the reconstruction plane.
        const double focusDepth = 4.0 * lambda / d.environmentIndex * distance * distance / (d.aperture * d.aperture);
        for (int k = -3; k <= 3; ++k)
            distances.push_back(distance + 0.5 * k * focusDepth);
        if (phaseOnly)
            for (double depth : {0.7, 0.85, 1.0, 1.15, 1.3})
                depths.push_back(depth);
        const auto scaleOf = [&d](double w) { return hologramPhaseScale(d, w); };
        auto byWavelength = optics::hologramSensitivity(h.problem, r.transmission, "wavelength", wavelengths, u, v.padding, pool, scaleOf);
        auto byDistance = distances.front() > 0.0
                              ? optics::hologramSensitivity(h.problem, r.transmission, "distance", distances, u, v.padding, pool)
                              : Result<optics::HologramSensitivity>::failure("the depth of focus reaches the element");
        if (byWavelength) {
            sim.views.push_back(sensitivityView("sensitivity-wavelength", "At other wavelengths", byWavelength.value(), 1e9,
                                                "wavelength [nm]", "independent propagation at each wavelength (the relief's dispersion)"));
            json points = json::array();
            for (const auto& p : byWavelength.value().points)
                points.push_back({{"wavelength", p.value}, {"correlation", p.correlation}, {"efficiency", p.efficiency}, {"reliable", p.reliable}});
            sim.metrics["sensitivity"]["wavelength"] = points;
        }
        if (byDistance) {
            sim.views.push_back(sensitivityView("sensitivity-distance", "In other planes", byDistance.value(), 1e3,
                                                "distance from the " + std::string(hd.plane == "lens" ? "lens" : "element") + " [mm]",
                                                "independent propagation to each plane"));
            json points = json::array();
            for (const auto& p : byDistance.value().points)
                points.push_back({{"distance", p.value}, {"correlation", p.correlation}, {"efficiency", p.efficiency}, {"reliable", p.reliable}});
            sim.metrics["sensitivity"]["distance"] = points;
            sim.metrics["focusDepth"] = focusDepth;
        }
        if (!depths.empty()) {
            auto byDepth = optics::hologramSensitivity(h.problem, r.transmission, "depth", depths, u, v.padding, pool);
            if (byDepth) {
                sim.views.push_back(sensitivityView("sensitivity-depth", "With a relief deeper or shallower", byDepth.value(), 1.0,
                                                    "the relief's depth over its design depth", "independent propagation of the scaled relief"));
                json points = json::array();
                for (const auto& p : byDepth.value().points)
                    points.push_back({{"depth", p.value}, {"correlation", p.correlation}, {"efficiency", p.efficiency}, {"reliable", p.reliable}});
                sim.metrics["sensitivity"]["depth"] = points;
            }
        }
    }
    sim.statements = r.statements;
    for (const std::string& c : v.checks)
        sim.statements.push_back("Check " + c);
    sim.limitations.push_back("Scalar thin-element model: the element multiplies the light by its transmission in one plane; each cell is "
                              "a flat pixel, polarization and the walls between cells are not included.");
    if (hd.plane == "lens")
        sim.limitations.push_back("The lens is an ideal thin lens: its focal plane is the Fourier transform of the element's light "
                                  "(paraxial); a real lens's aberrations are not included.");
    else
        sim.limitations.push_back("The reconstruction plane is reached by the Fresnel (paraxial) transform: valid for pictures small "
                                  "beside their distance.");
    sim.limitations.push_back("Designed for one wavelength and one plane; the sensitivities show what other conditions do. Coherent light "
                              "makes the picture grainy (speckle; its contrast is reported).");
    if (!phaseOnly)
        sim.limitations.push_back("A " + hd.encoding + " hologram is made on a modulator or as a mask, not as a relief: LumaForge assesses "
                                  "the feasibility of reliefs only in this version.");
    if (preview)
        sim.limitations.push_back(format("A preview: designed on %.0f × %.0f cells with fewer iterations; the full design follows and is "
                                         "the one kept.",
                                         static_cast<double>(n), static_cast<double>(n)));
    if (!v.reliable)
        sim.limitations.push_back("The independent propagation flagged a check (see the model): its numbers are approximate.");
    sim.results.push_back(format("%.1f %% of the incident light reaches the picture; the reconstruction follows it with a correlation of "
                                 "%.3f and an RMS error of %.3f.",
                                 100.0 * m.efficiency, m.correlation, m.rmsError));
    sim.results.push_back(hd.plane == "lens"
                              ? format("Reconstructed in the focal plane of the %.4g mm lens, on a window %.3g mm wide.", distance * 1e3,
                                       window * 1e3)
                              : format("Reconstructed %.4g m from the element, without a lens, on a window %.3g mm wide.", distance,
                                       window * 1e3));
    sim.results.push_back(format("Speckle contrast %.3f, uniformity of the brightest parts %.3f.", m.speckleContrast, m.uniformity));
    sim.results.push_back(format("Energy: %.2f %% in the picture, %.2f %% elsewhere in the window, %.2f %% beyond it", 100.0 * e.signal / incident,
                                 100.0 * (e.window - e.signal) / incident, 100.0 * e.outsideWindow / incident) +
                          (e.absorbed > 0.0 ? format(", %.2f %% absorbed by the element", 100.0 * e.absorbed / incident) : std::string()) +
                          format("; unaccounted %.1e of the incident light.", std::abs(e.unaccounted) / incident));
    if (phaseOnly && d.levels >= 2)
        sim.results.push_back(format("On %.0f levels: %.1f %% in the picture, against %.1f %% for the continuous phase.", d.levels,
                                     100.0 * m.efficiency, 100.0 * r.design.continuousValidation.metrics.efficiency));
    sim.results.push_back(phaseOnly ? "Designed by " + r.algorithm + " from a " + r.design.initial + format(" start in %.2f s.", r.seconds)
                                    : format("Computed directly in %.2f s.", r.seconds));
    sim.summary = format("The picture reconstructed with a correlation of %.3f and %.1f %% of the light in it (an independent "
                         "propagation of the designed hologram).",
                         m.correlation, 100.0 * m.efficiency);
    if (!preview)
        sim.designed = d;
    sim.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return sim;
}

}  // namespace

DemoView outputPlaneView(const std::string& id, const std::string& title, const std::string& kind, const std::string& method,
                         const std::vector<double>& values, std::size_t n, double pitch, double top, const std::string& normalization)
{
    return outputView(id, title, kind, method, values, n, pitch, top, normalization);
}

Result<DiffractiveSimulation> simulateDiffractive(const DiffractiveDesign& input, bool preview, resonant::compute::ThreadPool* pool,
                                                 const optics::WaveDesignProgress* progress)
{
    using R = Result<DiffractiveSimulation>;
    if (isHologramGoal(input.goal)) {
        if (Status v = validateDiffractiveDesign(input); !v)
            return R::failure(v.message());
        return simulateHologram(input, preview, pool, progress);
    }
    if (input.goal == "beam-shape") {
        if (Status v = validateDiffractiveDesign(input); !v)
            return R::failure(v.message());
        return simulateBeamShaper(input, preview, pool, progress);
    }
    if (isTwoImagesGoal(input.goal))
        return simulateTwoImages(input, preview, pool, progress);
    if (isColourGoal(input.goal))
        return simulateStructuralColour(input, preview, pool);
    const auto start = std::chrono::steady_clock::now();
    auto designed = withRecommendedStructure(input, pool);
    if (!designed)
        return R::failure(designed.message());
    const DiffractiveDesign& d = designed.value();
    auto plan = planGrid(d, preview);
    if (!plan)
        return R::failure(plan.message());
    const Plan& p = plan.value();
    // A tile at points (its edges fall between samples); an element over its aperture as the
    // mean over each sample (two samples a level keep a staircase's steps).
    auto sampled = optics::sampleStructure(p.structure, gridOf(p, d), p.phaseScale, p.periodic ? 1 : 4);
    if (!sampled)
        return R::failure(sampled.message());
    const optics::WaveField& t = sampled.value().transmission;
    auto figure = figureOf(d, p, t, true, pool);
    if (!figure)
        return R::failure(figure.message());
    const Figure& f = figure.value();

    DiffractiveSimulation sim;
    sim.goal = d.goal;
    sim.layout = p.periodic ? "periodic" : "aperture";
    sim.preview = preview;
    sim.nx = p.nx;
    sim.ny = p.ny;
    sim.pitch = p.dx;
    sim.orders = f.orders;
    sim.figure = f.figure;
    sim.figureReference = f.reference;
    sim.figureName = f.name;
    sim.uniformity = f.uniformity;
    sim.focalLength = f.focalLength;
    sim.spotRadius = f.spotRadius;
    sim.airyRadius = f.airyRadius;
    sim.transmittance = f.transmittance;
    sim.metrics = f.metrics;
    sim.results = f.results;
    const std::size_t crop = p.periodic ? 0 : 0;
    DemoView phase = phaseView("phase", p.periodic ? "The phase: a tile of whole periods" : "The structure's phase",
                               t, crop);
    if (p.periodic) {
        // A tile is microns wide: its axes in µm.
        phase.x0 *= 1e3;
        phase.dx *= 1e3;
        phase.y0 *= 1e3;
        phase.dy *= 1e3;
        phase.xLabel = "x [µm]";
        phase.yLabel = "y [µm]";
    }
    sim.views.push_back(phase);
    if (!isMask(d.structure)) {
        auto heights = heightsOf(d, p);
        if (heights) {
            const fab::MicroRelief relief = reliefFrom(p, heights.value(), "relief");
            sim.views.push_back(reliefView(relief, "relief", "The relief that makes this phase"));
        }
    }
    for (const DemoView& v : f.views)
        sim.views.push_back(v);
    sim.statements = f.statements;
    sim.statements.push_back(sampled.value().statement);
    const optics::ScalarValidity validity = p.vortex ? optics::ScalarValidity{}
                                                     : optics::structureValidity(d.structure, 0.5 * d.aperture, 0.5 * d.aperture, d.wavelength);
    if (!p.vortex)
        sim.statements.push_back(validity.statement);
    sim.limitations.push_back("Scalar thin-element model: the structure acts in one plane; polarization, shadowing by the relief's "
                              "walls and Fresnel reflection losses are not included.");
    if (validity.unreliable)
        sim.limitations.push_back("The finest period is close to the wavelength: scalar theory is unreliable here and a rigorous "
                                  "(vector) calculation would be needed for the efficiencies.");
    if (p.periodic && d.beam == "gaussian")
        sim.limitations.push_back("The orders are those of the structure under plane-wave illumination: a Gaussian beam's orders carry "
                                  "the beam's own divergence around these directions.");
    if (p.phaseScale != 1.0 && d.structure.modulation == "phase")
        sim.statements.push_back(format("The relief was designed at %.0f nm; at %.0f nm its phase is %.4f times the design phase "
                                        "(the optical path over the wavelength, with the material's dispersion).",
                                        d.structure.designWavelength * 1e9, d.wavelength * 1e9, p.phaseScale));
    if (preview)
        sim.limitations.push_back("A preview on a coarser grid: its sampling checks are relaxed and its numbers approximate; the full "
                                  "calculation is the one to trust.");
    if (p.vortex) {
        sim.limitations.push_back("The lens is an ideal thin lens: the focal plane is the Fourier transform of the light behind the plate "
                                  "(paraxial).");
        if (d.levels >= 2)
            sim.limitations.push_back("The plate is sampled on the simulation's grid, each sample the mean over its area: its steps are "
                                      "softened over one sample, which puts a little more light into the charge than the sharp-stepped "
                                      "staircase's sinc²(1/L).");
    }
    char text[400];
    if (p.vortex)
        std::snprintf(text, sizeof text, "Charge %d read from the computed light (winding %.3f); the core is dark to %.1e of the ring; "
                                         "%.1f %% of the light carries the charge.",
                      sim.metrics.value("measuredCharge", 0), sim.metrics.value("winding", 0.0), sim.metrics.value("coreRatio", 1.0),
                      100.0 * f.figure);
    else if (d.goal == "focus")
        std::snprintf(text, sizeof text, "Focus found at %.4g mm (design %.4g mm); %.1f %% of the transmitted light in the spot%s.",
                      f.focalLength * 1e3, d.focalLength * 1e3, 100.0 * f.figure,
                      f.reference >= 0.0 ? (", scalar theory " + format("%.1f %%", 100.0 * f.reference)).c_str() : "");
    else
        std::snprintf(text, sizeof text, "%s: %.1f %%%s.", f.name.c_str(), 100.0 * f.figure,
                      f.reference >= 0.0 ? (" (scalar theory " + format("%.1f %%", 100.0 * f.reference) + ")").c_str() : "");
    sim.summary = text;
    if (!sim.summary.empty())
        sim.summary[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(sim.summary[0])));
    if (sim.uniformity >= 0.0)
        sim.summary += format(" The weakest beam carries %.0f %% of the strongest.", 100.0 * sim.uniformity);
    if (p.vortex) {
        sim.layout = "vortex";
        sim.focalLength = d.focalLength;
    }
    sim.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return sim;
}

DemoView reliefView(const fab::MicroRelief& r, const std::string& id, const std::string& title)
{
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = "relief";
    v.method = "phase-to-depth conversion (thin element)";
    v.quantity = "height";
    v.unit = "nm";
    const auto [lo, hi] = std::minmax_element(r.height.begin(), r.height.end());
    v.normalization = format("0 to %.0f nm", (*hi - *lo) * 1e9);
    const bool micro = r.nx * r.dx < 2e-3;
    const double scale = micro ? 1e6 : 1e3;
    const std::size_t step = std::max<std::size_t>(1, (std::max(r.nx, r.ny) + 511) / 512);
    v.nx = r.nx / step;
    v.ny = r.ny / step;
    v.dx = r.dx * scale * static_cast<double>(step);
    v.dy = r.dy * scale * static_cast<double>(step);
    v.x0 = r.x(0) * scale;
    v.y0 = r.y(0) * scale;
    v.xLabel = micro ? "x [µm]" : "x [mm]";
    v.yLabel = micro ? "y [µm]" : "y [mm]";
    v.values.resize(v.nx * v.ny);
    for (std::size_t j = 0; j < v.ny; ++j)
        for (std::size_t i = 0; i < v.nx; ++i)
            v.values[j * v.nx + i] = (r.at(i * step, j * step) - *lo) * 1e9;
    finishView(v);
    return v;
}

fab::MicroRelief reliefFromView(const DemoView& v)
{
    fab::MicroRelief r;
    if (v.kind != "relief" || v.unit != "nm" || v.nx < 2 || v.ny < 2 || v.values.size() != v.nx * v.ny)
        return r;
    const double scale = v.xLabel.find("[µm]") != std::string::npos ? 1e-6 : v.xLabel.find("[mm]") != std::string::npos ? 1e-3 : 0.0;
    if (!(scale > 0.0) || !(v.dx > 0.0) || !(v.dy > 0.0))
        return r;
    r.nx = v.nx;
    r.ny = v.ny;
    r.dx = v.dx * scale;
    r.dy = v.dy * scale;
    r.name = v.id;
    r.height.resize(v.values.size());
    for (std::size_t k = 0; k < v.values.size(); ++k)
        r.height[k] = v.values[k] * 1e-9;
    return r;
}

DemoView reliefChangeView(const fab::MicroRelief& ideal, const fab::MicroRelief& made)
{
    DemoView v;
    v.id = "process-change";
    v.title = "Where the process changes the relief (as made − as designed)";
    v.kind = "difference";
    v.method = "the as-made relief (the process's limits applied geometrically) minus the designed relief";
    v.quantity = "height change";
    v.unit = "nm";
    if (ideal.nx != made.nx || ideal.ny != made.ny || ideal.height.size() != made.height.size() || ideal.height.empty())
        return v;
    const bool micro = ideal.nx * ideal.dx < 2e-3;
    const double scale = micro ? 1e6 : 1e3;
    const std::size_t step = std::max<std::size_t>(1, (std::max(ideal.nx, ideal.ny) + 511) / 512);
    v.nx = ideal.nx / step;
    v.ny = ideal.ny / step;
    v.dx = ideal.dx * scale * static_cast<double>(step);
    v.dy = ideal.dy * scale * static_cast<double>(step);
    v.x0 = ideal.x(0) * scale;
    v.y0 = ideal.y(0) * scale;
    v.xLabel = micro ? "x [µm]" : "x [mm]";
    v.yLabel = micro ? "y [µm]" : "y [mm]";
    // Each shown cell keeps the largest change of its block, with its sign: a narrow change is not
    // averaged away.
    v.values.assign(v.nx * v.ny, 0.0);
    std::size_t changed = 0;
    for (std::size_t j = 0; j < v.ny * step; ++j)
        for (std::size_t i = 0; i < v.nx * step; ++i) {
            const double d = (made.at(i, j) - ideal.at(i, j)) * 1e9;
            double& cell = v.values[(j / step) * v.nx + i / step];
            if (std::abs(d) > std::abs(cell))
                cell = d;
        }
    for (std::size_t k = 0; k < ideal.height.size(); ++k)
        if (std::abs(made.height[k] - ideal.height[k]) > 1e-10)
            ++changed;
    finishView(v);
    v.normalization = format("signed, nm; %.1f %% of the samples changed by more than 0.1 nm",
                             100.0 * static_cast<double>(changed) / static_cast<double>(ideal.height.size()));
    return v;
}

Result<fab::MicroRelief> diffractiveRelief(const DiffractiveDesign& input, bool preview)
{
    using R = Result<fab::MicroRelief>;
    if (isTwoImagesGoal(input.goal))
        return twoImagesRelief(input);
    if (isColourGoal(input.goal)) {
        auto grating = colourGratingDesign(input);
        if (!grating)
            return R::failure(grating.message());
        return diffractiveRelief(grating.value(), preview);
    }
    auto designed = withRecommendedStructure(input);
    if (!designed)
        return R::failure(designed.message());
    const DiffractiveDesign& d = designed.value();
    if (isMask(d.structure))
        return R::failure("an amplitude structure is a mask, not a relief");
    auto plan = planGrid(d, preview);
    if (!plan)
        return R::failure(plan.message());
    auto heights = heightsOf(d, plan.value());
    if (!heights)
        return R::failure(heights.message());
    return reliefFrom(plan.value(), heights.value(), d.goal + "-relief");
}

json FabricationAssessment::toJson(bool withValues) const
{
    json j = {{"inspection", inspection.toJson()},
              {"assessment", assessment.toJson()},
              {"figure", {{"name", figureName}, {"ideal", ideal}, {"asMade", made}}},
              {"changes", changes},
              {"tile", tile},
              {"views", json::array({idealRelief.toJson(withValues), madeRelief.toJson(withValues)})}};
    if (!madeChange.values.empty())
        j["views"].push_back(madeChange.toJson(withValues));
    return j;
}

Result<std::vector<FabricationAssessment>> assessFabrications(const DiffractiveDesign& input,
                                                              const std::vector<fab::ProcessProfile>& processes,
                                                              const std::vector<fab::ProcessProfile>& library, bool preview,
                                                              resonant::compute::ThreadPool* pool, const FabricationRoute& route)
{
    using R = Result<std::vector<FabricationAssessment>>;
    if (isTwoImagesGoal(input.goal)) {
        if (Status v = validateDiffractiveDesign(input); !v)
            return R::failure(v.message());
        return assessTwoImages(input, processes, library, pool, route);
    }
    if (isColourGoal(input.goal)) {
        if (Status v = validateDiffractiveDesign(input); !v)
            return R::failure(v.message());
        auto grating = colourGratingDesign(input);
        if (!grating)
            return R::failure(grating.message());
        auto all = assessFabrications(grating.value(), processes, library, preview, pool, route);
        if (!all)
            return all;
        for (FabricationAssessment& a : all.value())
            a.changes.push_back("The figure is the grating's strongest order at 550 nm (its colour follows from the same relief's "
                                "efficiencies at every wavelength).");
        return all;
    }
    auto designed = withRecommendedStructure(input, pool);
    if (!designed)
        return R::failure(designed.message());
    const DiffractiveDesign& d = designed.value();
    if (isMask(d.structure))
        return R::failure(isHologramGoal(d.goal) ? "a " + d.hologram.encoding +
                                                       " hologram is made on a modulator or as a mask, not as a relief: LumaForge judges "
                                                       "and prepares reliefs only (a mask's feasibility and geometry are not provided)"
                                                 : "an amplitude structure is a mask, not a relief: LumaForge judges and prepares "
                                                   "reliefs only (a mask's feasibility and geometry are not provided)");
    auto planned = planGrid(d, preview);
    if (!planned)
        return R::failure(planned.message());
    Plan p = planned.take();
    // The ideal relief on the plan's grid; a beam shaper's or a hologram's pixels on the finest of
    // 7, 5 and 3 samples a cell whose light the engine's checks accept (the share of the light near
    // the grid's Nyquist angle does not fall steadily with the samples: each odd count puts the
    // pixels' own diffraction elsewhere; and the steeper light of finer samples can leave the
    // Fresnel transform's paraxial range). The ideal relief is simulated once; an as-made relief
    // equal to one already simulated is not simulated again.
    std::vector<std::size_t> pixels = {p.upsample};
    if (p.shaper)
        pixels = p.upsample == 7 ? std::vector<std::size_t>{7, 5, 3} : std::vector<std::size_t>{5, 3};
    const std::size_t cells = p.nx / p.upsample;
    std::optional<optics::WaveField> sampledField;
    std::optional<fab::MicroRelief> idealRelief;
    Result<Figure> idealFigure = Result<Figure>::failure("no grid");
    for (std::size_t u : pixels) {
        if (p.shaper) {
            p.upsample = u;
            p.nx = p.ny = cells * u;
            p.dx = p.dy = d.aperture / static_cast<double>(p.nx);
        }
        auto heights = heightsOf(d, p);
        if (!heights)
            return R::failure(heights.message());
        auto sampled = optics::sampleStructure(p.structure, gridOf(p, d), p.phaseScale, 1);
        if (!sampled)
            return R::failure(sampled.message());
        fab::MicroRelief relief = reliefFrom(p, heights.value(), d.goal + "-relief");
        idealFigure = figureOf(d, p, reliefTransmission(d, sampled.value().transmission, relief.height), false, pool);
        sampledField = sampled.value().transmission;
        idealRelief = std::move(relief);
        if (idealFigure || (idealFigure.message().find("Nyquist") == std::string::npos &&
                            idealFigure.message().find("paraxial") == std::string::npos))
            break;
    }
    if (!idealFigure)
        return R::failure(idealFigure.message());
    const optics::WaveField& t = *sampledField;
    const fab::MicroRelief& ideal = *idealRelief;
    fab::ReliefInspection inspection = fab::inspectRelief(ideal);
    std::string tile;
    if (p.periodic) {
        // The tile repeats over the element: its features are the element's, its extent is not.
        inspection.width = inspection.height = d.aperture;
        tile = format("The inspected relief is a tile of %.0f whole periods, repeated over the %.3g mm element.",
                      static_cast<double>(p.tilesX), d.aperture * 1e3);
    } else {
        tile = "The inspected relief is the whole element; the ideal and the as-made relief are simulated on the same grid by "
               "the same model.";
    }
    std::vector<std::pair<std::vector<double>, double>> simulated = {{ideal.height, idealFigure.value().figure}};
    const DemoView idealView = reliefView(ideal, "ideal-relief", "The relief as designed");
    std::vector<FabricationAssessment> out;
    for (const fab::ProcessProfile& process : processes) {
        FabricationAssessment a;
        a.inspection = inspection;
        a.tile = tile;
        const fab::AsMade made = route.make ? route.make(ideal, process) : fab::asMadeRelief(ideal, process);
        a.changes = made.changes;
        a.figureName = idealFigure.value().name;
        a.ideal = idealFigure.value().figure;
        a.made = -1.0;
        for (const auto& [h, figure] : simulated)
            if (h == made.relief.height)
                a.made = figure;
        if (a.made < 0.0) {
            auto madeFigure = figureOf(d, p, reliefTransmission(d, t, made.relief.height), false, pool, true);
            if (!madeFigure)
                return R::failure(madeFigure.message());
            a.made = madeFigure.value().figure;
            if (!madeFigure.value().metrics.value("reliable", true))
                a.changes.push_back("The as-made relief's steps carry light to the limit of the simulation's grid: its figure of merit "
                                    "is approximate" +
                                    (madeFigure.value().statements.empty() ? std::string(".")
                                                                           : " (" + madeFigure.value().statements.front() + ")."));
            simulated.emplace_back(made.relief.height, a.made);
        }
        const double loss = a.ideal > 0.0 ? std::max(0.0, 1.0 - a.made / a.ideal) : -1.0;
        a.assessment = fab::assessRelief(a.inspection, process, library, loss, route.needs);
        a.idealRelief = idealView;
        a.madeRelief = reliefView(made.relief, "made-relief",
                                  route.madeTitle.empty() ? "The relief as " + process.name + " would make it" : route.madeTitle);
        a.madeChange = reliefChangeView(ideal, made.relief);
        out.push_back(std::move(a));
    }
    return out;
}

Result<FabricationAssessment> assessFabrication(const DiffractiveDesign& design, const fab::ProcessProfile& process,
                                                const std::vector<fab::ProcessProfile>& library, bool preview,
                                                resonant::compute::ThreadPool* pool, const FabricationRoute& route)
{
    auto all = assessFabrications(design, {process}, library, preview, pool, route);
    if (!all)
        return Result<FabricationAssessment>::failure(all.message());
    return all.take().front();
}

// ---------------------------------------------------------------------------------------------
// The element itself, for the Advanced Workspace (REQ-CHAT-20261206-029).

DemoView directionSpectrumView(const optics::DirectionSpectrum& spectrum, const std::string& title)
{
    return farFieldView(spectrum, title);
}

Result<DiffractiveElement> diffractiveElement(const DiffractiveDesign& input, bool preview, resonant::compute::ThreadPool* pool)
{
    using R = Result<DiffractiveElement>;
    if (isColourGoal(input.goal))
        return R::failure("a structural-colour design is a patch of grating (or a thin film) computed over the light's spectrum and the "
                          "viewing angles: it has no single element field to analyse (its colour is the designer's step 5)");
    const bool inverse = input.goal == "beam-shape" || isHologramGoal(input.goal) || isTwoImagesGoal(input.goal);
    DiffractiveDesign d = input;
    if (inverse) {
        if (Status v = validateDiffractiveDesign(input); !v)
            return R::failure(v.message());
        const bool designed = input.goal == "beam-shape" ? beamShapeDesigned(input)
                              : isHologramGoal(input.goal) ? hologramDesigned(input)
                                                           : twoImagesDesigned(input);
        if (!designed)
            return R::failure("this element's phase is found by its inverse design: calculate the design first (step 5, or "
                              "diffractive.design), then analyse it");
    } else {
        auto designed = withRecommendedStructure(input, pool);
        if (!designed)
            return R::failure(designed.message());
        d = designed.value();
    }
    // A two-image element is a designed phase map like a hologram's: the same flat cells.
    DiffractiveDesign planned = d;
    if (isTwoImagesGoal(d.goal))
        planned.goal = "hologram";
    auto plan = planGrid(planned, preview);
    if (!plan)
        return R::failure(plan.message());
    const Plan& p = plan.value();
    // A designed phase map's cells are flat: each sample is the cell it lies in (no averaging
    // across a cell's edge); a structure is sampled as the simulation samples it.
    auto sampled = optics::sampleStructure(p.structure, gridOf(p, d), p.phaseScale, p.shaper ? 1 : (p.periodic ? 1 : 4));
    if (!sampled)
        return R::failure(sampled.message());
    auto light = incident(p, d);
    if (!light)
        return R::failure(light.message());
    DiffractiveElement e;
    e.design = d;
    e.layout = p.periodic ? "periodic" : "aperture";
    e.incident = light.value();
    e.transmission = sampled.value().transmission;
    e.field = e.incident;
    for (std::size_t k = 0; k < e.field.u.size(); ++k)
        e.field.u[k] *= e.transmission.u[k];
    e.phaseScale = p.phaseScale;
    e.mask = isMask(d.structure);
    e.statements.push_back(sampled.value().statement);
    if (p.periodic)
        e.statements.push_back(format("A tile of %.0f × %.0f samples holding whole periods: the structure repeats beyond it.",
                                      static_cast<double>(p.nx), static_cast<double>(p.ny)));
    if (p.shaper)
        e.statements.push_back(format("The designed phase map's %.0f × %.0f cells, %.0f samples a cell side.",
                                      static_cast<double>(p.nx / p.upsample), static_cast<double>(p.ny / p.upsample),
                                      static_cast<double>(p.upsample)));
    if (isTwoImagesGoal(d.goal))
        e.statements.push_back("Under the design's own light (the first condition's lighting is the design's incidence).");
    if (p.phaseScale != 1.0 && d.structure.modulation == "phase")
        e.statements.push_back(format("The relief was designed at %.0f nm; at %.0f nm its phase is %.4f times the design phase.",
                                      d.structure.designWavelength * 1e9, d.wavelength * 1e9, p.phaseScale));
    if (preview)
        e.statements.push_back("A preview grid: coarser than the full calculation's.");
    return e;
}

}  // namespace lumaforge
