#include "DiffractiveAnalysis.h"

#include "DiffractiveDesign.h"
#include "compute/ThreadPool.h"
#include "fabrication/MicroRelief.h"
#include "optics/OpticalMaterialData.h"
#include "optics/WavePropagation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <thread>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
namespace optics = resonant::optics;

namespace {

using R = Result<json>;
constexpr double kPi = 3.14159265358979323846;

std::unique_ptr<resonant::compute::ThreadPool> makePool()
{
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    return std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(cores > 2 ? cores - 1 : cores));
}

std::string format(const char* pattern, double a, double b = 0.0, double c = 0.0)
{
    char text[400];
    std::snprintf(text, sizeof text, pattern, a, b, c);
    return text;
}

bool flag(const json& args, const char* key)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return false;
    if (!it->is_boolean())
        throw std::invalid_argument(std::string("'") + key + "' must be true or false");
    return it->get<bool>();
}

// A number argument within [lo, hi]; `fallback` when absent.
double number(const json& args, const char* key, double fallback, double lo, double hi)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_number())
        throw std::invalid_argument(std::string("'") + key + "' must be a number");
    const double v = it->get<double>();
    if (!std::isfinite(v) || v < lo || v > hi)
        throw std::invalid_argument(std::string("'") + key + "' must lie in " + format("%g..%g", lo, hi));
    return v;
}

std::size_t count(const json& args, const char* key, std::size_t fallback, std::size_t lo, std::size_t hi)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_number_integer() || it->get<long long>() < static_cast<long long>(lo) || it->get<long long>() > static_cast<long long>(hi))
        throw std::invalid_argument(std::string("'") + key + "' must be a whole number in " + format("%.0f..%.0f", static_cast<double>(lo),
                                                                                                    static_cast<double>(hi)));
    return static_cast<std::size_t>(it->get<long long>());
}

DiffractiveDesign designArgument(const json& args, const json& projectDesign)
{
    json given = args.value("design", json());
    if (given.is_null()) {
        if (!projectDesign.is_object() || projectDesign.empty())
            throw std::invalid_argument("'design' is required (no diffractive project is open)");
        given = projectDesign;
    }
    auto d = diffractiveDesignFromJson(given);
    if (!d)
        throw std::invalid_argument("design: " + d.message());
    return d.value();
}

json statementJson(const optics::WaveModelStatement& m)
{
    return {{"model", m.model}, {"method", m.method}, {"approximations", m.approximations}, {"validity", m.validity}};
}

json viewsJson(const std::vector<DemoView>& views, bool values)
{
    json list = json::array();
    for (const DemoView& v : views)
        list.push_back(v.toJson(values));
    return list;
}

json gridJson(const optics::WaveField& f)
{
    return {{"nx", f.nx}, {"ny", f.ny}, {"dx", f.dx}, {"dy", f.dy}, {"widthX", f.widthX()}, {"widthY", f.widthY()},
            {"wavelength", f.wavelength}, {"index", f.index}, {"wavelengthInMedium", f.wavelengthInMedium()}};
}

// The axes of an element's views: µm for a tile of periods, mm for an aperture.
struct Axes {
    double scale = 1e3;
    std::string unit = "mm";
};
Axes axesOf(const optics::WaveField& f)
{
    return f.widthX() < 2e-4 ? Axes{1e6, "µm"} : Axes{1e3, "mm"};
}

// A field's value per sample as a view, taking every step-th sample (a phase cannot be averaged):
// at most 512 samples a side.
template <class Value>
DemoView sampledView(const std::string& id, const std::string& title, const std::string& kind, const optics::WaveField& f, Value value)
{
    const Axes a = axesOf(f);
    const std::size_t step = (std::max(f.nx, f.ny) + 511) / 512;
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = kind;
    v.nx = f.nx / step;
    v.ny = f.ny / step;
    v.x0 = f.x(0) * a.scale;
    v.y0 = f.y(0) * a.scale;
    v.dx = f.dx * a.scale * static_cast<double>(step);
    v.dy = f.dy * a.scale * static_cast<double>(step);
    v.xLabel = "x [" + a.unit + "]";
    v.yLabel = "y [" + a.unit + "]";
    v.values.resize(v.nx * v.ny);
    for (std::size_t j = 0; j < v.ny; ++j)
        for (std::size_t i = 0; i < v.nx; ++i)
            v.values[j * v.nx + i] = value(f.at(i * step, j * step));
    finishView(v);
    if (step > 1)
        v.normalization = "every " + std::to_string(step) + "th sample shown";
    return v;
}

