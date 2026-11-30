#include "coupling/ElectricBellVisualization.h"

#include "coupling/VisualizationAdapters.h"
#include "visualization/FrameTransform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace resonant::coupling {

namespace vis = visualization;
using nlohmann::json;
using vis::FieldDataset;
using vis::ValueView;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr const char* kConvention = "e^{+j omega t}";
constexpr const char* kSolver = "coupling.electric-bell";

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

template <typename T>
std::shared_ptr<const void> keep(const std::shared_ptr<T>& p)
{
    return std::static_pointer_cast<const void>(p);
}

Result<FieldDataset> checked(FieldDataset d)
{
    if (Status s = d.validate(); !s)
        return Result<FieldDataset>::failure(d.name + ": " + s.message());
    return d;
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

vis::RigidTransform transformOf(const BellSpatialFrame& f)
{
    vis::RigidTransform t;
    t.rotation = f.rotation;
    t.translation = f.origin;
    return t;
}

// The resonator's mesh in its body frame: the solver's nodes in place, one region per layer,
// the electrode's outline as a feature.
std::shared_ptr<const vis::Geometry> bodyGeometry(const std::shared_ptr<const BellSpatialResult>& r, const ElectricBellSystem& system)
{
    const mechanics::StructuralModel& model = r->mesh.structure;
    vis::CellMesh mesh;
    mesh.points = std::shared_ptr<const std::vector<Vec3>>(r, &model.nodes);
    for (const mechanics::Element& e : model.elements) {
        std::vector<std::uint32_t> nodes(e.nodes.size());
        for (size_t k = 0; k < e.nodes.size(); ++k)
            nodes[k] = static_cast<std::uint32_t>(e.nodes[k]);
        mesh.addCell(e.nodes.size() == 20 ? vis::CellType::Hexa20 : vis::CellType::Hexa, nodes);
    }
    for (int l : r->mesh.elementLayer)
        mesh.cellRegion.push_back(l);
    vis::Geometry g = vis::Geometry::ofMesh(std::move(mesh));
    for (size_t l = 0; l < system.resonator.layers.size(); ++l) {
        const BellLayer& layer = system.resonator.layers[l];
        g.regions.push_back({"layer-" + std::to_string(l), layer.name, layer.material});
    }
    // The outer electrode of the transducer layer: its outline on the layer's outer face.
    if (!system.transducers.empty()) {
        const BellTransducer& t = system.transducers.front();
        double z = 0.0;
        for (int l = 0; l <= t.layer && size_t(l) < system.resonator.layers.size(); ++l)
            z += system.resonator.layers[size_t(l)].thickness;
        const double L = system.resonator.length, W = system.resonator.width;
        const double x0 = t.electrodeStart * L, x1 = t.electrodeEnd * L;
        vis::Feature f;
        f.kind = vis::FeatureKind::Outline;
        f.id = "electrode-outer";
        f.label = "outer electrode";
        f.description = "the transducer layer's outer electrode, wired to the load terminal (the inner one is grounded)";
        const Vec3 a(x0, 0, z), b(x1, 0, z), c(x1, W, z), d(x0, W, z);
        f.segments = {{a, b}, {b, c}, {c, d}, {d, a}};
        g.features.push_back(f);
    }
    return std::make_shared<const vis::Geometry>(std::move(g));
}

void spatialCommon(vis::Metadata& m, const BellSpatialResult& r, const vis::Geometry& g)
{
    m.sourceSolver = std::string(kSolver) + ".spatial (mechanics/PiezoelectricSolid, 20-node coupled elements)";
    m.declareUnknown("source-result", "the spatially resolved solution is computed for the scene and not stored as a project result");
    m.frame = "bell-body";
    m.time.kind = vis::TimeKind::Harmonic;
    m.time.frequencyHz = r.frequency;
    m.time.phaseConvention = kConvention;
    m.time.amplitude = "peak";
    m.spacing = g.characteristicSpacing();
    m.resolution = std::to_string(r.elements) + " 20-node elements, " + std::to_string(r.nodes) + " nodes";
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "the finite-element solution states no error estimate; its narrow-beam comparison is documented (docs/physics/ELECTRIC_BELL.md)");
    m.assumptions = r.assumptions;
    m.assumptions.insert(m.assumptions.begin(), std::string("fidelity: ") + std::string(fidelityStatement(r.fidelity)));
}

Result<FieldDataset> inWorld(FieldDataset d, const BellSpatialFrame& frame)
{
    auto valid = checked(std::move(d));
    if (!valid)
        return valid;
    return vis::transformDataset(valid.value(), transformOf(frame), "world");
}

// One component of every element field, wrapped in place.
ValueView elementComponent(const std::shared_ptr<const BellSpatialResult>& r, const std::vector<mechanics::PiezoElementField>& fields,
                           const std::complex<double>* first)
{
    return ValueView::wrap(keep(r), first, fields.size(), static_cast<std::ptrdiff_t>(sizeof(mechanics::PiezoElementField)));
}

FieldDataset axisSeries(const std::shared_ptr<const vis::Geometry>& axis, const std::string& id, const std::string& name, const std::string& unit,
                        std::vector<double> values, const std::string& origin)
{
    FieldDataset d;
    d.id = id;
    d.name = name;
    d.geometry = axis;
    vis::Metadata& m = d.metadata;
    m.sourceSolver = std::string(kSolver) + ".transient (fourth-order Runge-Kutta of the coupled chain)";
    m.declareUnknown("source-result", "the transient is computed for the scene and not stored as a project result");
    m.quantity = {id, name, unit};
    m.time.kind = vis::TimeKind::Static;
    m.time.meaning = "a record over the run on its time axis, " + origin;
    m.spacing = 0.0;
    m.declareUnknown("resolution", "the time step and the kept samples are stated in the assumptions");
    m.interpolation = vis::Interpolation::Linear;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "the run states its energy-balance residual, not an uncertainty of each value");
    d.frames.push_back({0.0, {ValueView::own(std::move(values))}});
    return d;
}

void add(BellScene& scene, const char* domain, const std::string& id, const std::string& title, const char* presentation, FieldDataset d)
{
    d.id = id;
    if (d.name.empty())
        d.name = title;
    scene.items.push_back({domain, id, title, presentation, std::move(d)});
}

}  // namespace

