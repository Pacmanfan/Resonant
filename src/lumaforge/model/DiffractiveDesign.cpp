#include "DiffractiveDesign.h"

#include "compute/ThreadPool.h"
#include "dsp/FourierTransform.h"
#include "optics/GratingOptics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"
#include "optics/ZonePlate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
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
                                                       "to it by the angular spectrum.");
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

Result<Figure> figureOf(const DiffractiveDesign& d, const Plan& plan, const optics::WaveField& transmission, bool views,
                        resonant::compute::ThreadPool* pool)
{
    if (plan.periodic)
        return periodicFigure(d, plan, transmission, views, pool);
    auto light = incident(plan, d);
    if (!light)
        return Result<Figure>::failure(light.message());
    optics::WaveField field = light.value();
    for (std::size_t k = 0; k < field.u.size(); ++k)
        field.u[k] *= transmission.u[k];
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
        {"beam-shape", "Shape a beam", "A phase element that turns the beam into a chosen profile (a top hat, a ring, a vortex).", 3,
         false},
        {"image", "Project an image", "A phase hologram whose far field is a picture.", 4, false},
        {"hologram", "Computer-generated hologram", "A hologram reconstructing a target in a chosen plane.", 4, false},
        {"angle-dependent", "Change with the viewing angle", "A structure that shows different results for different conditions.",
         5, false},
        {"structural-colour", "Colour from structure", "Colour produced by gratings or thin films instead of pigments.", 5, false},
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
    return {{"goal", goal},
            {"source", {{"wavelength", wavelength}, {"beam", beam}, {"beamWaist", beamWaist}, {"incidence", incidence}}},
            {"conditions", {{"mode", mode}, {"material", material}, {"environmentIndex", environmentIndex}, {"aperture", aperture}}},
            {"target", {{"deflection", deflection}, {"focalLength", focalLength}, {"beams", beams}, {"separation", separation}}},
            {"levels", levels},
            {"customStructure", customStructure},
            {"structure", optics::toJson(structure)},
            {"process", process}};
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
        return Status::failure("unknown goal '" + d.goal + "' (grating, focus, split, custom, ...)");
    if (!goal->available)
        return Status::failure("the goal '" + goal->label + "' arrives with phase " + std::to_string(goal->phase) +
                               " of the diffractive designer");
    if (!(d.wavelength >= 200e-9 && d.wavelength <= 20e-6))
        return Status::failure("the wavelength must be between 200 nm and 20 µm");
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
    return optics::validateStructure(d.structure);
}

json StructureRecommendation::toJson() const
{
    return {{"structure", optics::toJson(structure)},
            {"title", title},
            {"reason", reason},
            {"expectedEfficiency", expectedEfficiency},
            {"notes", notes}};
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
    } else {
        return R::failure("the goal '" + d.goal + "' has no recommendation in this version");
    }
    const optics::ScalarValidity validity = optics::structureValidity(s, 0.5 * d.aperture, 0.5 * d.aperture, lambda);
    rec.notes.push_back(validity.statement);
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

Result<DiffractiveDesign> withRecommendedStructure(const DiffractiveDesign& design)
{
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
    return j;
}

Result<DiffractiveSimulation> simulateDiffractive(const DiffractiveDesign& input, bool preview, resonant::compute::ThreadPool* pool)
{
    using R = Result<DiffractiveSimulation>;
    const auto start = std::chrono::steady_clock::now();
    auto designed = withRecommendedStructure(input);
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
    const optics::ScalarValidity validity = optics::structureValidity(d.structure, 0.5 * d.aperture, 0.5 * d.aperture, d.wavelength);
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
    char text[400];
    if (d.goal == "focus")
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

Result<fab::MicroRelief> diffractiveRelief(const DiffractiveDesign& input, bool preview)
{
    using R = Result<fab::MicroRelief>;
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
    return j;
}

Result<std::vector<FabricationAssessment>> assessFabrications(const DiffractiveDesign& input,
                                                              const std::vector<fab::ProcessProfile>& processes,
                                                              const std::vector<fab::ProcessProfile>& library, bool preview,
                                                              resonant::compute::ThreadPool* pool)
{
    using R = Result<std::vector<FabricationAssessment>>;
    auto designed = withRecommendedStructure(input);
    if (!designed)
        return R::failure(designed.message());
    const DiffractiveDesign& d = designed.value();
    if (isMask(d.structure))
        return R::failure("an amplitude structure is a mask, not a relief: its feasibility arrives with the fabrication phase");
    auto plan = planGrid(d, preview);
    if (!plan)
        return R::failure(plan.message());
    const Plan& p = plan.value();
    auto heights = heightsOf(d, p);
    if (!heights)
        return R::failure(heights.message());
    auto sampled = optics::sampleStructure(p.structure, gridOf(p, d), p.phaseScale, 1);
    if (!sampled)
        return R::failure(sampled.message());
    const optics::WaveField& t = sampled.value().transmission;

    const fab::MicroRelief ideal = reliefFrom(p, heights.value(), d.goal + "-relief");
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
    // The ideal relief once; an as-made relief equal to one already simulated is not simulated again.
    auto idealFigure = figureOf(d, p, reliefTransmission(d, t, ideal.height), false, pool);
    if (!idealFigure)
        return R::failure(idealFigure.message());
    std::vector<std::pair<std::vector<double>, double>> simulated = {{ideal.height, idealFigure.value().figure}};
    const DemoView idealView = reliefView(ideal, "ideal-relief", "The relief as designed");
    std::vector<FabricationAssessment> out;
    for (const fab::ProcessProfile& process : processes) {
        FabricationAssessment a;
        a.inspection = inspection;
        a.tile = tile;
        const fab::AsMade made = fab::asMadeRelief(ideal, process);
        a.changes = made.changes;
        a.figureName = idealFigure.value().name;
        a.ideal = idealFigure.value().figure;
        a.made = -1.0;
        for (const auto& [h, figure] : simulated)
            if (h == made.relief.height)
                a.made = figure;
        if (a.made < 0.0) {
            auto madeFigure = figureOf(d, p, reliefTransmission(d, t, made.relief.height), false, pool);
            if (!madeFigure)
                return R::failure(madeFigure.message());
            a.made = madeFigure.value().figure;
            simulated.emplace_back(made.relief.height, a.made);
        }
        const double loss = a.ideal > 0.0 ? std::max(0.0, 1.0 - a.made / a.ideal) : -1.0;
        a.assessment = fab::assessRelief(a.inspection, process, library, loss);
        a.idealRelief = idealView;
        a.madeRelief = reliefView(made.relief, "made-relief", "The relief as " + process.name + " would make it");
        out.push_back(std::move(a));
    }
    return out;
}

Result<FabricationAssessment> assessFabrication(const DiffractiveDesign& design, const fab::ProcessProfile& process,
                                                const std::vector<fab::ProcessProfile>& library, bool preview,
                                                resonant::compute::ThreadPool* pool)
{
    auto all = assessFabrications(design, {process}, library, preview, pool);
    if (!all)
        return Result<FabricationAssessment>::failure(all.message());
    return all.take().front();
}

}  // namespace lumaforge