DemoView phaseOf(const std::string& id, const std::string& title, const optics::WaveField& f, const std::string& method)
{
    DemoView v = sampledView(id, title, "phase", f, [](const optics::Amplitude& a) { return std::abs(a) > 0.0 ? std::arg(a) : 0.0; });
    v.method = method;
    v.quantity = "phase";
    v.unit = "rad";
    v.normalization = format("wrapped to −π..π at %.1f nm", f.wavelength * 1e9) + (v.normalization.empty() ? "" : "; " + v.normalization);
    v.minimum = -kPi;
    v.maximum = kPi;
    return v;
}

DemoView irradianceOf(const std::string& id, const std::string& title, const optics::WaveField& f, const std::string& method)
{
    const Axes a = axesOf(f);
    return intensityView(id, title, f, method, 0, a.scale, a.unit);
}

// The centred part of a field outside which the irradiance stays below `floor` of its peak (the
// logarithmic picture's floor), at least `least` samples a side, with a quarter more around it (the
// whole field when that is all of it): a propagated window is often far larger than the light in
// it. `note` says what was kept.
optics::WaveField centredPart(const optics::WaveField& f, double floor, std::size_t least, std::string& note)
{
    note.clear();
    if (f.nx == 0 || f.ny == 0)
        return f;
    const double peak = f.peakIrradiance();
    if (!(peak > 0.0))
        return f;
    const std::size_t cx = f.nx / 2, cy = f.ny / 2;
    std::size_t r = 0;  // the farthest bright sample's square-ring distance from the centre
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i)
            if (std::norm(f.at(i, j)) >= floor * peak)
                r = std::max(r, std::max(i > cx ? i - cx : cx - i, j > cy ? j - cy : cy - j));
    const std::size_t side = std::max<std::size_t>(least, 2 * (r + r / 4 + 1));
    const std::size_t wx = std::min(f.nx, side), wy = std::min(f.ny, side);
    if (wx == f.nx && wy == f.ny)
        return f;
    optics::WaveField part = f;
    part.nx = wx;
    part.ny = wy;
    part.u.assign(wx * wy, optics::Amplitude(0.0, 0.0));
    const std::size_t ox = cx - wx / 2, oy = cy - wy / 2;
    for (std::size_t j = 0; j < wy; ++j)
        for (std::size_t i = 0; i < wx; ++i)
            part.at(i, j) = f.at(i + ox, j + oy);
    note = format("the centred %.0f × %.0f samples", static_cast<double>(wx), static_cast<double>(wy)) +
           format(" of the %.0f × %.0f (beyond them the irradiance stays below 1e-4 of the peak)", static_cast<double>(f.nx),
                  static_cast<double>(f.ny)) +
           format(", holding %.2f %% of the power", 100.0 * part.power() / f.power());
    return part;
}

DemoView plot(const std::string& id, const std::string& title, const std::string& method, const std::string& quantity,
              const std::string& unit, double x0, double dx, std::vector<double> values, const std::string& xLabel,
              const std::string& yLabel)
{
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = "plot";
    v.method = method;
    v.quantity = quantity;
    v.unit = unit;
    v.nx = values.size();
    v.ny = 1;
    v.x0 = x0;
    v.dx = dx;
    v.xLabel = xLabel;
    v.yLabel = yLabel;
    v.values = std::move(values);
    finishView(v);
    return v;
}

Result<DiffractiveElement> elementOf(const json& args, const json& projectDesign, resonant::compute::ThreadPool* pool)
{
    return diffractiveElement(designArgument(args, projectDesign), flag(args, "preview"), pool);
}

