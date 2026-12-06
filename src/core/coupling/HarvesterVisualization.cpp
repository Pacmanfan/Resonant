#include "coupling/HarvesterVisualization.h"

#include "acoustics/FieldGrid.h"
#include "coupling/BellDemonstration.h"
#include "coupling/ElectricBellSpatial.h"
#include "coupling/HarvesterMaterials.h"
#include "coupling/HarvesterStructures.h"
#include "coupling/VisualizationAdapters.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <numbers>
#include <optional>

namespace resonant::coupling {

namespace vis = visualization;
using vis::FieldDataset;
using vis::ValueView;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);
using Vec3c = Eigen::Vector3cd;
constexpr const char* kSolver = "coupling/EnergyHarvesterResponse";

std::string number(double v)
{
    char b[32];
    std::snprintf(b, sizeof b, "%.4g", v);
    return b;
}

Result<FieldDataset> checked(FieldDataset d)
{
    if (Status s = d.validate(); !s)
        return Result<FieldDataset>::failure(d.name + ": " + s.message());
    return d;
}

void declareCommon(vis::Metadata& m, const std::string& solver)
{
    m.sourceSolver = solver;
    m.declareUnknown("source-result", "computed for the scene from the device's definition; not stored as a project result");
    m.spacing = 0.0;
    m.declareUnknown("resolution", "the sampling is stated in the dataset's axis");
    m.interpolation = vis::Interpolation::Linear;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "a reduced-order model's result: its stated fidelity, not an uncertainty of each value");
}

void harmonic(vis::Metadata& m, double f)
{
    m.time.kind = vis::TimeKind::Harmonic;
    m.time.frequencyHz = f;
    m.time.phaseConvention = "e^{+j omega t}";
    m.time.amplitude = "peak";
}

// A record along an axis (frequency, position along the beam, stage index), real or complex.
template <class T>
FieldDataset onAxis(const std::shared_ptr<const vis::Geometry>& axis, const std::string& id, const std::string& name, const std::string& unit,
                    std::vector<T> values, vis::TimeKind time, double frequency, const std::string& meaning)
{
    FieldDataset d;
    d.id = id;
    d.name = name;
    d.geometry = axis;
    vis::Metadata& m = d.metadata;
    declareCommon(m, std::string(kSolver));
    m.quantity = {id, name, unit};
    m.time.kind = time;
    if (time == vis::TimeKind::Harmonic) {
        d.complex = true;
        harmonic(m, frequency);
    } else {
        m.time.meaning = meaning;
    }
    d.frames.push_back({0.0, {ValueView::own(std::move(values))}});
    return d;
}

std::shared_ptr<const vis::Geometry> axisOf(const char* id, const char* name, const char* unit, std::vector<double> values)
{
    vis::SampledAxis a;
    a.quantity = {id, name, unit};
    a.count = values.size();
    a.values = ValueView::own(std::move(values));
    return std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(std::move(a)));
}

std::shared_ptr<const vis::Geometry> indexAxis(const char* id, const char* name, size_t n)
{
    std::vector<double> v;
    for (size_t i = 0; i < n; ++i)
        v.push_back(double(i));
    return axisOf(id, name, "1", v);
}

vis::StructuredGrid gridOf(const acoustics::GridFrame& f)
{
    vis::StructuredGrid g;
    g.origin = f.origin;
    g.axisU = f.axisU;
    g.axisV = f.axisV;
    g.axisW = f.axisW;
    g.nu = f.nu;
    g.nv = f.nv;
    g.nw = f.nw;
    return g;
}

void add(BellScene& scene, const char* domain, const std::string& id, const std::string& title, const char* presentation, FieldDataset d)
{
    d.id = id;
    if (d.name.empty())
        d.name = title;
    scene.items.push_back({domain, id, title, presentation, std::move(d)});
}

// Adds a dataset along an axis, checked.
template <class T>
Status addOnAxis(BellScene& scene, const char* domain, const std::string& id, const std::string& title, const char* presentation,
                 const std::shared_ptr<const vis::Geometry>& axis, const char* unit, std::vector<T> values, vis::TimeKind time, double f,
                 const std::string& meaning, std::vector<std::string> assumptions = {})
{
    auto d = checked(onAxis(axis, id, title, unit, std::move(values), time, f, meaning));
    if (!d)
        return Status::failure(d.message());
    d.value().metadata.assumptions = std::move(assumptions);
    add(scene, domain, id, title, presentation, d.take());
    return Status::success();
}

// The aperture's equivalent radius: where the simple source stands for it.
double apertureRadius(const HarvesterDevice& device, const ElectricBellSystem& system, const StructureNetwork* network)
{
    if (network && !network->elements.empty())
        return network->mouthRadius;
    if (device.collector.kind == "helmholtz")
        return device.collector.helmholtz.neckRadius;
    return std::sqrt(system.resonator.length * system.resonator.width / kPi);
}

// The cutaway: cells in the plane through the aperture (u along the beam, v along the normal towards the sound).
struct Cutaway {
    vis::CellMesh mesh;
    std::vector<double> part;
    std::vector<std::string> parts;
    std::vector<std::string> assumptions;
    Vec3 centre, u, v;
    Vec3 beamRoot;  // the root of the beam's exposed face in the cutaway
    int partOf(const std::string& name)
    {
        for (size_t i = 0; i < parts.size(); ++i)
            if (parts[i] == name)
                return int(i);
        parts.push_back(name);
        return int(parts.size() - 1);
    }
    std::shared_ptr<std::vector<Vec3>> points = std::make_shared<std::vector<Vec3>>();
    std::uint32_t point(double a, double b)
    {
        points->push_back(centre + a * u + b * v);
        return std::uint32_t(points->size() - 1);
    }
    // A quadrilateral u0..u1 at v0 (the near side) and u2..u3 at v1.
    void quad(const std::string& name, double u0, double u1, double v0, double u2, double u3, double v1)
    {
        const auto a = point(u0, v0), b = point(u1, v0), c = point(u3, v1), d = point(u2, v1);
        mesh.addCell(vis::CellType::Quad, {a, b, c, d});
        part.push_back(double(partOf(name)));
    }
};

