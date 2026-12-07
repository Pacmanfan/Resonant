#include "HybridBench.h"

#include "ColourDesign.h"

#include "compute/ThreadPool.h"
#include "fabrication/MicroRelief.h"
#include "optics/GratingOptics.h"
#include "optics/HybridOptics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/OpticalScene.h"
#include "optics/SpectralColour.h"
#include "optics/Tracer.h"
#include "optics/VectorRaster.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
using resonant::Vec3;
namespace optics = resonant::optics;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
const double kNaN = std::numeric_limits<double>::quiet_NaN();

std::string format(const char* pattern, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0)
{
    char text[512];
    std::snprintf(text, sizeof text, pattern, a, b, c, d);
    return text;
}

json number(double v) { return std::isfinite(v) ? json(v) : json(nullptr); }

bool broadband(const HybridLight& l) { return l.kind != "laser"; }

// The components in order along the axis, and the plate's index.
std::vector<HybridComponent> ordered(const HybridAssembly& a)
{
    std::vector<HybridComponent> c = a.components;
    std::stable_sort(c.begin(), c.end(), [](const HybridComponent& x, const HybridComponent& y) { return x.distance < y.distance; });
    return c;
}
std::size_t plateIndex(const std::vector<HybridComponent>& c)
{
    for (std::size_t k = 0; k < c.size(); ++k)
        if (c[k].kind == "plate")
            return k;
    return c.size();
}

Result<optics::Spectrum> spectrumOf(const HybridLight& l)
{
    if (l.kind == "laser")
        return optics::Spectrum::monochromatic(l.wavelength);
    return illuminantSpectrum(l.kind);
}

double indexOf(const std::string& material, double wavelength)
{
    const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(material);
    return m ? m->model.index(wavelength).real() : 1.5;
}

optics::GratingProfile profileOf(const std::string& p)
{
    if (p == "sinusoidal")
        return optics::GratingProfile::SinusoidalPhase;
    if (p == "blazed")
        return optics::GratingProfile::Blazed;
    if (p == "multilevel")
        return optics::GratingProfile::Multilevel;
    return optics::GratingProfile::BinaryPhase;
}

// A real biconvex lens of focal length f (the thick-lens maker's equation, both faces of radius R):
// 1/f = (n−1)(2/R − (n−1)t/(nR²))  =>  R = (n−1) f (1 + √(1 − t/(n f))).
double lensRadius(double f, double n, double t) { return (n - 1.0) * f * (1.0 + std::sqrt(std::max(0.0, 1.0 - t / (n * f)))); }

// The paraxial path of one direction from the plate's centre to the screen through ideal thin
// lenses: the predicted spot (x, y) on the screen.
std::pair<double, double> paraxialSpot(const std::vector<HybridComponent>& c, std::size_t plate, double screen, Vec3 at, Vec3 d)
{
    double x = at.x(), y = at.y(), z = at.z();
    double tx = d.x() / d.z(), ty = d.y() / d.z();
    for (std::size_t k = plate + 1; k < c.size(); ++k) {
        if (c[k].kind != "lens" || c[k].distance >= screen)
            continue;
        x += (c[k].distance - z) * tx;
        y += (c[k].distance - z) * ty;
        z = c[k].distance;
        tx -= x / c[k].focalLength;
        ty -= y / c[k].focalLength;
    }
    return {x + (screen - z) * tx, y + (screen - z) * ty};
}

// The order's direction behind the plate: the vector grating equation k_t' = k_t + m λ/Λ K̂ in the
// plate's plane (transmission), or nothing when the order is evanescent.
bool orderDirection(const HybridComponent& p, const Vec3& incident, double wavelength, int m, Vec3& out)
{
    const Vec3 n(std::sin(p.tilt), 0.0, std::cos(p.tilt));
    const Vec3 K = Vec3(std::cos(p.orientation) * std::cos(p.tilt), std::sin(p.orientation), -std::cos(p.orientation) * std::sin(p.tilt));
    const Vec3 t = incident - incident.dot(n) * n + (m * wavelength / p.period) * K;
    const double s = t.squaredNorm();
    if (s >= 1.0)
        return false;
    out = t + std::sqrt(1.0 - s) * n;
    return true;
}

// The power-weighted centre of a raster's cells within `radius` of (x0, y0).
struct Centroid {
    double x = kNaN, y = kNaN, power = 0.0;
};
template <typename Cell>
Centroid centroidNear(std::size_t nx, std::size_t ny, double left, double bottom, double dx, double dy, Cell power, double x0, double y0,
                      double radius)
{
    Centroid c;
    double sx = 0.0, sy = 0.0, sw = 0.0;
    const long i0 = static_cast<long>(std::floor((x0 - radius - left) / dx)), i1 = static_cast<long>(std::ceil((x0 + radius - left) / dx));
    const long j0 = static_cast<long>(std::floor((y0 - radius - bottom) / dy)), j1 = static_cast<long>(std::ceil((y0 + radius - bottom) / dy));
    for (long j = std::max(0L, j0); j <= std::min(static_cast<long>(ny) - 1, j1); ++j)
        for (long i = std::max(0L, i0); i <= std::min(static_cast<long>(nx) - 1, i1); ++i) {
            const double x = left + (i + 0.5) * dx, y = bottom + (j + 0.5) * dy;
            if (std::hypot(x - x0, y - y0) > radius)
                continue;
            const double w = power(static_cast<std::size_t>(i), static_cast<std::size_t>(j));
            sx += w * x;
            sy += w * y;
            sw += w;
        }
    if (sw > 0.0) {
        c.x = sx / sw;
        c.y = sy / sw;
        c.power = sw;
    }
    return c;
}