// diffractive.element
R element(const json& args, const json& projectDesign)
{
    auto pool = makePool();
    auto made = elementOf(args, projectDesign, pool.get());
    if (!made)
        return R::failure(made.message());
    const DiffractiveElement& e = made.value();
    std::vector<DemoView> views;
    views.push_back(irradianceOf("incident", "The light arriving", e.incident, "the source's field on the element's grid"));
    views.push_back(phaseOf("phase", "The element's phase", e.transmission, "the structure's transmission (thin element)"));
    DemoView amplitude = sampledView("amplitude", "The element's amplitude transmission", "map", e.transmission,
                                     [](const optics::Amplitude& a) { return std::abs(a); });
    amplitude.method = "the structure's transmission (thin element)";
    amplitude.quantity = "amplitude transmission";
    amplitude.unit = "";
    amplitude.normalization = "0 (opaque) to 1 (clear)" + (amplitude.normalization.empty() ? "" : "; " + amplitude.normalization);
    amplitude.minimum = 0.0;
    amplitude.maximum = std::max(1.0, amplitude.maximum);
    views.push_back(amplitude);
    views.push_back(phaseOf("leaving-phase", "The light leaving: its phase", e.field, "the light arriving times the transmission"));
    json relief = nullptr;
    if (!e.mask) {
        auto r = diffractiveRelief(e.design, flag(args, "preview"));
        if (r) {
            views.push_back(reliefView(r.value(), "relief", "The relief that makes this phase"));
            relief = resonant::fabrication::inspectRelief(r.value()).toJson();
        } else {
            relief = {{"refused", r.message()}};
        }
    }
    double lo = kPi, hi = -kPi;
    std::size_t opaque = 0;
    for (const optics::Amplitude& t : e.transmission.u) {
        if (std::abs(t) < 1e-9) {
            ++opaque;
            continue;
        }
        lo = std::min(lo, std::arg(t));
        hi = std::max(hi, std::arg(t));
    }
    const double incidentPower = e.incident.power(), leaving = e.field.power();
    return json{{"layout", e.layout},
                {"grid", gridJson(e.transmission)},
                {"phaseScale", e.phaseScale},
                {"mask", e.mask},
                {"phaseRange", {{"minimum", lo <= hi ? lo : 0.0}, {"maximum", lo <= hi ? hi : 0.0}}},
                {"opaqueShare", static_cast<double>(opaque) / static_cast<double>(std::max<std::size_t>(1, e.transmission.u.size()))},
                {"incidentPower", incidentPower},
                {"leavingPower", leaving},
                {"transmittance", incidentPower > 0.0 ? leaving / incidentPower : 0.0},
                {"relief", relief},
                {"design", e.design.toJson()},
                {"statements", e.statements},
                {"views", viewsJson(views, flag(args, "values"))}};
}