Cutaway cutaway(const HarvesterDevice& device, const ElectricBellSystem& system, const StructureNetwork* network, const Vec3& centre, const Vec3& axis,
                const Vec3& normal, double wallHalfWidth)
{
    Cutaway c;
    c.centre = centre;
    c.u = axis;
    c.v = normal;
    const BellResonator& res = system.resonator;
    double depth = 0.0;
    double opening = apertureRadius(device, system, network);
    // The device's outline from the face down (its depths and its radii there): the wall is drawn beside it.
    struct Section {
        double top, bottom, rTop, rBottom;
    };
    std::vector<Section> outline;
    // The channel of an acoustic structure: each element's section between its radii.
    if (network) {
        for (const auto& e : network->elements) {
            c.quad("channel (" + e.kind + ")", -e.inRadius, e.inRadius, -depth, -e.outRadius, e.outRadius, -(depth + e.length));
            outline.push_back({-depth, -(depth + e.length), e.inRadius, e.outRadius});
            depth += e.length;
        }
    }
    const bool helmholtz = device.collector.kind == "helmholtz";
    if (helmholtz) {
        const auto& h = device.collector.helmholtz;
        c.quad("Helmholtz neck (air)", -h.neckRadius, h.neckRadius, -depth, -h.neckRadius, h.neckRadius, -(depth + h.neckLength));
        outline.push_back({-depth, -(depth + h.neckLength), h.neckRadius, h.neckRadius});
        depth += h.neckLength;
        c.quad("Helmholtz cavity (air)", -h.cavityRadius, h.cavityRadius, -depth, -h.cavityRadius, h.cavityRadius, -(depth + h.cavityLength));
        outline.push_back({-depth, -(depth + h.cavityLength), h.cavityRadius, h.cavityRadius});
        depth += h.cavityLength;
    }
    // The beam: its exposed face at the depth reached, its layers behind it, root at -L/2.
    const double L = res.length, T = [&] {
        double t = 0.0;
        for (const auto& l : res.layers)
            t += l.thickness;
        return t;
    }();
    // The electrode is drawn as the top tenth of its transducer's layer over its span (its own thickness is not
    // modelled): every cell is then a surface, which a colour map draws (it refuses a mesh with line cells).
    const auto* transducer = system.transducers.empty() ? nullptr : &system.transducers.front();
    const double face = -depth;
    double bottom = face - T;
    for (size_t i = 0; i < res.layers.size(); ++i) {
        const double top = bottom + res.layers[i].thickness;
        const std::string name = "layer " + std::to_string(i) + ": " + res.layers[i].name + " (" + res.layers[i].material + ")";
        if (transducer && size_t(transducer->layer) == i) {
            const double h = 0.1 * res.layers[i].thickness;
            const double a = -0.5 * L + transducer->electrodeStart * L, b = -0.5 * L + transducer->electrodeEnd * L;
            c.quad(name, -0.5 * L, 0.5 * L, top - h, -0.5 * L, 0.5 * L, bottom);
            if (a > -0.5 * L)
                c.quad(name, -0.5 * L, a, top, -0.5 * L, a, top - h);
            if (b < 0.5 * L)
                c.quad(name, b, 0.5 * L, top, b, 0.5 * L, top - h);
            c.quad("electrode", a, b, top, a, b, top - h);
        } else {
            c.quad(name, -0.5 * L, 0.5 * L, top, -0.5 * L, 0.5 * L, bottom);
        }
        bottom = top;
    }
    c.beamRoot = centre - 0.5 * L * axis + face * normal;
    // The rigid wall either side of the device, drawn to the device's depth (a large baffle): beside each part at its
    // radius (the neck's, the cavity's, the channel's), and beside the beam below its face.
    if (device.collector.kind != "housing") {
        const double reach = std::max(wallHalfWidth, opening * 1.5);
        const double bottomOfWall = -(depth + T) - 0.1 * std::max(depth + T, 1e-3);
        outline.push_back({face, bottomOfWall, 0.5 * L, 0.5 * L});
        for (const Section& part : outline) {
            if (part.rTop >= reach || part.rBottom >= reach)
                continue;
            c.quad("rigid wall", -reach, -part.rTop, part.top, -reach, -part.rBottom, part.bottom);
            c.quad("rigid wall", part.rTop, reach, part.top, part.rBottom, reach, part.bottom);
        }
        c.assumptions.push_back("the wall is rigid and large (a baffle); it is drawn to the device's depth, not to a thickness");
    } else {
        c.assumptions.push_back("the face over a sealed housing small against the wavelength; the housing's body is not drawn");
    }
    c.assumptions.push_back("a cutaway through the aperture along the beam; the collector's parts are drawn with their radii and lengths, the "
                            "beam with its layers' thicknesses, the aperture at the resonator's face centre");
    if (transducer)
        c.assumptions.push_back("the electrode is drawn as the top tenth of its layer over its span; its thickness is not modelled");
    return c;
}

}  // namespace

