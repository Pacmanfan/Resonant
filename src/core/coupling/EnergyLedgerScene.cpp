#include "coupling/EnergyLedgerScene.h"

#include "coupling/CoupledRun.h"
#include "coupling/WorkflowActions.h"
#include "electromagnetics/LayeredMedia.h"
#include "foundation/Units.h"
#include "multiphysics/PhysicalSystem.h"
#include "project/Project.h"
#include "visualization/FlowLines.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace resonant::coupling {

using nlohmann::json;
namespace vis = visualization;

namespace {

constexpr double kC0 = 299792458.0;
constexpr double kMu0 = 1.25663706212e-6;
constexpr double kEps0 = 8.8541878128e-12;

std::string fixed(double v)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.6g", v);
    return buf;
}

double property(const Material* m, PhysicsDomain domain, const char* key, double fallback)
{
    if (!m)
        return fallback;
    const PropertyValue* v = m->property(domain, key);
    return v ? v->value : fallback;
}

// The slab's place in the world: the scene object the first region stands for (its bounding box), or the origin.
struct Placement {
    double x0 = 0.0, width = 0.1, y = 0.0, z0 = 0.0;
    std::string object;
};

Placement placementOf(const Project& project, const multiphysics::PhysicalSystem& system)
{
    Placement p;
    p.width = std::sqrt(system.lateralArea);
    p.x0 = -p.width / 2;
    for (const auto& r : system.regions)
        if (!r.objectId.empty())
            if (const SceneObject* o = findSceneObject(project, r.objectId); o && o->state.geometry) {
                const Aabb local = o->state.geometry->tessellate().bounds();
                const Mat4 m = project.scene.worldMatrix(*o);
                Aabb world;
                for (int k = 0; k < 8; ++k) {
                    const Vec3 c((k & 1) ? local.max.x() : local.min.x(), (k & 2) ? local.max.y() : local.min.y(), (k & 4) ? local.max.z() : local.min.z());
                    world.extend((m * c.homogeneous()).head<3>());
                }
                if (world.isValid()) {
                    p.x0 = world.min.x();
                    p.width = world.size().x();
                    p.y = world.min.y() - 0.02 * world.size().y();  // just in front of the -y face: the fields do not vary across it
                    p.z0 = world.min.z();
                    p.object = r.objectId;
                }
                break;
            }
    return p;
}

vis::Metadata metadata(const std::string& id, const std::string& name, const std::string& unit, const std::string& solver, const std::string& system)
{
    vis::Metadata m;
    m.sourceSolver = solver;
    m.sourceResult = "the energy scene of the physical system '" + system + "'";
    m.quantity = {id, name, unit};
    m.time.kind = vis::TimeKind::Static;
    m.interpolation = vis::Interpolation::Linear;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    return m;
}

}  // namespace

bool EnergyScene::closed() const
{
    for (const json& c : checks)
        if (c.value("status", std::string()) != "within")
            return false;
    return true;
}

json EnergyScene::toJson() const
{
    json fieldList = json::array();
    for (const auto& f : fields)
        fieldList.push_back({{"id", f.id}, {"name", f.name}, {"quantity", f.metadata.quantity.name}, {"unit", f.metadata.quantity.unit},
                             {"points", f.tupleCount()}, {"assumptions", f.metadata.assumptions}});
    return json{{"system", system},     {"fields", fieldList}, {"tracers", {{"id", tracers.id}, {"frames", tracers.frames.size()}}},
                {"loopSeconds", loopSeconds}, {"powers", powers}, {"checks", checks}, {"placement", placement}, {"features", features}, {"notes", notes},
                {"glyphScales", glyphScales},
                {"closed", closed()}};
}