acoustics::GridFrame bellSceneGrid(const ElectricBellSystem& system, int samples)
{
    const BellResonator& r = system.resonator;
    const Vec3 a = r.axis.normalized(), n = r.normal.normalized(), across = n.cross(a);
    // Along the axis and across: the face and the source, with a margin of half the larger span.
    const Vec3 source = system.source.model == "plane-wave" ? r.faceCentre() + 0.25 * n : system.source.position;
    const Vec3 rel = source - r.position;
    double along0 = std::min(0.0, rel.dot(a)), along1 = std::max(r.length, rel.dot(a));
    double side0 = std::min(-0.5 * r.width, rel.dot(across)), side1 = std::max(0.5 * r.width, rel.dot(across));
    double up1 = std::max(rel.dot(n), r.length);
    const double margin = 0.5 * std::max({along1 - along0, side1 - side0, up1});
    along0 -= margin, along1 += margin, side0 -= margin, side1 += margin, up1 += margin;
    const double up0 = r.mounting == "baffle" ? 0.0 : -margin;
    acoustics::GridFrame g;
    g.origin = r.position + along0 * a + side0 * across + up0 * n;
    g.axisU = (along1 - along0) * a;
    g.axisV = (side1 - side0) * across;
    g.axisW = (up1 - up0) * n;
    g.nu = g.nv = g.nw = std::max(2, samples);
    return g;
}

std::vector<std::string> BellScene::domains() const
{
    std::vector<std::string> out;
    for (const char* d : {"acoustic", "mechanical", "piezoelectric", "electrical", "energy"})
        for (const auto& i : items)
            if (i.domain == d) {
                out.push_back(d);
                break;
            }
    return out;
}

std::vector<const BellSceneItem*> BellScene::ofDomain(const std::string& domain) const
{
    std::vector<const BellSceneItem*> out;
    for (const auto& i : items)
        if (i.domain == domain)
            out.push_back(&i);
    return out;
}

const BellSceneItem* BellScene::find(const std::string& id) const
{
    for (const auto& i : items)
        if (i.id == id)
            return &i;
    return nullptr;
}

json BellScene::toJson() const
{
    json list = json::array();
    for (const auto& i : items) {
        const vis::Metadata& m = i.dataset.metadata;
        list.push_back({{"domain", i.domain},
                        {"id", i.id},
                        {"title", i.title},
                        {"presentation", i.presentation},
                        {"quantity", {{"id", m.quantity.id}, {"name", m.quantity.name}, {"unit", m.quantity.unit}}},
                        {"time", std::string(vis::toString(m.time.kind))},
                        {"frame", m.frame},
                        {"provenance", std::string(vis::toString(m.provenance))},
                        {"interpolation", std::string(vis::toString(m.interpolation))},
                        {"tuples", i.dataset.tupleCount()},
                        {"frames", i.dataset.frameCount()},
                        {"source", m.sourceSolver}});
    }
    auto vec = [](const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); };
    return {{"format", "resonant.electric-bell-scene"},
            {"version", 1},
            {"frequency", {{"value", frequency}, {"unit", "Hz"}}},
            {"times", {{"count", times.size()}, {"end", times.empty() ? 0.0 : times.back()}, {"unit", "s"}}},
            {"snapshotTimes", snapshotTimes},
            {"frame", {{"origin", vec(frame.origin)}, {"normal", vec(Vec3(frame.rotation.col(2)))}}},
            {"domains", domains()},
            {"fidelity", fidelity},
            {"items", list},
            {"assumptions", assumptions}};
}

