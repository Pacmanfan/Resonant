#include "coupling/ProgrammableVisualization.h"

#include "coupling/ProgrammableManufacturing.h"
#include "mechanics/Analyses.h"
#include "programmable/Configurations.h"
#include "programmable/Connectivity.h"
#include "programmable/TransitionPlanning.h"
#include "visualization/DatasetJson.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace resonant::coupling {

namespace vis = visualization;
using namespace programmable;
using nlohmann::json;

namespace {

void common(vis::Metadata& m, const std::string& solver, const std::string& resolution)
{
    m.sourceSolver = solver;
    m.declareUnknown("source-result", "computed for the scene; not stored as a project result");
    m.declareUnknown("uncertainty", "the model states no error estimate of each value (its limitations are in the assumptions)");
    m.resolution = resolution;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
}

Result<vis::FieldDataset> checked(vis::FieldDataset d)
{
    if (Status s = d.validate(); !s)
        return Result<vis::FieldDataset>::failure(d.id + ": " + s.message());
    return d;
}

// The shaped components' triangles at their poses, one region per component.
struct Mesh {
    std::shared_ptr<std::vector<Vec3>> points = std::make_shared<std::vector<Vec3>>();
    vis::CellMesh cells;
    std::vector<std::string> components;
    std::vector<std::pair<std::size_t, std::size_t>> pointRange;  // per component: first point, count
};

Mesh meshOf(const Structure& s, const std::map<std::string, Mat4>& poses)
{
    Mesh m;
    for (const programmable::Component& c : s.components) {
        if (c.shape.kind == ShapeKind::None)
            continue;
        const geometry::NamedSolid solid = shapeSolid(c.shape, poses.at(c.id), c.id, 16);
        const auto first = static_cast<std::uint32_t>(m.points->size());
        m.points->insert(m.points->end(), solid.positions.begin(), solid.positions.end());
        m.pointRange.push_back({first, solid.positions.size()});
        const auto region = static_cast<std::int32_t>(m.components.size());
        m.components.push_back(c.id);
        for (const auto& t : solid.triangles) {
            m.cells.addCell(vis::CellType::Triangle, {first + t[0], first + t[1], first + t[2]});
            m.cells.cellRegion.push_back(region);
        }
    }
    m.cells.points = m.points;
    return m;
}

std::shared_ptr<const vis::Geometry> geometryOf(Mesh& m, const Structure& s)
{
    vis::Geometry g = vis::Geometry::ofMesh(m.cells);
    for (const std::string& id : m.components) {
        const programmable::Component* c = s.component(id);
        g.regions.push_back({id, c->name.empty() ? id : c->name, c->material.reference});
    }
    return std::make_shared<const vis::Geometry>(std::move(g));
}

}  // namespace

Result<vis::FieldDataset> configurationGeometry(const Structure& s, const ConfigurationState& state, const std::string& label)
{
    auto poses = worldPoses(s, state);
    if (!poses)
        return Result<vis::FieldDataset>::failure(poses.message());
    Mesh m = meshOf(s, poses.value());
    if (m.components.empty())
        return Result<vis::FieldDataset>::failure("no component has a shape");
    vis::FieldDataset d;
    d.id = "geometry:" + label;
    d.name = "Components in " + label;
    d.geometry = geometryOf(m, s);
    d.association = vis::Association::Cell;
    common(d.metadata, "programmable.kinematics (forward kinematics of the joint tree)",
           std::to_string(m.cells.types.size()) + " triangles of " + std::to_string(m.components.size()) + " components");
    d.metadata.quantity = {"service_state", "in service (0) or stowed (1)", "1"};
    d.metadata.interpolation = vis::Interpolation::CellConstant;
    d.metadata.time.meaning = "the state " + label + " (geometry revision " + geometryRevision(s, state) + ")";
    d.metadata.spacing = d.geometry->characteristicSpacing();
    d.categories = {"in service", "stowed"};
    std::vector<double> stowed;
    for (std::int32_t r : m.cells.cellRegion)
        stowed.push_back(state.stowed.count(m.components[static_cast<std::size_t>(r)]) ? 1.0 : 0.0);
    d.frames.push_back({0.0, {vis::ValueView::own(std::move(stowed))}});
    d.metadata.assumptions = {"occupied shapes (box, sphere, capsule, cylinder) as faceted surfaces of 16 segments"};
    return checked(std::move(d));
}