Result<EnergyScene> energyScene(const Project& project, const std::string& systemId, const EnergySceneOptions& o, JobContext* context)
{
    using R = Result<EnergyScene>;
    json found;
    for (const json& j : project.extensions.value("multiphysics", json::object()).value("systems", json::array()))
        if (j.value("id", std::string()) == systemId)
            found = j;
    if (found.is_null())
        return R::failure("there is no physical system '" + systemId + "'");
    auto parsed = multiphysics::PhysicalSystem::fromJson(found);
    if (!parsed)
        return R::failure(parsed.message());
    const multiphysics::PhysicalSystem system = parsed.take();
    if (system.geometryKind != "layered-slab")
        return R::failure("the energy scene shows a layered slab; '" + systemId + "' is a " + system.geometryKind);
    const multiphysics::DomainDef* em = nullptr;
    const multiphysics::DomainDef* heat = nullptr;
    for (const auto& d : system.domains) {
        if (d.solver == em::kLayeredSolverId)
            em = &d;
        if (d.kind == "thermal")
            heat = &d;
    }
    if (!em)
        return R::failure("the system has no plane-wave electromagnetic domain (" + std::string(em::kLayeredSolverId) + ")");
    if (!(o.lateralSamples >= 2 && o.samplesPerWavelength >= 8.0 && o.tracerLines >= 1 && o.tracersPerLine >= 1 && o.tracerFrames >= 2))
        return R::failure("the scene needs at least two lateral samples, eight samples per wavelength and tracers");

    // The exact layered solution, one layer per region at its material's properties.
    em::LayeredProblem problem;
    problem.frequencyHz = em->settings.value("frequencyHz", 2.45e9);
    problem.incidentIntensity = em->settings.value("incidentIntensity", 1000.0);
    const auto halfSpace = [&](const std::string& id, em::MediumLayer& out) {
        const Material* m = id.empty() ? nullptr : project.materials.find(Id(id));
        out.name = m ? m->name() : "vacuum";
        out.permittivityReal = property(m, PhysicsDomain::Electromagnetic, "relativePermittivity", 1.0);
        out.permeability = property(m, PhysicsDomain::Electromagnetic, "relativePermeability", 1.0);
    };
    halfSpace(system.incidenceMaterial, problem.incidence);
    halfSpace(system.exitMaterial, problem.exit);
    std::vector<double> conductivity;
    for (const auto& r : system.regions) {
        const Material* m = project.materials.find(Id(r.materialId));
        if (!m)
            return R::failure("the material '" + r.materialId + "' is not in the project");
        em::MediumLayer l;
        l.name = r.id;
        l.thickness = r.thickness;
        l.permittivityReal = property(m, PhysicsDomain::Electromagnetic, "relativePermittivity", 1.0);
        l.lossTangent = property(m, PhysicsDomain::Electromagnetic, "lossTangent", 0.0);
        l.conductivity = property(m, PhysicsDomain::Electromagnetic, "conductivity", 0.0);
        l.permeability = property(m, PhysicsDomain::Electromagnetic, "relativePermeability", 1.0);
        problem.layers.push_back(l);
        conductivity.push_back(property(m, PhysicsDomain::Thermal, "thermalConductivity", 0.0));
    }
    auto solved = em::LayeredSolution::solve(problem);
    if (!solved)
        return R::failure(solved.message());
    const em::LayeredSolution& s = solved.value();
    const double omega = 2.0 * M_PI * problem.frequencyHz;
    const double d = problem.totalThickness();
    const double area = system.lateralArea;

    // The coupled run: the heat source and the temperature it gives.
    auto coupled = runPhysicalSystem(system, project.materials);
    if (!coupled)
        return R::failure("the coupled run: " + coupled.message());
    if (!coupled.value().ok())
        return R::failure("the coupled run did not complete: " + coupled.value().message);
    const auto& fields = coupled.value().fields;

    // Sampling: the slab's own wavelength sets the step; the faces fall on samples.
    double nMax = 1.0;
    for (const auto& l : problem.layers)
        nMax = std::max(nMax, std::sqrt(std::abs(l.relativePermittivity(omega)) * l.permeability));
    const double lambda0 = kC0 / problem.frequencyHz;
    double dz = lambda0 / nMax / o.samplesPerWavelength;
    for (const auto& l : problem.layers)
        dz = std::min(dz, l.thickness / 8.0);
    const double before = o.before >= 0.0 ? o.before : lambda0 / 2.0, after = o.after >= 0.0 ? o.after : lambda0 / 4.0;
    const int nb = static_cast<int>(std::ceil(before / dz)), ns = static_cast<int>(std::ceil(d / dz)), na = static_cast<int>(std::ceil(after / dz));
    const double step = d / ns;  // the faces on samples
    const int nz = nb + ns + na + 1;
    Placement place = placementOf(project, system);
    {
        // Narrower than a wide object: the fields repeat across the width, and the picture is better read upright.
        const double height = (nz - 1) * step, width = std::min(place.width, 0.8 * height);
        place.x0 += 0.5 * (place.width - width);
        place.width = width;
    }
    const int nx = o.lateralSamples;
    vis::StructuredGrid grid;
    grid.origin = Vec3(place.x0, place.y, place.z0 - nb * step);
    grid.axisU = Vec3(place.width, 0.0, 0.0);  // an axis spans the grid's whole extent
    grid.axisV = Vec3(0.0, 0.0, (nz - 1) * step);
    grid.nu = nx;
    grid.nv = nz;
    const auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    const auto depthOf = [&](int iz) { return (iz - nb) * step; };  // z in the stack (0 at the incident face)

    // The heat source and temperature of the coupled run, cell-centred along the depth.
    const multiphysics::FieldData* temperature = fields.contains(heat ? heat->id + ".temperature" : "") ? &fields.at(heat->id + ".temperature") : nullptr;
    const multiphysics::FieldData* source = fields.contains(heat ? heat->id + ".heat_source_density" : "") ? &fields.at(heat->id + ".heat_source_density") : nullptr;
    std::vector<double> centres, temps;
    if (temperature) {
        const auto& e = temperature->support.edges[2];
        for (size_t c = 0; c + 1 < e.size(); ++c) {
            centres.push_back(0.5 * (e[c] + e[c + 1]));
            temps.push_back(temperature->value(c));
        }
    }
    const auto regionAt = [&](double z) {
        double end = 0.0;
        for (size_t r = 0; r < problem.layers.size(); ++r) {
            end += problem.layers[r].thickness;
            if (z <= end)
                return static_cast<int>(r);
        }
        return static_cast<int>(problem.layers.size()) - 1;
    };
    // Temperature and conducted flux at a depth inside the slab (linear between cell centres, held at the outer half cells).
    const auto tempAt = [&](double z, double& T, double& q) {
        if (centres.empty())
            return false;
        size_t i = std::upper_bound(centres.begin(), centres.end(), z) - centres.begin();
        if (i == 0)
            i = 1;
        if (i >= centres.size())
            i = centres.size() - 1;
        const double a = centres[i - 1], b = centres[i];
        const double w = std::clamp((z - a) / (b - a), 0.0, 1.0);
        T = (1 - w) * temps[i - 1] + w * temps[i];
        q = -conductivity[static_cast<size_t>(regionAt(z))] * (temps[i] - temps[i - 1]) / (b - a);
        return true;
    };

    std::vector<double> wEm, pConv, sZ, vZ, zero, tK, qZ, inside;
    const size_t points = grid.pointCount();
    for (auto* v : {&wEm, &pConv, &sZ, &vZ, &zero, &tK, &qZ, &inside})
        v->reserve(points);
    for (int iz = 0; iz < nz; ++iz)
        for (int ix = 0; ix < nx; ++ix) {
            const double z = depthOf(iz);
            const int layer = s.layerAt(z);
            const em::MediumLayer& medium = z < 0.0 ? problem.incidence : z > d ? problem.exit : problem.layers[static_cast<size_t>(std::clamp(layer, 0, static_cast<int>(problem.layers.size()) - 1))];
            const auto E = s.electricField(z), H = s.magneticField(z);
            const double w = 0.25 * (kEps0 * medium.permittivityReal * std::norm(E) + kMu0 * medium.permeability * std::norm(H));
            const double S = s.poyntingFlux(z);
            wEm.push_back(w);
            pConv.push_back(z >= 0.0 && z <= d ? s.absorbedPowerDensity(std::clamp(z, 0.0, d)) : 0.0);
            sZ.push_back(S);
            vZ.push_back(w > 0.0 ? S / w : 0.0);
            zero.push_back(0.0);
            double T = system.ambientTemperature, q = 0.0;
            const bool in = z >= 0.0 && z <= d && tempAt(z, T, q);
            tK.push_back(in ? T : system.ambientTemperature);
            qZ.push_back(in ? q : 0.0);
            inside.push_back(in ? 1.0 : 0.0);
        }
    EnergyScene out;
    out.system = systemId;
    // What the pictures show, as numbers a narration can rely on.
    {
        double wMin = INFINITY, wMax = 0.0, qMin = 0.0, qMax = 0.0, vMax = 0.0;
        double sums[3] = {0.0, 0.0, 0.0}, counts[3] = {0.0, 0.0, 0.0}, vSums[3] = {0.0, 0.0, 0.0};
        for (std::size_t t = 0; t < points; ++t) {
            const double z = depthOf(static_cast<int>(t / static_cast<std::size_t>(nx)));
            const int part = z < 0.0 ? 0 : z <= d ? 1 : 2;
            sums[part] += wEm[t];
            vSums[part] += vZ[t];
            counts[part] += 1.0;
            if (z < 0.0) {
                wMin = std::min(wMin, wEm[t]);
                wMax = std::max(wMax, wEm[t]);
            }
            if (inside[t] > 0.0) {
                qMin = std::min(qMin, qZ[t]);
                qMax = std::max(qMax, qZ[t]);
            }
            vMax = std::max(vMax, vZ[t]);
        }
        out.features = {{"standingWaveContrast", wMax + wMin > 0.0 ? (wMax - wMin) / (wMax + wMin) : 0.0},
                        {"heatFluxTowardsIncidentFace", qMin},
                        {"heatFluxTowardsExitFace", qMax},
                        {"largestEnergyVelocity", vMax},
                        {"meanEnergyDensity", {{"before", sums[0] / std::max(counts[0], 1.0)}, {"inside", sums[1] / std::max(counts[1], 1.0)},
                                               {"after", sums[2] / std::max(counts[2], 1.0)}}},
                        {"meanEnergyVelocity", {{"before", vSums[0] / std::max(counts[0], 1.0)}, {"inside", vSums[1] / std::max(counts[1], 1.0)},
                                                {"after", vSums[2] / std::max(counts[2], 1.0)}}},
                        {"densityInsideToBefore", sums[1] / std::max(counts[1], 1.0) / std::max(sums[0] / std::max(counts[0], 1.0), 1e-300)},
                        {"densityAfterToBefore", sums[2] / std::max(counts[2], 1.0) / std::max(sums[0] / std::max(counts[0], 1.0), 1e-300)},
                        {"velocityInsideToBefore", vSums[1] / std::max(counts[1], 1.0) / std::max(vSums[0] / std::max(counts[0], 1.0), 1e-300)},
                        {"velocityAfterToLight", vSums[2] / std::max(counts[2], 1.0) / kC0},
                        {"speedOfLight", kC0},
                        {"meaning", "the standing-wave contrast (max - min) / (max + min) of the energy density in front of the slab; the largest "
                                    "conducted heat flux towards each face (W/m^2, negative towards the incident face); the largest energy velocity"}};
    }
    const std::string emSolver = std::string(em::kLayeredSolverId) + " " + em::kLayeredSolverVersion;
    const std::string coupledSolver = "the coupled engine (" + (heat ? heat->solver : std::string("no thermal domain")) + ")";
    const std::string resolution = std::to_string(nx) + " x " + std::to_string(nz) + " samples on the plane through the slab, " + fixed(step * 1e3) +
                                   " mm along the depth (the faces on samples)";
    const std::string planeWave = "a plane wave at normal incidence on an infinitely wide layered slab: the fields vary only along the depth; "
                                  "across the width the values repeat, and the plane is drawn just in front of the slab's object";
    const auto scalarField = [&](const std::string& id, const std::string& name, const std::string& qid, const std::string& unit, const std::string& solver,
                                 std::vector<double> values, std::vector<std::string> assumptions, bool masked) {
        vis::FieldDataset f;
        f.id = id;
        f.name = name;
        f.geometry = geometry;
        f.metadata = metadata(qid, name, unit, solver, systemId);
        f.metadata.time.meaning = "time-averaged over a period of the wave, at the steady state";
        f.metadata.spacing = grid.maxSpacing();
        f.metadata.resolution = resolution;
        f.metadata.declareUnknown("uncertainty", "computed values; the models' assumptions are listed");
        f.metadata.assumptions = std::move(assumptions);
        f.metadata.assumptions.push_back(planeWave);
        f.frames.push_back({0.0, {vis::ValueView::own(std::move(values))}});
        if (masked)
            f.mask = vis::Mask{vis::ValueView::own(inside), true, "outside the slab: the air is not modelled thermally"};
        out.fields.push_back(std::move(f));
    };
    // Arrows on a coarser grid of their own (a fixed number across the plane, or across the slab), so they can be read.
    const auto coarseGrid = [&](double z0, double z1, int rows) {
        vis::StructuredGrid g;
        g.origin = Vec3(place.x0 + 0.5 * place.width / 7.0, place.y, place.z0 + z0);
        g.axisU = Vec3(place.width * 6.0 / 7.0, 0.0, 0.0);
        g.axisV = Vec3(0.0, 0.0, z1 - z0);
        g.nu = 7;
        g.nv = rows;
        return g;
    };
    const auto vectorField = [&](const std::string& id, const std::string& name, const std::string& qid, const std::string& unit, const std::string& solver,
                                 const std::vector<double>& zc, std::vector<std::string> assumptions, bool masked,
                                 const vis::StructuredGrid* own = nullptr, const std::vector<double>* ownMask = nullptr) {
        vis::FieldDataset f;
        f.id = id;
        f.name = name;
        f.geometry = own ? std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(*own)) : geometry;
        f.layout = vis::ComponentLayout::vector();
        f.metadata = metadata(qid, name, unit, solver, systemId);
        f.metadata.time.meaning = "time-averaged over a period of the wave, at the steady state";
        f.metadata.spacing = own ? own->maxSpacing() : grid.maxSpacing();
        f.metadata.resolution = own ? std::to_string(own->nu) + " x " + std::to_string(own->nv) + " arrows on the plane" : resolution;
        f.metadata.declareUnknown("uncertainty", "computed values; the models' assumptions are listed");
        f.metadata.assumptions = std::move(assumptions);
        f.metadata.assumptions.push_back(planeWave);
        f.frames.push_back({0.0, {vis::ValueView::own(std::vector<double>(zc.size(), 0.0)), vis::ValueView::own(std::vector<double>(zc.size(), 0.0)),
                                  vis::ValueView::own(zc)}});
        if (masked)
            f.mask = vis::Mask{vis::ValueView::own(ownMask ? *ownMask : inside), true, "outside the slab: the air is not modelled thermally"};
        out.fields.push_back(std::move(f));
    };
    // The arrows' samples: the Poynting vector over the whole plane, the heat flux across the slab.
    const auto arrows = [&](const vis::StructuredGrid& g, bool heatFlux, std::vector<double>& zc, std::vector<double>& valid) {
        double largest = 0.0;
        for (int iv = 0; iv < g.nv; ++iv)
            for (int iu = 0; iu < g.nu; ++iu) {
                const double z = g.point(iu, iv, 0).z() - place.z0;
                double T = 0.0, q = 0.0, value = 0.0;
                bool ok = true;
                if (heatFlux) {
                    ok = z >= 0.0 && z <= d && tempAt(z, T, q);
                    value = ok ? q : 0.0;
                } else {
                    value = s.poyntingFlux(z);
                }
                zc.push_back(value);
                valid.push_back(ok ? 1.0 : 0.0);
                largest = std::max(largest, std::abs(value));
            }
        return largest;
    };
    const double height = (nz - 1) * step;
    const vis::StructuredGrid poyntingGrid = coarseGrid(-nb * step + 0.025 * height, -nb * step + 0.975 * height, 18);
    const vis::StructuredGrid heatGrid = coarseGrid(0.15 * d, 0.85 * d, 3);  // near each face and in the middle
    std::vector<double> sArrows, sValid, qArrows, qValid;
    const double sMax = arrows(poyntingGrid, false, sArrows, sValid), qMax = arrows(heatGrid, true, qArrows, qValid);
    // m per unit: the largest arrow four fifths of its rows' spacing.
    out.glyphScales["energy/poynting"] = sMax > 0.0 ? 0.8 * poyntingGrid.axisV.norm() / (poyntingGrid.nv - 1) / sMax : 0.0;
    out.glyphScales["energy/heat-flux"] = qMax > 0.0 ? 0.8 * heatGrid.axisV.norm() / (heatGrid.nv - 1) / qMax : 0.0;
    scalarField("energy/em-density", "electromagnetic energy density", "electromagnetic_energy_density", "J/m^3", emSolver, wEm,
                {"w = (eps0 eps' |E|^2 + mu0 mu' |H|^2) / 4 of the exact layered solution (peak phasors)",
                 "the non-dispersive form: in a lossy material it is the field's reactive energy, not a thermodynamic energy"},
                false);
    scalarField("energy/converted-density", "power converted to heat per volume", "absorbed_power_density", "W/m^3", emSolver, pConv,
                {"p = (omega eps0 eps'' + sigma) |E|^2 / 2: dielectric and conduction loss, zero in the lossless half-spaces"}, false);
    if (temperature) {
        scalarField("energy/temperature", "temperature", "temperature", "K", coupledSolver, tK,
                    {"the coupled run's steady cell temperatures, linear between the cell centres"}, true);
        vectorField("energy/heat-flux", "conducted heat flux", "heat_flux", "W/m^2", coupledSolver, qArrows,
                    {"-k dT/dz between the coupled run's cell centres (held over the outer half cells); at the faces it leaves by convection"},
                    true, &heatGrid, &qValid);
    }
    vectorField("energy/poynting", "time-averaged Poynting vector", "poynting_flux", "W/m^2", emSolver, sArrows,
                {"S = Re(E x H*) / 2 along the depth: the net flow of the wave's energy, incident minus reflected in front of the slab"}, false,
                &poyntingGrid);
    vectorField("energy/velocity", "energy transport velocity", "energy_velocity", "m/s", emSolver, vZ,
                {"S / w: the speed at which the time-averaged energy moves; below the speed of light in the medium wherever the wave is "
                 "partly standing"},
                false);
    for (const auto& f : out.fields)
        if (Status st = f.validate(); !st)
            return R::failure(f.id + ": " + st.message());

    // Tracers along the Poynting vector at the energy velocity, released below the slab.
    const vis::FieldDataset& velocity = out.fields.back();
    std::vector<Vec3> seeds;
    for (int k = 0; k < o.tracerLines; ++k)
        seeds.push_back(grid.origin + Vec3(place.width * (k + 0.5) / o.tracerLines, 0.0, 0.25 * step));
    vis::FlowOptions flow;
    flow.direction = vis::FlowDirection::Forward;
    flow.step = 0.25 * step;
    flow.integrator = vis::Integrator::RungeKutta4;
    flow.maximumSteps = 200000;
    auto lines = vis::streamlines(velocity, 0, seeds, flow);
    if (!lines)
        return R::failure("the tracers' lines: " + lines.message());
    double slowest = 0.0;
    for (const auto& l : lines.value().lines)
        if (!l.timeOfFlight.empty())
            slowest = std::max(slowest, l.timeOfFlight.back() - l.timeOfFlight.front());
    if (!(slowest > 0.0)) {
        std::string why;
        for (const auto& l : lines.value().lines)
            why += " [" + std::to_string(l.points.size()) + " points, ends " + std::string(vis::toString(l.forwardEnd)) + "/" + std::string(vis::toString(l.backwardEnd)) + "]";
        return R::failure("the energy does not cross the plane: no tracer moves" + why);
    }
    auto tracers = vis::streamlineTracers(lines.value(), velocity.id, o.tracersPerLine, o.tracerFrames, slowest / o.tracerFrames);
    if (!tracers)
        return R::failure(tracers.message());
    out.tracers = tracers.take();
    out.tracers.id = "energy/tracers";
    out.tracers.name = "the wave's energy, moving at its transport velocity";
    out.tracers.representation = "tracer";
    out.tracers.metadata.time.origin = "the start of the loop; the times are the energy's own (nanoseconds), to be played slowed down";
    out.loopSeconds = slowest;

    // Powers and the local checks of the junctions.
    const double incident = problem.incidentIntensity * area;
    const double reflected = s.reflectance() * incident, transmitted = s.transmittance() * incident;
    const double drop = (s.poyntingFlux(0.0) - s.poyntingFlux(d)) * area;
    // Simpson's rule over each region (even sample counts), against the flux drop.
    double integral = 0.0, start = 0.0;
    for (const auto& l : problem.layers) {
        const int n = 2 * std::max(400, static_cast<int>(std::ceil(l.thickness / dz)) * 8);
        const double h = l.thickness / n;
        double sum = s.absorbedPowerDensity(start) + s.absorbedPowerDensity(start + l.thickness);
        for (int k = 1; k < n; ++k)
            sum += (k % 2 ? 4.0 : 2.0) * s.absorbedPowerDensity(start + k * h);
        integral += sum * h / 3.0 * area;
        start += l.thickness;
    }
    const double heatSource = source ? source->integral() / (source->support.edges[0].back() - source->support.edges[0].front()) /
                                           (source->support.edges[1].back() - source->support.edges[1].front()) * area
                                     : 0.0;
    double convected = 0.0;
    for (const auto& t : coupled.value().ledger.terms())
        if (heat && t.participant == heat->id && t.kind == multiphysics::TermKind::BoundaryOut)
            convected += t.value;
    out.features["reflectedFraction"] = s.reflectance();
    out.features["transmittedFraction"] = s.transmittance();
    out.features["convertedFraction"] = s.absorptance();
    out.powers = {{"incident", incident},       {"reflected", reflected}, {"transmitted", transmitted}, {"converted", drop},
                  {"heatSource", heatSource}, {"convected", convected}, {"unit", "W"},
                  {"note", "at the steady state; the heat source and the convection are the coupled run's"}};
    const auto check = [&](const std::string& junction, const std::string& from, const std::string& to, double given, double received, const std::string& detail) {
        const double diff = received - given;
        const double tol = o.tolerance * std::max({std::abs(given), std::abs(received), 1e-300});
        out.checks.push_back({{"junction", junction}, {"from", from}, {"to", to}, {"given", given}, {"received", received}, {"difference", diff},
                              {"tolerance", tol}, {"unit", "W"}, {"status", std::abs(diff) <= tol ? "within" : "exceeded"}, {"detail", detail},
                              {"local", true}});
    };
    check("incident wave -> slab", "the incident wave", "the wave in the slab", incident - reflected - transmitted, drop,
          "what the wave brings in, less what is reflected and transmitted, against the Poynting vector's drop across the slab");
    check("wave -> material", "the Poynting vector's drop", "the converted power density", drop, integral,
          "the flux the wave loses across the slab against the volume integral of the power density it converts (Simpson's rule)");
    if (source)
        check("material -> heat", "the converted power", "the coupled run's heat source", integral, heatSource,
              "the exact solution's converted power against the heat source the thermal participant received (its own cells)");
    if (heat && source && heat->settings.value("transient", false) == false)
        check("heat -> outside", "the heat source", "convection at the faces", heatSource, convected,
              "at the steady state everything the material receives leaves by convection at its faces");
    out.placement = {{"origin", {grid.origin.x(), grid.origin.y(), grid.origin.z()}}, {"width", place.width}, {"height", height}, {"object", place.object},
                     {"min", {grid.origin.x(), grid.origin.y(), grid.origin.z()}},
                     {"max", {grid.origin.x() + place.width, grid.origin.y(), grid.origin.z() + height}},
                     {"incidentFace", place.z0}, {"exitFace", place.z0 + d}, {"step", step}};
    out.notes.push_back("the wave arrives from -z (below the slab in the world) and leaves through +z");
    out.notes.push_back("the scene shows the steady state: the heating's history is the accounting study's");
    (void)context;
    return out;
}