Result<BellScene> bellScene(const ElectricBellSystem& system, const BellVisualizationOptions& options)
{
    using R = Result<BellScene>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (options.gridSamples < 2 || options.gridSamples > 200 || options.snapshots < 0 || options.snapshots > 400 || options.modes < 0 || options.modes > 6 ||
        options.transientSamples < 2)
        return R::failure("the scene needs 2 to 200 grid samples per axis, up to 400 snapshots, up to 6 modes and at least 2 transient samples");
    BellScene scene;
    const double f = options.frequencyHz > 0.0 ? options.frequencyHz : system.source.frequency;
    scene.frequency = f;
    scene.frame = bellSpatialFrame(system);
    const acoustics::GridFrame grid = options.grid ? *options.grid : bellSceneGrid(system, options.gridSamples);
    std::vector<std::string> fidelities;

    // --- acoustic --------------------------------------------------------------------------
    {
        auto field = bellPressureField(system, f, grid, "sound pressure of the source");
        if (!field)
            return R::failure(field.message());
        auto d = acousticFieldDataset(field.value());
        if (!d)
            return R::failure(d.message());
        add(scene, "acoustic", "acoustic.pressure", "Sound pressure (harmonic)", "volume, isosurface, slice, wavefronts (phase), animation at omega t",
            d.take());
    }
    if (options.snapshots > 0 && system.medium.attenuation == 0.0) {
        // From switch-on until the steady field fills the grid: the longest path from the source or its image, and two periods.
        const Vec3 source = system.source.position;
        const Vec3 image = bellImageExcitation(system).position;
        double longest = 0.0;
        for (int w = 0; w < grid.nw; w += std::max(1, grid.nw - 1))
            for (int v = 0; v < grid.nv; v += std::max(1, grid.nv - 1))
                for (int u = 0; u < grid.nu; u += std::max(1, grid.nu - 1)) {
                    const Vec3 x = grid.point(u, v, w);
                    longest = std::max({longest, (x - source).norm(), (x - image).norm()});
                }
        const double span = longest / system.medium.soundSpeed + 2.0 / f;
        auto series = std::make_shared<std::vector<BellPressureSnapshot>>();
        for (int k = 0; k < options.snapshots; ++k) {
            const double t = span * double(k + 1) / double(options.snapshots);
            auto s = bellPressureSnapshot(system, t, grid);
            if (!s)
                return R::failure(s.message());
            scene.snapshotTimes.push_back(t);
            series->push_back(s.take());
        }
        FieldDataset d;
        d.name = "instantaneous sound pressure from switch-on";
        d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(grid)));
        vis::Metadata& m = d.metadata;
        m.sourceSolver = std::string(kSolver) + ".source-field (the source's waveform and its image, travelling at the speed of sound)";
        m.declareUnknown("source-result", "the instants are computed for the scene and not stored as a project result");
        m.quantity = {"acoustic_pressure", "instantaneous acoustic pressure", "Pa"};
        m.time.kind = vis::TimeKind::Series;
        m.time.origin = "time from the source's switch-on";
        m.spacing = d.geometry->characteristicSpacing();
        m.resolution = std::to_string(grid.nu) + " x " + std::to_string(grid.nv) + " x " + std::to_string(grid.nw) + " samples, " +
                       std::to_string(options.snapshots) + " instants";
        m.interpolation = vis::Interpolation::Linear;
        m.computedPrecision = "double (evaluated), stored in single precision";
        m.provenance = vis::Provenance::Computed;
        m.declareUnknown("uncertainty", "the analytical field model states no uncertainty of its values");
        m.assumptions = series->front().assumptions;
        for (const auto& s : *series)
            d.frames.push_back({s.time, {ValueView::wrap(keep(series), s.pressure.data(), s.pressure.size())}});
        d.mask = vis::Mask{ValueView::wrap(keep(series), series->front().calculated.data(), series->front().calculated.size()), true,
                           "behind the baffle or at the source: not calculated"};
        auto ok = checked(std::move(d));
        if (!ok)
            return R::failure(ok.message());
        add(scene, "acoustic", "acoustic.pressure-in-time", "Sound pressure from switch-on (wavefront, then steady)", "volume, slice, animation in time",
            ok.take());
    } else if (options.snapshots > 0) {
        scene.assumptions.push_back("no instants of the field: an attenuating medium has no single delay for a waveform");
    }
    {
        auto in = bellIntensityField(system, f, grid);
        if (!in)
            return R::failure(in.message());
        auto field = std::make_shared<BellIntensityField>(in.take());
        FieldDataset d;
        d.name = "acoustic intensity";
        d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(grid)));
        d.layout = vis::ComponentLayout::vector();
        vis::Metadata& m = d.metadata;
        m.sourceSolver = std::string(kSolver) + ".source-field";
        m.declareUnknown("source-result", "computed for the scene and not stored as a project result");
        m.quantity = {"acoustic_intensity", "time-averaged acoustic intensity", "W/m^2"};
        m.time.kind = vis::TimeKind::Static;
        m.time.meaning = "time-averaged over a period of the steady state at " + number(f) + " Hz";
        m.spacing = d.geometry->characteristicSpacing();
        m.resolution = std::to_string(grid.nu) + " x " + std::to_string(grid.nv) + " x " + std::to_string(grid.nw) + " samples";
        m.interpolation = vis::Interpolation::Linear;
        m.computedPrecision = "double";
        m.provenance = vis::Provenance::Computed;
        m.declareUnknown("uncertainty", "the analytical field model states no uncertainty of its values");
        m.assumptions = field->assumptions;
        vis::FieldFrame frame;
        for (int c = 0; c < 3; ++c)
            frame.components.push_back(ValueView::wrap(keep(field), field->intensity.front().data() + c, field->intensity.size(),
                                                       static_cast<std::ptrdiff_t>(sizeof(Vec3))));
        d.frames.push_back(std::move(frame));
        d.mask = vis::Mask{ValueView::wrap(keep(field), field->calculated.data(), field->calculated.size()), true,
                           "behind the baffle or at the source: not calculated"};
        auto ok = checked(std::move(d));
        if (!ok)
            return R::failure(ok.message());
        add(scene, "acoustic", "acoustic.intensity", "Acoustic intensity (time-averaged)", "vectors, streamlines", ok.take());
    }

    // --- mechanical and piezoelectric: the resonator resolved in space -------------------------
    if (options.spatial3d) {
        auto solved = solveBellSpatial(system, f, options.spatial);
        if (!solved)
            return R::failure("the spatially resolved resonator: " + solved.message());
        auto r = std::make_shared<const BellSpatialResult>(solved.take());
        fidelities.push_back(std::string(toString(r->fidelity)) + " (mechanical and piezoelectric fields)");
        const auto geometry = bodyGeometry(r, system);
        const std::size_t nodes = r->mesh.structure.nodes.size();
        {
            FieldDataset d;
            d.name = "geometry";
            d.geometry = geometry;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {"region", "layer", "1"};
            m.time.kind = vis::TimeKind::Static;
            m.time.frequencyHz = 0.0;
            m.time.phaseConvention.clear();
            m.time.amplitude.clear();
            m.time.meaning = "the undeformed resonator";
            m.interpolation = vis::Interpolation::CellConstant;
            d.association = vis::Association::Cell;
            std::vector<std::int32_t> layer(r->mesh.elementLayer.begin(), r->mesh.elementLayer.end());
            d.frames.push_back({0.0, {ValueView::own(std::move(layer))}});
            for (const auto& l : system.resonator.layers)
                d.categories.push_back(l.name);
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return R::failure(w.message());
            add(scene, "mechanical", "mechanical.geometry", "The resonator, undeformed (layers, electrode outline)", "surface by layer", w.take());
        }
        {
            FieldDataset d;
            d.name = "displacement";
            d.geometry = geometry;
            d.layout = vis::ComponentLayout::vector();
            d.complex = true;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {"displacement", "displacement", "m"};
            m.interpolation = vis::Interpolation::ElementShape;
            m.assumptions.push_back("the physical displacement amplitude at every node (largest " + number(r->maxDisplacement * 1e6) +
                                    " um): a deformed view that scales it must state its scale factor");
            vis::FieldFrame frame;
            for (int c = 0; c < 3; ++c)
                frame.components.push_back(ValueView::wrap(keep(r), r->displacement.data() + c, nodes, 3 * static_cast<std::ptrdiff_t>(sizeof(Complex))));
            d.frames.push_back(std::move(frame));
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return R::failure(w.message());
            add(scene, "mechanical", "mechanical.displacement", "Displacement (harmonic, physical amplitude)", "deformed geometry, vectors, animation at omega t",
                w.take());
        }
        auto cellTensor = [&](const char* id, const char* name, const char* unit, bool strain, const char* title, const char* domain) -> Status {
            FieldDataset d;
            d.name = name;
            d.geometry = geometry;
            d.association = vis::Association::Cell;
            d.layout = vis::ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"}, strain);
            d.complex = true;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {id, name, unit};
            m.interpolation = vis::Interpolation::CellConstant;
            m.assumptions.push_back("at each element's centre, constant over the element: the solver's resolution; nothing is averaged to the nodes");
            vis::FieldFrame frame;
            for (int c = 0; c < 6; ++c)
                frame.components.push_back(elementComponent(r, r->fields, strain ? &r->fields.front().strain(c) : &r->fields.front().stress(c)));
            d.frames.push_back(std::move(frame));
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return Status::failure(w.message());
            add(scene, domain, std::string(domain) + "." + id, title, "tensor glyphs, component or von Mises map", w.take());
            return Status::success();
        };
        if (Status s = cellTensor("strain", "strain", "1", true, "Strain (harmonic, engineering shear)", "mechanical"); !s)
            return R::failure(s.message());
        if (Status s = cellTensor("stress", "stress", "Pa", false, "Stress (harmonic; c^E S - e^T E in the transducer)", "mechanical"); !s)
            return R::failure(s.message());
        {
            // The time-averaged strain energy density 1/4 Re(T . S*) (engineering shear: the Voigt product is the tensor product).
            std::vector<double> density;
            density.reserve(r->fields.size());
            for (const auto& e : r->fields)
                density.push_back(0.25 * std::real(e.stress.dot(e.strain)));  // dot conjugates its first argument: Re(S^H T) = Re(T . S*)
            FieldDataset d;
            d.name = "strain energy density";
            d.geometry = geometry;
            d.association = vis::Association::Cell;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {"strain_energy_density", "time-averaged strain energy density", "J/m^3"};
            m.time.kind = vis::TimeKind::Static;
            m.time.frequencyHz = 0.0;
            m.time.phaseConvention.clear();
            m.time.amplitude.clear();
            m.time.meaning = "time-averaged over a period of the steady state at " + number(r->frequency) + " Hz";
            m.interpolation = vis::Interpolation::CellConstant;
            m.derivation = {"1/4 Re(T . S*) at each element's centre from the harmonic stress and strain"};
            d.frames.push_back({0.0, {ValueView::own(std::move(density))}});
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return R::failure(w.message());
            add(scene, "mechanical", "mechanical.energy-density", "Structural energy distribution (time-averaged strain energy density)", "colour map",
                w.take());
        }
        // The mode shapes of the modal model on the same mesh: w = phi(x / L), u = -(z - z_n) phi'(x / L) / L.
        if (options.modes > 0) {
            auto modal = bellModalModel(system, std::max(1, options.modes));
            if (!modal)
                return R::failure(modal.message());
            const double L = system.resonator.length, zn = modal.value().neutralAxis;
            for (int k = 0; k < options.modes && size_t(k) < modal.value().shapes.size(); ++k) {
                const mechanics::BeamMode& mode = modal.value().shapes[size_t(k)];
                std::vector<double> ux(nodes), uy(nodes, 0.0), uz(nodes);
                for (std::size_t i = 0; i < nodes; ++i) {
                    const Vec3& x = r->mesh.structure.nodes[i];
                    const double s = std::clamp(x.x() / L, 0.0, 1.0);
                    uz[i] = mode.value(s);
                    ux[i] = -(x.z() - zn) * mode.slope(s) / L;
                }
                FieldDataset d;
                d.name = "mode " + std::to_string(k + 1);
                d.geometry = geometry;
                d.layout = vis::ComponentLayout::vector();
                vis::Metadata& m = d.metadata;
                spatialCommon(m, *r, *geometry);
                m.sourceSolver = std::string(kSolver) + ".modal (mechanics/ModalHarvester, Rayleigh-Ritz bending modes)";
                m.quantity = {"mode_shape", "mode shape (unit tip deflection)", "1"};
                m.time.kind = vis::TimeKind::Static;
                m.time.frequencyHz = 0.0;
                m.time.phaseConvention.clear();
                m.time.amplitude.clear();
                m.time.meaning = "bending mode " + std::to_string(k + 1) + " of the modal model at " + number(mode.frequency) +
                                 " Hz (short circuit), normalized to a unit tip deflection: a shape, not an amplitude";
                m.interpolation = vis::Interpolation::ElementShape;
                m.assumptions = modal.value().assumptions;
                m.assumptions.push_back("the narrow-beam mode evaluated at the finite-element nodes (Euler-Bernoulli kinematics through the thickness)");
                d.frames.push_back({0.0, {ValueView::own(std::move(ux)), ValueView::own(std::move(uy)), ValueView::own(std::move(uz))}});
                auto w = inWorld(std::move(d), scene.frame);
                if (!w)
                    return R::failure(w.message());
                add(scene, "mechanical", "mechanical.mode-" + std::to_string(k + 1), "Mode shape " + std::to_string(k + 1) + " (" + number(mode.frequency) + " Hz)",
                    "deformed geometry (scaled shape), animation", w.take());
            }
        }
        // Piezoelectric: the potential at every node, the field quantities in the transducer layer.
        std::vector<std::uint8_t> inLayer;
        inLayer.reserve(r->fields.size());
        for (const auto& e : r->fields)
            inLayer.push_back(e.piezoelectric ? 1 : 0);
        auto layerMask = std::make_shared<const std::vector<std::uint8_t>>(std::move(inLayer));
        {
            FieldDataset d;
            d.name = "electric potential";
            d.geometry = geometry;
            d.complex = true;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {"electric_potential", "electric potential", "V"};
            m.interpolation = vis::Interpolation::ElementShape;
            m.assumptions.push_back("the potential of the piezoelectric layer's nodes (the inner electrode grounded, the outer at the terminal voltage "
                                    "of " + number(std::abs(r->voltage)) + " V); zero at the nodes of the elastic layers, where no potential is solved");
            d.frames.push_back({0.0, {ValueView::wrap(keep(r), r->potential.data(), r->potential.size())}});
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return R::failure(w.message());
            add(scene, "piezoelectric", "piezoelectric.potential", "Electric potential (harmonic)", "colour map on the transducer layer, isolines",
                w.take());
        }
        auto cellVector = [&](const char* id, const char* name, const char* unit, int which, const char* title) -> Status {
            FieldDataset d;
            d.name = name;
            d.geometry = geometry;
            d.association = vis::Association::Cell;
            d.layout = vis::ComponentLayout::vector();
            d.complex = true;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {id, name, unit};
            m.interpolation = vis::Interpolation::CellConstant;
            m.assumptions.push_back("at each element's centre of the transducer layer, constant over the element");
            vis::FieldFrame frame;
            for (int c = 0; c < 3; ++c) {
                const mechanics::PiezoElementField& e = r->fields.front();
                const std::complex<double>* first = which == 0 ? &e.electricField(c) : which == 1 ? &e.electricDisplacement(c) : &e.polarization(c);
                frame.components.push_back(elementComponent(r, r->fields, first));
            }
            d.frames.push_back(std::move(frame));
            d.mask = vis::Mask{ValueView::wrap(keep(layerMask), layerMask->data(), layerMask->size()), true, "outside the piezoelectric layer: no field is solved"};
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return Status::failure(w.message());
            add(scene, "piezoelectric", std::string("piezoelectric.") + id, title, "vectors, colour map of a component", w.take());
            return Status::success();
        };
        if (Status s = cellVector("electric_field", "electric field", "V/m", 0, "Electric field (harmonic)"); !s)
            return R::failure(s.message());
        if (Status s = cellVector("electric_displacement", "electric displacement", "C/m^2", 1, "Electric displacement (harmonic)"); !s)
            return R::failure(s.message());
        if (Status s = cellVector("polarization", "polarization", "C/m^2", 2, "Polarization D - eps0 E (harmonic)"); !s)
            return R::failure(s.message());
        {
            // The charge on the outer electrode: sigma = -D . n (n out of the layer, into the electrode), in the top row of the
            // transducer's elements under the electrode.
            double top = -1e300;
            for (const auto& e : r->fields)
                if (e.piezoelectric)
                    top = std::max(top, e.centre.z());
            const BellTransducer& t = system.transducers.front();
            std::vector<Complex> sigma(r->fields.size(), Complex(0.0, 0.0));
            std::vector<std::uint8_t> onElectrode(r->fields.size(), 0);
            const double tol = 1e-9 * system.resonator.thickness();
            for (size_t i = 0; i < r->fields.size(); ++i) {
                const auto& e = r->fields[i];
                const double s = e.centre.x() / system.resonator.length;
                if (e.piezoelectric && std::abs(e.centre.z() - top) < tol + 0.25 * system.resonator.layers[size_t(t.layer)].thickness / options.spatial.elementsThrough &&
                    s >= t.electrodeStart && s <= t.electrodeEnd) {
                    sigma[i] = -e.electricDisplacement[2];
                    onElectrode[i] = 1;
                }
            }
            FieldDataset d;
            d.name = "charge density on the outer electrode";
            d.geometry = geometry;
            d.association = vis::Association::Cell;
            d.complex = true;
            vis::Metadata& m = d.metadata;
            spatialCommon(m, *r, *geometry);
            m.quantity = {"surface_charge_density", "free charge density on the outer electrode", "C/m^2"};
            m.interpolation = vis::Interpolation::CellConstant;
            m.derivation = {"sigma = -D . n at the centres of the elements next to the outer electrode (n out of the layer)"};
            d.frames.push_back({0.0, {ValueView::own(std::move(sigma))}});
            d.mask = vis::Mask{ValueView::own(std::move(onElectrode)), true, "not next to the outer electrode"};
            auto w = inWorld(std::move(d), scene.frame);
            if (!w)
                return R::failure(w.message());
            add(scene, "piezoelectric", "piezoelectric.charge-density", "Charge distribution on the electrode (harmonic)", "colour map on the electrode",
                w.take());
        }
        for (const auto& a : r->outsideBoundary)
            scene.assumptions.push_back("spatial fields, outside their model: " + a);
    } else {
        scene.assumptions.push_back("no spatially resolved fields: the mechanical and piezoelectric domains are not resolved in space in this scene");
    }

    // --- electrical and energy: the chain in time, and the load response ------------------------
    {
        BellTransientOptions to;
        to.duration = options.transientDuration > 0.0 ? options.transientDuration : 40.0 / f;
        to.samples = options.transientSamples;
        ElectricBellSystem driven = system;
        if (options.frequencyHz > 0.0)
            driven.source.frequency = options.frequencyHz;
        auto run = solveBellTransient(driven, to);
        if (!run)
            return R::failure("the transient: " + run.message());
        const BellTransientResult& t = run.value();
        fidelities.push_back(std::string(toString(t.fidelity)) + " (electrical and energy records)");
        vis::SampledAxis axis;
        axis.quantity = {"time", "time from switch-on", "s"};
        axis.count = t.samples.size();
        std::vector<double> times;
        for (const auto& s : t.samples)
            times.push_back(s.time);
        scene.times = times;
        axis.values = ValueView::own(times);
        const auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(std::move(axis)));
        auto series = [&](double BellTransientSample::* field) {
            std::vector<double> out;
            for (const auto& s : t.samples)
                out.push_back(s.*field);
            return out;
        };
        const std::string origin = "from switch-on at rest (" + std::to_string(t.samples.size()) + " samples, step " + number(t.step) + " s)";
        auto record = [&](const char* domain, const char* id, const char* title, const char* unit, std::vector<double> values) -> Status {
            FieldDataset d = axisSeries(geometry, id, title, unit, std::move(values), origin);
            d.metadata.assumptions = t.assumptions;
            auto ok = checked(std::move(d));
            if (!ok)
                return Status::failure(ok.message());
            add(scene, domain, std::string(domain) + "." + id, title, "plot against time", ok.take());
            return Status::success();
        };
        const double resistance = system.circuit.kind == "open" || system.circuit.kind == "short" || system.circuit.kind == "capacitive" ? 0.0
                                                                                                                                         : system.circuit.resistance;
        std::vector<Status> made;
        made.push_back(record("electrical", "voltage", "Terminal voltage", "V", series(&BellTransientSample::voltage)));
        if (resistance > 0.0) {
            std::vector<double> current;
            for (const auto& s : t.samples)
                current.push_back((system.circuit.kind == "rectifier-storage" ? s.storageVoltage : s.voltage) / resistance);
            made.push_back(record("electrical", "current", "Current in the load resistor", "A", std::move(current)));
        } else {
            scene.assumptions.push_back("no load current: the circuit (" + system.circuit.kind + ") has no load resistor");
        }
        made.push_back(record("electrical", "instantaneous_power", "Instantaneous power in the load", "W", series(&BellTransientSample::loadPower)));
        {
            std::vector<double> average;
            for (const auto& s : t.samples)
                average.push_back(s.time > 0.0 ? s.useful / s.time : 0.0);
            made.push_back(record("electrical", "average_power", "Average load power since switch-on", "W", std::move(average)));
        }
        made.push_back(record("electrical", "stored_energy", "Energy stored in the circuit", "J", series(&BellTransientSample::electricalStored)));
        made.push_back(record("energy", "work", "Work of the sound on the face (input)", "J", series(&BellTransientSample::work)));
        made.push_back(record("energy", "radiated", "Sound re-radiated by the face (outgoing)", "J", series(&BellTransientSample::radiated)));
        made.push_back(record("energy", "structural_loss", "Structural damping (dissipated)", "J", series(&BellTransientSample::structuralLoss)));
        made.push_back(record("energy", "transferred", "Piezoelectric transfer (internal)", "J", series(&BellTransientSample::transferred)));
        made.push_back(record("energy", "useful", "Energy in the load (useful)", "J", series(&BellTransientSample::useful)));
        made.push_back(record("energy", "circuit_loss", "Diode loss (dissipated)", "J", series(&BellTransientSample::circuitLoss)));
        {
            std::vector<double> stored;
            for (const auto& s : t.samples)
                stored.push_back(s.kinetic + s.elastic + s.electricalStored);
            made.push_back(record("energy", "stored", "Stored energy (resonator and circuit)", "J", std::move(stored)));
        }
        made.push_back(record("energy", "residual", "Balance residual", "J", series(&BellTransientSample::residual)));
        for (const Status& s : made)
            if (!s)
                return R::failure(s.message());
    }
    if (system.circuit.kind == "resistive" || system.circuit.kind == "resistive-capacitive") {
        std::vector<double> loads = options.loads;
        if (loads.empty())
            for (int k = -10; k <= 10; ++k)
                loads.push_back(system.circuit.resistance * std::pow(10.0, 0.1 * k));
        std::sort(loads.begin(), loads.end());
        std::vector<double> power, voltage;
        for (double load : loads) {
            auto changed = withBellParameter(system, "circuit.resistance", load);
            if (!changed)
                return R::failure(changed.message());
            auto h = solveBellHarmonic(changed.value(), f);
            if (!h)
                return R::failure(h.message());
            power.push_back(h.value().loadPower);
            voltage.push_back(std::abs(h.value().voltage));
        }
        vis::SampledAxis axis;
        axis.quantity = {"load_resistance", "load resistance", "ohm"};
        axis.count = loads.size();
        axis.values = ValueView::own(loads);
        const auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(std::move(axis)));
        for (int which = 0; which < 2; ++which) {
            FieldDataset d;
            d.geometry = geometry;
            vis::Metadata& m = d.metadata;
            m.sourceSolver = std::string(kSolver) + ".harmonic (the coupled chain, reduced-order)";
            m.declareUnknown("source-result", "computed for the scene and not stored as a project result");
            m.quantity = which == 0 ? vis::QuantityInfo{"load_power", "time-averaged load power", "W"} : vis::QuantityInfo{"voltage_amplitude", "terminal voltage amplitude", "V"};
            m.time.kind = vis::TimeKind::Static;
            m.time.meaning = "the steady state at " + number(f) + " Hz for each load";
            m.declareUnknown("resolution", "the loads are the listed samples");
            m.interpolation = vis::Interpolation::None;
            m.computedPrecision = "double";
            m.provenance = vis::Provenance::Computed;
            m.declareUnknown("uncertainty", "the reduced-order model states its fidelity, not an uncertainty");
            m.assumptions = {std::string("fidelity: ") + std::string(fidelityStatement(BellFidelity::ReducedOrder))};
            d.name = which == 0 ? "load response: power" : "load response: voltage";
            d.frames.push_back({0.0, {ValueView::own(which == 0 ? power : voltage)}});
            auto ok = checked(std::move(d));
            if (!ok)
                return R::failure(ok.message());
            add(scene, "electrical", which == 0 ? "electrical.load-response-power" : "electrical.load-response-voltage",
                which == 0 ? "Load response: power against load resistance" : "Load response: voltage against load resistance", "plot against the load",
                ok.take());
        }
    }
    for (size_t i = 0; i < fidelities.size(); ++i)
        scene.fidelity += (i ? "; " : "") + fidelities[i];
    scene.assumptions.insert(scene.assumptions.begin(),
                             {"every dataset is computed by the bell's solvers for this scene; nothing is drawn that was not computed",
                              "the source is prescribed; the resonator does not scatter or radiate into the field shown",
                              "harmonic datasets share " + number(f) + " Hz and the e^{+j omega t} convention; records share the transient's time axis"});
    return scene;
}