Result<vis::FieldDataset> connectivityDataset(const Structure& s, const ConfigurationState& state, const std::string& label)
{
    using R = Result<vis::FieldDataset>;
    auto poses = worldPoses(s, state);
    auto graph = connectivity(s, state);
    if (!poses || !graph)
        return R::failure(poses ? graph.message() : poses.message());
    auto world = [&](const std::string& id, const Vec3& local) -> Vec3 {
        if (id == kGround)
            return local;
        const Mat4& p = poses.value().at(id);
        return p.topLeftCorner<3, 3>() * local + p.topRightCorner<3, 1>();
    };
    auto points = std::make_shared<std::vector<Vec3>>();
    vis::CellMesh cells;
    std::vector<double> engagement;
    const std::vector<std::string> categories{"joint", "disconnected", "contact", "compliant", "rigid", "controlled"};
    auto categoryOf = [&](const std::string& e) {
        if (e == "fixed" || e == "revolute" || e == "prismatic")
            return 0.0;
        return static_cast<double>(std::find(categories.begin(), categories.end(), e) - categories.begin());
    };
    for (const GraphEdge& e : graph.value().edges) {
        Vec3 a, b;
        if (e.kind == "joint") {
            const Joint* j = s.joint(e.id);
            const Mat4 frame = (j->parent == kGround ? Mat4::Identity() : poses.value().at(j->parent)) * j->anchor.matrix();
            a = j->parent == kGround ? frame.topRightCorner<3, 1>() : Vec3(poses.value().at(j->parent).topRightCorner<3, 1>());
            b = frame.topRightCorner<3, 1>();
            if ((a - b).norm() < 1e-12)
                b = poses.value().at(j->child).topRightCorner<3, 1>();
        } else {
            const Connection* c = s.connection(e.id);
            a = world(c->a, c->pointA);
            b = world(c->b, c->pointB);
            if ((a - b).norm() < 1e-12)  // coincident attachment points: draw from the components' origins
                a = c->a == kGround ? a : Vec3(poses.value().at(c->a).topRightCorner<3, 1>());
        }
        const auto first = static_cast<std::uint32_t>(points->size());
        points->push_back(a);
        points->push_back(b);
        cells.addCell(vis::CellType::Line, {first, first + 1});
        engagement.push_back(categoryOf(e.engagement));
    }
    if (engagement.empty())
        return R::failure("the structure has no joint or connection");
    cells.points = points;
    vis::FieldDataset d;
    d.id = "connectivity:" + label;
    d.name = "Joints and connections in " + label;
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(cells)));
    d.association = vis::Association::Cell;
    common(d.metadata, "programmable.connectivity (the connection states of the configuration)", std::to_string(engagement.size()) + " edges");
    d.metadata.quantity = {"engagement", "engagement", "1"};
    d.metadata.interpolation = vis::Interpolation::CellConstant;
    d.metadata.time.meaning = "the state " + label + " (topology revision " + topologyRevision(s, state) + ")";
    d.metadata.assumptions = {"graph connectivity: not a stiffness or a transmission"};
    d.categories = categories;
    d.frames.push_back({0.0, {vis::ValueView::own(std::move(engagement))}});
    return checked(std::move(d));
}

Result<vis::FieldDataset> transitionMotion(const Structure& s, const TransitionResult& t, int frames)
{
    using R = Result<vis::FieldDataset>;
    if (t.states.empty())
        return R::failure("the transition has no sampled motion");
    auto start = worldPoses(s, t.states.front());
    if (!start)
        return R::failure(start.message());
    Mesh m = meshOf(s, start.value());
    if (m.components.empty())
        return R::failure("no component has a shape");
    vis::FieldDataset d;
    d.id = "transition:" + t.plan.from + "->" + t.plan.to;
    d.name = "Motion " + t.plan.from + " -> " + t.plan.to;
    d.geometry = geometryOf(m, s);
    d.association = vis::Association::Point;
    d.layout = vis::ComponentLayout::vector();
    common(d.metadata, "programmable.transition (" + t.fidelity + ")", std::to_string(t.states.size()) + " sampled states");
    d.metadata.quantity = {"displacement", "displacement from the start", "m"};
    d.metadata.time.kind = vis::TimeKind::Series;
    d.metadata.time.origin = "simulated time of the transition (its plan's start)";
    d.metadata.assumptions = {"the modelled trajectory: each frame is a sampled state of the simulated transition, not an interpolation between the end states",
                              "rigid components"};
    const std::size_t K = t.states.size();
    const int n = std::max(2, std::min<int>(frames, static_cast<int>(K)));
    for (int f = 0; f < n; ++f) {
        const std::size_t k = static_cast<std::size_t>(std::lround(static_cast<double>(f) * (K - 1) / (n - 1)));
        auto poses = placeComponents(s, t.states[k]);
        if (!poses)
            return R::failure(poses.message());
        std::vector<double> ux, uy, uz;
        for (std::size_t c = 0; c < m.components.size(); ++c) {
            const Mat4 relative = poses.value().at(m.components[c]) * start.value().at(m.components[c]).inverse();
            for (std::size_t p = m.pointRange[c].first; p < m.pointRange[c].first + m.pointRange[c].second; ++p) {
                const Vec3 x = (*m.points)[p];
                const Vec3 moved = relative.topLeftCorner<3, 3>() * x + relative.topRightCorner<3, 1>();
                ux.push_back(moved.x() - x.x());
                uy.push_back(moved.y() - x.y());
                uz.push_back(moved.z() - x.z());
            }
        }
        d.frames.push_back({t.time[k] - t.time.front(), {vis::ValueView::own(std::move(ux)), vis::ValueView::own(std::move(uy)), vis::ValueView::own(std::move(uz))}});
    }
    return checked(std::move(d));
}