// diffractive.spectrum
R spectrum(const json& args, const json& projectDesign)
{
    auto pool = makePool();
    auto made = elementOf(args, projectDesign, pool.get());
    if (!made)
        return R::failure(made.message());
    const DiffractiveElement& e = made.value();
    const std::size_t padding = count(args, "padding", e.layout == "periodic" ? 1 : 2, 1, 8);
    auto computed = optics::directionSpectrum(e.field, padding, pool.get());
    if (!computed)
        return R::failure(computed.message());
    const optics::DirectionSpectrum& s = computed.value();
    double total = s.evanescentPower;
    for (double p : s.power)
        total += p;
    total = std::max(total, 1e-300);
    // The grid's Nyquist direction: the largest direction cosine its samples carry.
    const double nyquistX = e.field.wavelengthInMedium() / (2.0 * e.field.dx), nyquistY = e.field.wavelengthInMedium() / (2.0 * e.field.dy);
    double edge = 0.0;
    for (std::size_t j = 0; j < s.ny; ++j)
        for (std::size_t i = 0; i < s.nx; ++i)
            if (std::abs(s.alpha(i)) > 0.9 * nyquistX || std::abs(s.beta(j)) > 0.9 * nyquistY)
                edge += s.power[i + s.nx * j];
    // The strongest directions: local maxima above 10⁻⁴ of the brightest, at most twelve.
    double peak = 0.0;
    for (double p : s.power)
        peak = std::max(peak, p);
    json peaks = json::array();
    std::vector<std::pair<double, std::size_t>> found;
    for (std::size_t j = 1; j + 1 < s.ny; ++j)
        for (std::size_t i = 1; i + 1 < s.nx; ++i) {
            const double p = s.power[i + s.nx * j];
            if (p < 1e-4 * peak || std::hypot(s.alpha(i), s.beta(j)) >= 1.0)
                continue;
            bool maximum = true;
            for (int dj = -1; dj <= 1 && maximum; ++dj)
                for (int di = -1; di <= 1 && maximum; ++di)
                    if ((di || dj) && s.power[(i + di) + s.nx * (j + dj)] > p)
                        maximum = false;
            if (maximum)
                found.push_back({p, i + s.nx * j});
        }
    std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (std::size_t k = 0; k < found.size() && k < 12; ++k) {
        const std::size_t i = found[k].second % s.nx, j = found[k].second / s.nx;
        // The power of the peak's direction: its cell and its neighbours (a spot spreads over a few cells).
        double p = 0.0;
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di)
                p += s.power[(i + di) + s.nx * (j + dj)];
        peaks.push_back({{"alpha", s.alpha(i)}, {"beta", s.beta(j)},
                         {"angleX", std::asin(std::clamp(s.alpha(i), -1.0, 1.0))},
                         {"angleY", std::asin(std::clamp(s.beta(j), -1.0, 1.0))},
                         {"share", p / total}});
    }
    std::vector<DemoView> views;
    views.push_back(directionSpectrumView(s, "The angular spectrum (the far field)"));
    // The cut through the axis along x, relative to its brightest cell, logarithmic.
    std::vector<double> cut(s.nx);
    double cutPeak = 0.0;
    for (std::size_t i = 0; i < s.nx; ++i) {
        cut[i] = s.power[i + s.nx * (s.ny / 2)];
        cutPeak = std::max(cutPeak, cut[i]);
    }
    for (double& c : cut)
        c /= std::max(cutPeak, 1e-300);
    DemoView cutView = plot("cut", "Along x through the axis", s.model.method, "radiant intensity", "relative", s.alpha(0), s.dAlpha,
                            cut, "sin θx", "relative to the brightest");
    cutView.logDecades = 5;
    cutView.normalization = "relative to the brightest direction on the cut, logarithmic over five decades";
    views.push_back(cutView);
    return json{{"layout", e.layout},
                {"padding", padding},
                {"grid", gridJson(e.field)},
                {"resolution", {{"alpha", s.dAlpha}, {"beta", s.dBeta}}},
                {"nyquist", {{"alpha", nyquistX}, {"beta", nyquistY}}},
                {"evanescentShare", s.evanescentPower / total},
                {"bandEdgeShare", edge / total},
                {"peaks", peaks},
                {"model", statementJson(s.model)},
                {"statements",
                 {format("The light leaving the element as plane waves: each cell a direction (sin θx, sin θy) = λ(fx, fy), %.0f-times "
                         "zero-padded for a finer angular resolution.",
                         static_cast<double>(padding)),
                  format("The grid carries directions up to sin θ = %.3f along x (λ/2dx); %.2e of the power lies within the last 10 %% of "
                         "that band, where the samples alias.",
                         nyquistX, edge / total),
                  nyquistX < 1.0 ? std::string("Directions beyond the grid's band are not represented: a finer grid would hold them.")
                                 : std::string("The grid holds every propagating direction (λ/2dx ≥ 1).")}},
                {"views", viewsJson(views, flag(args, "values"))}};
}