Result<BellScene> harvesterScene(const HarvesterDevice& device, const HarvesterSceneOptions& options)
{
    using R = Result<BellScene>;
    if (Status v = device.validate(); !v)
        return R::failure(v.message());
    auto effective = harvesterSystem(device);
    if (!effective)
        return R::failure(effective.message());
    const ElectricBellSystem& system = effective.value();
    const double f0 = system.source.frequency;
    const double start = options.startHz > 0.0 ? options.startHz : 0.7 * f0, end = options.endHz > 0.0 ? options.endHz : 1.3 * f0;
    auto response = harvesterFrequencyResponse(device, start, end, std::max(options.points, 3));
    if (!response)
        return R::failure("the frequency response: " + response.message());
    const double f = options.frequencyHz > 0.0 ? options.frequencyHz : response.value().powerResonance;
    auto solved = solveHarvesterHarmonic(device, f);
    if (!solved)
        return R::failure(solved.message());
    const HarvesterHarmonicResult& r = solved.value();
    BellScene scene;
    scene.frequency = f;
    scene.fidelity = "reduced-order (" + std::string(toString(r.fidelity)) + "): every harmonic dataset from one steady solution at " + number(f) +
                     " Hz; the curves from the frequency response and the load sweep, the records from the run";
    const BellResonator& res = system.resonator;
    const Vec3 axis = res.axis.normalized(), normal = res.normal.normalized();
    const Vec3 centre = res.faceCentre();
    const double w = 2.0 * kPi * f, rho = system.medium.density, c0 = system.medium.soundSpeed, k = w / c0;
    std::optional<StructureNetwork> network;
    if (device.structure.kind != "none") {
        auto n = structureNetwork(device.structure, system.medium);
        if (!n)
            return R::failure(n.message());
        network = n.take();
    }
    const double opening = apertureRadius(device, system, network ? &*network : nullptr);
    const double lambda = c0 / f;
    const double extent = options.gridExtent > 0.0 ? options.gridExtent : std::max(0.1 * lambda, 2.0 * res.length);
    const bool wall = device.collector.kind != "housing";
    const Complex out = -r.apertureVolumeVelocity;  // the aperture's outward volume velocity
    // The aperture's re-radiation as a simple source in the wall (half-space) or in free space.
    auto simple = [&](const Vec3& x, Complex& p, Vec3c& grad) -> bool {
        const Vec3 d = x - centre;
        const double dist = d.norm();
        if (dist < opening)
            return false;
        p = kJ * w * rho * out * std::exp(-kJ * k * dist) / ((wall ? 2.0 : 4.0) * kPi * dist);
        const Complex g = p * (-kJ * k - 1.0 / dist);
        grad = Vec3c(g * d.x() / dist, g * d.y() / dist, g * d.z() / dist);
        return true;
    };

    // --- device: the cutaway ---------------------------------------------------------------------------
    {
        Cutaway c = cutaway(device, system, network ? &*network : nullptr, centre, axis, normal, extent);
        c.mesh.points = c.points;
        std::vector<std::string> names = c.parts;
        FieldDataset d;
        d.name = "The device's cutaway: its parts";
        auto geometry = vis::Geometry::ofMesh(std::move(c.mesh));
        for (const auto& n : names)
            geometry.regions.push_back({n, n, ""});
        d.geometry = std::make_shared<const vis::Geometry>(std::move(geometry));
        d.association = vis::Association::Cell;
        declareCommon(d.metadata, "coupling/HarvesterVisualization (the definition's dimensions)");
        d.metadata.interpolation = vis::Interpolation::None;
        d.metadata.quantity = {"part", "part of the device", "1"};
        d.metadata.time.kind = vis::TimeKind::Static;
        d.metadata.time.meaning = "the geometry of the definition";
        d.metadata.declareUnknown("uncertainty", "dimensions as defined");
        d.metadata.assumptions = c.assumptions;
        d.categories = names;
        d.frames.push_back({0.0, {ValueView::own(std::move(c.part))}});
        auto ok = checked(std::move(d));
        if (!ok)
            return R::failure(ok.message());
        add(scene, "device", "device.cutaway", "The device in a cutaway: wall, channel, neck, cavity, beam layers, electrode", "cells coloured by part", ok.take());
    }

    // --- acoustic: pressure, velocity and intensity in front of the wall ----------------------------------
    {
        const int n = std::max(3, options.gridSamples);
        const double h = 2.0 * extent / double(n - 1);
        const Vec3 across = axis.cross(normal).normalized();
        acoustics::GridFrame g3;  // three layers: the plane and one spacing either side, for the gradient across it
        g3.origin = centre - extent * axis - h * across;
        g3.axisU = 2.0 * extent * axis;
        g3.axisV = 2.0 * extent * normal;
        g3.axisW = 2.0 * h * across;
        g3.nu = g3.nv = n;
        g3.nw = 3;
        ElectricBellSystem atDrive = system;
        atDrive.source.frequency = f;
        auto field3 = bellPressureField(atDrive, f, g3, "harvester-pressure-gradient");
        if (!field3)
            return R::failure("the incident field: " + field3.message());
        const acoustics::FieldResult& s3 = *field3.value();
        acoustics::GridFrame g = g3;
        g.origin = centre - extent * axis;
        g.axisW = Vec3::Zero();
        g.nw = 1;
        auto plane = std::make_shared<acoustics::FieldResult>(s3);
        plane->frame = g;
        plane->pressure.assign(g.pointCount(), {0.0f, 0.0f});
        plane->nearSource.assign(g.pointCount(), 0);
        std::vector<Complex> vu(g.pointCount()), vv(g.pointCount()), vw(g.pointCount());
        std::vector<double> iu(g.pointCount()), iv(g.pointCount()), iw(g.pointCount());
        std::vector<std::uint8_t> calculated(g.pointCount(), 1);
        auto src = [&](int a, int b, int c) {
            const auto z = s3.pressure[g3.index(a, b, c)];
            return Complex(z.real(), z.imag());
        };
        auto derivative = [&](int a, int b, int along) {
            // Second order: central inside, one-sided at the edges.
            auto at = [&](int i) { return along == 0 ? src(i, b, 1) : src(a, i, 1); };
            const int i = along == 0 ? a : b;
            if (i == 0)
                return (-3.0 * at(0) + 4.0 * at(1) - at(2)) / (2.0 * h);
            if (i == n - 1)
                return (3.0 * at(n - 1) - 4.0 * at(n - 2) + at(n - 3)) / (2.0 * h);
            return (at(i + 1) - at(i - 1)) / (2.0 * h);
        };
        double maxP = 0.0, sumP = 0.0;
        size_t counted = 0, near = 0;
        for (int a = 0; a < n; ++a)
            for (int b = 0; b < n; ++b) {
                const size_t idx = g.index(a, b, 0);
                const Vec3 x = g.point(a, b, 0);
                Complex p = src(a, b, 1);
                const Complex du = derivative(a, b, 0), dv = derivative(a, b, 1), dw = (src(a, b, 2) - src(a, b, 0)) / (2.0 * h);
                Vec3c grad(du * axis.x() + dv * normal.x() + dw * across.x(), du * axis.y() + dv * normal.y() + dw * across.y(),
                           du * axis.z() + dv * normal.z() + dw * across.z());
                Complex ps;
                Vec3c gs;
                if (!simple(x, ps, gs) || s3.nearSource[g3.index(a, b, 1)]) {
                    calculated[idx] = 0;
                    plane->nearSource[idx] = 1;
                    ++near;
                    continue;
                }
                p += ps;
                grad += gs;
                plane->pressure[idx] = {float(p.real()), float(p.imag())};
                const Vec3c vel = -grad / (kJ * w * rho);
                // Components along the world axes.
                vu[idx] = vel.x();
                vv[idx] = vel.y();
                vw[idx] = vel.z();
                iu[idx] = 0.5 * std::real(p * std::conj(vel.x()));
                iv[idx] = 0.5 * std::real(p * std::conj(vel.y()));
                iw[idx] = 0.5 * std::real(p * std::conj(vel.z()));
                maxP = std::max(maxP, std::abs(p));
                sumP += std::abs(p);
                ++counted;
            }
        plane->statistics.maxMagnitude = maxP;
        plane->statistics.meanMagnitude = counted ? sumP / double(counted) : 0.0;
        plane->statistics.nearSourceSamples = near;
        plane->assumptions.push_back("the incident wave with its reflection by the rigid wall (a standing wave in front of it), and the aperture's "
                                     "re-radiation as a simple source of the solution's volume velocity (" + number(std::abs(out)) +
                                     " m^3/s); within the aperture's radius (" + number(opening) + " m) the simple source does not stand for "
                                     "the field: not calculated");
        auto d = acousticFieldDataset(plane);
        if (!d)
            return R::failure(d.message());
        add(scene, "acoustic", "acoustic.pressure", "Sound pressure in front of the wall: incident, reflected and re-radiated (harmonic)",
            "colour map on a plane, animated by phase", d.take());
        const auto grid = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(g)));
        const std::vector<std::string> how = {"v = -grad p / (j omega rho): the incident and reflected field's gradient by second-order differences "
                                              "on the plane and across it (spacing " + number(h) + " m), the simple source's analytically"};
        auto mask = vis::Mask{ValueView::own(calculated), true, "within the aperture's radius: not calculated"};
        {
            FieldDataset v;
            v.name = "acoustic particle velocity";
            v.geometry = grid;
            v.layout = vis::ComponentLayout::vector();
            v.complex = true;
            declareCommon(v.metadata, std::string(kSolver) + " (the plane's field)");
            v.metadata.quantity = {"particle_velocity", "acoustic particle velocity", "m/s"};
            harmonic(v.metadata, f);
            v.metadata.assumptions = how;
            v.frames.push_back({0.0, {ValueView::own(vu), ValueView::own(vv), ValueView::own(vw)}});
            v.mask = mask;
            auto ok = checked(std::move(v));
            if (!ok)
                return R::failure(ok.message());
            add(scene, "acoustic", "acoustic.velocity", "Acoustic particle velocity (harmonic)", "vectors on the plane, animated by phase", ok.take());
        }
        {
            FieldDataset v;
            v.name = "acoustic intensity";
            v.geometry = grid;
            v.layout = vis::ComponentLayout::vector();
            declareCommon(v.metadata, std::string(kSolver) + " (the plane's field)");
            v.metadata.quantity = {"acoustic_intensity", "time-averaged acoustic intensity", "W/m^2"};
            v.metadata.time.kind = vis::TimeKind::Static;
            v.metadata.time.meaning = "1/2 Re(p v*), time-averaged over a period of the steady state at " + number(f) + " Hz";
            v.metadata.assumptions = how;
            v.frames.push_back({0.0, {ValueView::own(iu), ValueView::own(iv), ValueView::own(iw)}});
            v.mask = mask;
            auto ok = checked(std::move(v));
            if (!ok)
                return R::failure(ok.message());
            add(scene, "acoustic", "acoustic.intensity", "Acoustic intensity (time-averaged): the power flowing into the aperture", "vectors, streamlines",
                ok.take());
        }
        // The pressure along the normal through the aperture: the standing wave in front of the wall.
        {
            const int m = std::max(3, options.linePoints);
            acoustics::GridFrame line;
            line.origin = centre + opening * normal;
            line.axisU = (std::max(0.5 * lambda, 4.0 * opening) - opening) * normal;
            line.axisV = Vec3::Zero();
            line.nu = m;
            line.nv = 1;
            auto incident = bellPressureField(atDrive, f, line, "harvester-pressure-line");
            if (!incident)
                return R::failure("the incident field along the normal: " + incident.message());
            std::vector<double> distance;
            std::vector<Complex> pressure;
            for (int i = 0; i < m; ++i) {
                const Vec3 x = line.point(i, 0, 0);
                const auto z = incident.value()->pressure[line.index(i, 0, 0)];
                Complex p(z.real(), z.imag()), ps;
                Vec3c gs;
                if (simple(x, ps, gs))
                    p += ps;
                distance.push_back((x - centre).dot(normal));
                pressure.push_back(p);
            }
            if (Status st = addOnAxis(scene, "acoustic", "acoustic.standing_wave", "Sound pressure along the normal through the aperture (harmonic)",
                                      "plot against distance, animated by phase", axisOf("distance", "distance from the wall along the normal", "m", distance), "Pa",
                                      pressure, vis::TimeKind::Harmonic, f, "",
                                      {"the incident and reflected waves form a standing wave with nodes a half wavelength apart; the aperture's "
                                       "re-radiation adds a near field close to it"});
                !st)
                return R::failure(st.message());
        }
        // The collector's state where it is: the aperture and (Helmholtz) the cavity's centre.
        auto points = std::make_shared<std::vector<Vec3>>();
        std::vector<Complex> pressure;
        const double channel = network ? network->length : 0.0;
        points->push_back(centre);
        pressure.push_back(r.blockedPressure);
        if (device.collector.kind == "helmholtz") {
            const auto& hh = device.collector.helmholtz;
            points->push_back(centre - (channel + hh.neckLength + 0.5 * hh.cavityLength) * normal);
            pressure.push_back(r.cavityPressure);
        }
        FieldDataset c;
        c.id = "acoustic.collector";
        c.name = device.collector.kind == "helmholtz" ? "Blocked pressure at the mouth and pressure in the cavity (harmonic)" : "Blocked pressure at the face (harmonic)";
        c.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(points));
        declareCommon(c.metadata, std::string(kSolver));
        c.metadata.interpolation = vis::Interpolation::None;
        c.metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
        c.complex = true;
        harmonic(c.metadata, f);
        c.frames.push_back({0.0, {ValueView::own(std::move(pressure))}});
        auto ok = checked(std::move(c));
        if (!ok)
            return R::failure(ok.message());
        add(scene, "acoustic", "acoustic.collector", ok.value().name, "values at points (in the cutaway)", ok.take());
    }

    // --- acoustic: along the structure's channel --------------------------------------------------------
    if (network && r.throughStructure) {
        const auto stations = structureStations(*network, f, r.structureEndPressure, r.structureEndVolumeVelocity);
        std::vector<double> position, gain, flux;
        std::vector<Complex> pressure;
        for (const auto& s : stations) {
            position.push_back(s.position);
            pressure.push_back(s.pressure);
            gain.push_back(r.incidentPressure > 0.0 ? std::abs(s.pressure) / r.incidentPressure : 0.0);
            flux.push_back(s.flux());
        }
        // Stations at a junction share a position: keep the axis strictly increasing (the later of equal positions).
        std::vector<double> px, pg, pf;
        std::vector<Complex> pp;
        for (size_t i = 0; i < position.size(); ++i) {
            if (!px.empty() && position[i] <= px.back() + 1e-15) {
                pp.back() = pressure[i], pg.back() = gain[i], pf.back() = flux[i];
                continue;
            }
            px.push_back(position[i]), pp.push_back(pressure[i]), pg.push_back(gain[i]), pf.push_back(flux[i]);
        }
        const auto along = axisOf("position", "position along the channel from the mouth", "m", px);
        const std::vector<std::string> how = {"the channel's own two-ports applied from the collector's input back to the mouth "
                                              "(coupling/HarvesterStructures structureStations)"};
        for (Status st : {addOnAxis(scene, "acoustic", "acoustic.channel_pressure", "Sound pressure along the channel (harmonic)", "plot along the channel",
                                    along, "Pa", pp, vis::TimeKind::Harmonic, f, "", how),
                          addOnAxis(scene, "acoustic", "acoustic.channel_concentration", "Concentration along the channel: |p| over the incident pressure",
                                    "plot along the channel", along, "1", pg, vis::TimeKind::Static, 0.0, "amplitude ratio at the steady state", how),
                          addOnAxis(scene, "acoustic", "acoustic.channel_flux", "Power passed on towards the collector along the channel (transmission)",
                                    "plot along the channel", along, "W", pf, vis::TimeKind::Static, 0.0,
                                    "1/2 Re(p U*), time-averaged; its drop is what the channel dissipates", how)})
            if (!st)
                return R::failure(st.message());
        // A locally resonant channel: its unit cell over the frequency range.
        for (const auto& e : network->elements) {
            if (e.kind != "resonator-cell")
                continue;
            std::vector<double> phase, attenuation;
            for (double x : response.value().frequency) {
                const Complex q = manipulators::resonatorDuctBloch(e.resonator, x) * e.resonator.spacing;
                phase.push_back(q.real());
                attenuation.push_back(q.imag());
            }
            const auto freq = axisOf("frequency", "frequency", "Hz", response.value().frequency);
            const std::vector<std::string> bloch = {"the first cell's Bloch wavenumber times its length (manipulators/ResonatorDuct resonatorDuctBloch): "
                                                    "an infinite periodic channel of that cell"};
            for (Status st : {addOnAxis(scene, "acoustic", "acoustic.unit_cell_phase", "Unit cell: Bloch phase per cell", "plot against frequency", freq,
                                        "rad", phase, vis::TimeKind::Static, 0.0, "Re(q a) of the steady state at each frequency", bloch),
                              addOnAxis(scene, "acoustic", "acoustic.unit_cell_attenuation", "Unit cell: attenuation per cell (band gaps)",
                                        "plot against frequency", freq, "1", attenuation, vis::TimeKind::Static, 0.0,
                                        "Im(q a) in nepers per cell at each frequency", bloch)})
                if (!st)
                    return R::failure(st.message());
            break;
        }
    }

    // --- mechanical and piezoelectric: along the beam, from the coupled solution -----------------------
    {
        BellDemonstration demo;  // only its definition and section: the profile's reconstruction
        demo.system = system;
        auto section = bellSection(system);
        if (!section)
            return R::failure(section.message());
        demo.section = section.take();
        const BellSection& sec = demo.section;
        const Complex q = r.resonators.front().tipDisplacement, V = r.resonators.front().voltage;
        // The profile at the phases 0 and 90 degrees gives the complex amplitude of each quantity along the beam.
        const auto re = bellBeamProfile(demo, BellFidelity::ReducedOrder, {q.real()}, V.real(), options.beamPoints);
        const auto im = bellBeamProfile(demo, BellFidelity::ReducedOrder, {q.imag()}, V.imag(), options.beamPoints);
        const auto shape = bellBeamProfile(demo, BellFidelity::ReducedOrder, {1.0}, 0.0, options.beamPoints);
        const int layer = sec.transducerLayer;
        const double modulus = layer >= 0 && size_t(layer) < res.layers.size() ? res.layers[size_t(layer)].youngsModulus : 0.0;
        double EI = 0.0;
        for (size_t i = 0; i < res.layers.size() && i < sec.top.size(); ++i)
            EI += res.layers[i].youngsModulus * sec.width *
                  (std::pow(sec.top[i] - sec.neutralAxis, 3) - std::pow(sec.bottom[i] - sec.neutralAxis, 3)) / 3.0;
        std::vector<double> s, energy, modeShape;
        std::vector<Complex> deflection, velocity, strain, stress, field, potential, charge, displacement;
        std::vector<std::uint8_t> electroded;
        for (size_t i = 0; i < re.size(); ++i) {
            s.push_back(re[i].s * res.length);
            const Complex wdef(re[i].deflection, im[i].deflection), e(re[i].strain, im[i].strain);
            const Complex E(re[i].electricField, im[i].electricField), qd(re[i].chargeDensity, im[i].chargeDensity);
            deflection.push_back(wdef);
            velocity.push_back(kJ * w * wdef);
            strain.push_back(e);
            stress.push_back(modulus * e);
            const Complex curvature = sec.offset != 0.0 ? -e / sec.offset : Complex(0.0);
            energy.push_back(0.25 * EI * std::norm(curvature));
            modeShape.push_back(shape[i].deflection);
            const bool on = re[i].s >= sec.electrodeStart - 1e-12 && re[i].s <= sec.electrodeEnd + 1e-12;
            electroded.push_back(on ? 1 : 0);
            field.push_back(E);
            potential.push_back(on ? V : Complex(0.0));
            charge.push_back(qd);
            displacement.push_back(on ? qd + sec.eps33 * E : Complex(0.0));
        }
        const auto along = axisOf("position", "position along the beam from the root", "m", s);
        const std::vector<std::string> how = {"the lumped model's static shape scaled by the solution's tip deflection",
                                              "the bending-layer reduction of the transducer's constants (as the models)"};
        for (Status st :
             {addOnAxis(scene, "mechanical", "mechanical.deflection", "Deflection along the beam (physical amplitude)", "deformed beam, animated by phase", along,
                        "m", deflection, vis::TimeKind::Harmonic, f, "", how),
              addOnAxis(scene, "mechanical", "mechanical.velocity", "Velocity along the beam", "plot along the beam, animated by phase", along, "m/s", velocity,
                        vis::TimeKind::Harmonic, f, "", how),
              addOnAxis(scene, "mechanical", "mechanical.strain", "Bending strain at the transducer layer", "colour along the beam", along, "1", strain,
                        vis::TimeKind::Harmonic, f, "", how),
              addOnAxis(scene, "mechanical", "mechanical.stress", "Bending stress in the transducer layer (its modulus times the strain)",
                        "colour along the beam", along, "Pa", stress, vis::TimeKind::Harmonic, f, "", how),
              addOnAxis(scene, "mechanical", "mechanical.strain_energy", "Strain energy per length (time-averaged)", "colour along the beam", along, "J/m",
                        energy, vis::TimeKind::Static, 0.0, "1/4 EI |kappa|^2, time-averaged over a period of the steady state", how),
              addOnAxis(scene, "mechanical", "mechanical.mode_shape", "The first bending mode's shape (the lumped model's, tip 1)", "deformed beam", along,
                        "1", modeShape, vis::TimeKind::Static, 0.0, "the shape every coupled mode gives the beam in the reduced-order model",
                        {"the reduced-order model has one bending mode; the coupled modes differ in how the collector's air moves with it "
                         "(mechanical.natural_frequencies)"}),
              addOnAxis(scene, "piezoelectric", "piezoelectric.electric_field", "Electric field across the transducer layer", "colour along the beam", along,
                        "V/m", field, vis::TimeKind::Harmonic, f, "", how),
              addOnAxis(scene, "piezoelectric", "piezoelectric.potential", "The upper electrode's potential (the lower at zero)", "colour along the beam",
                        along, "V", potential, vis::TimeKind::Harmonic, f, "", {"the electrode is one equipotential at the terminal voltage; 0 where no electrode"}),
              addOnAxis(scene, "piezoelectric", "piezoelectric.charge_density", "Charge density the strain generates on the electrode", "colour along the beam",
                        along, "C/m^2", charge, vis::TimeKind::Harmonic, f, "", how),
              addOnAxis(scene, "piezoelectric", "piezoelectric.electric_displacement",
                        "Electric displacement on the electrode: the free charge per area (Q = theta q - C_p V)", "colour along the beam", along, "C/m^2",
                        displacement, vis::TimeKind::Harmonic, f, "", {"D3 = the strain's charge density + eps33 E3 (eps33 = eps33T - d31^2 / s11E)"})})
            if (!st)
                return R::failure(st.message());
        // The beam's centreline in the cutaway with its displacement: a deformed geometry.
        Cutaway c = cutaway(device, system, network ? &*network : nullptr, centre, axis, normal, extent);
        auto pts = std::make_shared<std::vector<Vec3>>();
        vis::CellMesh mesh;
        std::vector<Complex> dx, dy, dz;
        for (size_t i = 0; i < s.size(); ++i) {
            pts->push_back(c.beamRoot + s[i] * axis);
            dx.push_back(deflection[i] * normal.x());
            dy.push_back(deflection[i] * normal.y());
            dz.push_back(deflection[i] * normal.z());
            if (i > 0)
                mesh.addCell(vis::CellType::Line, {std::uint32_t(i - 1), std::uint32_t(i)});
        }
        mesh.points = pts;
        FieldDataset d;
        d.name = "displacement of the beam's face";
        d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(mesh)));
        d.layout = vis::ComponentLayout::vector();
        d.complex = true;
        declareCommon(d.metadata, std::string(kSolver));
        d.metadata.quantity = {"displacement", "displacement", "m"};
        harmonic(d.metadata, f);
        d.metadata.assumptions = {"the beam's exposed face in the cutaway; the physical amplitude: a display that magnifies it states the factor"};
        d.frames.push_back({0.0, {ValueView::own(dx), ValueView::own(dy), ValueView::own(dz)}});
        auto ok = checked(std::move(d));
        if (!ok)
            return R::failure(ok.message());
        add(scene, "mechanical", "mechanical.beam_displacement", "The beam in the cutaway, deformed (harmonic)", "deformed geometry, animated by phase", ok.take());
        // An architected layer: the moduli the models solve through the thickness.
        bool architected = false;
        for (const auto& a : device.architecture)
            architected = architected || a.kind != "homogeneous";
        if (architected) {
            std::vector<double> height, E;
            for (size_t i = 0; i < res.layers.size() && i < sec.top.size(); ++i) {
                height.push_back(0.5 * (sec.top[i] + sec.bottom[i]));
                E.push_back(res.layers[i].youngsModulus);
            }
            if (Status st = addOnAxis(scene, "mechanical", "mechanical.layer_modulus", "Young's modulus through the thickness (each sublayer's)",
                                      "steps through the thickness", axisOf("height", "height above the shielded back face", "m", height), "Pa", E,
                                      vis::TimeKind::Static, 0.0, "the constants of each sublayer at its mid-height",
                                      {"the architected layers replaced by the sublayers their models give (coupling/HarvesterMaterials)"});
                !st)
                return R::failure(st.message());
        }
    }
    {
        auto natural = harvesterNaturalFrequencies(device);
        if (natural) {
            const auto& nf = natural.value();
            std::vector<double> values;
            for (double x : nf.shorted)
                values.push_back(x);
            if (Status st = addOnAxis(scene, "mechanical", "mechanical.natural_frequencies", "Coupled natural frequencies, terminals shorted",
                                      "bars by mode", indexAxis("mode", "mode index", values.size()), "Hz", values, vis::TimeKind::Static, 0.0,
                                      "undamped, of the coupled device",
                                      {"open terminals: " + [&] {
                                           std::string t;
                                           for (double x : nf.open)
                                               t += (t.empty() ? "" : ", ") + number(x) + " Hz";
                                           return t;
                                       }()});
                !st)
                return R::failure(st.message());
        }
    }

    // --- electrical and energy: against frequency and the load ---------------------------------------
    {
        const auto& fr = response.value();
        const auto freq = axisOf("frequency", "frequency", "Hz", fr.frequency);
        const std::string meaning = "the steady response at each frequency (amplitude or time average)";
        for (Status st : {addOnAxis(scene, "electrical", "electrical.load_power", "Load power against frequency (time-averaged)", "plot against frequency", freq,
                                    "W", fr.loadPower, vis::TimeKind::Static, 0.0, meaning),
                          addOnAxis(scene, "electrical", "electrical.voltage", "Load voltage against frequency (amplitude)", "plot against frequency", freq, "V",
                                    fr.voltage, vis::TimeKind::Static, 0.0, meaning),
                          addOnAxis(scene, "electrical", "electrical.current", "Load current against frequency (amplitude)", "plot against frequency", freq, "A",
                                    fr.current, vis::TimeKind::Static, 0.0, meaning),
                          addOnAxis(scene, "mechanical", "mechanical.tip_displacement", "Tip deflection against frequency (amplitude)", "plot against frequency",
                                    freq, "m", fr.tipDisplacement, vis::TimeKind::Static, 0.0, meaning),
                          addOnAxis(scene, "energy", "energy.aperture_work", "Work of the sound at the aperture against frequency", "plot against frequency", freq,
                                    "W", fr.apertureWork, vis::TimeKind::Static, 0.0, meaning),
                          addOnAxis(scene, "energy", "energy.capture_efficiency", "Capture efficiency against frequency", "plot against frequency", freq, "1",
                                    fr.captureEfficiency, vis::TimeKind::Static, 0.0, meaning)})
            if (!st)
                return R::failure(st.message());
        if (system.circuit.linear() && system.circuit.resistance > 0.0) {
            std::vector<double> loads;
            const int m = std::max(3, options.loadPoints);
            for (int i = 0; i < m; ++i)
                loads.push_back(system.circuit.resistance * std::pow(10.0, -1.0 + 2.0 * i / double(m - 1)));
            auto sweep = harvesterLoadSweep(device, f, loads);
            if (sweep) {
                std::vector<double> ohms, P, U;
                for (const auto& p : sweep.value().points)
                    ohms.push_back(p.resistance), P.push_back(p.loadPower), U.push_back(p.voltage);
                const auto ohm = axisOf("resistance", "load resistance", "ohm", ohms);
                const std::vector<std::string> note = {"a resistive load at " + number(f) + " Hz, the load capacitance kept; the refined optimum " +
                                                       number(sweep.value().optimalResistance) + " ohm (" + sweep.value().validity + ")"};
                for (Status st : {addOnAxis(scene, "electrical", "electrical.load_response", "Load power against the load resistance", "plot against the load", ohm,
                                            "W", P, vis::TimeKind::Static, 0.0, "time-averaged at the scene's frequency", note),
                                  addOnAxis(scene, "electrical", "electrical.load_voltage", "Load voltage against the load resistance", "plot against the load", ohm,
                                            "V", U, vis::TimeKind::Static, 0.0, "amplitude at the scene's frequency", note)})
                    if (!st)
                        return R::failure(st.message());
            }
        }
    }

    // --- energy: the chain's stages, where the work goes, the efficiency's factors ----------------------
    {
        std::vector<double> input, output, losses;
        std::string names;
        for (size_t i = 0; i < r.chain.stages.size(); ++i) {
            const auto& st = r.chain.stages[i];
            input.push_back(st.input);
            output.push_back(st.output);
            losses.push_back(st.dissipated + st.otherOutput());
            names += (i ? ", " : "") + std::to_string(i) + " " + st.id;
        }
        const auto stages = indexAxis("stage", "stage of the chain (index)", input.size());
        for (auto [id, title, values] : {std::tuple{"energy.stage_input", "Power entering each stage", input},
                                         std::tuple{"energy.stage_output", "Power each stage passes on", output},
                                         std::tuple{"energy.stage_losses", "Power each stage loses or sends out", losses}})
            if (Status st = addOnAxis(scene, "energy", id, title, "energy-flow diagram", stages, "W", values, vis::TimeKind::Static, 0.0,
                                      "time-averaged over a period of the steady state", {"the stages: " + names});
                !st)
                return R::failure(st.message());
        const std::vector<std::pair<const char*, double>> where = {{"re-radiated by the aperture", r.reradiated},
                                                                    {"neck's boundary layer (viscous)", r.viscousLoss},
                                                                    {"acoustic structure", r.structureLoss},
                                                                    {"cantilever's structural damping", r.structuralLoss},
                                                                    {"other electrical losses", r.otherElectricalLoss},
                                                                    {"the load (useful)", r.loadPower}};
        std::vector<double> values;
        std::string labels;
        for (size_t i = 0; i < where.size(); ++i) {
            values.push_back(where[i].second);
            labels += (i ? ", " : "") + std::to_string(i) + " " + where[i].first;
        }
        if (Status st = addOnAxis(scene, "energy", "energy.destinations", "Where the sound's work at the aperture goes (damping and the load)", "bars",
                                  indexAxis("destination", "destination (index)", values.size()), "W", values, vis::TimeKind::Static, 0.0,
                                  "time-averaged over a period of the steady state; they add up to the work at the aperture (" + number(r.apertureWork) + " W)",
                                  {"the destinations: " + labels});
            !st)
            return R::failure(st.message());
        std::vector<double> ratios;
        std::string ratioNames;
        for (const auto& x : r.ratios) {
            if (!x.efficiency)
                continue;
            ratioNames += (ratios.empty() ? "" : ", ") + std::to_string(ratios.size()) + " " + x.name + " (" + x.numerator + " over " + x.denominator + ")";
            ratios.push_back(x.value);
        }
        if (Status st = addOnAxis(scene, "energy", "energy.efficiencies", "The efficiency's factors at the steady state", "bars",
                                  indexAxis("ratio", "ratio (index)", ratios.size()), "1", ratios, vis::TimeKind::Static, 0.0,
                                  "ratios of time-averaged powers, each named by its numerator and denominator", {"the ratios: " + ratioNames});
            !st)
            return R::failure(st.message());
    }

    // --- in time, where the device has a run ---------------------------------------------------------
    if (options.transientDuration > 0.0) {
        HarvesterTransientOptions t;
        t.duration = options.transientDuration;
        t.samples = options.transientSamples;
        HarvesterDevice driven = device;
        driven.system.source.frequency = f;
        auto run = solveHarvesterTransient(driven, t);
        if (!run) {
            scene.assumptions.push_back("no records in time: " + run.message());
        } else {
            const auto& x = run.value();
            scene.times = x.time;
            const auto times = axisOf("time", "time from switch-on", "s", x.time);
            const std::string meaning = "a record over the run from rest";
            std::vector<double> energy(x.time.size(), 0.0);
            for (size_t i = 1; i < x.time.size(); ++i)
                energy[i] = energy[i - 1] + 0.5 * (x.loadPower[i] + x.loadPower[i - 1]) * (x.time[i] - x.time[i - 1]);
            for (Status st : {addOnAxis(scene, "electrical", "electrical.voltage_time", "Load voltage in time", "plot against time", times, "V", x.voltage,
                                        vis::TimeKind::Static, 0.0, meaning),
                              addOnAxis(scene, "electrical", "electrical.load_power_time", "Instantaneous load power in time", "plot against time", times, "W",
                                        x.loadPower, vis::TimeKind::Static, 0.0, meaning),
                              addOnAxis(scene, "energy", "energy.load_energy_time", "Energy the load has received", "plot against time", times, "J", energy,
                                        vis::TimeKind::Static, 0.0, "the record's load power integrated from rest (trapezoids)"),
                              addOnAxis(scene, "acoustic", "acoustic.cavity_pressure_time", "Pressure at the collector in time", "plot against time", times, "Pa",
                                        device.collector.kind == "helmholtz" ? x.cavityPressure : x.incidentPressure, vis::TimeKind::Static, 0.0, meaning)})
                if (!st)
                    return R::failure(st.message());
            if (system.circuit.kind == "resistive" && system.circuit.resistance > 0.0) {
                std::vector<double> current;
                for (double v : x.voltage)
                    current.push_back(v / system.circuit.resistance);
                if (Status st = addOnAxis(scene, "electrical", "electrical.current_time", "Load current in time (the resistor's, v / R)", "plot against time",
                                          times, "A", current, vis::TimeKind::Static, 0.0, meaning);
                    !st)
                    return R::failure(st.message());
            }
        }
    }
    scene.assumptions.push_back("every dataset is a calculation of the reduced-order device; nothing is measured");
    scene.assumptions.push_back("the deflection is the physical amplitude: a display that magnifies it must say by how much");
    for (const auto& a : r.assumptions)
        scene.assumptions.push_back(a);
    return scene;
}

