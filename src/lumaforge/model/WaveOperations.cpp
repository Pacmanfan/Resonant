#include "WaveOperations.h"

#include "DemoStudio.h"

#include "compute/ThreadPool.h"
#include "optics/GratingOptics.h"
#include "optics/OpticalMaterialData.h"
#include "optics/WavePropagation.h"
#include "optics/WaveSources.h"
#include "optics/ZonePlate.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace lumaforge {

using nlohmann::json;
using resonant::Result;
namespace optics = resonant::optics;

namespace {

using R = Result<json>;

constexpr double kPi = 3.141592653589793238462643383280;

std::unique_ptr<resonant::compute::ThreadPool> makePool()
{
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    return std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(cores > 2 ? cores - 1 : cores));
}

double number(const json& args, const char* key, double fallback)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_number())
        throw std::invalid_argument(std::string("'") + key + "' must be a number");
    return it->get<double>();
}

double required(const json& args, const char* key)
{
    const auto it = args.find(key);
    if (it == args.end() || !it->is_number())
        throw std::invalid_argument(std::string("'") + key + "' is required (a number)");
    return it->get<double>();
}

std::string text(const json& args, const char* key, const std::string& fallback)
{
    const auto it = args.find(key);
    if (it == args.end() || it->is_null())
        return fallback;
    if (!it->is_string())
        throw std::invalid_argument(std::string("'") + key + "' must be a string");
    return it->get<std::string>();
}

json statementJson(const optics::WaveModelStatement& m)
{
    return {{"model", m.model}, {"method", m.method}, {"approximations", m.approximations}, {"validity", m.validity}};
}

json diagnosticsJson(const optics::PropagationDiagnostics& d)
{
    json checks = json::array();
    for (const optics::PropagationCheck& c : d.checks)
        checks.push_back({{"id", c.id}, {"passed", c.passed}, {"detail", c.detail}});
    return {{"fresnelNumber", d.fresnelNumber},
            {"criticalDistance", d.criticalDistance},
            {"nyquistPowerFraction", d.nyquistPowerFraction},
            {"bandLimitPowerFraction", d.bandLimitPowerFraction},
            {"inputPower", d.inputPower},
            {"outputPower", d.outputPower},
            {"outsideWindowPower", d.outsideWindowPower},
            {"gridNx", d.gridNx},
            {"gridNy", d.gridNy},
            {"memoryBytes", d.memoryBytes},
            {"outputPitchX", d.outputPitchX},
            {"outputPitchY", d.outputPitchY},
            {"checks", checks},
            {"reliable", d.reliable}};
}

// The 1/e² radius along x from the second moment (2√⟨x²⟩ about the centroid).
double secondMomentRadius(const optics::WaveField& f)
{
    double sum = 0.0, first = 0.0, second = 0.0;
    for (std::size_t j = 0; j < f.ny; ++j)
        for (std::size_t i = 0; i < f.nx; ++i) {
            const double p = std::norm(f.at(i, j)), x = f.x(i);
            sum += p;
            first += p * x;
            second += p * x * x;
        }
    if (!(sum > 0.0))
        return 0.0;
    const double mean = first / sum;
    return 2.0 * std::sqrt(std::max(0.0, second / sum - mean * mean));
}

// The irradiance on at most 256 x 256 cells (averages of square blocks), row 0 at the bottom.
json irradianceJson(const optics::WaveField& f)
{
    const std::size_t step = std::max<std::size_t>(1, (std::max(f.nx, f.ny) + 255) / 256);
    const std::size_t nx = f.nx / step, ny = f.ny / step;
    std::vector<double> values(nx * ny, 0.0);
    for (std::size_t j = 0; j < ny * step; ++j)
        for (std::size_t i = 0; i < nx * step; ++i)
            values[(j / step) * nx + i / step] += std::norm(f.at(i, j)) / static_cast<double>(step * step);
    return {{"nx", nx},
            {"ny", ny},
            {"dx", f.dx * static_cast<double>(step)},
            {"dy", f.dy * static_cast<double>(step)},
            {"x0", f.x(0) + 0.5 * f.dx * static_cast<double>(step - 1)},
            {"y0", f.y(0) + 0.5 * f.dy * static_cast<double>(step - 1)},
            {"unit", "W/m^2"},
            {"values", values}};
}