// --- the struck hand bell ----------------------------------------------------------------------

Result<BellScene> handBellScene(const HandBellRinging& r, const HandBellSceneOptions& options)
{
    using R = Result<BellScene>;
    if (r.modes.modes.empty() || r.time.size() < 2)
        return R::failure("the ringing holds no modes or no sound: compute it with ringHandBell");
    BellScene scene;
    scene.frequency = r.partials.empty() ? 0.0 : r.partials.front().frequency;
    std::vector<double> instants = options.instants;
    if (instants.empty())
        for (int k = 1; k <= 12; ++k)
            instants.push_back(r.strike.contactDuration + 0.02 * k / 12.0);
    scene.snapshotTimes = instants;
    for (const auto& f : r.fidelity)
        scene.fidelity += (scene.fidelity.empty() ? "" : "; ") + f;
    vis::RigidTransform toWorld;
    toWorld.rotation = r.rotation;
    toWorld.translation = r.origin;
    auto own = std::make_shared<const HandBellRinging>(r);
    const mechanics::StructuralModel& model = own->modes.mesh.structure;
    const std::size_t nodes = model.nodes.size();
    // The bell's mesh in its frame, one region (the wall).
    vis::CellMesh mesh;
    mesh.points = std::shared_ptr<const std::vector<Vec3>>(own, &model.nodes);
    for (const mechanics::Element& e : model.elements) {
        std::vector<std::uint32_t> ids(e.nodes.size());
        for (size_t k = 0; k < e.nodes.size(); ++k)
            ids[k] = static_cast<std::uint32_t>(e.nodes[k]);
        mesh.addCell(e.nodes.size() == 20 ? vis::CellType::Hexa20 : vis::CellType::Hexa, ids);
    }
    vis::Geometry g = vis::Geometry::ofMesh(std::move(mesh));
    g.regions.push_back({"wall", "bell wall", r.bell.material.name});
    const auto geometry = std::make_shared<const vis::Geometry>(std::move(g));
    auto common = [&](vis::Metadata& m) {
        m.sourceSolver = std::string(kSolver) + ".hand-bell (coupling/HandBell: 20-node shell modes, Hertz strike, modal ringing)";
        m.declareUnknown("source-result", "the ringing is computed for the scene and not stored as a project result");
        m.frame = "hand-bell";
        m.spacing = geometry->characteristicSpacing();
        m.resolution = std::to_string(model.elements.size()) + " 20-node elements, " + std::to_string(nodes) + " nodes";
        m.computedPrecision = "double";
        m.provenance = vis::Provenance::Computed;
        m.declareUnknown("uncertainty", "the modes are checked on a thin ring and by refinement; no error estimate of each value");
        m.assumptions = own->modes.assumptions;
    };
    auto world = [&](FieldDataset d) -> Result<FieldDataset> {
        auto ok = checked(std::move(d));
        if (!ok)
            return ok;
        return vis::transformDataset(ok.value(), toWorld, "world");
    };
    {
        FieldDataset d;
        d.name = "the hand bell";
        d.geometry = geometry;
        d.association = vis::Association::Cell;
        common(d.metadata);
        d.metadata.quantity = {"region", "wall", "1"};
        d.metadata.time.kind = vis::TimeKind::Static;
        d.metadata.time.meaning = "the bell at rest, where it hangs";
        d.metadata.interpolation = vis::Interpolation::CellConstant;
        d.frames.push_back({0.0, {ValueView::own(std::vector<std::int32_t>(model.elements.size(), 0))}});
        d.categories = {"bell wall"};
        auto w = world(std::move(d));
        if (!w)
            return R::failure(w.message());
        add(scene, "mechanical", "bell.geometry", "The hand bell, at rest", "surface", w.take());
    }
    {
        auto frames = std::make_shared<std::vector<Eigen::VectorXd>>();
        for (double t : instants)
            frames->push_back(own->displacementAt(t));
        FieldDataset d;
        d.name = "the bell's displacement";
        d.geometry = geometry;
        d.layout = vis::ComponentLayout::vector();
        common(d.metadata);
        d.metadata.quantity = {"displacement", "displacement", "m"};
        d.metadata.time.kind = vis::TimeKind::Series;
        d.metadata.time.origin = "time from the clapper's first contact";
        d.metadata.interpolation = vis::Interpolation::ElementShape;
        d.metadata.assumptions.push_back("the physical displacement of the ringing (all computed modes): a view that magnifies it must state its scale");
        for (size_t f = 0; f < frames->size(); ++f) {
            vis::FieldFrame frame;
            frame.time = instants[f];
            for (int c = 0; c < 3; ++c)
                frame.components.push_back(ValueView::wrap(keep(frames), (*frames)[f].data() + c, nodes, 3 * static_cast<std::ptrdiff_t>(sizeof(double))));
            d.frames.push_back(std::move(frame));
        }
        auto w = world(std::move(d));
        if (!w)
            return R::failure(w.message());
        add(scene, "mechanical", "bell.displacement", "The bell ringing (physical amplitude)", "deformed geometry (scaled, scale stated), animation", w.take());
    }
    for (int k = 0; k < options.modeShapes && size_t(k) < r.partials.size(); ++k) {
        const HandBellMode& mode = own->modes.modes[size_t(r.partials[size_t(k)].mode)];
        FieldDataset d;
        d.name = "partial " + std::to_string(k + 1);
        d.geometry = geometry;
        d.layout = vis::ComponentLayout::vector();
        common(d.metadata);
        // The mass-normalized shape times the partial's struck modal amplitude: metres, the
        // displacement of this partial alone at its peak after the strike.
        const double amplitude = std::abs(r.partials[size_t(k)].amplitude);
        auto scaled = std::make_shared<std::vector<double>>(size_t(mode.shape.size()));
        for (size_t i = 0; i < scaled->size(); ++i)
            (*scaled)[i] = mode.shape[Eigen::Index(i)] * amplitude;
        d.metadata.quantity = {"displacement", "the partial's displacement at its struck amplitude", "m"};
        d.metadata.time.kind = vis::TimeKind::Static;
        d.metadata.time.meaning = "the bell's mode at " + number(mode.frequency) + " Hz, n = " + std::to_string(mode.nodalDiameters) + ", m = " +
                                  std::to_string(mode.nodalCircles) + ", at the peak amplitude the strike gave it";
        d.metadata.interpolation = vis::Interpolation::ElementShape;
        vis::FieldFrame frame;
        for (int c = 0; c < 3; ++c)
            frame.components.push_back(ValueView::wrap(keep(scaled), scaled->data() + c, nodes, 3 * static_cast<std::ptrdiff_t>(sizeof(double))));
        d.frames.push_back(std::move(frame));
        auto w = world(std::move(d));
        if (!w)
            return R::failure(w.message());
        add(scene, "mechanical", "bell.partial-" + std::to_string(k + 1),
            "Partial " + std::to_string(k + 1) + " (" + number(mode.frequency) + " Hz, n = " + std::to_string(mode.nodalDiameters) + ")",
            "deformed geometry (scaled, scale stated)",
            w.take());
    }
    // The sound on the ringing's grid at the same instants.
    if (!r.partials.empty() && !r.partials.front().fieldTransfer.empty() && r.fieldFrame) {
        auto frames = std::make_shared<std::vector<std::vector<float>>>();
        for (double t : instants)
            frames->push_back(own->fieldAt(t));
        FieldDataset d;
        d.name = "the bell's sound";
        d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r.fieldFrame)));
        vis::Metadata& m = d.metadata;
        m.sourceSolver = std::string(kSolver) + ".hand-bell sound (coupling/SurfaceRadiation per partial, summed)";
        m.declareUnknown("source-result", "computed for the scene and not stored as a project result");
        m.quantity = {"acoustic_pressure", "instantaneous acoustic pressure", "Pa"};
        m.time.kind = vis::TimeKind::Series;
        m.time.origin = "time from the clapper's first contact";
        m.spacing = d.geometry->characteristicSpacing();
        m.resolution = std::to_string(r.fieldFrame->nu) + " x " + std::to_string(r.fieldFrame->nv) + " x " + std::to_string(r.fieldFrame->nw) + " samples";
        m.interpolation = vis::Interpolation::Linear;
        m.computedPrecision = "double (evaluated), stored in single precision";
        m.provenance = vis::Provenance::Computed;
        if (r.listenerUncertainty > 0.0)
            m.uncertainty.push_back({vis::UncertaintyCategory::Numerical, "the change between two resolutions of the full-wave grid (the listener's pressure, RMS)",
                                     0.0, r.listenerUncertainty, std::nullopt});
        else
            m.declareUnknown("uncertainty", "the ringing was computed at one resolution of the full-wave grid (no resolution check)");
        m.assumptions = r.assumptions;
        for (size_t f = 0; f < frames->size(); ++f)
            d.frames.push_back({instants[f], {ValueView::wrap(keep(frames), (*frames)[f].data(), (*frames)[f].size())}});
        auto ok = checked(std::move(d));
        if (!ok)
            return R::failure(ok.message());
        add(scene, "acoustic", "bell.sound", "The bell's sound around it (instants after the strike)", "volume, slice, animation in time", ok.take());
    }
    // Records on the ringing's time axis.
    {
        vis::SampledAxis axis;
        axis.quantity = {"time", "time from the clapper's first contact", "s"};
        axis.count = r.time.size();
        axis.values = ValueView::own(r.time);
        scene.times = r.time;
        const auto line = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(std::move(axis)));
        auto record = [&](const char* domain, const char* id, const char* title, const char* unit, std::vector<double> values) -> Status {
            FieldDataset d = axisSeries(line, id, title, unit, std::move(values), "from the strike");
            d.metadata.sourceSolver = std::string(kSolver) + ".hand-bell";
            d.metadata.assumptions = r.assumptions;
            auto ok = checked(std::move(d));
            if (!ok)
                return Status::failure(ok.message());
            add(scene, domain, std::string("bell.") + id, title, "plot against time", ok.take());
            return Status::success();
        };
        if (Status s = record("acoustic", "face_pressure", "The bell's sound on the resonator's face", "Pa", r.facePressure); !s)
            return R::failure(s.message());
        if (Status s = record("acoustic", "listener_pressure", "The bell's sound at the listener", "Pa", r.listenerPressure); !s)
            return R::failure(s.message());
        if (r.helmholtz) {
            if (Status s = record("acoustic", "mouth_pressure", "The bell's sound at the Helmholtz resonator's mouth (blocked)", "Pa", r.helmholtz->mouthPressure); !s)
                return R::failure(s.message());
            if (Status s = record("acoustic", "cavity_pressure", "The Helmholtz resonator's cavity pressure (on the cantilever)", "Pa", r.helmholtz->cavityPressure); !s)
                return R::failure(s.message());
        }
    }
    if (r.chained && !r.chain.samples.empty()) {
        vis::SampledAxis axis;
        axis.quantity = {"time", "time from the clapper's first contact", "s"};
        axis.count = r.chain.samples.size();
        std::vector<double> times;
        for (const auto& x : r.chain.samples)
            times.push_back(x.time);
        axis.values = ValueView::own(times);
        const auto line = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(std::move(axis)));
        auto series = [&](double BellTransientSample::* field) {
            std::vector<double> out;
            for (const auto& x : r.chain.samples)
                out.push_back(x.*field);
            return out;
        };
        auto record = [&](const char* domain, const char* id, const char* title, const char* unit, std::vector<double> values) -> Status {
            FieldDataset d = axisSeries(line, id, title, unit, std::move(values), "from the strike (the chain driven by the bell)");
            d.metadata.assumptions = r.chain.assumptions;
            auto ok = checked(std::move(d));
            if (!ok)
                return Status::failure(ok.message());
            add(scene, domain, std::string("bell.") + id, title, "plot against time", ok.take());
            return Status::success();
        };
        std::vector<Status> made;
        made.push_back(record("electrical", "voltage", "Terminal voltage (the bell's chain)", "V", series(&BellTransientSample::voltage)));
        made.push_back(record("electrical", "load_power", "Instantaneous power in the load (the bell's chain)", "W", series(&BellTransientSample::loadPower)));
        // With the Helmholtz resonator the chain's input is the sound's work at its mouth (the
        // re-radiation and the neck's loss come off it before the cantilever); without, on the face.
        made.push_back(record("energy", "face_work", r.helmholtz ? "Work of the bell's sound at the Helmholtz resonator's mouth" : "Work of the bell's sound on the face",
                              "J", series(&BellTransientSample::work)));
        if (r.helmholtz)
            made.push_back(record("energy", "reradiated", "Sound re-radiated from the resonator's mouth", "J", series(&BellTransientSample::radiated)));
        made.push_back(record("energy", "useful", "Energy in the load (the bell's chain)", "J", series(&BellTransientSample::useful)));
        for (const Status& s : made)
            if (!s)
                return R::failure(s.message());
    }
    scene.assumptions = r.assumptions;
    scene.assumptions.insert(scene.assumptions.begin(), "every dataset is computed by the bell's solvers for this scene; nothing is drawn that was not computed");
    return scene;
}

}  // namespace resonant::coupling