// --- presentation styles ---------------------------------------------------------------------------------

namespace {

struct Meaning {
    const char* kind;
    const char* meaning;
};

// What every dataset of a harvester scene means physically, whatever the style draws it with.
const std::map<std::string, Meaning>& meanings()
{
    static const std::map<std::string, Meaning> m = {
        {"device.cutaway", {"categories", "which part of the device a cell is (its name in the legend); dimensions as defined, nothing computed"}},
        {"acoustic.pressure",
         {"diverging", "the sound pressure at the animation's phase, Pa: above zero compression, below zero rarefaction, zero the ambient pressure"}},
        {"acoustic.velocity", {"arrows", "the air's particle velocity at the animation's phase, m/s: direction of motion, length proportional to speed"}},
        {"acoustic.intensity", {"arrows", "the time-averaged acoustic intensity, W/m^2: the direction sound energy flows, length proportional to its flux"}},
        {"acoustic.standing_wave", {"line", "the sound pressure along the normal at the animation's phase, Pa, against the distance from the wall"}},
        {"acoustic.collector", {"diverging", "the pressure at the aperture (blocked) and in the cavity at the animation's phase, Pa, signed as the field"}},
        {"acoustic.channel_pressure", {"line", "the pressure along the channel at the animation's phase, Pa, against the distance from the mouth"}},
        {"acoustic.channel_concentration", {"line", "the pressure amplitude over the incident wave's, against the distance from the mouth: above 1 concentrated"}},
        {"acoustic.channel_flux", {"line", "the time-averaged power passing towards the collector, W: what the channel transmits; a drop is a loss"}},
        {"acoustic.unit_cell_phase", {"line", "the phase the wave advances per unit cell, rad, against frequency: 0 to pi in a pass band"}},
        {"acoustic.unit_cell_attenuation", {"line", "the amplitude's decay per unit cell in nepers (no unit), against frequency: above zero in a band gap"}},
        {"acoustic.cavity_pressure_time", {"line", "the pressure at the collector, Pa, against the time from switch-on"}},
        {"mechanical.deflection", {"deformation", "the beam's deflection along its face normal, m, at the animation's phase: the displayed offset of the beam"}},
        {"mechanical.velocity", {"line", "the beam's velocity along its normal at the animation's phase, m/s, against the position from the root"}},
        {"mechanical.beam_displacement", {"deformation", "the displacement of the beam's face in the cutaway, m, at the animation's phase"}},
        {"mechanical.strain", {"diverging", "the bending strain at the transducer layer's mid-height at the animation's phase: above zero tension, below compression"}},
        {"mechanical.stress", {"diverging", "the bending stress in the transducer layer at the animation's phase, Pa: above zero tension, below compression"}},
        {"mechanical.strain_energy", {"sequential", "the time-averaged strain energy per length, J/m: where the beam stores its elastic energy (zero none)"}},
        {"mechanical.mode_shape", {"line", "the first bending mode's shape normalized to 1 at the tip: relative deflection, no unit"}},
        {"mechanical.natural_frequencies", {"bars", "each coupled mode's undamped natural frequency, Hz (bar height)"}},
        {"mechanical.tip_displacement", {"line", "the tip deflection amplitude, m, against frequency"}},
        {"mechanical.layer_modulus", {"bars", "each sublayer's Young's modulus, Pa, against its height above the back face"}},
        {"piezoelectric.electric_field", {"diverging", "the electric field across the transducer layer at the animation's phase, V/m: above zero upwards"}},
        {"piezoelectric.potential", {"diverging", "the upper electrode's potential at the animation's phase, V, against the lower electrode at zero"}},
        {"piezoelectric.charge_density", {"diverging", "the charge per area the strain generates on the electrode at the animation's phase, C/m^2, signed"}},
        {"piezoelectric.electric_displacement",
         {"diverging", "the electric displacement on the electrode (its free charge per area) at the animation's phase, C/m^2, signed"}},
        {"electrical.load_power", {"line", "the load's time-averaged power, W, against frequency"}},
        {"electrical.voltage", {"line", "the load voltage's amplitude, V, against frequency"}},
        {"electrical.current", {"line", "the load current's amplitude, A, against frequency"}},
        {"electrical.load_response", {"line", "the load's time-averaged power, W, against the load resistance (logarithmic)"}},
        {"electrical.load_voltage", {"line", "the load voltage's amplitude, V, against the load resistance (logarithmic)"}},
        {"electrical.voltage_time", {"line", "the load voltage, V, against the time from switch-on"}},
        {"electrical.current_time", {"line", "the load current, A, against the time from switch-on"}},
        {"electrical.load_power_time", {"line", "the load's instantaneous power, W, against the time from switch-on"}},
        {"energy.stage_input", {"flow", "the time-averaged power entering each stage of the chain, W: an arrow's width"}},
        {"energy.stage_output", {"flow", "the time-averaged power each stage passes to the next, W: an arrow's width"}},
        {"energy.stage_losses", {"flow", "the time-averaged power each stage dissipates or sends out of the chain, W: a side arrow's width"}},
        {"energy.destinations", {"bars", "where the sound's time-averaged work at the aperture goes, W: re-radiation, each damping, the load"}},
        {"energy.efficiencies", {"bars", "the efficiency's factors, each a ratio of two named powers (no unit, 0 to 1)"}},
        {"energy.aperture_work", {"line", "the sound's time-averaged work at the aperture, W, against frequency"}},
        {"energy.capture_efficiency", {"line", "the absorbed power over the available power, against frequency"}},
        {"energy.load_energy_time", {"line", "the energy the load has received since switch-on, J"}},
    };
    return m;
}

std::vector<HarvesterPresentationStyle> makeStyles()
{
    std::vector<HarvesterPresentationStyle> s;
    {
        HarvesterPresentationStyle e;
        e.id = "engineering";
        e.title = "Engineering";
        e.purpose = "numbers to design with: units, axes, grids and colour bars on every view, the device in its true proportions";
        e.background = "light";
        e.formulas = false;
        e.deformation = "true scale; a magnification the user chooses is stated beside the beam";
        e.emphasis = {"device.cutaway", "acoustic.pressure", "mechanical.stress", "electrical.load_power", "electrical.load_response", "energy.stage_input",
                      "energy.destinations"};
        e.colourMaps = {{"diverging", "blue-white-red"}, {"sequential", "viridis"}, {"categories", "categories"}};
        e.palettes = {{"diverging", "blue-white-red, symmetric about zero at plus and minus the largest magnitude, with a colour bar in the unit"},
                      {"sequential", "viridis from zero to the largest value, with a colour bar in the unit"},
                      {"arrows", "black arrows, length proportional to magnitude, with a scale arrow in the unit"},
                      {"deformation", "the deflected shape over the undeformed outline, the factor stated"},
                      {"line", "a line on a grid with labelled axes in the units"},
                      {"bars", "grey bars with their values in the unit"},
                      {"categories", "one fixed colour per part, with a legend"},
                      {"flow", "arrows whose width is proportional to the power, labelled in W"}};
        s.push_back(e);
    }
    {
        HarvesterPresentationStyle a;
        a.id = "analytical";
        a.title = "Analytical";
        a.purpose = "the physics behind the numbers: curves against frequency and load with their peaks marked, ratios with what they divide, the formulas";
        a.background = "light";
        a.formulas = true;
        a.deformation = "true scale";
        a.emphasis = {"electrical.load_power", "mechanical.tip_displacement", "mechanical.natural_frequencies", "energy.efficiencies", "acoustic.standing_wave",
                      "acoustic.channel_concentration", "acoustic.unit_cell_attenuation"};
        a.colourMaps = {{"diverging", "blue-white-red"}, {"sequential", "gray"}, {"categories", "categories"}};
        a.palettes = {{"diverging", "blue-white-red symmetric about zero, the colour bar with the formula of the quantity"},
                      {"sequential", "grey lightness from zero to the largest value"},
                      {"arrows", "thin arrows, length proportional to magnitude, scale stated"},
                      {"deformation", "the deflected shape over the undeformed outline, true scale"},
                      {"line", "lines with markers at the computed points, the peaks and the natural frequencies marked"},
                      {"bars", "bars with their values and the names of numerator and denominator"},
                      {"categories", "outlines of the parts, labelled"},
                      {"flow", "a ledger diagram: arrow widths proportional to the power, each labelled with its value and its share"}};
        s.push_back(a);
    }
    {
        HarvesterPresentationStyle m;
        m.id = "material-science";
        m.title = "Material Science";
        m.purpose = "what the materials do: the layers and their moduli, strain, stress, field and charge in the transducer, the architected matter";
        m.background = "light";
        m.deformation = "true scale; a magnification is stated";
        m.emphasis = {"device.cutaway", "mechanical.strain", "mechanical.stress", "mechanical.strain_energy", "piezoelectric.electric_displacement",
                      "piezoelectric.electric_field", "mechanical.layer_modulus", "acoustic.unit_cell_phase"};
        m.colourMaps = {{"diverging", "blue-orange"}, {"sequential", "viridis"}, {"categories", "categories"}};
        m.palettes = {{"diverging", "blue-orange symmetric about zero (tension orange, compression blue for strain and stress), colour bar in the unit"},
                      {"sequential", "viridis from zero to the largest value, colour bar in the unit"},
                      {"arrows", "arrows, length proportional to magnitude, scale stated"},
                      {"deformation", "the deflected layers over the undeformed ones, the factor stated"},
                      {"line", "a line with labelled axes in the units"},
                      {"bars", "bars by layer with their values"},
                      {"categories", "one colour per material, with a legend of materials and thicknesses"},
                      {"flow", "arrows whose width is proportional to the power, labelled in W"}};
        s.push_back(m);
    }
    {
        HarvesterPresentationStyle c;
        c.id = "cinematic";
        c.title = "Cinematic";
        c.purpose = "the device as a whole at a glance: the travelling sound, the moving beam, the energy flowing to the load - the same datasets, a darker "
                    "stage and fewer overlays";
        c.background = "dark";
        c.axes = false;
        c.grid = false;
        c.values = false;
        c.deformation = "magnified so the tip moves a tenth of the beam's length; the factor is always shown";
        c.emphasis = {"acoustic.pressure", "mechanical.beam_displacement", "acoustic.intensity", "energy.stage_input", "electrical.voltage_time"};
        c.colourMaps = {{"diverging", "blue-orange"}, {"sequential", "viridis"}, {"categories", "categories"}};
        c.palettes = {{"diverging", "blue-orange symmetric about zero on the dark stage, a small colour bar in the unit"},
                      {"sequential", "viridis from zero to the largest value, a small colour bar"},
                      {"arrows", "glowing arrows, length proportional to magnitude, a small scale arrow"},
                      {"deformation", "the magnified deflected beam, the factor shown in a corner"},
                      {"line", "a light line on the dark stage with its axis labels"},
                      {"bars", "light bars with a single value label"},
                      {"categories", "muted part colours with a small legend"},
                      {"flow", "luminous arrows whose width is proportional to the power, the load's value shown"}};
        s.push_back(c);
    }
    return s;
}

}  // namespace