// diffractive.propagate
R propagateElement(const json& args, const json& projectDesign)
{
    auto pool = makePool();
    auto made = elementOf(args, projectDesign, pool.get());
    if (!made)
        return R::failure(made.message());
    const DiffractiveElement& e = made.value();
    const bool lens = flag(args, "lens");
    const bool unreliable = flag(args, "acceptUnreliable");
    Result<optics::PropagationResult> result = Result<optics::PropagationResult>::failure("not computed");
    json recommendation = nullptr;
    json request;
    if (lens) {
        const double f = number(args, "focalLength", e.design.focalLength, 1e-4, 100.0);
        result = optics::lensFourierTransform(e.field, f, pool.get(), unreliable);
        request = {{"lens", true}, {"focalLength", f}, {"acceptUnreliable", unreliable}};
    } else {
        if (!args.contains("distance"))
            throw std::invalid_argument("'distance' is required (or lens: true for a lens's focal plane)");
        optics::PropagationRequest r;
        r.distance = number(args, "distance", 0.0, -100.0, 100.0);
        if (r.distance == 0.0)
            throw std::invalid_argument("'distance' must not be 0");
        const std::string method = args.value("method", std::string("recommended"));
        auto m = optics::propagationMethodFromId(method);
        if (!m)
            throw std::invalid_argument("'method' must be recommended, angular-spectrum, fresnel-transfer-function, "
                                        "fresnel-single-transform or fraunhofer");
        r.method = m.value();
        r.padding = count(args, "padding", 0, 0, 16);
        r.keepPadding = flag(args, "keepPadding");
        r.acceptUnreliable = unreliable;
        r.maxSamples = count(args, "maxSamples", std::size_t(1) << 24, 4096, std::size_t(1) << 24);
        r.pool = pool.get();
        const optics::PropagationRecommendation rec = optics::recommendPropagation(e.field, r.distance, r.maxSamples);
        recommendation = {{"method", optics::propagationMethodId(rec.method)}, {"name", optics::propagationMethodName(rec.method)},
                          {"padding", rec.padding}, {"fresnelNumber", rec.fresnelNumber}, {"reason", rec.reason}};
        request = {{"distance", r.distance}, {"method", method}, {"padding", r.padding}, {"keepPadding", r.keepPadding},
                   {"acceptUnreliable", unreliable}, {"maxSamples", r.maxSamples}};
        result = optics::propagate(e.field, r);
    }
    if (!result)
        return R::failure(result.message());
    const optics::PropagationResult& p = result.value();
    const optics::PropagationDiagnostics& g = p.diagnostics;
    json checks = json::array();
    for (const optics::PropagationCheck& c : g.checks)
        checks.push_back({{"id", c.id}, {"passed", c.passed}, {"detail", c.detail}});
    std::vector<DemoView> views;
    const std::string method = optics::propagationMethodName(p.method);
    // The pictures: the whole window, or (view: "light", the default) the centred part outside which
    // the irradiance stays below 10⁻⁴ of the peak; the numbers are the whole window's either way.
    const std::string shown = args.value("view", std::string("light"));
    if (shown != "light" && shown != "whole")
        throw std::invalid_argument("'view' must be light or whole");
    std::string cropNote;
    const optics::WaveField part = shown == "light" ? centredPart(p.field, 1e-4, 64, cropNote) : p.field;
    auto noted = [&](DemoView v) {
        if (!cropNote.empty())
            v.normalization += "; " + cropNote;
        return v;
    };
    views.push_back(noted(irradianceOf("irradiance", lens ? "In the lens's focal plane" : "On the plane", part, method)));
    DemoView logView = irradianceOf("irradiance-log", "The same, logarithmic", part, method);
    logView.logDecades = 4;
    logView.normalization = "relative to the peak, logarithmic over four decades";
    views.push_back(noted(logView));
    views.push_back(noted(phaseOf("phase", "Its phase", part, method)));
    request["view"] = shown;
    return json{{"request", request},
                {"method", optics::propagationMethodId(p.method)},
                {"methodName", method},
                {"choice", p.choice},
                {"recommendation", recommendation},
                {"model", statementJson(p.model)},
                {"diagnostics",
                 {{"fresnelNumber", g.fresnelNumber},
                  {"criticalDistance", g.criticalDistance},
                  {"nyquistPowerFraction", g.nyquistPowerFraction},
                  {"bandLimitPowerFraction", g.bandLimitPowerFraction},
                  {"inputPower", g.inputPower},
                  {"outputPower", g.outputPower},
                  {"outsideWindowPower", g.outsideWindowPower},
                  {"grid", {{"nx", g.gridNx}, {"ny", g.gridNy}}},
                  {"memoryBytes", g.memoryBytes},
                  {"outputPitch", {{"x", g.outputPitchX}, {"y", g.outputPitchY}}},
                  {"checks", checks},
                  {"reliable", g.reliable}}},
                {"output", gridJson(p.field)},
                {"layout", e.layout},
                {"statements", e.statements},
                {"seconds", p.seconds},
                {"views", viewsJson(views, flag(args, "values"))}};
}