Result<vis::FieldDataset> waveField(const Structure& s, const ConfigurationState& state, const WaveSettings& settings, double frequency,
                                    int samples)
{
    using R = Result<vis::FieldDataset>;
    auto model = waveModel(s, state, settings);
    if (!model)
        return R::failure(model.message());
    auto point = acoustics::solveNetwork(model.value().network, frequency);
    if (!point)
        return R::failure(point.message());
    auto poses = worldPoses(s, state);
    auto points = std::make_shared<std::vector<Vec3>>();
    vis::CellMesh cells;
    std::vector<std::complex<double>> pressure;
    for (const auto& [channel, index] : model.value().ductOf) {
        const acoustics::Duct& duct = model.value().network.ducts[index];
        const std::vector<Complex> p = acoustics::ductPressure(model.value().network, point.value(), index, samples);
        const Mat4& pose = poses.value().at(channel);
        const auto first = static_cast<std::uint32_t>(points->size());
        for (int i = 0; i < samples; ++i) {
            const double x = -duct.length / 2 + duct.length * i / (samples - 1);
            points->push_back(pose.topLeftCorner<3, 3>() * Vec3(x, 0, 0) + pose.topRightCorner<3, 1>());
            pressure.push_back(p[static_cast<std::size_t>(i)]);
            if (i > 0)
                cells.addCell(vis::CellType::Line, {first + static_cast<std::uint32_t>(i - 1), first + static_cast<std::uint32_t>(i)});
        }
    }
    cells.points = points;
    vis::FieldDataset d;
    d.id = "wave:" + std::to_string(frequency);
    d.name = "Pressure along the channels at " + std::to_string(frequency) + " Hz";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(cells)));
    d.association = vis::Association::Point;
    d.complex = true;
    common(d.metadata, "acoustics.duct-network (plane-wave network of one configuration)",
           std::to_string(samples) + " samples along each of " + std::to_string(model.value().ductOf.size()) + " channels");
    d.metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    d.metadata.time.kind = vis::TimeKind::Harmonic;
    d.metadata.time.frequencyHz = frequency;
    d.metadata.time.phaseConvention = "e^{+j omega t}";
    d.metadata.time.amplitude = "peak";
    d.metadata.spacing = d.geometry->characteristicSpacing();
    d.metadata.assumptions = {"plane waves: one value across each channel's section", "for an incident wave of the source port's amplitude"};
    for (const std::string& w : point.value().warnings)
        d.metadata.assumptions.push_back(w);
    d.frames.push_back({0.0, {vis::ValueView::own(std::move(pressure))}});
    return checked(std::move(d));
}