double displayEncode(double v)
{
    v = std::clamp(v, 0.0, 1.0);
    return v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
}

json componentJson(const HybridComponent& c)
{
    json j = {{"id", c.id},       {"name", c.name},         {"kind", c.kind},         {"distance", c.distance},
              {"diameter", c.diameter}, {"material", c.material}};
    if (c.kind == "plate") {
        j.update({{"period", c.period},
                  {"orientation", c.orientation},
                  {"profile", c.profile},
                  {"phaseDepth", c.phaseDepth},
                  {"levels", c.levels},
                  {"designWavelength", c.designWavelength},
                  {"tilt", c.tilt}});
    } else {
        j.update({{"focalLength", c.focalLength}, {"thickness", c.thickness}});
    }
    return j;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// The assembly as JSON
// ---------------------------------------------------------------------------------------------

json HybridAssembly::toJson() const
{
    json list = json::array();
    for (const HybridComponent& c : components)
        list.push_back(componentJson(c));
    return {{"name", name},
            {"light",
             {{"kind", light.kind},
              {"wavelength", light.wavelength},
              {"power", light.power},
              {"waist", light.waist},
              {"diameter", light.diameter},
              {"angle", light.angle}}},
            {"components", list},
            {"screen", {{"distance", screen.distance}, {"size", screen.size}, {"cells", screen.cells}}},
            {"model", model}};
}

Result<HybridAssembly> HybridAssembly::fromJson(const json& j)
{
    using R = Result<HybridAssembly>;
    if (!j.is_object())
        return R::failure("a hybrid assembly is a JSON object");
    HybridAssembly a;
    a.components.clear();
    try {
        a.name = j.value("name", a.name);
        a.model = j.value("model", a.model);
        if (j.contains("light")) {
            const json& l = j.at("light");
            a.light.kind = l.value("kind", a.light.kind);
            a.light.wavelength = l.value("wavelength", a.light.wavelength);
            a.light.power = l.value("power", a.light.power);
            a.light.waist = l.value("waist", a.light.waist);
            a.light.diameter = l.value("diameter", a.light.diameter);
            a.light.angle = l.value("angle", a.light.angle);
        }
        for (const json& c : j.value("components", json::array())) {
            HybridComponent h;
            h.kind = c.value("kind", h.kind);
            h.id = c.value("id", h.kind + std::to_string(a.components.size() + 1));
            h.name = c.value("name", h.kind == "plate" ? std::string("Diffractive plate") : std::string("Lens"));
            h.distance = c.value("distance", h.distance);
            h.diameter = c.value("diameter", h.diameter);
            h.material = c.value("material", h.kind == "lens" ? std::string("n-bk7") : h.material);
            h.period = c.value("period", h.period);
            h.orientation = c.value("orientation", h.orientation);
            h.profile = c.value("profile", h.profile);
            h.phaseDepth = c.value("phaseDepth", h.phaseDepth);
            h.levels = c.value("levels", h.levels);
            h.designWavelength = c.value("designWavelength", h.designWavelength);
            h.tilt = c.value("tilt", h.tilt);
            h.focalLength = c.value("focalLength", h.focalLength);
            h.thickness = c.value("thickness", h.thickness);
            a.components.push_back(h);
        }
        if (j.contains("screen")) {
            const json& s = j.at("screen");
            a.screen.distance = s.value("distance", a.screen.distance);
            a.screen.size = s.value("size", a.screen.size);
            a.screen.cells = s.value("cells", a.screen.cells);
        }
    } catch (const json::exception& e) {
        return R::failure(std::string("the hybrid assembly: ") + e.what());
    }
    return a;
}

HybridAssembly defaultHybridAssembly()
{
    HybridAssembly a;
    HybridComponent plate;
    plate.id = "plate";
    plate.name = "Binary grating";
    plate.distance = 0.05;
    plate.diameter = 10e-3;
    a.components.push_back(plate);
    HybridComponent lens;
    lens.id = "lens";
    lens.name = "Lens, f = 100 mm";
    lens.kind = "lens";
    lens.distance = 0.06;
    lens.diameter = 6e-3;
    lens.material = "n-bk7";
    lens.focalLength = 0.1;
    a.components.push_back(lens);
    a.screen.distance = 0.16;
    return a;
}

Status validateHybrid(const HybridAssembly& a)
{
    const HybridLight& l = a.light;
    if (l.kind != "laser" && l.kind != "sunlight" && l.kind != "white-led" && l.kind != "halogen-lamp")
        return Status::failure("the light is a laser, sunlight, a white LED or a halogen lamp");
    if (!(l.wavelength >= 380e-9 && l.wavelength <= 2e-6))
        return Status::failure("the laser's wavelength is between 380 nm and 2 µm");
    if (!(l.power > 0.0))
        return Status::failure("the light's power is positive");
    if (!(l.waist >= 20e-6 && l.waist <= 5e-3))
        return Status::failure("the laser's waist is between 20 µm and 5 mm");
    if (!(l.diameter >= 0.1e-3 && l.diameter <= 50e-3))
        return Status::failure("the beam's diameter is between 0.1 and 50 mm");
    if (!(std::abs(l.angle) <= 0.35))
        return Status::failure("the light's angle is within ±20°");
    if (a.model != "auto" && a.model != "rays" && a.model != "wave")
        return Status::failure("the model is auto, rays or wave");
    const std::vector<HybridComponent> c = ordered(a);
    int plates = 0;
    double previous = 0.0;
    for (const HybridComponent& h : c) {
        if (h.kind != "plate" && h.kind != "lens")
            return Status::failure("a component is a plate or a lens, not '" + h.kind + "'");
        if (!(h.distance > 0.0 && h.distance < a.screen.distance))
            return Status::failure("'" + h.name + "' lies between the light and the screen");
        if (h.distance - previous < 1e-3 && previous > 0.0)
            return Status::failure("'" + h.name + "' is less than 1 mm from the component before it");
        previous = h.distance;
        if (!(h.diameter >= 0.5e-3 && h.diameter <= 100e-3))
            return Status::failure("'" + h.name + "': its diameter is between 0.5 and 100 mm");
        if (!optics::findReferenceOpticalMaterial(h.material))
            return Status::failure("'" + h.name + "': unknown material '" + h.material + "'");
        if (h.kind == "plate") {
            ++plates;
            if (!(h.period >= 1e-6 && h.period <= 1e-3))
                return Status::failure("the plate's period is between 1 µm and 1 mm");
            if (h.profile != "binary" && h.profile != "sinusoidal" && h.profile != "blazed" && h.profile != "multilevel")
                return Status::failure("the plate's profile is binary, sinusoidal, blazed or multilevel");
            if (!(h.phaseDepth > 0.0 && h.phaseDepth <= 4.0 * kPi))
                return Status::failure("the plate's phase depth is between 0 and 4π");
            if (h.profile == "multilevel" && !(h.levels >= 2 && h.levels <= 16))
                return Status::failure("a multilevel plate has 2 to 16 levels");
            if (!(h.designWavelength >= 380e-9 && h.designWavelength <= 2e-6))
                return Status::failure("the plate's design wavelength is between 380 nm and 2 µm");
            if (!(std::abs(h.tilt) <= 0.35))
                return Status::failure("the plate's tilt is within ±20°");
        } else {
            if (!(h.focalLength >= 5e-3 && h.focalLength <= 2.0))
                return Status::failure("'" + h.name + "': its focal length is between 5 mm and 2 m (converging lenses)");
            if (!(h.thickness >= 0.5e-3 && h.thickness <= 0.5 * h.focalLength))
                return Status::failure("'" + h.name + "': its centre thickness is between 0.5 mm and half its focal length");
            const double n = indexOf(h.material, 550e-9);
            const double R = lensRadius(h.focalLength, n, h.thickness);
            if (!(R > 0.5 * h.diameter) || h.thickness - 2.0 * (R - std::sqrt(R * R - 0.25 * h.diameter * h.diameter)) <= 0.0)
                return Status::failure("'" + h.name + "': a biconvex lens of this focal length, diameter and thickness has no edge; make it "
                                       "thicker, smaller or weaker");
        }
    }
    if (plates != 1)
        return Status::failure("the assembly holds one diffractive plate (two plates would need the tracer to start from the first "
                               "plate's rays, which the engine does not offer yet)");
    if (!(a.screen.size >= 1e-3 && a.screen.size <= 0.5) || !(a.screen.cells >= 32 && a.screen.cells <= 1024))
        return Status::failure("the screen is 1 mm to 0.5 m wide, with 32 to 1024 cells a side");
    return Status::success();
}

Result<std::string> hybridRoute(const HybridAssembly& a)
{
    using R = Result<std::string>;
    if (Status v = validateHybrid(a); !v)
        return R::failure(v.message());
    const std::vector<HybridComponent> c = ordered(a);
    const std::size_t plate = plateIndex(c);
    const std::string route = a.model == "auto" ? (broadband(a.light) ? "rays" : "wave") : a.model;
    if (route == "wave") {
        if (broadband(a.light))
            return R::failure("the coherent coupling takes a laser: light from " + a.light.kind +
                              " carries no phase to keep; it goes through the ray coupling (model rays)");
        if (a.light.angle != 0.0 || c[plate].tilt != 0.0)
            return R::failure("the coherent coupling takes the beam along the axis and the plate across it: tilts go through the ray "
                              "coupling (model rays)");
    } else {
        if (plate > 0)
            return R::failure("the ray coupling takes collimated light at the plate: a lens before it makes the light converge, and the "
                              "engine's tracer cannot yet start from given rays; move the lens behind the plate, or use the wave route "
                              "with a laser");
    }
    return route;
}

Result<DiffractiveDesign> hybridPlateDesign(const HybridAssembly& a)
{
    using R = Result<DiffractiveDesign>;
    if (Status v = validateHybrid(a); !v)
        return R::failure(v.message());
    const std::vector<HybridComponent> c = ordered(a);
    const HybridComponent& p = c[plateIndex(c)];
    DiffractiveDesign g;
    g.goal = "custom";
    g.customStructure = true;
    g.wavelength = p.designWavelength;
    g.mode = "transmission";
    g.material = p.material;
    g.aperture = std::min(p.diameter, 2e-3);
    g.levels = p.profile == "multilevel" ? p.levels : 0;
    optics::DiffractiveStructure& s = g.structure;
    s.primitive = "linear-grating";
    s.profile = p.profile;
    s.period = p.period;
    s.orientation = p.orientation;
    s.phaseDepth = p.phaseDepth;
    s.levels = std::max(2, p.levels);
    s.designWavelength = p.designWavelength;
    if (Status v = validateDiffractiveDesign(g); !v)
        return R::failure("the plate as a structure: " + v.message());
    return g;
}

Result<json> hybridPlateRequirements(const HybridAssembly& a)
{
    using R = Result<json>;
    auto g = hybridPlateDesign(a);
    if (!g)
        return R::failure(g.message());
    auto relief = diffractiveRelief(g.value(), true);
    if (!relief)
        return R::failure(relief.message());
    const resonant::fabrication::ReliefInspection in = resonant::fabrication::inspectRelief(relief.value());
    const double feature = std::min(in.smallestFeature > 0.0 ? in.smallestFeature : in.smallestGap,
                                    in.smallestGap > 0.0 ? in.smallestGap : in.smallestFeature);
    json j = {{"depth", in.depth},
              {"smallestFeature", feature},
              {"aspectRatio", feature > 0.0 ? in.depth / feature : 0.0},
              {"levels", in.levelCount},
              {"maxSlope", in.maxSlope},
              {"material", g.value().material},
              {"summary", in.summary}};
    j["statement"] = format("A relief %.3g µm deep in ", in.depth * 1e6) + g.value().material +
                     format(", its smallest feature %.3g µm (aspect ratio %.2g), ", feature * 1e6, feature > 0.0 ? in.depth / feature : 0.0) +
                     (in.levelCount ? std::to_string(in.levelCount) + " levels" : std::string("continuous")) +
                     ": the designer's relief of the plate's grating (Fabricate it from the Diffractive Surface designer for the processes).";
    return j;
}

json HybridSimulation::toJson(bool withValues) const
{
    json v = json::array();
    for (const DemoView& d : views)
        v.push_back(d.toJson(withValues));
    json s = json::array();
    for (const HybridSpot& p : spots)
        s.push_back({{"order", p.order}, {"wavelength", p.wavelength}, {"predicted", p.predicted}, {"measured", number(p.measured)},
                     {"power", p.power}});
    return {{"route", route},       {"preview", preview},   {"views", v},           {"spots", s},
            {"values", values},     {"statements", statements}, {"limitations", limitations}, {"components", components},
            {"summary", summary},   {"seconds", seconds}};
}

// ---------------------------------------------------------------------------------------------
// The simulation
// ---------------------------------------------------------------------------------------------

namespace {

// Coupling 1: the orders as the engine's sources, traced through the real lenses to the screen.
Result<HybridSimulation> rayRoute(const HybridAssembly& a, const std::vector<HybridComponent>& c, std::size_t plate, bool preview,
                                  HybridSimulation r)
{
    using R = Result<HybridSimulation>;
    const HybridComponent& p = c[plate];
    auto spectrum = spectrumOf(a.light);
    if (!spectrum)
        return R::failure(spectrum.message());
    const double mean = spectrum.value().meanWavelength();
    optics::OpticalSource source;
    source.id = "light";
    source.kind = a.light.kind == "sunlight" ? optics::SourceKind::Sun : optics::SourceKind::Directional;
    source.power = a.light.power;
    source.spectrum = spectrum.value();
    source.position = Vec3(0, 0, 0);
    source.direction = Vec3(std::sin(a.light.angle), 0.0, std::cos(a.light.angle));
    source.apertureShape = "disc";
    if (a.light.kind == "laser") {
        source.profile = "gaussian";
        source.beamRadius = a.light.waist;
        source.apertureWidth = source.apertureHeight = 4.0 * a.light.waist;
    } else {
        source.apertureWidth = source.apertureHeight = a.light.diameter;
    }
    optics::DiffractiveFace face;
    face.position = Vec3(0, 0, p.distance);
    face.normal = Vec3(std::sin(p.tilt), 0.0, std::cos(p.tilt));
    face.axis = Vec3(std::cos(p.orientation) * std::cos(p.tilt), std::sin(p.orientation), -std::cos(p.orientation) * std::sin(p.tilt));
    face.grating.period = p.period;
    face.grating.profile = profileOf(p.profile);
    face.grating.levels = std::max(2, p.levels);
    face.grating.depth = optics::depthForPhase(p.phaseDepth, p.designWavelength, optics::GratingMode::Transmission,
                                               indexOf(p.material, p.designWavelength), 1.0);
    face.grating.mode = optics::GratingMode::Transmission;
    face.material = p.material;
    face.maxOrder = 5;
    auto coupling = optics::diffractCollimatedSource(source, face, broadband(a.light) ? (preview ? 12 : 24) : 1);
    if (!coupling)
        return R::failure(coupling.message());
    // The rest of the assembly: the real lenses and the screen.
    optics::OpticalScene scene;
    scene.ambient = "air";
    for (std::size_t k = plate + 1; k < c.size(); ++k) {
        const HybridComponent& l = c[k];
        const double radius = lensRadius(l.focalLength, indexOf(l.material, mean), l.thickness);
        scene.elements.push_back({{"type", "lens"},
                                  {"id", l.id},
                                  {"medium", l.material},
                                  {"center", {0.0, 0.0, l.distance}},
                                  {"axis", {0.0, 0.0, -1.0}},
                                  {"up", {0.0, 1.0, 0.0}},
                                  {"diameter", l.diameter},
                                  {"thickness", l.thickness},
                                  {"frontRadius", radius},
                                  {"backRadius", radius}});
        r.statements.push_back("The lens '" + l.name +
                               format("' as the engine's real biconvex singlet: faces of radius %.4g mm, %.3g mm thick, f = %.4g mm at the "
                                      "light's mean wavelength (thick-lens maker's equation).",
                                      radius * 1e3, l.thickness * 1e3, l.focalLength * 1e3));
    }
    optics::OpticalTarget screen;
    screen.id = "screen";
    // The screen faces the light; its local x is the assembly's +x and its local y the assembly's −y.
    screen.surface = optics::OpticalSurface::plane(Vec3(0, 0, a.screen.distance), Vec3(0, 0, -1), Vec3(0, -1, 0), a.screen.size,
                                                   a.screen.size);
    screen.nx = screen.ny = preview ? std::min(a.screen.cells, 128) : a.screen.cells;
    if (broadband(a.light))
        for (int b = 0; b < 20; ++b)
            screen.bands.push_back({380e-9 + 20e-9 * b, 400e-9 + 20e-9 * b});
    scene.targets = {screen};
    scene.settings.rays = preview ? 100000 : 400000;
    auto traced = optics::traceBeyondFace(scene, coupling.value());
    if (!traced)
        return R::failure(traced.message());
    const optics::IrradianceMap* map = traced.value().map("screen");
    if (!map)
        return R::failure("the tracer returned no screen");
    const std::size_t nx = static_cast<std::size_t>(map->nx), ny = static_cast<std::size_t>(map->ny);
    const double cell = a.screen.size / static_cast<double>(nx);
    const double left = -0.5 * a.screen.size, bottom = -0.5 * a.screen.size;
    // The map's row j is at local y; the assembly's y is −local y: the view's row j is the map's row ny−1−j.
    auto powerAt = [&](std::size_t i, std::size_t j) { return map->power[map->index(static_cast<int>(i), static_cast<int>(ny - 1 - j))]; };
    DemoView view;
    view.id = "screen";
    view.title = format("The screen %.0f mm from the light (traced rays)", a.screen.distance * 1e3);
    view.kind = "map";
    view.method = "coupling 1 (each order a source) and the engine's ray tracer through the real lenses";
    view.quantity = "irradiance";
    view.unit = "relative";
    view.normalization = "relative to the brightest cell";
    view.nx = nx;
    view.ny = ny;
    view.x0 = (left + 0.5 * cell) * 1e3;
    view.y0 = (bottom + 0.5 * cell) * 1e3;
    view.dx = view.dy = cell * 1e3;
    view.xLabel = "x [mm]";
    view.yLabel = "y [mm]";
    double peak = 0.0;
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i) {
            view.values.push_back(powerAt(i, j));
            peak = std::max(peak, powerAt(i, j));
        }
    for (double& v : view.values)
        v /= std::max(peak, 1e-300);
    finishView(view);
    view.logDecades = 3;  // the weak orders beside the strong ones
    view.normalization = "relative to the brightest cell, on a logarithmic scale over three decades";
    r.views.push_back(view);
    // Across the screen: each column's power summed over the screen's height.
    DemoView profile;
    profile.id = "profile";
    profile.title = "Across the screen (summed over its height)";
    profile.kind = "plot";
    profile.method = view.method;
    profile.quantity = "power";
    profile.unit = "relative";
    profile.normalization = "relative to the brightest column";
    profile.xLabel = "x [mm]";
    profile.yLabel = "relative power";
    profile.x0 = view.x0;
    profile.dx = view.dx;
    profile.nx = nx;
    profile.ny = 1;
    profile.values.assign(nx, 0.0);
    for (std::size_t j = 0; j < ny; ++j)
        for (std::size_t i = 0; i < nx; ++i)
            profile.values[i] += powerAt(i, j);
    const double strongest = *std::max_element(profile.values.begin(), profile.values.end());
    for (double& v : profile.values)
        v /= std::max(strongest, 1e-300);
    finishView(profile);
    r.views.push_back(profile);
    if (broadband(a.light)) {
        // The colour of each column: its bands' powers through the CIE 1931 functions.
        std::vector<optics::Raster> rasters;
        std::vector<double> wavelengths;
        for (std::size_t b = 0; b < map->bands.size() && b < map->bandPower.size(); ++b) {
            optics::Raster column(static_cast<int>(nx), 1, 0.0);
            for (std::size_t j = 0; j < ny; ++j)
                for (std::size_t i = 0; i < nx; ++i)
                    column.at(static_cast<int>(i), 0) += map->bandPower[b][map->index(static_cast<int>(i), static_cast<int>(j))];
            rasters.push_back(column);
            wavelengths.push_back(0.5 * (map->bands[b].first + map->bands[b].second));
        }
        const optics::ColorImage picture = optics::colourPicture(rasters, wavelengths, optics::spectrumXyz(spectrum.value()));
        DemoView colour;
        colour.id = "screen-colour";
        colour.title = "The colours across the screen (each 20 nm band through the CIE 1931 functions)";
        colour.kind = "colour";
        colour.method = view.method;
        colour.quantity = "colour";
        colour.unit = "sRGB";
        colour.normalization = "white-balanced to the light; the brightest column's largest component at 1";
        colour.nx = nx;
        colour.ny = 1;
        colour.x0 = view.x0;
        colour.dx = view.dx;
        colour.xLabel = "x [mm]";
        for (std::size_t i = 0; i < nx; ++i) {
            const int ci = static_cast<int>(i);
            colour.rgb.push_back({displayEncode(picture.channel(ci, 0, 0)), displayEncode(picture.channel(ci, 0, 1)),
                                  displayEncode(picture.channel(ci, 0, 2))});
            colour.values.push_back(picture.luminance(ci, 0));
        }
        finishView(colour);
        r.views.push_back(colour);
    }
    // The orders' powers at the plate.
    DemoView bars;
    bars.id = "orders";
    bars.title = "The light in each order behind the plate";
    bars.kind = "bars";
    bars.method = "the scalar efficiencies of the grating at each of the light's wavelengths (the coupling's sources)";
    bars.quantity = "power";
    bars.unit = "share of the incident light";
    std::map<int, double> byOrder;
    for (const optics::DiffractedBeam& b : coupling.value().beams)
        byOrder[b.order] += b.power;
    const double incident = std::max(coupling.value().ledger.incident, 1e-300);
    for (const auto& [m, w] : byOrder) {
        bars.labels.push_back(format("%+.0f", m));
        bars.values.push_back(w / incident);
    }
    finishView(bars);
    r.views.push_back(bars);
    // The spots: the orders −2..2 at 450, 550 and 650 nm (broadband: in their bands) or at the laser's line.
    const std::vector<double> lines = broadband(a.light) ? std::vector<double>{450e-9, 550e-9, 650e-9} : std::vector<double>{a.light.wavelength};
    const Vec3 incidentDirection = source.direction;
    const Vec3 at(p.distance * std::tan(a.light.angle), 0.0, p.distance);
    for (double lambda : lines)
        for (int m = -2; m <= 2; ++m) {
            Vec3 d;
            if (!orderDirection(p, incidentDirection, lambda, m, d))
                continue;
            const auto [px, py] = paraxialSpot(c, plate, a.screen.distance, at, d);
            if (std::abs(px) > 0.5 * a.screen.size || std::abs(py) > 0.5 * a.screen.size)
                continue;
            HybridSpot s;
            s.order = m;
            s.wavelength = lambda;
            s.predicted = px;
            const double radius = std::max(3.0 * cell, 0.02 * a.screen.size);
            Centroid found;
            if (broadband(a.light)) {
                const std::size_t band = static_cast<std::size_t>((lambda - 380e-9) / 20e-9);
                found = centroidNear(nx, ny, left, bottom, cell, cell,
                                     [&](std::size_t i, std::size_t j) {
                                         return map->bandPower[band][map->index(static_cast<int>(i), static_cast<int>(ny - 1 - j))];
                                     },
                                     px, py, radius);
            } else {
                found = centroidNear(nx, ny, left, bottom, cell, cell, powerAt, px, py, radius);
            }
            s.measured = found.x;
            s.power = found.power;
            r.spots.push_back(s);
        }
    const optics::HybridLedger& led = coupling.value().ledger;
    r.values = {{"incident", led.incident},
                {"diffracted", led.diffracted},
                {"evanescent", led.evanescent},
                {"onScreen", map->total()},
                {"sources", coupling.value().sources.size()},
                {"rays", traced.value().rays},
                {"screenCell", cell}};
    for (const std::string& s : coupling.value().statements)
        r.statements.push_back(s);
    r.statements.push_back(format("The screen: %.0f rays traced by the engine's tracer through the real lenses; %.3g %% of the incident "
                                  "light reaches it.",
                                  static_cast<double>(traced.value().rays), 100.0 * map->total() / incident));
    r.limitations.push_back("The ray coupling keeps power and direction, not phase: orders that overlap on the screen add their "
                            "powers and do not interfere, and a lens's focus is the ray picture's (no diffraction-limited spot).");
    return r;
}

// Coupling 2: the laser's field through the plate and ideal thin lenses to the screen.
Result<HybridSimulation> waveRoute(const HybridAssembly& a, const std::vector<HybridComponent>& c, std::size_t plate, bool preview,
                                   resonant::compute::ThreadPool* pool, HybridSimulation r)
{
    using R = Result<HybridSimulation>;
    const HybridComponent& p = c[plate];
    optics::CoherentBeamInput in;
    in.power = a.light.power;
    in.wavelength = a.light.wavelength;
    in.waist = a.light.waist;
    double z = 0.0;
    for (std::size_t k = 0; k < plate; ++k) {
        in.before.push_back({"space", c[k].distance - z, 0.0, 0.0});
        in.before.push_back({"lens", 0.0, c[k].focalLength, c[k].diameter});
        z = c[k].distance;
    }
    in.before.push_back({"space", p.distance - z, 0.0, 0.0});
    z = p.distance;
    for (std::size_t k = plate + 1; k < c.size(); ++k) {
        in.after.push_back({"space", c[k].distance - z, 0.0, 0.0});
        in.after.push_back({"lens", 0.0, c[k].focalLength, c[k].diameter});
        z = c[k].distance;
    }
    if (in.after.empty()) {
        in.observation = a.screen.distance - z;
    } else {
        in.after.push_back({"space", a.screen.distance - z, 0.0, 0.0});
        in.observation = 0.0;
    }
    in.element.primitive = "linear-grating";
    in.element.profile = p.profile;
    in.element.period = p.period;
    in.element.orientation = p.orientation;
    in.element.phaseDepth = p.phaseDepth;
    in.element.levels = std::max(2, p.levels);
    in.element.designWavelength = p.designWavelength;
    in.material = p.material;
    // The grid: the screen's window (and four beam radii at the plate), four samples a period
    // (eight for a blazed or sinusoidal profile), at most 2048 a side (1024 for the preview).
    const std::complex<double> q = optics::gaussianQ(a.light.waist, a.light.wavelength, in.before);
    const double w0 = std::sqrt(a.light.wavelength * std::max(q.imag(), 1e-30) / kPi);
    const double wAt = w0 * std::sqrt(1.0 + std::pow(q.real() / std::max(q.imag(), 1e-30), 2.0));
    double window = std::max(a.screen.size, 4.0 * wAt);
    const double perPeriod = p.profile == "binary" || p.profile == "multilevel" ? 4.0 : 8.0;
    double pitch = p.period / perPeriod;
    const std::size_t limit = preview ? 1024 : 2048;
    std::size_t n = static_cast<std::size_t>(std::ceil(window / pitch / 2.0)) * 2;
    if (n < 256) {
        n = 256;
        pitch = window / static_cast<double>(n);
    }
    if (n > limit) {
        n = limit;
        window = static_cast<double>(n) * pitch;
        r.statements.push_back(format("The wave route's window is %.3g mm (%.0f samples of %.3g µm): narrower than the screen; light "
                                      "beyond it is not computed.",
                                      window * 1e3, static_cast<double>(n), pitch * 1e6));
    }
    in.samples = n;
    in.pitch = pitch;
    auto coupled = optics::coherentBeamThroughElement(in, pool);
    if (!coupled)
        return R::failure(coupled.message());
    const optics::CoherentCoupling& cc = coupled.value();
    const optics::WaveField& f = cc.observed;
    // The screen: the observed field cropped to the screen's side.
    const std::size_t crop = std::min<std::size_t>(f.nx, static_cast<std::size_t>(std::ceil(a.screen.size / f.dx / 2.0)) * 2);
    DemoView screen = intensityView("screen", format("The screen %.0f mm from the light (the propagated field)", a.screen.distance * 1e3),
                                    f, "coupling 2: " + (cc.methods.empty() ? std::string() : cc.methods.back()), crop);
    screen.logDecades = 3;  // the weak orders beside the strong ones
    screen.normalization += ", on a logarithmic scale over three decades";
    r.views.push_back(screen);
    r.views.push_back(intensityView("incident", "The laser's beam at the plate", cc.incident, "the Gaussian beam by the ABCD law",
                                    std::min<std::size_t>(cc.incident.nx, static_cast<std::size_t>(std::ceil(4.0 * wAt / pitch / 2.0)) * 2)));
    r.views.push_back(phaseView("transmitted-phase", "The phase leaving the plate", cc.transmitted,
                                std::min<std::size_t>(cc.transmitted.nx, static_cast<std::size_t>(std::ceil(4.0 * p.period / pitch)) * 2)));
    // A cut along x through the screen's centre.
    DemoView cut;
    cut.id = "cut";
    cut.title = "Across the screen (y = 0)";
    cut.kind = "plot";
    cut.method = screen.method;
    cut.quantity = "irradiance";
    cut.unit = "relative";
    cut.normalization = "relative to the peak";
    cut.xLabel = "x [mm]";
    cut.yLabel = "relative irradiance";
    const std::size_t j0 = f.ny / 2;
    const std::size_t i0 = (f.nx - crop) / 2;
    double peak = 0.0;
    for (std::size_t i = i0; i < i0 + crop; ++i)
        peak = std::max(peak, std::norm(f.at(i, j0)));
    cut.x0 = f.x(i0) * 1e3;
    cut.dx = f.dx * 1e3;
    cut.nx = crop;
    cut.ny = 1;
    for (std::size_t i = i0; i < i0 + crop; ++i)
        cut.values.push_back(std::norm(f.at(i, j0)) / std::max(peak, 1e-300));
    finishView(cut);
    r.views.push_back(cut);
    // The spots: orders −2..2 at the laser's line.
    const double left = f.x(0) - 0.5 * f.dx, bottom = f.y(0) - 0.5 * f.dy;
    const double radius = std::max(3.0 * f.dx, 0.02 * a.screen.size);
    for (int m = -2; m <= 2; ++m) {
        Vec3 d;
        if (!orderDirection(p, Vec3::UnitZ(), a.light.wavelength, m, d))
            continue;
        const auto [px, py] = paraxialSpot(c, plate, a.screen.distance, Vec3(0, 0, p.distance), d);
        if (std::abs(px) > 0.5 * std::min(a.screen.size, window) || std::abs(py) > 0.5 * std::min(a.screen.size, window))
            continue;
        const Centroid found = centroidNear(f.nx, f.ny, left, bottom, f.dx, f.dy,
                                            [&](std::size_t i, std::size_t j) { return std::norm(f.at(i, j)) * f.dx * f.dy; }, px, py, radius);
        HybridSpot s;
        s.order = m;
        s.wavelength = a.light.wavelength;
        s.predicted = px;
        s.measured = found.x;
        s.power = found.power;
        r.spots.push_back(s);
    }
    r.values = {{"incident", cc.incidentPower},
                {"transmitted", cc.transmittedPower},
                {"onScreen", cc.observedPower},
                {"waistAtPlate", cc.waistAtElement},
                {"curvatureAtPlate", cc.curvatureAtElement},
                {"samples", n},
                {"pitch", pitch},
                {"methods", cc.methods},
                {"reliable", cc.propagation.diagnostics.reliable}};
    for (const std::string& s : cc.statements)
        r.statements.push_back(s);
    if (!cc.propagation.diagnostics.reliable)
        for (const optics::PropagationCheck& k : cc.propagation.diagnostics.checks)
            if (!k.passed)
                r.statements.push_back("Propagation check not met (" + k.id + "): " + k.detail);
    r.limitations.push_back("The wave route's lenses are ideal thin lenses (paraxial phase, no aberration); the ray route uses the real "
                            "thick lenses: their foci differ by the lenses' aberrations and principal planes.");
    return r;
}

}  // namespace