// diffractive.focalRegion
R focalRegion(const json& args, const json& projectDesign)
{
    auto pool = makePool();
    const DiffractiveDesign d = designArgument(args, projectDesign);
    auto made = diffractiveElement(d, flag(args, "preview"), pool.get());
    if (!made)
        return R::failure(made.message());
    const DiffractiveElement& e = made.value();
    const bool focusing = d.goal == "focus";
    if (!focusing && (!args.contains("from") || !args.contains("to")))
        throw std::invalid_argument("'from' and 'to' are required: only a focusing element has a focal region of its own (an element "
                                    "working with a lens is seen in the lens's focal plane: diffractive.propagate {lens: true})");
    const double from = number(args, "from", 0.5 * d.focalLength, 1e-6, 100.0);
    const double to = number(args, "to", 1.5 * d.focalLength, 1e-6, 100.0);
    if (to <= from)
        throw std::invalid_argument("'to' must be beyond 'from'");
    const std::size_t n = count(args, "count", 121, 8, 1001);
    const std::size_t padding = count(args, "padding", 2, 1, 8);
    auto axial = optics::axialScan(e.field, from, to, n, padding, pool.get());
    if (!axial)
        return R::failure(axial.message());
    auto section = optics::crossSection(e.field, from, to, std::min<std::size_t>(n, 241), padding, pool.get());
    if (!section)
        return R::failure(section.message());
    const optics::AxialScan& a = axial.value();
    const optics::CrossSection& c = section.value();
    std::vector<DemoView> views;
    std::vector<double> along = a.irradiance;
    const double peak = std::max(a.peakIrradiance, 1e-300);
    for (double& v : along)
        v /= peak;
    views.push_back(plot("axis", "Along the axis", a.model.method, "irradiance", "relative", a.z.front() * 1e3,
                         n > 1 ? (a.z.back() - a.z.front()) * 1e3 / static_cast<double>(n - 1) : 1.0, along, "z [mm]",
                         "relative to the peak"));
    DemoView map;
    map.id = "x-z";
    map.title = "In the x-z plane";
    map.kind = "map";  // z and x on their own scales (the region is far longer than it is wide)
    map.method = c.model.method;
    map.quantity = "irradiance";
    map.unit = "relative";
    map.normalization = "relative to the brightest point of the plane";
    // Rows: the planes (z up the picture), columns: x.
    const std::size_t step = (c.nx + 511) / 512;
    map.nx = c.nx / step;
    map.ny = c.nz;
    map.x0 = c.x0 * 1e3;
    map.dx = c.dx * 1e3 * static_cast<double>(step);
    map.y0 = c.z.front() * 1e3;
    map.dy = c.nz > 1 ? (c.z.back() - c.z.front()) * 1e3 / static_cast<double>(c.nz - 1) : 1.0;
    map.xLabel = "x [mm]";
    map.yLabel = "z [mm]";
    map.values.assign(map.nx * map.ny, 0.0);
    double top = 0.0;
    for (std::size_t k = 0; k < c.nz; ++k)
        for (std::size_t i = 0; i < map.nx * step; ++i)
            map.values[k * map.nx + i / step] += c.irradiance[k * c.nx + i] / static_cast<double>(step);
    for (double v : map.values)
        top = std::max(top, v);
    for (double& v : map.values)
        v /= std::max(top, 1e-300);
    finishView(map);
    views.push_back(map);
    json found = {{"peakDistance", a.peakDistance}, {"peakIrradiance", a.peakIrradiance}};
    if (focusing)
        found["designFocalLength"] = d.focalLength;
    return json{{"from", from},
                {"to", to},
                {"count", n},
                {"padding", padding},
                {"axis", found},
                {"grid", {{"nx", a.gridNx}, {"ny", a.gridNy}}},
                {"bandLimitPowerFraction", a.bandLimitPowerFraction},
                {"model", statementJson(a.model)},
                {"statements", e.statements},
                {"views", viewsJson(views, flag(args, "values"))}};
}