Result<std::vector<vis::FieldDataset>> structuralDatasets(const Structure& s, const ConfigurationState& state, const MaterialLibrary& materials,
                                                          const LoadCase& load, const FrameSettings& frame)
{
    using R = Result<std::vector<vis::FieldDataset>>;
    auto fm = frameModel(s, state, materials, frame);
    if (!fm)
        return R::failure(fm.message());
    StructuralSettings settings;
    settings.frame = frame;
    settings.modes = 0;
    settings.buckling = false;
    const mechanics::StructuralModel& model = fm.value().model;
    const mechanics::SystemMatrices system = mechanics::assemble(model);
    std::vector<mechanics::ForceInput> forces;
    auto poses = worldPoses(s, state);
    for (const PointLoad& p : load.loads) {
        auto it = fm.value().nodesOf.find(p.component);
        if (it == fm.value().nodesOf.end() || p.force.norm() == 0)
            continue;
        const Vec3 at = poses.value().at(p.component).topLeftCorner<3, 3>() * p.point + poses.value().at(p.component).topRightCorner<3, 1>();
        const std::size_t node = mechanics::nearestNode(model, at);
        mechanics::ForceInput f;
        f.pattern = mechanics::forcePattern(model, node, p.force.normalized());
        f.amplitude = p.force.norm();
        forces.push_back(std::move(f));
    }
    auto st = mechanics::solveStatic(model, system, forces);
    if (!st)
        return R::failure("the configuration does not carry the load case: " + st.message());
    auto points = std::make_shared<const std::vector<Vec3>>(model.nodes);
    vis::CellMesh cells;
    cells.points = points;
    std::vector<double> stress;
    for (const mechanics::Element& e : model.elements) {
        cells.addCell(vis::CellType::Line, {static_cast<std::uint32_t>(e.nodes[0]), static_cast<std::uint32_t>(e.nodes[1])});
        stress.push_back(mechanics::elementStress(model, e, st.value().displacement).maxNormal);
    }
    auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(cells)));
    std::vector<double> ux, uy, uz;
    for (std::size_t n = 0; n < model.nodes.size(); ++n) {
        const Vec3 u = model.translation(st.value().displacement, n);
        ux.push_back(u.x());
        uy.push_back(u.y());
        uz.push_back(u.z());
    }
    std::vector<vis::FieldDataset> out(2);
    vis::FieldDataset& disp = out[0];
    disp.id = "displacement:" + load.name;
    disp.name = "Displacement under " + load.name;
    disp.geometry = geometry;
    disp.layout = vis::ComponentLayout::vector();
    common(disp.metadata, "mechanics.frame (Euler-Bernoulli frame model of the configuration)", std::to_string(model.elements.size()) + " frame elements");
    disp.metadata.quantity = {"displacement", "displacement", "m"};
    disp.metadata.spacing = geometry->characteristicSpacing();
    disp.metadata.assumptions = {"linear static response of the configuration's frame model", "physical amplitude: a display that exaggerates it says by how much"};
    disp.frames.push_back({0.0, {vis::ValueView::own(std::move(ux)), vis::ValueView::own(std::move(uy)), vis::ValueView::own(std::move(uz))}});
    vis::FieldDataset& sig = out[1];
    sig.id = "stress:" + load.name;
    sig.name = "Largest member stress under " + load.name;
    sig.geometry = geometry;
    sig.association = vis::Association::Cell;
    common(sig.metadata, disp.metadata.sourceSolver, disp.metadata.resolution);
    sig.metadata.quantity = {"stress", "largest normal stress (axial + bending at the extreme fibre)", "Pa"};
    sig.metadata.interpolation = vis::Interpolation::CellConstant;
    sig.metadata.spacing = geometry->characteristicSpacing();
    sig.metadata.assumptions = {"at either end of each element; torsional shear not included"};
    sig.frames.push_back({0.0, {vis::ValueView::own(std::move(stress))}});
    for (vis::FieldDataset& d : out)
        if (Status v = d.validate(); !v)
            return R::failure(d.id + ": " + v.message());
    return out;
}

std::vector<vis::FieldDataset> transitionSeries(const TransitionResult& t)
{
    std::vector<vis::FieldDataset> out;
    if (t.time.size() < 2)
        return out;
    vis::SampledAxis axis;
    axis.quantity = {"time", "simulated time of the transition", "s"};
    std::vector<double> times;
    for (double x : t.time)
        times.push_back(x - t.time.front());
    axis.count = times.size();
    axis.values = vis::ValueView::own(std::move(times));
    auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(axis));
    auto series = [&](const std::string& id, const std::string& name, const std::string& unit, std::vector<double> values) {
        vis::FieldDataset d;
        d.id = id;
        d.name = name;
        d.geometry = geometry;
        common(d.metadata, "programmable.transition (" + t.fidelity + ")", std::to_string(t.time.size()) + " samples");
        d.metadata.quantity = {id, name, unit};
        d.metadata.time.meaning = "a record over the transition on its time axis";
        d.metadata.interpolation = vis::Interpolation::Linear;
        d.frames.push_back({0.0, {vis::ValueView::own(std::move(values))}});
        if (d.validate())
            out.push_back(std::move(d));
    };
    std::vector<double> work(t.time.size(), 0.0), electrical(t.time.size(), 0.0);
    for (const ActuatorHistory& a : t.actuators) {
        series("position:" + a.mechanism, a.mechanism + " position", a.motionUnit, a.position);
        series("force:" + a.mechanism, a.mechanism + " force", a.forceUnit, a.force);
        series("power:" + a.mechanism, a.mechanism + " mechanical power", "W", a.power);
        for (std::size_t k = 1; k < t.time.size(); ++k) {
            const double dt = t.time[k] - t.time[k - 1];
            work[k] += 0.5 * (a.power[k] + a.power[k - 1]) * dt;
            electrical[k] += 0.5 * (a.electricalPower[k] + a.electricalPower[k - 1]) * dt;
        }
    }
    // Cumulative sums.
    for (std::size_t k = 1; k < work.size(); ++k) {
        work[k] += work[k - 1];
        electrical[k] += electrical[k - 1];
    }
    series("energy:work", "cumulative actuator work", "J", work);
    series("energy:electrical", "cumulative electrical input", "J", electrical);
    return out;
}