json HarvesterPresentationStyle::toJson() const
{
    json p = json::object();
    for (const auto& [k, v] : palettes)
        p[k] = v;
    json maps = json::object();
    for (const auto& [k, v] : colourMaps)
        maps[k] = v;
    return {{"id", id}, {"title", title}, {"purpose", purpose}, {"background", background},
            {"overlays", {{"axes", axes}, {"grid", grid}, {"colourBars", colourBars}, {"values", values}, {"formulas", formulas}}},
            {"deformation", deformation}, {"emphasis", emphasis}, {"palettes", p}, {"colourMaps", maps}};
}

const std::vector<HarvesterPresentationStyle>& harvesterPresentationStyles()
{
    static const std::vector<HarvesterPresentationStyle> styles = makeStyles();
    return styles;
}

const HarvesterPresentationStyle* harvesterPresentationStyle(const std::string& id)
{
    for (const auto& s : harvesterPresentationStyles())
        if (s.id == id)
            return &s;
    return nullptr;
}

Result<HarvesterEncoding> harvesterEncoding(const HarvesterPresentationStyle& style, const BellSceneItem& item)
{
    const auto& m = meanings();
    const auto it = m.find(item.id);
    if (it == m.end())
        return Result<HarvesterEncoding>::failure("the dataset '" + item.id + "' has no defined physical meaning for a visual encoding");
    for (const auto& [kind, palette] : style.palettes)
        if (kind == it->second.kind) {
            HarvesterEncoding e{item.id, kind, palette, it->second.meaning, ""};
            for (const auto& [k, map] : style.colourMaps)
                if (k == kind)
                    e.colourMap = map;
            return e;
        }
    return Result<HarvesterEncoding>::failure("the style '" + style.id + "' does not draw " + it->second.kind + " datasets");
}

