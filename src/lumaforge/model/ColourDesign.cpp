#include "ColourDesign.h"

#include "electromagnetics/ObliqueLayers.h"
#include "optics/GratingOptics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/SpectralColour.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
using resonant::Status;
namespace optics = resonant::optics;
namespace em = resonant::em;

namespace {

constexpr double kPi = 3.141592653589793238462643383280;
constexpr double kDegree = kPi / 180.0;
constexpr double kLight = 299792458.0;

std::string format(const char* pattern, double a = 0.0, double b = 0.0, double c = 0.0, double d = 0.0)
{
    char text[600];
    std::snprintf(text, sizeof text, pattern, a, b, c, d);
    return text;
}

Result<optics::GratingProfile> profileOf(const std::string& id)
{
    if (id == "sinusoidal")
        return optics::GratingProfile::SinusoidalPhase;
    if (id == "binary")
        return optics::GratingProfile::BinaryPhase;
    if (id == "blazed")
        return optics::GratingProfile::Blazed;
    return Result<optics::GratingProfile>::failure("the grating's profile is sinusoidal, binary or blazed");
}

// The geometry in the surface's frame: signed angles along x (the light on −x at −lightAngle),
// the surface turned by `tilt` towards +x.
optics::ColourGeometry geometryOf(const DiffractiveDesign& d, double lightAngle, double viewAngle, double tilt)
{
    optics::ColourGeometry g;
    const double light = -lightAngle - tilt, view = viewAngle - tilt;
    g.lightPolar = std::abs(light);
    g.lightAzimuth = light < 0.0 ? kPi : 0.0;
    g.viewPolar = std::abs(view);
    g.viewAzimuth = view < 0.0 ? kPi : 0.0;
    g.sourceRadius = d.colour.sourceSize;
    return g;
}

optics::ColourGrating gratingOf(const DiffractiveDesign& d)
{
    optics::ColourGrating g;
    g.period = d.colour.period;
    g.orientation = d.colour.orientation;
    auto profile = profileOf(d.colour.profile);
    g.profile = profile ? profile.value() : optics::GratingProfile::SinusoidalPhase;
    g.depth = d.colour.depth;
    g.mode = d.mode == "reflection" ? optics::GratingMode::Reflection : optics::GratingMode::Transmission;
    g.material = d.mode == "reflection" ? d.colour.coating : d.material;
    g.environmentIndex = d.environmentIndex;
    return g;
}

double peakOf(const std::vector<double>& v)
{
    double p = 0.0;
    for (double x : v)
        p = std::max(p, x);
    return p;
}

// A free-standing film (between air half-spaces): its unpolarized reflectance (or transmittance) at
// the viewing angle, per wavelength, from the layered-media solution.
Result<optics::ColourResponse> filmAt(const DiffractiveDesign& d, double viewAngle, double tilt, const optics::Spectrum& spectrum)
{
    using R = Result<optics::ColourResponse>;
    const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(d.colour.coating);
    if (!m)
        return R::failure("unknown film material '" + d.colour.coating + "'");
    const double angle = std::abs(viewAngle - tilt);
    if (!(angle < 89.0 * kDegree))
        return R::failure("the viewer must be above the film (below 89°)");
    optics::ColourGeometry g;
    g.lightPolar = angle;  // the extended source's light that the film sends to the viewer
    optics::ColourResponse out = optics::pigmentColour([](double) { return 1.0; }, g, spectrum);
    const bool reflect = d.mode == "reflection";
    for (std::size_t k = 0; k < out.wavelengths.size(); ++k) {
        const double lambda = out.wavelengths[k];
        const std::complex<double> n = m->model.index(lambda);
        em::IsotropicLayer layer;
        layer.thickness = d.colour.depth;
        // e^{+jωt}: losses have a negative imaginary permittivity.
        layer.permittivity = std::pow(std::complex<double>(n.real(), -std::abs(n.imag())), 2.0);
        const double f = kLight / lambda;
        const em::ObliqueResponse te = em::obliqueStack({layer}, f, angle, em::Polarization::TE);
        const em::ObliqueResponse tm = em::obliqueStack({layer}, f, angle, em::Polarization::TM);
        out.response[k] = 0.5 * (reflect ? te.reflectance + tm.reflectance : te.transmittance + tm.transmittance);
    }
    optics::Xyz xyz{0.0, 0.0, 0.0};
    double y = 0.0, a = 0.0, b = 0.0;
    for (std::size_t k = 0; k < out.wavelengths.size(); ++k) {
        const optics::Xyz c = optics::colourMatching(out.wavelengths[k]);
        for (int i = 0; i < 3; ++i)
            xyz[i] += out.illuminant[k] * out.response[k] * c[i];
        y += out.illuminant[k] * c[1];
        a += out.wavelengths[k] * out.illuminant[k] * out.response[k];
        b += out.illuminant[k] * out.response[k];
    }
    if (y > 0.0)
        for (double& v : xyz)
            v /= y;
    out.xyz = xyz;
    out.luminance = xyz[1];
    out.rgb = optics::balancedRgb(xyz, optics::illuminantWhite(spectrum));
    out.dominantWavelength = b > 0.0 ? a / b : 0.0;
    out.whiteLuminance = 0.0;  // an extended source: the film's spectrum, not an image of a small lamp
    out.predictedWavelength = 0.0;
    out.orders.clear();
    out.statement = "A free-standing film of " + m->name + format(" %.0f nm thick between air half-spaces: its ", d.colour.depth * 1e9) +
                    (reflect ? "reflectance" : "transmittance") +
                    format(" at %.1f° from the layered-media solution (TE and TM averaged: unpolarized light), the film's index from "
                           "the engine's catalogue; the source extended (a sky or a diffuser filling the mirror direction), so the "
                           "viewer sees the film's own spectrum at every angle. Y = 1 is the source itself.",
                           angle / kDegree);
    return out;
}

DemoView plotOf(const std::string& id, const std::string& title, const std::string& method, const std::string& quantity,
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

// One exposure for a set of colours: the brightest at 1.
std::vector<std::array<double, 3>> exposed(const std::vector<optics::Rgb>& colours)
{
    double top = 0.0;
    for (const optics::Rgb& c : colours)
        for (double v : c)
            top = std::max(top, v);
    std::vector<std::array<double, 3>> out;
    for (const optics::Rgb& c : colours)
        out.push_back({top > 0.0 ? c[0] / top : 0.0, top > 0.0 ? c[1] / top : 0.0, top > 0.0 ? c[2] / top : 0.0});
    return out;
}

}  // namespace

bool isColourGoal(const std::string& goal) { return goal == "structural-colour"; }

const std::vector<ColourIlluminant>& colourIlluminants()
{
    static const std::vector<ColourIlluminant> list = {
        {"sunlight", "Sunlight", "idealized: a 5778 K blackbody between 380 and 780 nm (the sun's colour temperature; no atmosphere)"},
        {"white-led", "White LED", "idealized: a blue line at 450 nm (20 nm wide, 28 % of the power) and a phosphor band about 560 nm "
                                   "(110 nm wide)"},
        {"halogen-lamp", "Halogen lamp", "idealized: a 3000 K blackbody between 380 and 780 nm"},
        {"laser-532", "Green laser (532 nm)", "idealized: one line at 532 nm"},
    };
    return list;
}

Result<optics::Spectrum> illuminantSpectrum(const std::string& id)
{
    if (id == "sunlight")
        return optics::Spectrum::blackbody(5778.0, 380e-9, 780e-9);
    if (id == "white-led")
        return optics::Spectrum::whiteLed();
    if (id == "halogen-lamp")
        return optics::Spectrum::blackbody(3000.0, 380e-9, 780e-9);
    if (id == "laser-532")
        return optics::Spectrum::monochromatic(532e-9);
    return Result<optics::Spectrum>::failure("unknown light '" + id + "' (sunlight, white-led, halogen-lamp, laser-532)");
}

DiffractiveDesign defaultColourDesign()
{
    DiffractiveDesign d;
    d.goal = "structural-colour";
    d.mode = "reflection";
    d.material = "pmma";
    d.wavelength = 550e-9;
    d.aperture = 1e-3;
    d.levels = 0;
    d.colour = DiffractiveColour{};
    return d;
}

Status validateColour(const DiffractiveDesign& d)
{
    const DiffractiveColour& c = d.colour;
    if (!illuminantSpectrum(c.illuminant))
        return Status::failure("the light is sunlight, white-led, halogen-lamp or laser-532");
    if (!(c.lightAngle >= 0.0 && c.lightAngle < 80.0 * kDegree))
        return Status::failure("the light's angle must be from 0° to 80°");
    if (!(std::abs(c.viewAngle) < 80.0 * kDegree))
        return Status::failure("the viewing angle must be within ±80°");
    if (!(c.sourceSize >= 0.05 * kDegree && c.sourceSize <= 20.0 * kDegree))
        return Status::failure("the source's angular radius must be between 0.05° and 20°");
    if (std::abs(d.incidence) > 1e-12)
        return Status::failure("a colour's light comes from its own angle (the light's angle), not the angle of incidence");
    if (c.kind == "grating") {
        if (!(c.period >= 0.3e-6 && c.period <= 20e-6))
            return Status::failure("the grating's period must be between 0.3 and 20 µm");
        if (!profileOf(c.profile))
            return Status::failure(profileOf(c.profile).message());
        if (!(c.depth >= 0.0 && c.depth <= 3e-6))
            return Status::failure("the relief's depth must be between 0 and 3 µm");
        if (d.mode == "reflection") {
            const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(c.coating);
            if (!m || m->category != "metal")
                return Status::failure("a reflective grating's coating is one of the engine's metals (aluminium, gold, stainless-steel)");
        }
    } else if (c.kind == "thin-film") {
        if (!(c.depth >= 10e-9 && c.depth <= 5e-6))
            return Status::failure("the film's thickness must be between 10 nm and 5 µm");
        const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(c.coating);
        if (!m || m->category == "metal" || m->category == "gas")
            return Status::failure("the film is one of the engine's transparent materials (water, a glass, a polymer)");
    } else {
        return Status::failure("the colour comes from a grating or a thin film (grating, thin-film)");
    }
    return Status::success();
}

Result<optics::ColourResponse> colourAt(const DiffractiveDesign& d, double lightAngle, double viewAngle, double tilt)
{
    auto spectrum = illuminantSpectrum(d.colour.illuminant);
    if (!spectrum)
        return Result<optics::ColourResponse>::failure(spectrum.message());
    if (d.colour.kind == "thin-film")
        return filmAt(d, viewAngle, tilt, spectrum.value());
    return optics::structuralColour(gratingOf(d), geometryOf(d, lightAngle, viewAngle, tilt), spectrum.value());
}

Result<optics::ColourResponse> matchedPigmentAt(const DiffractiveDesign& d, double lightAngle, double viewAngle, double tilt)
{
    auto design = colourAt(d, d.colour.lightAngle, d.colour.viewAngle);
    if (!design)
        return design;
    auto spectrum = illuminantSpectrum(d.colour.illuminant);
    const optics::ColourResponse& r = design.value();
    const double peak = peakOf(r.response);
    std::vector<double> rho(r.response.size(), 0.0);
    for (std::size_t k = 0; k < rho.size(); ++k)
        rho[k] = peak > 0.0 ? 0.9 * r.response[k] / peak : 0.0;
    const std::vector<double> w = r.wavelengths;
    auto reflectance = [w, rho](double lambda) {
        if (w.empty())
            return 0.0;
        const double step = w.size() > 1 ? w[1] - w[0] : 1.0;
        const double u = std::clamp((lambda - w.front()) / step, 0.0, static_cast<double>(w.size() - 1));
        const std::size_t i = std::min<std::size_t>(static_cast<std::size_t>(u), w.size() - 2);
        const double t = u - static_cast<double>(i);
        return rho[i] * (1.0 - t) + rho[i + 1] * t;
    };
    optics::ColourGeometry g = geometryOf(d, lightAngle, viewAngle, tilt);
    return optics::pigmentColour(reflectance, g, spectrum.value());
}

Result<DemoView> colourSurfaceView(const DiffractiveDesign& d, const std::vector<ColourPatch>& patches, std::size_t cols,
                                   double lightAngle, double viewAngle, double tilt, const std::string& id, const std::string& title,
                                   std::vector<optics::ColourResponse>* responses)
{
    if (patches.empty() || cols == 0)
        return Result<DemoView>::failure("a surface needs at least one patch");
    const std::size_t rows = (patches.size() + cols - 1) / cols, cell = 12;
    std::vector<optics::Rgb> colours;
    for (const ColourPatch& p : patches) {
        DiffractiveDesign q = d;
        q.colour.period = p.period;
        q.colour.orientation = p.orientation;
        auto r = colourAt(q, lightAngle, viewAngle, tilt);
        if (!r)
            return Result<DemoView>::failure(r.message());
        colours.push_back(r.value().rgb);
        if (responses)
            responses->push_back(r.value());
    }
    const std::vector<std::array<double, 3>> shown = exposed(colours);
    DemoView v;
    v.id = id;
    v.title = title;
    v.kind = "colour";
    v.method = "each patch's colour integrated from its computed spectral response (CIE 1931, white-balanced to the light)";
    v.quantity = "colour";
    v.unit = "sRGB";
    v.normalization = "one exposure for the whole surface: the brightest patch at 1";
    v.nx = cols * cell;
    v.ny = rows * cell;
    v.dx = v.dy = 1.0;
    v.xLabel = "patch column";
    v.yLabel = "patch row";
    v.values.assign(v.nx * v.ny, 0.0);
    v.rgb.assign(v.nx * v.ny, {0.0, 0.0, 0.0});
    for (std::size_t p = 0; p < patches.size(); ++p) {
        const std::size_t r0 = (p / cols) * cell, c0 = (p % cols) * cell;
        for (std::size_t j = 1; j + 1 < cell; ++j)
            for (std::size_t i = 1; i + 1 < cell; ++i) {
                const std::size_t q = (r0 + j) * v.nx + c0 + i;
                v.rgb[q] = shown[p];
                v.values[q] = 0.2126 * shown[p][0] + 0.7152 * shown[p][1] + 0.0722 * shown[p][2];
            }
    }
    finishView(v);
    return v;
}

Result<DiffractiveDesign> colourGratingDesign(const DiffractiveDesign& d)
{
    using R = Result<DiffractiveDesign>;
    if (d.colour.kind != "grating")
        return R::failure("a thin film is made by coating or by a soap solution, not as a relief: LumaForge assesses reliefs only");
    DiffractiveDesign g;
    g.goal = "custom";
    g.customStructure = true;
    g.wavelength = 550e-9;
    g.mode = d.mode;
    g.material = d.mode == "transmission" ? d.material : "pmma";
    g.environmentIndex = d.environmentIndex;
    g.aperture = d.aperture;
    g.incidence = 0.0;
    g.levels = 0;
    optics::DiffractiveStructure& s = g.structure;
    s.primitive = "linear-grating";
    s.profile = d.colour.profile;
    s.period = d.colour.period;
    s.orientation = d.colour.orientation;
    s.designWavelength = 550e-9;
    const double n = d.mode == "transmission" ? diffractiveMaterialIndex(g, 550e-9) : 1.5;
    s.phaseDepth = optics::reliefPhase(d.colour.depth, 550e-9,
                                       d.mode == "reflection" ? optics::GratingMode::Reflection : optics::GratingMode::Transmission, n,
                                       d.environmentIndex, 0.0);
    if (Status v = validateDiffractiveDesign(g); !v)
        return R::failure("the grating as a structure: " + v.message());
    return g;
}

Result<DiffractiveSimulation> simulateStructuralColour(const DiffractiveDesign& d, bool preview, resonant::compute::ThreadPool* pool)
{
    using R = Result<DiffractiveSimulation>;
    const auto start = std::chrono::steady_clock::now();
    if (Status v = validateDiffractiveDesign(d); !v)
        return R::failure(v.message());
    auto spectrum = illuminantSpectrum(d.colour.illuminant);
    if (!spectrum)
        return R::failure(spectrum.message());
    const optics::Xyz white = optics::illuminantWhite(spectrum.value());
    const DiffractiveColour& c = d.colour;
    const bool grating = c.kind == "grating";
    auto here = colourAt(d, c.lightAngle, c.viewAngle);
    if (!here)
        return R::failure(here.message());
    const optics::ColourResponse& r = here.value();
    DiffractiveSimulation sim;
    sim.goal = d.goal;
    sim.layout = "colour";
    sim.preview = preview;
    sim.figure = r.luminance;
    sim.figureName = "the luminance seen, relative to the source seen directly (Y)";
    sim.figureReference = -1.0;
    // The angles: the viewer from −20° to +40° (the light where it is), and the light from 0° to 60°
    // (the viewer where they are); a pigment printed to match the colour beside each.
    const double step = (preview ? 4.0 : 2.0) * kDegree;
    std::vector<double> views, lights;
    for (double a = -20.0 * kDegree; a <= 40.0 * kDegree + 1e-9; a += step)
        views.push_back(a);
    for (double a = 0.0; a <= 60.0 * kDegree + 1e-9; a += step)
        lights.push_back(a);
    std::vector<optics::Rgb> structureByView, pigmentByView, structureByLight, pigmentByLight;
    std::vector<optics::Xyz> xyzStructure, xyzPigment;
    std::vector<double> dominant, predicted, luminance;
    for (double a : views) {
        auto s = colourAt(d, c.lightAngle, a);
        auto p = matchedPigmentAt(d, c.lightAngle, a);
        if (!s || !p)
            return R::failure(!s ? s.message() : p.message());
        structureByView.push_back(s.value().rgb);
        pigmentByView.push_back(p.value().rgb);
        xyzStructure.push_back(s.value().xyz);
        xyzPigment.push_back(p.value().xyz);
        dominant.push_back(s.value().dominantWavelength * 1e9);
        predicted.push_back(s.value().predictedWavelength * 1e9);
        luminance.push_back(s.value().luminance);
    }
    for (double a : lights) {
        auto s = colourAt(d, a, c.viewAngle);
        auto p = matchedPigmentAt(d, a, c.viewAngle);
        if (!s || !p)
            return R::failure(!s ? s.message() : p.message());
        structureByLight.push_back(s.value().rgb);
        pigmentByLight.push_back(p.value().rgb);
    }
    const double structureShift = optics::structuralColourAngleShift(xyzStructure, white);
    const double pigmentShift = optics::structuralColourAngleShift(xyzPigment, white);
    auto strip = [&](const std::string& id, const std::string& title, const std::vector<optics::Rgb>& top,
                     const std::vector<optics::Rgb>& bottom, const std::vector<double>& angles, const std::string& xLabel) {
        DemoView v;
        v.id = id;
        v.title = title;
        v.kind = "colour";
        v.method = "each swatch integrated from its computed spectral response (CIE 1931, white-balanced to the light)";
        v.quantity = "colour";
        v.unit = "sRGB";
        v.normalization = "upper row: the structure, lower row: the matched pigment; each row exposed for its own brightest swatch (the "
                          "structure's glint is far brighter than the pigment)";
        v.nx = angles.size();
        v.ny = 2;
        v.x0 = angles.front() / kDegree;
        v.dx = angles.size() > 1 ? (angles[1] - angles[0]) / kDegree : 1.0;
        v.y0 = 0.0;
        v.dy = 1.0;
        v.xLabel = xLabel;
        v.yLabel = "pigment (0) / structure (1)";
        const auto a = exposed(bottom), b = exposed(top);
        v.rgb = a;
        v.rgb.insert(v.rgb.end(), b.begin(), b.end());
        for (const auto& q : v.rgb)
            v.values.push_back(0.2126 * q[0] + 0.7152 * q[1] + 0.0722 * q[2]);
        finishView(v);
        return v;
    };
    sim.views.push_back(strip("colour-view", "The same surface seen from different angles (structure above, pigment below)",
                              structureByView, pigmentByView, views, "viewing angle [°]"));
    sim.views.push_back(strip("colour-light", "The same surface lit from different angles (structure above, pigment below)",
                              structureByLight, pigmentByLight, lights, "the light's angle [°]"));
    {
        std::vector<double> response(r.response.begin(), r.response.end());
        DemoView v = plotOf("response", format("Its spectral response at the design angles (light %.0f°, viewer %.0f°)", c.lightAngle / kDegree,
                                               c.viewAngle / kDegree),
                            grating ? "the engine's colour model: orders × scalar efficiencies × coating × source and viewer discs"
                                    : "layered-media reflectance of the film",
                            "share of the source's radiance seen", "relative", r.wavelengths.front() * 1e9,
                            (r.wavelengths[1] - r.wavelengths[0]) * 1e9, response, "wavelength [nm]", "R(λ)");
        sim.views.push_back(v);
    }
    sim.views.push_back(plotOf("illuminant", "The light's spectrum: " + c.illuminant, "the source model (see the model statements)",
                               "relative spectral power", "relative", r.wavelengths.front() * 1e9,
                               (r.wavelengths[1] - r.wavelengths[0]) * 1e9, r.illuminant, "wavelength [nm]", "S(λ), summing to 1"));
    {
        DemoView v = plotOf("hue", "Where the colour lies in the spectrum, against the viewing angle", "centroid of S(λ)R(λ)",
                            "dominant wavelength", "nm", views.front() / kDegree, (views[1] - views[0]) / kDegree, dominant,
                            "viewing angle [°]", "wavelength [nm] (0: nothing seen)");
        if (grating) {
            v.reference = predicted;
            v.referenceLabel = "the grating equation's first order, λ = Λ |sin θ_V − sin θ_L|";
        }
        sim.views.push_back(v);
    }
    // The grating: its relief and the wave engine's cross-check of the efficiencies at 550 nm.
    json crossCheck = nullptr;
    if (grating) {
        auto proxy = colourGratingDesign(d);
        if (proxy) {
            auto wave = simulateDiffractive(proxy.value(), preview, pool);
            if (wave) {
                optics::LinearGrating lg;
                lg.period = c.period;
                lg.profile = gratingOf(d).profile;
                lg.depth = c.depth;
                lg.mode = gratingOf(d).mode;
                optics::GratingConditions gc;
                gc.wavelength = 550e-9;
                gc.nIncident = d.environmentIndex;
                gc.nExit = d.environmentIndex;
                gc.nStructure = d.mode == "transmission" ? diffractiveMaterialIndex(proxy.value(), 550e-9) : 1.5;
                const std::vector<optics::GratingOrder> model = optics::gratingOrders(lg, gc, 3);
                DemoView bars;
                bars.id = "cross-check";
                bars.title = "Cross-check at 550 nm: the colour model's efficiencies against the wave engine's sampled grating";
                bars.kind = "bars";
                bars.method = "the wave engine: one period's sampled transmission, its far field (the designer's periodic simulation)";
                bars.quantity = "share of the light in each order";
                bars.referenceLabel = "the colour model (closed-form scalar efficiencies)";
                crossCheck = json::array();
                for (const DiffractiveOrder& o : wave.value().orders) {
                    if (o.my != 0 || std::abs(o.mx) > 3)
                        continue;
                    double ref = 0.0;
                    for (const optics::GratingOrder& g : model)
                        if (g.m == o.mx)
                            ref = g.efficiency;
                    bars.labels.push_back(format("m = %+.0f", o.mx));
                    bars.values.push_back(o.efficiency);
                    bars.reference.push_back(ref);
                    crossCheck.push_back({{"order", o.mx}, {"wave", o.efficiency}, {"model", ref}});
                }
                finishView(bars);
                sim.views.push_back(bars);
                for (const DemoView& v : wave.value().views)
                    if (v.id == "relief" || v.id == "phase")
                        sim.views.push_back(v);
                sim.statements.push_back("Cross-check: " + wave.value().summary);
            }
        }
    }
    const optics::ColourResponse pigmentHere = matchedPigmentAt(d, c.lightAngle, c.viewAngle).take();
    sim.metrics = {{"kind", c.kind},
                   {"illuminant", c.illuminant},
                   {"rgb", {r.rgb[0], r.rgb[1], r.rgb[2]}},
                   {"xyz", {r.xyz[0], r.xyz[1], r.xyz[2]}},
                   {"luminance", r.luminance},
                   {"whiteLuminance", r.whiteLuminance},
                   {"dominantWavelength", r.dominantWavelength},
                   {"predictedWavelength", r.predictedWavelength},
                   {"orders", r.orders},
                   {"angleShift", structureShift},
                   {"pigmentAngleShift", pigmentShift},
                   {"pigmentLuminance", pigmentHere.luminance},
                   {"crossCheck", crossCheck}};
    for (const ColourIlluminant& i : colourIlluminants())
        if (i.id == c.illuminant)
            sim.statements.push_back("The light: " + i.label + ", " + i.model + ".");
    sim.statements.push_back(r.statement);
    sim.statements.push_back("The pigment beside it: a diffuse reflector whose reflectance is the structure's response at the design "
                             "angles (scaled to a peak of 0.9): a printed copy of the colour, the same from every angle.");
    sim.limitations.push_back(grating ? "Scalar thin-element efficiencies (the period over the wavelength sets how far they hold), "
                                        "unpolarized light, no multiple reflections; the source and the viewer as discs of directions."
                                      : "A free-standing film between air half-spaces (a soap film): a film on a substrate needs the "
                                        "substrate as a half-space, which the layered-media solution here does not take.");
    if (preview)
        sim.limitations.push_back("A preview: the angles in steps of 4°.");
    sim.results.push_back(format("Seen from %.0f° with the light at %.0f°: luminance %.3g of the source's", c.viewAngle / kDegree,
                                 c.lightAngle / kDegree, r.luminance) +
                          (r.whiteLuminance > 0.0 ? format(" (white paper: %.3g)", r.whiteLuminance) : std::string()) +
                          (r.dominantWavelength > 0.0 ? format(", centred on %.0f nm.", r.dominantWavelength * 1e9) : std::string(".")));
    if (grating && r.predictedWavelength > 0.0)
        sim.results.push_back(format("The grating equation puts the first order's wavelength at %.0f nm for these angles.",
                                     r.predictedWavelength * 1e9));
    sim.results.push_back(format("Its hue turns by %.0f° over the viewing angles; the matched pigment's by %.1f°.", structureShift / kDegree,
                                 pigmentShift / kDegree));
    sim.summary = r.luminance > 0.0
                      ? format("Colour from structure: centred on %.0f nm, its hue turning %.0f° as the viewer moves; a pigment of the same "
                               "colour does not change.",
                               r.dominantWavelength * 1e9, structureShift / kDegree)
                      : std::string("No light reaches the viewer from the structure at these angles: move the viewer or the light.");
    sim.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return sim;
}

}  // namespace lumaforge