const ProgrammableSceneItem* ProgrammableScene::find(const std::string& id) const
{
    for (const ProgrammableSceneItem& i : items)
        if (i.id == id)
            return &i;
    return nullptr;
}

json ProgrammableScene::toJson(bool values) const
{
    json items_ = json::array();
    for (const ProgrammableSceneItem& i : items) {
        json j{{"domain", i.domain}, {"id", i.id}, {"title", i.title}, {"presentation", i.presentation},
               {"quantity", i.dataset.metadata.quantity.name}, {"unit", i.dataset.metadata.quantity.unit},
               {"frames", i.dataset.frameCount()}, {"provenance", std::string(vis::toString(i.dataset.metadata.provenance))},
               {"assumptions", i.dataset.metadata.assumptions}};
        if (values)
            j["dataset"] = vis::toJson(i.dataset);
        items_.push_back(std::move(j));
    }
    return {{"items", items_}, {"notes", notes}};
}

Result<ProgrammableScene> programmableScene(const Structure& s, const ProgrammableSceneOptions& o)
{
    using R = Result<ProgrammableScene>;
    ProgrammableScene scene;
    std::vector<std::string> ids = o.configurations;
    if (ids.empty())
        for (const Configuration& c : s.configurations)
            ids.push_back(c.id);
    for (const std::string& id : ids) {
        const Configuration* c = s.configuration(id);
        if (!c)
            return R::failure(id + " is not a configuration");
        auto g = configurationGeometry(s, c->state, id);
        if (g)
            scene.items.push_back({"geometry", g.value().id, "Configuration " + id, "surface", g.take()});
        else
            scene.notes.push_back(id + ": no geometry: " + g.message());
        auto k = connectivityDataset(s, c->state, id);
        if (k)
            scene.items.push_back({"connectivity", k.value().id, "Connections in " + id, "lines", k.take()});
        if (o.wave && o.frequencyHz > 0) {
            auto w = waveField(s, c->state, *o.wave, o.frequencyHz);
            if (w) {
                vis::FieldDataset d = w.take();
                d.id = "wave:" + id;
                scene.items.push_back({"wave", d.id, "Pressure in " + id, "line plot along the channels", std::move(d)});
            } else {
                scene.notes.push_back(id + ": no wave field: " + w.message());
            }
        }
        if (o.materials && o.load) {
            auto m = structuralDatasets(s, c->state, *o.materials, *o.load, o.frame);
            if (m) {
                for (vis::FieldDataset& d : m.value()) {
                    d.id += "@" + id;
                    scene.items.push_back({"mechanical", d.id, d.name + " in " + id, d.layout.rank == 1 ? "deformed geometry" : "colored lines", std::move(d)});
                }
            } else {
                scene.notes.push_back(id + ": no structural datasets: " + m.message());
            }
        }
    }
    if (o.transition) {
        auto plan = planTransition(s, o.transition->first, o.transition->second);
        if (!plan)
            return R::failure(plan.message());
        auto t = simulateTransition(s, plan.value());
        if (!t)
            return R::failure(t.message());
        auto motion = transitionMotion(s, t.value());
        if (motion)
            scene.items.push_back({"transition", motion.value().id, "The modelled transition", "deformed geometry", motion.take()});
        for (vis::FieldDataset& d : transitionSeries(t.value())) {
            const std::string domain = d.id.rfind("energy:", 0) == 0 ? "energy" : "actuation";
            scene.items.push_back({domain, d.id, d.name, "plot", std::move(d)});
        }
        if (!t.value().feasible)
            scene.notes.push_back("the transition is not feasible: " + (t.value().reasons.empty() ? std::string() : t.value().reasons.front()));
    }
    return scene;
}

}  // namespace resonant::coupling