// --- the state at an instant ---------------------------------------------------------------------------

const HarvesterStateValue* HarvesterInstant::find(const std::string& id) const
{
    for (const auto& v : values)
        if (v.id == id)
            return &v;
    return nullptr;
}

json HarvesterInstant::toJson() const
{
    json v = json::array();
    for (const auto& x : values) {
        json e = {{"domain", x.domain}, {"id", x.id}, {"label", x.label}, {"unit", x.unit}, {"value", x.value}};
        if (x.hasAverage)
            e["average"] = x.average;
        v.push_back(e);
    }
    return {{"kind", kind}, {"frequency", frequency}, {"phase", phase}, {"time", time}, {"device", device}, {"revision", revision}, {"values", v}};
}

HarvesterInstant harvesterInstant(const HarvesterDevice& device, const HarvesterHarmonicResult& r, double phase)
{
    HarvesterInstant out;
    out.kind = "harmonic";
    out.frequency = r.frequency;
    out.phase = phase;
    out.time = r.frequency > 0.0 ? phase / (2.0 * kPi * r.frequency) : 0.0;
    out.device = device.id;
    out.revision = device.revision;
    const Complex e = std::exp(kJ * phase);
    auto at = [&](Complex x) { return std::real(x * e); };
    auto put = [&](const char* domain, const char* id, const char* label, const char* unit, double value, std::optional<double> average = {}) {
        out.values.push_back({domain, id, label, unit, value, average.value_or(0.0), average.has_value()});
    };
    put("acoustic", "blocked_pressure", "Blocked pressure at the aperture", "Pa", at(r.blockedPressure));
    put("acoustic", "aperture_volume_velocity", "Volume velocity into the aperture", "m^3/s", at(r.apertureVolumeVelocity));
    put("acoustic", "aperture_power", "Work rate of the blocked pressure on the aperture's flow", "W", at(r.blockedPressure) * at(r.apertureVolumeVelocity),
        r.apertureWork);
    if (device.collector.kind == "helmholtz")
        put("acoustic", "cavity_pressure", "Pressure in the cavity", "Pa", at(r.cavityPressure));
    const auto& c = r.resonators.front();
    put("mechanical", "tip_displacement", "Tip deflection", "m", at(c.tipDisplacement));
    put("mechanical", "tip_velocity", "Tip velocity", "m/s", at(c.tipVelocity));
    put("electrical", "voltage", "Load voltage", "V", at(c.voltage));
    put("electrical", "current", "Load current", "A", at(c.current));
    const auto& circuit = device.system.circuit;
    if (circuit.resistance > 0.0 && (circuit.kind == "resistive" || circuit.kind == "resistive-capacitive"))
        put("electrical", "load_power", "Instantaneous power in the resistor (v^2 / R)", "W", std::pow(at(c.voltage), 2) / circuit.resistance, r.loadPower);
    return out;
}