Result<HybridSimulation> simulateHybrid(const HybridAssembly& a, bool preview, resonant::compute::ThreadPool* pool)
{
    using R = Result<HybridSimulation>;
    const auto start = std::chrono::steady_clock::now();
    auto route = hybridRoute(a);
    if (!route)
        return R::failure(route.message());
    const std::vector<HybridComponent> c = ordered(a);
    const std::size_t plate = plateIndex(c);
    HybridSimulation r;
    r.route = route.value();
    r.preview = preview;
    // Each component: what it is, where, and its simulation model.
    for (std::size_t k = 0; k < c.size(); ++k) {
        json j = componentJson(c[k]);
        if (c[k].kind == "plate") {
            j["model"] = "a thin diffractive element: " + std::string(r.route == "rays" ? "coupling 1 (each order of the grating equation a "
                                                                                        "new collimated source, scalar efficiencies)"
                                                                                      : "coupling 2 (the field times its sampled transmission)");
            auto req = hybridPlateRequirements(a);
            j["fabrication"] = req ? req.value() : json{{"statement", req.message()}};
        } else {
            j["model"] = r.route == "rays" ? "the engine's real biconvex singlet (ray traced, Fresnel losses)"
                                           : (k < plate ? "an ideal thin lens on the Gaussian beam (ABCD law)"
                                                        : "an ideal thin lens on the field (paraxial phase and aperture)");
            j["fabrication"] = {{"statement", "a conventional lens: bought or made by grinding and polishing (outside LumaForge's "
                                              "relief processes)"}};
        }
        r.components.push_back(j);
    }
    Result<HybridSimulation> out = r.route == "rays" ? rayRoute(a, c, plate, preview, r) : waveRoute(a, c, plate, preview, pool, r);
    if (!out)
        return out;
    HybridSimulation s = out.take();
    // For a laser along the axis, the other route too: where the ray picture and the wave picture put the spots.
    if (s.route == "wave") {
        HybridAssembly rays = a;
        rays.model = "rays";
        if (hybridRoute(rays)) {
            HybridSimulation base;
            auto other = rayRoute(rays, c, plate, true, base);
            if (other) {
                json compare = json::array();
                double worst = 0.0;
                for (const HybridSpot& w : s.spots)
                    for (const HybridSpot& q : other.value().spots)
                        if (q.order == w.order && std::isfinite(q.measured) && std::isfinite(w.measured)) {
                            compare.push_back({{"order", w.order}, {"wave", w.measured}, {"rays", q.measured}});
                            worst = std::max(worst, std::abs(w.measured - q.measured));
                        }
                s.values["rayRoute"] = compare;
                s.values["routesDiffer"] = worst;
                s.statements.push_back(format("The ray route (real lenses, no phase) puts the same spots within %.3g µm of the wave "
                                              "route's (ideal lenses).",
                                              worst * 1e6));
            }
        }
    }
    double worst = 0.0;
    std::size_t found = 0;
    for (const HybridSpot& p : s.spots)
        if (std::isfinite(p.measured) && p.power > 0.0) {
            worst = std::max(worst, std::abs(p.measured - p.predicted));
            ++found;
        }
    s.values["spotsFound"] = found;
    s.values["spotError"] = worst;
    s.summary = format("%.0f order spots on the screen, each within %.3g µm of where the paraxial grating equation puts it", static_cast<double>(found),
                       worst * 1e6) +
                (s.route == "rays" ? std::string(" (coupling 1: rays, the engine's tracer).") : std::string(" (coupling 2: the laser's field)."));
    s.limitations.push_back("One diffractive plate (a linear grating) per assembly, in transmission; converging lenses only.");
    s.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return s;
}

}  // namespace lumaforge