json accountingJunctions(const json& result)
{
    json out = json::array();
    const double relative = result.value("tolerances", json::object()).value("relative", 1e-6);
    const json ledger = result.value("ledger", json::object());
    std::set<std::string> external;
    for (const json& e : ledger.value("entities", json::array())) {
        const std::string kind = e.value("kind", std::string());
        if (kind == "source" || kind == "sink" || kind == "environment")
            external.insert(e.value("id", std::string()));
    }
    // Every internal transfer: what its source gave and what its destination received.
    for (const json& x : ledger.value("exchanges", json::array())) {
        const std::string from = x.value("from", std::string()), to = x.value("to", std::string());
        if (external.contains(from) || external.contains(to) || from.rfind("outside:", 0) == 0 || to.rfind("outside:", 0) == 0 || !x.contains("amount"))
            continue;
        const double received = x.value("amount", 0.0), given = x.value("sourceAmount", received);
        const double tol = relative * std::max({std::abs(given), std::abs(received), 1e-300});
        out.push_back({{"junction", from + " -> " + to},
                       {"kind", "transfer"},
                       {"mechanism", x.value("mechanism", std::string())},
                       {"from", from},
                       {"to", to},
                       {"given", given},
                       {"received", received},
                       {"difference", received - given},
                       {"tolerance", tol},
                       {"unit", x.value("unit", std::string())},
                       {"status", std::abs(received - given) <= tol ? "within" : "exceeded"},
                       {"detail", x.contains("sourceAmount") ? "the source's integral against the destination's (the transfer's mapping)"
                                                             : "one amount: given as received"}});
    }
    // Every participant's own balance (a coupled physical system).
    const json audit = result.value("engineAudit", json::object());
    const double auditTol = audit.value("tolerance", relative);
    for (const json& p : audit.value("participants", json::array())) {
        const double in = p.value("input", 0.0) + p.value("transferIn", 0.0);
        const double outgoing = p.value("boundaryOut", 0.0) + p.value("transferOut", 0.0) + p.value("dissipated", 0.0) + p.value("stored", 0.0);
        const double tol = auditTol * std::max({std::abs(in), std::abs(outgoing), 1e-300});
        const double residual = in - outgoing;
        out.push_back({{"junction", p.value("participant", std::string())},
                       {"kind", "participant"},
                       {"mechanism", p.value("domain", std::string()) + " participant's own balance"},
                       {"from", "in (input and transfers in)"},
                       {"to", "out (boundaries, transfers out, dissipated, stored)"},
                       {"given", in},
                       {"received", outgoing},
                       {"difference", -residual},
                       {"tolerance", tol},
                       {"unit", audit.value("mode", std::string()).find("(J)") != std::string::npos ? "J" : "W"},
                       {"status", std::abs(residual) <= tol ? "within" : "exceeded"},
                       {"detail", "solver residual " + fixed(p.value("solverResidual", 0.0)) + "; the participant's residual " + fixed(p.value("residual", 0.0))}});
    }
    return out;
}

}  // namespace resonant::coupling