Result<HarvesterInstant> harvesterInstant(const HarvesterDevice& device, const HarvesterTransientResult& run, double time)
{
    using R = Result<HarvesterInstant>;
    if (run.time.size() < 2)
        return R::failure("the run has no record in time");
    if (time < run.time.front() || time > run.time.back())
        return R::failure("the time " + number(time) + " s is outside the run (" + number(run.time.front()) + " to " + number(run.time.back()) + " s)");
    size_t i = size_t(std::upper_bound(run.time.begin(), run.time.end(), time) - run.time.begin());
    i = std::clamp<size_t>(i, 1, run.time.size() - 1);
    const double t0 = run.time[i - 1], t1 = run.time[i], a = t1 > t0 ? (time - t0) / (t1 - t0) : 0.0;
    auto at = [&](const std::vector<double>& v) { return v.size() == run.time.size() ? (1.0 - a) * v[i - 1] + a * v[i] : 0.0; };
    HarvesterInstant out;
    out.kind = "run";
    out.frequency = device.system.source.frequency;
    out.time = time;
    out.device = device.id;
    out.revision = device.revision;
    auto put = [&](const char* domain, const char* id, const char* label, const char* unit, double value) {
        out.values.push_back({domain, id, label, unit, value, 0.0, false});
    };
    put("acoustic", "incident_pressure", "Incident pressure at the aperture", "Pa", at(run.incidentPressure));
    if (device.collector.kind == "helmholtz")
        put("acoustic", "cavity_pressure", "Pressure in the cavity", "Pa", at(run.cavityPressure));
    put("mechanical", "tip_displacement", "Tip deflection", "m", at(run.tipDisplacement));
    put("electrical", "voltage", "Load voltage", "V", at(run.voltage));
    put("electrical", "load_power", "Instantaneous load power", "W", at(run.loadPower));
    double energy = 0.0;
    for (size_t k = 1; k < i; ++k)
        energy += 0.5 * (run.loadPower[k] + run.loadPower[k - 1]) * (run.time[k] - run.time[k - 1]);
    energy += 0.5 * (run.loadPower[i - 1] + at(run.loadPower)) * (time - t0);
    put("energy", "load_energy", "Energy the load has received since switch-on", "J", energy);
    return out;
}

}  // namespace resonant::coupling