// A source's field from {source, grid, aperture?}.
Result<optics::WaveField> sourceField(const json& args)
{
    using F = Result<optics::WaveField>;
    const json source = args.value("source", json::object());
    const json grid = args.value("grid", json::object());
    if (!source.is_object() || !grid.is_object())
        return F::failure("'source' and 'grid' are objects");
    optics::WaveGrid g;
    const double n = number(grid, "n", 256);
    g.nx = static_cast<std::size_t>(number(grid, "nx", n));
    g.ny = static_cast<std::size_t>(number(grid, "ny", n));
    g.dx = g.dy = number(grid, "pitch", 0.0);
    g.wavelength = required(source, "wavelength");
    g.index = number(source, "index", 1.0);
    if (g.nx < 8 || g.ny < 1 || g.nx > 4096 || g.ny > 4096)
        return F::failure("the grid holds 8 to 4096 samples a side");
    if (!(g.dx > 0.0))
        return F::failure("'grid.pitch' (the sample spacing, m) is required");
    if (!(g.wavelength > 0.0) || g.wavelength > 1e-4)
        return F::failure("'source.wavelength' is a wavelength in metres");
    const std::string kind = text(source, "kind", "plane");
    Result<optics::WaveField> field = F::failure("unknown source kind '" + kind + "' (plane, gaussian)");
    if (kind == "plane") {
        field = optics::planeWave(g, number(source, "irradiance", 1.0), number(source, "alpha", 0.0), number(source, "beta", 0.0));
    } else if (kind == "gaussian") {
        optics::GaussianBeam beam;
        beam.power = number(source, "power", 1e-3);
        beam.waist = required(source, "waist");
        beam.waistDistance = number(source, "waistDistance", 0.0);
        beam.beamQuality = number(source, "beamQuality", 1.0);
        beam.centreX = number(source, "centreX", 0.0);
        beam.centreY = number(source, "centreY", 0.0);
        field = optics::gaussianBeam(g, beam);
    }
    if (!field)
        return field;
    if (const auto a = args.find("aperture"); a != args.end() && !a->is_null()) {
        optics::Aperture aperture;
        const std::string shape = text(*a, "shape", "disc");
        if (shape == "disc")
            aperture.shape = optics::ApertureShape::Disc;
        else if (shape == "rectangle")
            aperture.shape = optics::ApertureShape::Rectangle;
        else if (shape == "slit")
            aperture.shape = optics::ApertureShape::Slit;
        else
            return F::failure("unknown aperture shape '" + shape + "' (disc, rectangle, slit)");
        aperture.width = required(*a, "width");
        aperture.height = number(*a, "height", aperture.width);
        optics::WaveField f = field.take();
        optics::applyAperture(f, aperture);
        return f;
    }
    return field;
}

double structureIndex(const json& args, double wavelength)
{
    if (args.contains("nStructure"))
        return number(args, "nStructure", 1.5);
    const std::string material = text(args, "material", "pmma");
    const optics::ReferenceOpticalMaterial* m = optics::findReferenceOpticalMaterial(material);
    if (!m)
        throw std::invalid_argument("unknown material '" + material + "' (the engine's reference materials)");
    return m->model.index(wavelength).real();
}

R recommend(const json& args)
{
    auto field = sourceField(args);
    if (!field)
        return R::failure(field.message());
    const auto r = optics::recommendPropagation(field.value(), required(args, "distance"));
    return json{{"method", optics::propagationMethodId(r.method)},
                {"methodName", optics::propagationMethodName(r.method)},
                {"padding", r.padding},
                {"fresnelNumber", r.fresnelNumber},
                {"reason", r.reason}};
}