// materials.dispersion
R dispersion(const json& args, const json& projectDesign)
{
    json materials = json::array();
    for (const optics::ReferenceOpticalMaterial& m : optics::referenceOpticalMaterials())
        materials.push_back({{"id", m.id}, {"name", m.name}, {"category", m.category},
                             {"range", {m.model.minWavelength, m.model.maxWavelength}}});
    std::string id = args.value("material", std::string());
    double wavelength = 0.0, environment = 1.0;
    std::string mode = "transmission";
    if (projectDesign.is_object() && !projectDesign.empty()) {
        if (auto d = diffractiveDesignFromJson(projectDesign)) {
            if (id.empty())
                id = d.value().material;
            wavelength = d.value().wavelength;
            environment = d.value().environmentIndex;
            mode = d.value().mode;
        }
    }
    if (id.empty())
        return json{{"materials", materials}};
    const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(id);
    if (!m)
        throw std::invalid_argument("'" + id + "' is not a material of the engine's reference catalogue (materials lists them)");
    const double from = number(args, "from", 380e-9, 100e-9, 20e-6);
    const double to = number(args, "to", 780e-9, 100e-9, 20e-6);
    if (to <= from)
        throw std::invalid_argument("'to' must be beyond 'from'");
    const std::size_t n = count(args, "count", 81, 2, 1001);
    wavelength = number(args, "wavelength", wavelength > 0.0 ? wavelength : 633e-9, 100e-9, 20e-6);
    environment = number(args, "environmentIndex", environment, 1.0, 3.0);
    mode = args.value("mode", mode);
    if (mode != "transmission" && mode != "reflection")
        throw std::invalid_argument("'mode' must be transmission or reflection");
    std::vector<double> nValues(n), kValues(n), lambdas(n);
    bool absorbing = false;
    for (std::size_t i = 0; i < n; ++i) {
        lambdas[i] = from + (to - from) * static_cast<double>(i) / static_cast<double>(n - 1);
        const std::complex<double> index = m->model.index(lambdas[i]);
        nValues[i] = index.real();
        kValues[i] = index.imag();
        absorbing = absorbing || index.imag() > 0.0;
    }
    const std::complex<double> at = m->model.index(wavelength);
    const double dLambda = (to - from) * 1e9 / static_cast<double>(n - 1);
    std::vector<DemoView> views;
    DemoView nView = plot("n", "Refractive index n", "the engine's reference catalogue", "refractive index", "", from * 1e9, dLambda, nValues,
                          "wavelength [nm]", "n");
    views.push_back(nView);
    if (absorbing)
        views.push_back(plot("k", "Extinction coefficient k", "the engine's reference catalogue", "extinction coefficient", "", from * 1e9,
                             dLambda, kValues, "wavelength [nm]", "k"));
    // One wave of phase: a transmissive relief's depth λ/(n − n₀); a reflective relief's λ/(2n₀).
    json oneWave = nullptr;
    std::string depthText;
    if (mode == "reflection") {
        oneWave = wavelength / (2.0 * environment);
        depthText = format("In reflection one wave of phase is a relief %.4g µm deep (λ/2n₀), whatever the coating's index.",
                           oneWave.get<double>() * 1e6);
    } else if (at.real() > environment) {
        oneWave = wavelength / (at.real() - environment);
        depthText = format("In transmission one wave of phase is a relief %.4g µm deep (λ/(n − n₀) at %.1f nm).",
                           oneWave.get<double>() * 1e6, wavelength * 1e9);
    } else {
        depthText = "In transmission a relief needs a material denser than its surroundings (n > n₀).";
    }
    json statements = {depthText, "Data: " + m->source + (m->conditions.empty() ? "" : " (" + m->conditions + ")") + ".",
                       format("The data hold from %.0f to %.0f nm; outside, a formula is evaluated as it stands and a table's end "
                              "value is kept.",
                              m->model.minWavelength * 1e9, m->model.maxWavelength * 1e9)};
    if (!m->model.inRange(wavelength) || !m->model.inRange(from) || !m->model.inRange(to))
        statements.push_back("Part of the range asked lies outside the data's range: those values are extrapolated.");
    return json{{"materials", materials},
                {"material",
                 {{"id", m->id}, {"name", m->name}, {"category", m->category}, {"source", m->source}, {"dataset", m->dataset},
                  {"conditions", m->conditions}, {"range", {m->model.minWavelength, m->model.maxWavelength}}}},
                {"wavelengths", lambdas},
                {"n", nValues},
                {"k", kValues},
                {"at", {{"wavelength", wavelength}, {"n", at.real()}, {"k", at.imag()}, {"inRange", m->model.inRange(wavelength)}}},
                {"mode", mode},
                {"environmentIndex", environment},
                {"oneWaveDepth", oneWave},
                {"statements", statements},
                {"views", viewsJson(views, flag(args, "values"))}};
}

}  // namespace