R propagateOperation(const json& args)
{
    auto field = sourceField(args);
    if (!field)
        return R::failure(field.message());
    optics::PropagationRequest request;
    request.distance = required(args, "distance");
    const std::string method = text(args, "method", "recommended");
    const auto chosen = optics::propagationMethodFromId(method);
    if (!chosen)
        return R::failure("unknown method '" + method +
                          "' (recommended, angular-spectrum, fresnel-transfer-function, fresnel-single-transform, fraunhofer)");
    request.method = *chosen;
    request.padding = static_cast<std::size_t>(std::max(0.0, number(args, "padding", 0.0)));
    request.acceptUnreliable = args.value("acceptUnreliable", false);
    const auto pool = makePool();
    request.pool = pool.get();
    auto result = optics::propagate(field.value(), request);
    if (!result)
        return R::failure(result.message());
    const optics::PropagationResult& r = result.value();
    json out = {{"method", optics::propagationMethodId(r.method)},
                {"methodName", optics::propagationMethodName(r.method)},
                {"choice", r.choice},
                {"model", statementJson(r.model)},
                {"diagnostics", diagnosticsJson(r.diagnostics)},
                {"reliable", r.diagnostics.reliable},
                {"seconds", r.seconds},
                {"input", {{"power", field.value().power()}, {"peakIrradiance", field.value().peakIrradiance()},
                           {"radius", secondMomentRadius(field.value())}}},
                {"output", {{"power", r.field.power()}, {"peakIrradiance", r.field.peakIrradiance()},
                            {"radius", secondMomentRadius(r.field)}, {"nx", r.field.nx}, {"ny", r.field.ny},
                            {"pitchX", r.field.dx}, {"pitchY", r.field.dy}}}};
    if (args.value("values", false))
        out["irradiance"] = irradianceJson(r.field);
    return out;
}

R gratingOperation(const json& args)
{
    optics::LinearGrating g;
    g.period = required(args, "period");
    auto profile = optics::gratingProfileFromId(text(args, "profile", "binary-phase"));
    if (!profile)
        return R::failure(profile.message());
    g.profile = profile.value();
    g.dutyCycle = number(args, "dutyCycle", 0.5);
    g.levels = static_cast<int>(number(args, "levels", 4));
    g.modulation = number(args, "modulation", 1.0);
    const std::string mode = text(args, "mode", "transmission");
    if (mode != "transmission" && mode != "reflection")
        return R::failure("'mode' is transmission or reflection");
    g.mode = mode == "reflection" ? optics::GratingMode::Reflection : optics::GratingMode::Transmission;
    optics::GratingConditions c;
    c.wavelength = required(args, "wavelength");
    c.incidence = number(args, "incidence", 0.0);
    c.nIncident = number(args, "nIncident", 1.0);
    c.nExit = g.mode == optics::GratingMode::Reflection ? c.nIncident : number(args, "nExit", 1.0);
    c.nStructure = structureIndex(args, c.wavelength);
    if (!(g.period > 0.0) || !(c.wavelength > 0.0))
        return R::failure("the period and the wavelength are positive lengths in metres");
    if (g.dutyCycle <= 0.0 || g.dutyCycle >= 1.0)
        return R::failure("'dutyCycle' lies between 0 and 1");
    const double nEnvironment = g.mode == optics::GratingMode::Reflection ? c.nIncident : c.nExit;
    if (args.contains("phase"))
        g.depth = optics::depthForPhase(required(args, "phase"), c.wavelength, g.mode, c.nStructure, nEnvironment, c.incidence);
    else
        g.depth = number(args, "depth", optics::depthForPhase(kPi, c.wavelength, g.mode, c.nStructure, nEnvironment, c.incidence));
    const int maxOrder = static_cast<int>(std::clamp(number(args, "maxOrder", 3.0), 0.0, 20.0));
    json orders = json::array();
    double propagatingTotal = 0.0;
    for (const optics::GratingOrder& o : optics::gratingOrders(g, c, maxOrder, args.value("renormalize", false))) {
        orders.push_back({{"m", o.m}, {"propagating", o.propagating}, {"sine", o.sine},
                          {"angle", o.propagating ? json(o.angle) : json(nullptr)}, {"efficiency", o.efficiency}});
        if (o.propagating)
            propagatingTotal += o.efficiency;
    }
    const optics::ScalarValidity v = optics::scalarValidity(g.period, c.wavelength);
    return json{{"orders", orders},
                {"depth", g.depth},
                {"phaseDepth", optics::gratingPhaseDepth(g, c)},
                {"nStructure", c.nStructure},
                {"propagatingEfficiency", propagatingTotal},
                {"validity", {{"periodOverWavelength", v.periodOverWavelength}, {"comfortable", v.comfortable},
                              {"unreliable", v.unreliable}, {"statement", v.statement}}},
                {"model", {{"model", "scalar thin-element diffraction"},
                           {"method", "the grating equation for the directions; the profile's Fourier coefficients for the efficiencies"},
                           {"validity", v.statement}}}};
}

R zonePlateOperation(const json& args)
{
    optics::ZonePlateDesign d;
    d.wavelength = required(args, "wavelength");
    d.focalLength = required(args, "focalLength");
    d.zoneCount = static_cast<int>(number(args, "zones", 0.0));
    d.aperture = number(args, "aperture", 0.0);
    auto type = optics::zonePlateTypeFromId(text(args, "type", "binary-phase"));
    if (!type)
        return R::failure(type.message());
    d.type = type.value();
    d.levels = static_cast<int>(number(args, "levels", 4));
    d.index = number(args, "index", 1.0);
    if (!(d.wavelength > 0.0) || !(d.focalLength > 0.0))
        return R::failure("the wavelength and the focal length are positive lengths in metres");
    if (d.zoneCount <= 0 && !(d.aperture > 0.0))
        return R::failure("give the number of zones ('zones') or the aperture's diameter ('aperture')");
    const int zones = optics::zoneCount(d);
    if (zones > 100000)
        return R::failure("more than 100000 zones");
    const std::vector<double> radii = optics::zoneRadii(d);
    json foci = json::array();
    for (const optics::ZonePlateFocus& f : optics::zonePlateFoci(d, static_cast<int>(std::clamp(number(args, "maxOrder", 5.0), 1.0, 15.0))))
        foci.push_back({{"order", f.order}, {"focalLength", std::isfinite(f.focalLength) ? json(f.focalLength) : json(nullptr)},
                        {"efficiency", f.efficiency}});
    json out = {{"zones", zones},
                {"aperture", optics::apertureDiameter(d)},
                {"outermostZoneWidth", optics::outermostZoneWidth(d)},
                {"radii", std::vector<double>(radii.begin(), radii.begin() + static_cast<long>(std::min<std::size_t>(radii.size(), 200)))},
                {"foci", foci}};
    if (d.type != optics::ZonePlateType::BinaryAmplitude) {
        const double n = structureIndex(args, d.wavelength);
        const double phase = d.type == optics::ZonePlateType::BinaryPhase ? kPi : 2.0 * kPi;
        out["depth"] = optics::depthForPhase(phase, d.wavelength, optics::GratingMode::Transmission, n, d.index);
        out["nStructure"] = n;
    }
    if (args.value("simulate", false)) {
        const double width = optics::outermostZoneWidth(d);
        const double perZone = std::max(3.0, number(args, "samplesPerZone", 3.0));
        const double dx = width / perZone;
        const std::size_t n = static_cast<std::size_t>(std::ceil(optics::apertureDiameter(d) * 1.15 / dx / 2.0)) * 2;
        if (n > 720)
            return R::failure("the plate needs " + std::to_string(n) + " samples a side to be simulated (at most 720): use fewer zones");
        auto field = optics::zonePlateField(d, n, dx);
        if (!field)
            return R::failure(field.message());
        const auto pool = makePool();
        const auto start = std::chrono::steady_clock::now();
        auto scan = optics::axialScan(field.value(), 0.5 * d.focalLength, 1.5 * d.focalLength, 201, 4, pool.get());
        if (!scan)
            return R::failure(scan.message());
        out["simulation"] = {{"focus", scan.value().peakDistance},
                             {"focusError", std::abs(scan.value().peakDistance - d.focalLength) / d.focalLength},
                             {"peakIrradiance", scan.value().peakIrradiance},
                             {"samples", n},
                             {"pitch", dx},
                             {"gridNx", scan.value().gridNx},
                             {"bandLimitPowerFraction", scan.value().bandLimitPowerFraction},
                             {"seconds", std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()},
                             {"model", statementJson(scan.value().model)}};
    }
    return out;
}