const std::vector<OperationInfo>& diffractiveAnalysisOperations()
{
    static const std::vector<OperationInfo> list = {
        {"diffractive.element", "the element plane of a diffractive design, as the designer's simulation samples it: the light arriving, "
                                "the element's phase (wrapped, at its wavelength) and amplitude, the light leaving, the relief; the grid, "
                                "the phase range, the transmittance {design?, preview?, values?}",
         false},
        {"diffractive.spectrum", "the frequency domain: the angular spectrum of the light leaving the element over direction cosines (the "
                                 "engine's directionSpectrum), its cut along x, the strongest directions with their shares, the "
                                 "evanescent share and the share at the grid's band edge {design?, padding?, preview?, values?}",
         false},
        {"diffractive.propagate", "the light leaving the element carried to a plane with the numerical controls chosen {distance, "
                                  "method? (recommended, angular-spectrum, fresnel-transfer-function, fresnel-single-transform, "
                                  "fraunhofer), padding?, keepPadding?, maxSamples?, acceptUnreliable?} or into a lens's focal plane "
                                  "{lens: true, focalLength?}: the irradiance and phase, every check of the engine with its numbers, the "
                                  "method the engine recommends and why; the pictures show the centred part beyond which the irradiance stays below "
                                  "10⁻⁴ of the peak (view: light) "
                                  "or the whole window (view: whole) {design?, view?, preview?, values?}",
         false},
        {"diffractive.focalRegion", "the irradiance along the axis and in the x-z plane behind a focusing element (the engine's axialScan "
                                    "and crossSection) {design?, from?, to? (a focus: half to one and a half focal lengths), count?, "
                                    "padding?, preview?, values?}",
         false},
        {"materials.dispersion", "a reference material's refractive index n and extinction k over a wavelength range from the engine's "
                                 "catalogue, its source and range, and the relief depth of one wave of phase {material? (the open "
                                 "design's), from?, to?, count?, wavelength?, environmentIndex?, mode?, values?}; without a material, "
                                 "the catalogue",
         false},
    };
    return list;
}

std::optional<Result<json>> diffractiveAnalysisOperation(const std::string& op, const json& args, const json& projectDesign)
{
    try {
        if (op == "diffractive.element")
            return element(args, projectDesign);
        if (op == "diffractive.spectrum")
            return spectrum(args, projectDesign);
        if (op == "diffractive.propagate")
            return propagateElement(args, projectDesign);
        if (op == "diffractive.focalRegion")
            return focalRegion(args, projectDesign);
        if (op == "materials.dispersion")
            return dispersion(args, projectDesign);
    } catch (const std::invalid_argument& e) {
        return R::failure(e.what());
    }
    return std::nullopt;
}

}  // namespace lumaforge