R demosList(const std::filesystem::path& root)
{
    auto demos = loadDemoCatalogue(root.string());
    if (!demos)
        return R::failure(demos.message());
    json list = json::array();
    for (const DemoInfo& d : demos.value())
        list.push_back(d.toJson());
    return json{{"directory", root.string()}, {"demos", list}};
}

R demosRun(const json& args, const std::filesystem::path& root)
{
    auto demos = loadDemoCatalogue(root.string());
    if (!demos)
        return R::failure(demos.message());
    const std::string id = text(args, "id", "");
    const DemoInfo* demo = findDemo(demos.value(), id);
    if (!demo)
        return R::failure("no demonstration '" + id + "' (demos.list names them)");
    const auto pool = makePool();
    auto run = runDemo(*demo, args.value("parameters", json::object()), pool.get());
    if (!run)
        return R::failure(run.message());
    json out = run.value().toJson(args.value("values", false));
    const std::string directory = text(args, "directory", "");
    if (!directory.empty()) {
        if (auto written = writeDemoRun(run.value(), directory); !written)
            return R::failure(written.message());
        out["directory"] = directory;
    }
    return out;
}

}  // namespace

const std::vector<OperationInfo>& waveOperations()
{
    static const std::vector<OperationInfo> list = {
        {"wave.recommend", "the wave propagation method the physics and the sampling call for {source: {kind: plane | gaussian, "
                           "wavelength, ...}, grid: {n | nx, ny, pitch}, aperture?, distance}", false},
        {"wave.propagate", "carry a source's field over a distance with the engine's wave optics and every check of the result "
                           "{source, grid, aperture? {shape: disc | rectangle | slit, width, height?}, distance, method?, padding?, "
                           "acceptUnreliable?, values? (the irradiance on at most 256 x 256 cells)}", false},
        {"diffractive.grating", "a linear grating's orders: their directions, scalar efficiencies and the model's validity {period, "
                                "profile?, depth? | phase?, dutyCycle?, levels?, mode?, wavelength, incidence?, nIncident?, nExit?, "
                                "material? | nStructure?, maxOrder?}", false},
        {"diffractive.zonePlate", "a Fresnel zone plate's zones, foci and relief depth; with simulate, its field propagated and the "
                                  "focus found in it {wavelength, focalLength, zones? | aperture?, type?, levels?, material?, simulate?}", false},
        {"demos.list", "the Demo Studio's demonstrations: objective, explanation, parameters, criteria, limitations and the phase "
                       "that delivers each", false},
        {"demos.run", "compute a demonstration and evaluate its acceptance criteria {id, parameters?, values? (the views' grids), "
                      "directory? (writes the run manifest, the views and the pictures)}", false},
    };
    return list;
}

std::optional<Result<json>> waveOperation(const std::string& op, const json& args, const std::filesystem::path& demosRoot)
{
    try {
        if (op == "wave.recommend")
            return recommend(args);
        if (op == "wave.propagate")
            return propagateOperation(args);
        if (op == "diffractive.grating")
            return gratingOperation(args);
        if (op == "diffractive.zonePlate")
            return zonePlateOperation(args);
        if (op == "demos.list")
            return demosList(demosRoot);
        if (op == "demos.run")
            return demosRun(args, demosRoot);
    } catch (const std::invalid_argument& e) {
        return R::failure(e.what());
    }
    return std::nullopt;
}

}  // namespace lumaforge
