#include "coupling/ArchitectureVisualization.h"

#include "matter/Manufacturing.h"
#include "multiscale/Resolution.h"
#include "project/Project.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>

namespace resonant::coupling {

namespace vis = visualization;
using vis::FieldDataset;
using vis::ValueView;
using json = nlohmann::json;

namespace {

constexpr double kEpsilon0 = 8.8541878128e-12;  // F/m

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

// The voxel centres of a model, `repeat` cells along each axis, starting at voxel `first`, `count`
// voxels per axis (0: all of the repeated cells).
vis::StructuredGrid voxelGrid(const multiscale::VoxelRve& rve, std::array<int, 3> first, std::array<int, 3> count)
{
    vis::StructuredGrid g;
    std::array<double, 3> h{};
    for (int a = 0; a < 3; ++a)
        h[static_cast<size_t>(a)] = rve.voxel(a);
    g.origin = Vec3((first[0] + 0.5) * h[0], (first[1] + 0.5) * h[1], (first[2] + 0.5) * h[2]);
    g.nu = count[0];
    g.nv = count[1];
    g.nw = count[2];
    g.axisU = Vec3((count[0] - 1) * h[0], 0.0, 0.0);
    g.axisV = Vec3(0.0, (count[1] - 1) * h[1], 0.0);
    g.axisW = Vec3(0.0, 0.0, (count[2] - 1) * h[2]);
    return g;
}

int wrap(int i, int n)
{
    const int r = i % n;
    return r < 0 ? r + n : r;
}

// Common facts of a dataset of the voxel model.
FieldDataset voxelDataset(const std::string& id, const std::string& name, std::shared_ptr<const vis::Geometry> geometry, vis::QuantityInfo quantity,
                          const std::string& source, const std::string& solver, const std::string& representation, const std::string& scale)
{
    FieldDataset d;
    d.id = id;
    d.name = name;
    d.geometry = std::move(geometry);
    vis::Metadata& m = d.metadata;
    m.quantity = std::move(quantity);
    m.sourceSolver = solver;
    m.sourceResult = source;
    m.frame = "architecture";
    m.time.kind = vis::TimeKind::Static;
    m.spacing = d.geometry->characteristicSpacing();
    const vis::StructuredGrid& g = d.geometry->grid;
    m.resolution = std::to_string(g.nu) + " x " + std::to_string(g.nv) + " x " + std::to_string(g.nw) + " voxels of " + number(m.spacing * 1e6) + " um";
    m.interpolation = vis::Interpolation::Nearest;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.representation = representation;
    m.scale = scale;
    m.assumptions.push_back("one value per voxel, constant over the voxel: the voxel model's resolution, never smoothed");
    return d;
}

Result<FieldDataset> checked(FieldDataset d)
{
    if (Status s = d.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return d;
}

// Thickness of the solid at every voxel (sections 12.5): the diameter of the largest ball centred at
// a voxel centre that stays inside the solid and contains the voxel's centre, capped at `cap`.
std::vector<double> localThickness(const multiscale::VoxelRve& rve, const std::vector<char>& solid, double cap)
{
    const std::array<double, 3> h{rve.voxel(0), rve.voxel(1), rve.voxel(2)};
    const std::array<int, 3>& n = rve.n;
    const double hMin = std::min({h[0], h[1], h[2]});
    const int reach = static_cast<int>(std::ceil(cap / hMin)) + 1;
    // The offsets within reach, with the distance from a voxel centre to the cube of the voxel there.
    struct Offset {
        int di, dj, dk;
        double cube, centre;
    };
    std::vector<Offset> offsets;
    for (int dk = -reach; dk <= reach; ++dk)
        for (int dj = -reach; dj <= reach; ++dj)
            for (int di = -reach; di <= reach; ++di) {
                const std::array<int, 3> d{di, dj, dk};
                double cube = 0.0, centre = 0.0;
                for (int a = 0; a < 3; ++a) {
                    const double along = std::abs(d[static_cast<size_t>(a)]) * h[static_cast<size_t>(a)];
                    const double c = std::max(0.0, along - 0.5 * h[static_cast<size_t>(a)]);
                    cube += c * c;
                    centre += along * along;
                }
                offsets.push_back({di, dj, dk, std::sqrt(cube), std::sqrt(centre)});
            }
    std::vector<Offset> byCentre = offsets;
    std::sort(offsets.begin(), offsets.end(), [](const Offset& a, const Offset& b) { return a.cube < b.cube; });
    std::sort(byCentre.begin(), byCentre.end(), [](const Offset& a, const Offset& b) { return a.centre < b.centre; });
    const auto at = [&](int i, int j, int k, bool& inside) -> size_t {
        if (rve.periodic) {
            inside = true;
            return rve.index(wrap(i, n[0]), wrap(j, n[1]), wrap(k, n[2]));
        }
        inside = i >= 0 && j >= 0 && k >= 0 && i < n[0] && j < n[1] && k < n[2];
        return inside ? rve.index(i, j, k) : 0;
    };
    // D: the distance from each solid voxel's centre to the nearest void (or outside) voxel cube.
    std::vector<double> distance(rve.count(), 0.0);
    for (int k = 0; k < n[2]; ++k)
        for (int j = 0; j < n[1]; ++j)
            for (int i = 0; i < n[0]; ++i) {
                const size_t v = rve.index(i, j, k);
                if (!solid[v])
                    continue;
                double nearest = 0.5 * cap + hMin;
                for (const Offset& o : offsets) {
                    if (o.cube >= nearest)
                        break;  // sorted: no nearer void can follow
                    bool inside = false;
                    const size_t w = at(i + o.di, j + o.dj, k + o.dk, inside);
                    if (!inside || !solid[w])
                        nearest = o.cube;
                }
                distance[v] = nearest;
            }
    // T: the largest 2 D of a ball that holds the voxel's centre.
    std::vector<double> thickness(rve.count(), 0.0);
    for (int k = 0; k < n[2]; ++k)
        for (int j = 0; j < n[1]; ++j)
            for (int i = 0; i < n[0]; ++i) {
                const size_t c = rve.index(i, j, k);
                if (!solid[c])
                    continue;
                const double radius = distance[c];
                for (const Offset& o : byCentre) {
                    if (o.centre > radius)
                        break;
                    bool inside = false;
                    const size_t w = at(i + o.di, j + o.dj, k + o.dk, inside);
                    if (inside && solid[w])
                        thickness[w] = std::max(thickness[w], 2.0 * radius);
                }
            }
    return thickness;
}

std::optional<std::array<double, 3>> boxOfRegion(const matter::Architecture& a, const std::string& regionId, std::array<double, 3>& minimum)
{
    const matter::FunctionalRegion* r = a.region(regionId);
    if (!r)
        return std::nullopt;
    if (r->extent == "subvolume") {
        const json mn = r->subvolume.value("min", json::array()), mx = r->subvolume.value("max", json::array());
        if (mn.is_array() && mx.is_array() && mn.size() == 3 && mx.size() == 3) {
            std::array<double, 3> maximum{};
            for (size_t k = 0; k < 3; ++k) {
                minimum[k] = mn[k].get<double>();
                maximum[k] = mx[k].get<double>();
            }
            return maximum;
        }
    }
    for (const auto& s : a.stacks) {
        double z = 0.0;
        for (const auto& l : s.layers) {
            if (l.region == regionId && s.length > 0.0 && s.width > 0.0) {
                minimum = {0.0, 0.0, z};
                return std::array<double, 3>{s.length, s.width, z + l.thickness};
            }
            z += l.thickness;
        }
    }
    return std::nullopt;
}

}  // namespace

// --- the architecture ------------------------------------------------------------------------------

Result<std::vector<FieldDataset>> microstructureDatasets(const MicrostructureModel& model, const PhaseRoles& roles, const std::string& source, int repeat)
{
    using R = Result<std::vector<FieldDataset>>;
    const multiscale::VoxelRve& rve = model.rve;
    if (rve.phase.size() != rve.count() || rve.phases.empty())
        return R::failure("the voxel model has no phases to show");
    if (repeat < 1 || repeat > 4)
        return R::failure("a representative view repeats the cell one to four times along each axis");
    if (repeat > 1 && !rve.periodic)
        return R::failure("only a periodic cell can be repeated: this model is not periodic");
    if (rve.phases.size() > 255)
        return R::failure("the voxel model has more phases than a phase map holds (255)");
    const bool representative = repeat > 1;
    const std::string scale = representative ? "representative" : "cell";
    const std::array<int, 3> count{rve.n[0] * repeat, rve.n[1] * repeat, rve.n[2] * repeat};
    auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(voxelGrid(rve, {0, 0, 0}, count)));
    std::vector<std::string> categories;
    for (size_t p = 0; p < rve.phases.size(); ++p) {
        const std::string role = p < roles.roles.size() ? roles.roles[p] : std::string();
        categories.push_back(rve.phases[p] + (role.empty() ? std::string() : " (" + role + ")"));
    }
    const auto tile = [&](const auto& value) {
        using T = std::decay_t<decltype(value(size_t{0}))>;
        std::vector<T> out(static_cast<size_t>(count[0]) * count[1] * count[2]);
        size_t at = 0;
        for (int k = 0; k < count[2]; ++k)
            for (int j = 0; j < count[1]; ++j)
                for (int i = 0; i < count[0]; ++i)
                    out[at++] = value(rve.index(i % rve.n[0], j % rve.n[1], k % rve.n[2]));
        return out;
    };
    std::vector<FieldDataset> out;
    {
        FieldDataset d = voxelDataset(source + "/" + scale + "/phase", "Phase of each voxel", geometry, {"phase", "phase of the voxel", "1"}, source,
                                      "voxel model of the architecture", "resolved", scale);
        d.metadata.declareUnknown("uncertainty", "a phase index is exact for the voxel model; how the voxels stair-step curved surfaces is its resolution");
        d.metadata.assumptions.push_back(model.source);
        if (representative)
            d.metadata.assumptions.push_back("the cell repeated " + std::to_string(repeat) + " times along each axis: the same periodic cell, not a "
                                             "computed larger region");
        for (const std::string& n : model.notes)
            d.metadata.assumptions.push_back(n);
        d.categories = categories;
        d.frames.push_back({0.0, {ValueView::own(tile([&](size_t v) { return static_cast<std::uint8_t>(rve.phase[v]); }))}});
        auto c = checked(std::move(d));
        if (!c)
            return R::failure(c.message());
        out.push_back(std::move(c.value()));
    }
    if (representative)
        return out;
    {
        // The interfaces: a voxel with a face neighbour of another phase.
        std::vector<std::uint8_t> boundary(rve.count(), 0);
        size_t faces = 0;
        for (int k = 0; k < rve.n[2]; ++k)
            for (int j = 0; j < rve.n[1]; ++j)
                for (int i = 0; i < rve.n[0]; ++i) {
                    const size_t v = rve.index(i, j, k);
                    const std::array<std::array<int, 3>, 3> steps{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
                    for (const auto& s : steps) {
                        int a = i + s[0], b = j + s[1], c = k + s[2];
                        if (!rve.periodic && (a >= rve.n[0] || b >= rve.n[1] || c >= rve.n[2]))
                            continue;
                        const size_t w = rve.index(wrap(a, rve.n[0]), wrap(b, rve.n[1]), wrap(c, rve.n[2]));
                        if (rve.phase[w] != rve.phase[v]) {
                            boundary[v] = boundary[w] = 1;
                            ++faces;
                        }
                    }
                }
        FieldDataset d = voxelDataset(source + "/cell/interfaces", "Voxels at an interface between phases", geometry,
                                      {"interface", "voxel at an interface", "1"}, source, "voxel model of the architecture", "resolved", "cell");
        d.metadata.declareUnknown("uncertainty", "exact for the voxel model");
        d.metadata.assumptions.push_back("1 where a face of the voxel touches another phase" +
                                         std::string(rve.periodic ? " (across the cell's faces too: the cell is periodic)" : "") + "; " +
                                         std::to_string(faces) + " voxel faces lie on an interface");
        d.categories = {"inside a phase", "at an interface"};
        d.frames.push_back({0.0, {ValueView::own(std::move(boundary))}});
        auto c = checked(std::move(d));
        if (!c)
            return R::failure(c.message());
        out.push_back(std::move(c.value()));
    }
    if (!rve.grain.empty() && rve.grain.size() == rve.count() && !rve.axes.empty()) {
        // Material orientation: the unit c-axis of each voxel's grain.
        std::vector<double> x(rve.count(), 0.0), y(rve.count(), 0.0), z(rve.count(), 0.0);
        std::vector<std::uint8_t> valid(rve.count(), 0);
        for (size_t v = 0; v < rve.count(); ++v) {
            const int g = rve.grain[v];
            if (g < 0 || g >= rve.grainCount())
                continue;
            x[v] = rve.axes[static_cast<size_t>(g)][0];
            y[v] = rve.axes[static_cast<size_t>(g)][1];
            z[v] = rve.axes[static_cast<size_t>(g)][2];
            valid[v] = 1;
        }
        FieldDataset d = voxelDataset(source + "/cell/orientation", "Grain orientation (c-axis)", geometry, {"orientation", "unit c-axis of the grain", "1"},
                                      source, "voxel model of the architecture", "resolved", "cell");
        d.metadata.declareUnknown("uncertainty", "the axes are those the model was generated with");
        d.metadata.assumptions.push_back("a unit vector in the architecture's axes; its sign carries no meaning (an axis, not an arrow)");
        d.layout = vis::ComponentLayout::vector();
        d.frames.push_back({0.0, {ValueView::own(std::move(x)), ValueView::own(std::move(y)), ValueView::own(std::move(z))}});
        d.mask = vis::Mask{ValueView::own(std::move(valid)), true, "the voxel belongs to no grain"};
        auto c = checked(std::move(d));
        if (!c)
            return R::failure(c.message());
        out.push_back(std::move(c.value()));
    }
    return out;
}

// --- computed fields -------------------------------------------------------------------------------

Result<LocalFieldDatasets> localFieldDatasets(const MicrostructureModel& model, const Project& project, const json& options, const std::string& source)
{
    using R = Result<LocalFieldDatasets>;
    auto solved = microstructureLocalFields(model, project, options);
    if (!solved)
        return R::failure(solved.message());
    const MicrostructureFields& s = solved.value();
    const multiscale::VoxelRve& rve = model.rve;
    const multiscale::ResolutionReport report = multiscale::resolutionOf(rve, options.value("requiredVoxels", 4));
    LocalFieldDatasets out;
    std::vector<std::string> notes;
    if (!report.resolved)
        notes.push_back("the voxel model is under-resolved: the fields show where the flux goes, not its value inside the thin phases");
    for (const std::string& w : s.warnings)
        notes.push_back(w);
    const std::string solver = s.electrostatic ? "periodic electrostatics of the voxel model (finite elements)" : "periodic steady conduction of the voxel model (finite elements)";
    const std::string loading = "under the mean potential gradient (" + number(s.gradient.x()) + ", " + number(s.gradient.y()) + ", " +
                                number(s.gradient.z()) + ") " + (s.electrostatic ? "V/m" : "K/m");

    // What each dataset holds per voxel, from the gradient g and the flux K g of the solver.
    struct Quantity {
        std::string key, name;
        vis::QuantityInfo info;
        int kind;  // 0 vector from g (times factor), 1 vector from flux (times factor), 2 scalar g.flux (times factor)
        double factor;
    };
    std::vector<Quantity> quantities;
    if (s.electrostatic) {
        quantities = {{"electric-field", "Electric field", {"electric_field", "electric field E = -grad phi", "V/m"}, 0, -1.0},
                      {"electric-displacement", "Electric displacement", {"electric_displacement", "electric displacement D = eps0 eps_r E", "C/m^2"}, 1, -kEpsilon0},
                      {"energy-density", "Electric energy density", {"electric_energy_density", "electric energy density E.D / 2", "J/m^3"}, 2, 0.5 * kEpsilon0}};
    } else {
        quantities = {{"temperature-gradient", "Temperature gradient", {"temperature_gradient", "temperature gradient grad T", "K/m"}, 0, 1.0},
                      {"heat-flux", "Heat flux", {"heat_flux", "heat flux q = -k grad T", "W/m^2"}, 1, -1.0}};
    }
    const auto build = [&](std::array<int, 3> first, std::array<int, 3> count, const std::string& scale) -> Result<std::vector<FieldDataset>> {
        auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(voxelGrid(rve, first, count)));
        std::vector<FieldDataset> sets;
        const size_t tuples = static_cast<size_t>(count[0]) * count[1] * count[2];
        for (const Quantity& q : quantities) {
            std::vector<double> x(tuples), y(tuples), z(tuples), scalar(tuples);
            size_t at = 0;
            for (int k = 0; k < count[2]; ++k)
                for (int j = 0; j < count[1]; ++j)
                    for (int i = 0; i < count[0]; ++i, ++at) {
                        const size_t v = rve.index(wrap(first[0] + i, rve.n[0]), wrap(first[1] + j, rve.n[1]), wrap(first[2] + k, rve.n[2]));
                        const Eigen::Vector3d& g = s.fields.gradient[v];
                        const Eigen::Vector3d& f = s.fields.flux[v];
                        const Eigen::Vector3d value = q.factor * (q.kind == 0 ? g : f);
                        x[at] = value.x();
                        y[at] = value.y();
                        z[at] = value.z();
                        scalar[at] = q.factor * g.dot(f);
                    }
            FieldDataset d = voxelDataset(source + "/" + scale + "/" + q.key, q.name, geometry, q.info, source, solver, "resolved", scale);
            d.metadata.declareUnknown("uncertainty", "the discretization error of the voxel model is not estimated here; the residual of the solve is " +
                                                         number(s.fields.residual));
            d.metadata.assumptions.push_back("the mean over each voxel of the piecewise trilinear finite-element solution " + loading);
            d.metadata.assumptions.push_back(s.electrostatic ? "insulating phases with their relative permittivities; an empty phase is vacuum"
                                                             : "steady conduction with the phases' conductivities; a periodic cell");
            if (scale == "local")
                d.metadata.assumptions.push_back("a local region of the cell: " + std::to_string(count[0]) + " x " + std::to_string(count[1]) + " x " +
                                                 std::to_string(count[2]) + " voxels around the largest flux");
            for (const std::string& n : notes)
                d.metadata.assumptions.push_back(n);
            if (q.kind == 2) {
                d.frames.push_back({0.0, {ValueView::own(std::move(scalar))}});
            } else {
                d.layout = vis::ComponentLayout::vector();
                d.frames.push_back({0.0, {ValueView::own(std::move(x)), ValueView::own(std::move(y)), ValueView::own(std::move(z))}});
            }
            auto c = checked(std::move(d));
            if (!c)
                return Result<std::vector<FieldDataset>>::failure(c.message());
            sets.push_back(std::move(c.value()));
        }
        return sets;
    };
    auto cell = build({0, 0, 0}, rve.n, "cell");
    if (!cell)
        return R::failure(cell.message());
    out.cell = std::move(cell.value());
    // The local region: a box of `localBox` voxels per edge around the voxel of the largest flux.
    const int box = options.value("localBox", 8);
    if (box > 0) {
        const size_t v = s.fields.largestFluxVoxel;
        const std::array<int, 3> centre{static_cast<int>(v % static_cast<size_t>(rve.n[0])),
                                        static_cast<int>((v / static_cast<size_t>(rve.n[0])) % static_cast<size_t>(rve.n[1])),
                                        static_cast<int>(v / (static_cast<size_t>(rve.n[0]) * static_cast<size_t>(rve.n[1])))};
        for (int a = 0; a < 3; ++a) {
            out.localCount[static_cast<size_t>(a)] = std::min(box, rve.n[static_cast<size_t>(a)]);
            int first = centre[static_cast<size_t>(a)] - out.localCount[static_cast<size_t>(a)] / 2;
            if (!rve.periodic)
                first = std::clamp(first, 0, rve.n[static_cast<size_t>(a)] - out.localCount[static_cast<size_t>(a)]);
            out.localFirst[static_cast<size_t>(a)] = first;
        }
        auto local = build(out.localFirst, out.localCount, "local");
        if (!local)
            return R::failure(local.message());
        out.local = std::move(local.value());
    }
    // Per phase: the mean gradient and flux (their volume averages are the applied gradient and K_eff G).
    json phases = json::array();
    for (size_t p = 0; p < rve.phases.size(); ++p) {
        Eigen::Vector3d g = Eigen::Vector3d::Zero(), f = Eigen::Vector3d::Zero();
        size_t n = 0;
        for (size_t v = 0; v < rve.count(); ++v)
            if (rve.phase[v] == p) {
                g += s.fields.gradient[v];
                f += s.fields.flux[v];
                ++n;
            }
        if (n == 0)
            continue;
        g /= static_cast<double>(n);
        f /= static_cast<double>(n);
        phases.push_back({{"phase", rve.phases[p]}, {"meanGradient", {g.x(), g.y(), g.z()}}, {"meanFlux", {f.x(), f.y(), f.z()}}});
    }
    out.summary = {{"physics", s.electrostatic ? "electrostatics" : "steady conduction"},
                   {"gradient", {s.gradient.x(), s.gradient.y(), s.gradient.z()}},
                   {"coefficients", s.coefficients},
                   {"phases", phases},
                   {"meanFlux", {s.fields.meanFlux.x(), s.fields.meanFlux.y(), s.fields.meanFlux.z()}},
                   {"resolved", report.resolved},
                   {"localBox", {{"first", out.localFirst}, {"count", out.localCount}}}};
    return out;
}

// --- tensors ---------------------------------------------------------------------------------------

Result<FieldDataset> tensorBoxDataset(const Eigen::Matrix3d& tensor, const vis::QuantityInfo& quantity, const Vec3& minimum, const Vec3& maximum, int samples,
                                      const std::string& frame, const std::string& source, const std::string& scale, std::vector<std::string> derivation)
{
    if (samples < 1 || samples > 16)
        return Result<FieldDataset>::failure("a tensor box has one to sixteen samples per edge");
    if (!tensor.allFinite() || (tensor - tensor.transpose()).norm() > 1e-9 * std::max(1.0, tensor.norm()))
        return Result<FieldDataset>::failure("the tensor is not symmetric");
    vis::StructuredGrid g;
    const Vec3 extent = maximum - minimum;
    if (!(extent.minCoeff() > 0.0))
        return Result<FieldDataset>::failure("the box has no volume");
    g.nu = g.nv = g.nw = samples;
    const double inset = samples > 1 ? 0.0 : 0.5;
    g.origin = minimum + inset * extent;
    if (samples > 1) {
        g.axisU = Vec3(extent.x(), 0.0, 0.0);
        g.axisV = Vec3(0.0, extent.y(), 0.0);
        g.axisW = Vec3(0.0, 0.0, extent.z());
    }
    FieldDataset d;
    d.id = source + "/" + scale + "/" + quantity.id;
    d.name = "Effective " + quantity.name;
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    vis::Metadata& m = d.metadata;
    m.quantity = quantity;
    m.sourceSolver = "periodic homogenization of the voxel model";
    m.sourceResult = source;
    m.frame = frame;
    m.time.kind = vis::TimeKind::Static;
    m.spacing = g.maxSpacing();
    m.resolution = "one effective tensor, constant over the region (" + std::to_string(samples) + " samples per edge to place the glyphs)";
    m.interpolation = vis::Interpolation::Nearest;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Derived;
    m.representation = "homogenized";
    m.scale = scale;
    m.declareUnknown("uncertainty", "the homogenization's discretization error is the voxel model's; its validity is assessed separately (scale separation)");
    m.assumptions.push_back("an effective property of the periodic cell replaces its geometry: one tensor over the whole region, no local field inside it");
    m.assumptions.push_back("components in the frame '" + frame + "' (the architecture's axes)");
    m.derivation = std::move(derivation);
    d.layout = vis::ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"});
    const size_t tuples = g.pointCount();
    const std::array<std::pair<int, int>, 6> entries{{{0, 0}, {1, 1}, {2, 2}, {0, 1}, {1, 2}, {2, 0}}};
    vis::FieldFrame f;
    for (const auto& [i, j] : entries)
        f.components.push_back(ValueView::own(std::vector<double>(tuples, tensor(i, j))));
    d.frames.push_back(std::move(f));
    return checked(std::move(d));
}

Result<FieldDataset> directionalPropertyDataset(const vis::DirectionalSurface& surface, const vis::QuantityInfo& quantity, const Vec3& centre,
                                                double metresPerUnit, const std::string& frame, const std::string& source,
                                                const std::string& representation, const std::string& scale)
{
    if (surface.positions.empty() || surface.positions.size() != surface.values.size())
        return Result<FieldDataset>::failure("the directional surface has no values");
    if (!(metresPerUnit > 0.0))
        return Result<FieldDataset>::failure("the surface needs a positive scale (metres per unit of the property)");
    vis::CellMesh mesh;
    auto points = std::make_shared<std::vector<Vec3>>();
    points->reserve(surface.positions.size());
    for (const Vec3& p : surface.positions)
        points->push_back(centre + metresPerUnit * p);
    mesh.points = points;
    for (const auto& t : surface.triangles)
        mesh.addCell(vis::CellType::Triangle, {t[0], t[1], t[2]});
    FieldDataset d;
    d.id = source + "/" + scale + "/" + quantity.id + "-directional";
    d.name = "Directional " + quantity.name;
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofMesh(std::move(mesh)));
    vis::Metadata& m = d.metadata;
    m.quantity = quantity;
    m.sourceSolver = "directional value of the effective tensor";
    m.sourceResult = source;
    m.frame = frame;
    m.time.kind = vis::TimeKind::Static;
    m.spacing = d.geometry->characteristicSpacing();
    m.resolution = std::to_string(surface.positions.size()) + " directions (a refined icosahedron)";
    m.interpolation = vis::Interpolation::Linear;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Derived;
    m.representation = representation;
    m.scale = scale;
    m.declareUnknown("uncertainty", "that of the tensor it is drawn from");
    m.assumptions.push_back("the distance of the surface from its centre in each direction n is the property in that direction (" +
                            number(metresPerUnit) + " m per " + quantity.unit + "); not a shape of the material");
    m.assumptions.push_back("largest " + number(surface.maximum) + " " + quantity.unit + ", smallest " + number(surface.minimum) + " " + quantity.unit);
    m.derivation = {"value(n) over the sphere of directions"};
    d.frames.push_back({0.0, {ValueView::own(surface.values)}});
    return checked(std::move(d));
}

// --- manufacturing ---------------------------------------------------------------------------------

ManufacturingLimits manufacturingLimitsOf(const matter::Process& process)
{
    ManufacturingLimits l;
    l.process = process.id;
    const auto stated = [&](const char* key) -> std::optional<double> {
        for (const json* where : {&process.constraints, &process.parameters})
            if (where->contains(key) && (*where)[key].is_number() && (*where)[key].get<double>() > 0.0)
                return (*where)[key].get<double>();
        return std::nullopt;
    };
    for (const char* key : {"minFeatureSize", "minWallThickness", "minStrutDiameter"})
        if (auto v = stated(key)) {
            l.minimumFeature = v;
            l.minimumKey = key;
            break;
        }
    l.buildDirection = matter::buildDirectionOf(process);
    l.selfSupportingAngle = stated("minSelfSupportingAngle");
    return l;
}

Result<ManufacturingMaps> manufacturingDatasets(const MicrostructureModel& model, const ManufacturingLimits& limits, const std::string& source)
{
    using R = Result<ManufacturingMaps>;
    const multiscale::VoxelRve& rve = model.rve;
    if (rve.phase.size() != rve.count())
        return R::failure("the voxel model has no phases");
    std::vector<char> solid(rve.count(), 0);
    size_t solidCount = 0;
    for (size_t v = 0; v < rve.count(); ++v) {
        const size_t p = rve.phase[v];
        const bool empty = p < model.phaseMaterials.size() && model.phaseMaterials[p] == "void";
        solid[v] = empty ? 0 : 1;
        solidCount += solid[v];
    }
    ManufacturingMaps out;
    out.report = {{"process", limits.process}};
    auto geometry = std::make_shared<vis::Geometry>(vis::Geometry::ofGrid(voxelGrid(rve, {0, 0, 0}, rve.n)));
    const double hMin = std::min({rve.voxel(0), rve.voxel(1), rve.voxel(2)});
    const double hMax = std::max({rve.voxel(0), rve.voxel(1), rve.voxel(2)});
    if (limits.buildDirection) {
        // The build direction as a line from the cell's lowest centre, half the cell long.
        const auto& b = *limits.buildDirection;
        const Vec3 dir(b[0], b[1], b[2]);
        const Vec3 centre(0.5 * rve.size[0], 0.5 * rve.size[1], 0.5 * rve.size[2]);
        const double half = 0.25 * std::min({rve.size[0], rve.size[1], rve.size[2]});
        vis::Feature f;
        f.kind = vis::FeatureKind::Direction;
        f.id = "build-direction";
        f.label = "build direction";
        f.description = "the build direction the process " + limits.process + " states";
        f.segments.push_back({centre - half * dir, centre + half * dir});
        geometry->features.push_back(f);
        out.report["buildDirection"] = {b[0], b[1], b[2]};
    } else {
        out.report["buildDirection"] = {{"status", "not-assessed"}, {"reason", "the process states no build direction"}};
    }
    std::shared_ptr<const vis::Geometry> shared = geometry;

    // Thin features.
    if (!limits.minimumFeature) {
        out.report["thin"] = {{"status", "not-assessed"}, {"reason", "the process states no minimum feature size (minFeatureSize, minWallThickness or minStrutDiameter)"}};
    } else if (*limits.minimumFeature < 4.0 * hMax) {
        out.report["thin"] = {{"status", "not-assessed"},
                              {"reason", "the minimum feature (" + number(*limits.minimumFeature * 1e6) + " um) spans fewer than four voxels of " +
                                             number(hMax * 1e6) + " um: the map cannot tell it apart; refine the voxel model"}};
    } else {
        const double s = *limits.minimumFeature;
        const std::vector<double> thickness = localThickness(rve, solid, s + 2.0 * hMax);
        // Three classes: the local thickness T is known to a voxel (the true one lies in [T, T + h]).
        std::vector<std::uint8_t> map(rve.count(), 0);
        size_t thin = 0, undecided = 0;
        for (size_t v = 0; v < rve.count(); ++v) {
            if (!solid[v])
                continue;
            if (thickness[v] + hMax < s) {
                map[v] = 2;
                ++thin;
            } else if (thickness[v] < s) {
                map[v] = 3;
                ++undecided;
            } else {
                map[v] = 1;
            }
        }
        FieldDataset d = voxelDataset(source + "/cell/thin-features", "Features thinner than the process's minimum", shared,
                                      {"feature_size_check", "local thickness against the minimum feature", "1"}, source,
                                      "local thickness of the voxel model (largest inscribed ball)", "resolved", "cell");
        d.metadata.provenance = vis::Provenance::Derived;
        d.metadata.declareUnknown("uncertainty", "the thickness is known to one voxel (" + number(hMax * 1e6) + " um)");
        d.metadata.assumptions.push_back("the local thickness of a solid voxel is the diameter of the largest ball inside the solid that holds it, "
                                         "known to one voxel; corners of a thick body are thin by this measure");
        d.metadata.derivation = {"local thickness of the solid phases", "compared with " + limits.minimumKey + " = " + number(s * 1e6) +
                                                                            " um of the process " + limits.process};
        d.categories = {"void", "thick enough", "thinner than the minimum", "within one voxel of the minimum"};
        d.frames.push_back({0.0, {ValueView::own(std::move(map))}});
        auto c = checked(std::move(d));
        if (!c)
            return R::failure(c.message());
        out.datasets.push_back(std::move(c.value()));
        out.report["thin"] = {{"status", thin > 0 ? "violated" : (undecided > 0 ? "not-decided" : "satisfied")},
                              {"minimum", s},
                              {"key", limits.minimumKey},
                              {"thinVoxels", thin},
                              {"undecidedVoxels", undecided},
                              {"solidVoxels", solidCount},
                              {"thinFraction", solidCount ? static_cast<double>(thin) / static_cast<double>(solidCount) : 0.0}};
    }

    // Unsupported overhangs.
    int axis = -1, sign = 1;
    if (limits.buildDirection) {
        const auto& b = *limits.buildDirection;
        for (int a = 0; a < 3; ++a)
            if (std::abs(std::abs(b[static_cast<size_t>(a)]) - 1.0) < 1e-9) {
                axis = a;
                sign = b[static_cast<size_t>(a)] > 0.0 ? 1 : -1;
            }
    }
    if (!limits.buildDirection || !limits.selfSupportingAngle) {
        out.report["support"] = {{"status", "not-assessed"},
                                 {"reason", std::string("the process states no ") + (!limits.buildDirection ? "build direction" : "self-supporting angle (minSelfSupportingAngle)")}};
    } else if (axis < 0) {
        out.report["support"] = {{"status", "not-assessed"},
                                 {"reason", "the build direction is not along an axis of the voxel model: the map is made for axis-aligned builds only"}};
    } else {
        const double angle = *limits.selfSupportingAngle;
        const std::array<int, 3>& n = rve.n;
        const int u = (axis + 1) % 3, w = (axis + 2) % 3;
        const double dz = rve.voxel(axis), du = rve.voxel(u), dw = rve.voxel(w);
        const double reach = dz / std::tan(angle);  // the horizontal offset a layer may hang over the one below
        const int ru = static_cast<int>(std::floor(reach / du + 1e-9)), rw = static_cast<int>(std::floor(reach / dw + 1e-9));
        std::vector<std::uint8_t> map(rve.count(), 0);
        size_t unsupported = 0;
        const auto idx = [&](int along, int a, int b) {
            std::array<int, 3> ijk{};
            ijk[static_cast<size_t>(axis)] = along;
            ijk[static_cast<size_t>(u)] = a;
            ijk[static_cast<size_t>(w)] = b;
            return rve.index(ijk[0], ijk[1], ijk[2]);
        };
        // A part is placed with its lowest solid layer on the build plate.
        int firstSolid = -1;
        for (int layer = 0; layer < n[static_cast<size_t>(axis)] && firstSolid < 0; ++layer) {
            const int along = sign > 0 ? layer : n[static_cast<size_t>(axis)] - 1 - layer;
            for (int a = 0; a < n[static_cast<size_t>(u)] && firstSolid < 0; ++a)
                for (int b = 0; b < n[static_cast<size_t>(w)] && firstSolid < 0; ++b)
                    if (solid[idx(along, a, b)])
                        firstSolid = layer;
        }
        for (int layer = 0; layer < n[static_cast<size_t>(axis)]; ++layer) {
            const int along = sign > 0 ? layer : n[static_cast<size_t>(axis)] - 1 - layer;
            const int below = along - sign;
            const bool onPlate = !rve.periodic && layer == firstSolid;
            for (int a = 0; a < n[static_cast<size_t>(u)]; ++a)
                for (int b = 0; b < n[static_cast<size_t>(w)]; ++b) {
                    const size_t v = idx(along, a, b);
                    if (!solid[v])
                        continue;
                    bool supported = onPlate;
                    for (int da = -ru; da <= ru && !supported; ++da)
                        for (int db = -rw; db <= rw && !supported; ++db) {
                            if (std::hypot(da * du, db * dw) > reach + 1e-12)
                                continue;
                            int aa = a + da, bb = b + db, cc = below;
                            if (rve.periodic) {
                                aa = wrap(aa, n[static_cast<size_t>(u)]);
                                bb = wrap(bb, n[static_cast<size_t>(w)]);
                                cc = wrap(cc, n[static_cast<size_t>(axis)]);
                            } else if (aa < 0 || bb < 0 || aa >= n[static_cast<size_t>(u)] || bb >= n[static_cast<size_t>(w)] || cc < 0 ||
                                       cc >= n[static_cast<size_t>(axis)]) {
                                continue;
                            }
                            supported = solid[idx(cc, aa, bb)] != 0;
                        }
                    map[v] = supported ? 1 : 2;
                    unsupported += supported ? 0 : 1;
                }
        }
        FieldDataset d = voxelDataset(source + "/cell/unsupported", "Overhangs the process cannot build without support", shared,
                                      {"support_check", "support of each solid voxel by the layer below", "1"}, source,
                                      "layer-by-layer support of the voxel model", "resolved", "cell");
        d.metadata.provenance = vis::Provenance::Derived;
        d.metadata.declareUnknown("uncertainty", "the overhang is judged at the voxel size");
        d.metadata.assumptions.push_back("a solid voxel is supported when solid lies in the layer below within the self-supporting angle (" +
                                         number(angle * 180.0 / std::numbers::pi) + " degrees from the build plane, a reach of " + number(reach * 1e6) +
                                         " um)" + (rve.periodic ? "; the cell is periodic, so its first layer rests on the cell below"
                                                                : "; the part's lowest solid layer stands on the build plate"));
        d.metadata.derivation = {"layer-by-layer support along the build direction of the process " + limits.process};
        d.categories = {"void", "supported", "unsupported"};
        d.frames.push_back({0.0, {ValueView::own(std::move(map))}});
        auto c = checked(std::move(d));
        if (!c)
            return R::failure(c.message());
        out.datasets.push_back(std::move(c.value()));
        out.report["support"] = {{"status", unsupported > 0 ? "violated" : "satisfied"},
                                 {"angle", angle},
                                 {"unsupportedVoxels", unsupported},
                                 {"solidVoxels", solidCount}};
    }
    out.report["processInducedEffects"] = "not shown as a field: no process simulation computes one (the layer check's residual stresses are in the "
                                          "manufacturability report)";
    return out;
}

// --- comparison with measurements --------------------------------------------------------------------

Result<std::vector<FieldDataset>> comparisonDatasets(const laboratory::FieldComparison& c, const ComparisonInput& input)
{
    using R = Result<std::vector<FieldDataset>>;
    const size_t n = c.positions.size();
    if (n == 0 || c.measured.size() != n || c.predicted.size() != n || c.residual.size() != n)
        return R::failure("the comparison holds no points with measured and predicted values");
    if (!input.measuredStandard.empty() && input.measuredStandard.size() != n)
        return R::failure("the measured uncertainties do not match the points");
    if (!(input.predictedStandard >= 0.0))
        return R::failure("the model's uncertainty cannot be negative");
    auto points = std::make_shared<std::vector<Vec3>>();
    for (const auto& p : c.positions)
        points->push_back(Vec3(p[0], p[1], p[2]));
    auto geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofPoints(points));
    const bool reconstructed = !input.reconstruction.empty();
    const auto make = [&](const std::string& key, const std::string& name, vis::QuantityInfo q, vis::Provenance provenance, std::vector<double> values,
                          const std::string& solver, const std::string& sourceResult) {
        FieldDataset d;
        d.id = input.measurementSource + "/compare/" + key;
        d.name = name;
        d.geometry = geometry;
        vis::Metadata& m = d.metadata;
        m.quantity = std::move(q);
        m.sourceSolver = solver;
        m.sourceResult = sourceResult;
        m.frame = c.frame.empty() ? "world" : c.frame;
        m.time.kind = vis::TimeKind::Static;
        m.spacing = 0.0;
        m.resolution = std::to_string(n) + " measured points";
        m.interpolation = vis::Interpolation::None;
        m.computedPrecision = "double";
        m.provenance = provenance;
        m.assumptions.push_back("only the measured points are data: nothing is known between them");
        d.frames.push_back({0.0, {ValueView::own(std::move(values))}});
        return d;
    };
    std::vector<FieldDataset> out;
    {
        FieldDataset d = make("measured", reconstructed ? "Reconstructed measurement" : "Measured", input.quantity,
                              reconstructed ? vis::Provenance::Derived : vis::Provenance::Measured, c.measured, "laboratory measurement",
                              input.measurementSource);
        if (reconstructed) {
            d.metadata.assumptions.push_back("reconstructed, not measured directly at these points: " + input.reconstruction);
            d.metadata.derivation = {"reconstruction: " + input.reconstruction};
        }
        if (!input.measuredStandard.empty())
            d.metadata.uncertainty.push_back({vis::UncertaintyCategory::Measurement, "standard uncertainty of each measured value",
                                              0.0, 0.0, ValueView::own(input.measuredStandard)});
        else
            d.metadata.declareUnknown("uncertainty", "the measurement states none");
        out.push_back(std::move(d));
    }
    {
        FieldDataset d = make("predicted", "Model prediction at the measured points", input.quantity, vis::Provenance::Computed, c.predicted,
                              "the model's field, read at the measured points", input.modelSource);
        d.metadata.assumptions.push_back("the prediction is read at the measured points in the prediction's frame");
        if (input.predictedStandard > 0.0)
            d.metadata.uncertainty.push_back({vis::UncertaintyCategory::Model, "stated standard uncertainty of the prediction", input.predictedStandard, 0.0, {}});
        else
            d.metadata.declareUnknown("uncertainty", "the model's uncertainty is not stated");
        out.push_back(std::move(d));
    }
    {
        vis::QuantityInfo q = input.quantity;
        q.id += "_residual";
        q.name += " residual (measured - predicted)";
        FieldDataset d = make("residual", "Residual", q, vis::Provenance::Derived, c.residual, "comparison", input.measurementSource + " - " + input.modelSource);
        d.metadata.derivation = {"measured - predicted at each measured point"};
        d.metadata.declareUnknown("uncertainty", "the residual's is the combined uncertainty dataset beside it");
        out.push_back(std::move(d));
    }
    {
        std::vector<double> u(n, 0.0);
        for (size_t i = 0; i < n; ++i) {
            const double um = input.measuredStandard.empty() ? 0.0 : input.measuredStandard[i];
            u[i] = std::sqrt(um * um + input.predictedStandard * input.predictedStandard);
        }
        vis::QuantityInfo q = input.quantity;
        q.id += "_uncertainty";
        q.name += " combined standard uncertainty";
        FieldDataset d = make("uncertainty", "Combined standard uncertainty", q, vis::Provenance::Derived, std::move(u), "comparison",
                              input.measurementSource + " - " + input.modelSource);
        d.metadata.derivation = {"sqrt(u_measured^2 + u_model^2) at each measured point"};
        if (input.measuredStandard.empty())
            d.metadata.assumptions.push_back("the measurement states no uncertainty: this is the model's alone");
        if (input.predictedStandard == 0.0)
            d.metadata.assumptions.push_back("the model's uncertainty is not stated: this is the measurement's alone");
        d.metadata.declareUnknown("uncertainty", "an uncertainty of an uncertainty is not stated");
        out.push_back(std::move(d));
    }
    for (FieldDataset& d : out)
        if (Status s = d.validate(); !s)
            return R::failure(s.message());
    return out;
}

// --- the whole view ----------------------------------------------------------------------------------

const FieldDataset* ArchitectureView::find(const std::string& id) const
{
    for (const auto& d : datasets)
        if (d.id == id)
            return d.dataset.get();
    return nullptr;
}

json ArchitectureView::summary() const
{
    json rows = json::array();
    for (const auto& d : datasets) {
        const FieldDataset& f = *d.dataset;
        double lo = std::numeric_limits<double>::infinity(), hi = -lo;
        const int components = f.layout.components();
        for (size_t t = 0; t < f.tupleCount(); ++t) {
            if (!f.valid(t))
                continue;
            double v = 0.0;
            if (components == 1) {
                v = f.real(0, t);
            } else if (f.layout.rank == 1) {
                v = f.vector(0, t).norm();
            } else {
                v = f.tensor(0, t).real().norm();
            }
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        rows.push_back({{"id", d.id},
                        {"name", f.name},
                        {"quantity", f.metadata.quantity.name},
                        {"unit", f.metadata.quantity.unit},
                        {"representation", f.metadata.representation},
                        {"scale", f.metadata.scale},
                        {"provenance", std::string(vis::toString(f.metadata.provenance))},
                        {"rank", f.layout.rank},
                        {"tuples", f.tupleCount()},
                        {"categories", f.categories},
                        {"range", std::isfinite(lo) ? json{lo, hi} : json(nullptr)}});
    }
    return rows;
}

Result<ArchitectureView> architectureView(const matter::Architecture& a, const Project& project, const json& options)
{
    using R = Result<ArchitectureView>;
    const std::string featureId = options.value("feature", std::string()), regionId = options.value("region", std::string());
    if (featureId.empty() == regionId.empty())
        return R::failure("name one feature or one region whose architecture to show");
    json modelOptions = {{"voxels", options.value("voxels", 24)}};
    if (!featureId.empty())
        modelOptions["feature"] = featureId;
    else
        modelOptions["region"] = regionId;
    auto built = microstructureModel(a, project, modelOptions);
    if (!built)
        return R::failure(built.message());
    const MicrostructureModel& model = built.value();
    const matter::Feature* feature = featureId.empty() ? nullptr : a.feature(featureId);
    const std::string host = feature ? feature->region : regionId;
    const std::string source = a.id + "/" + (feature ? featureId : regionId);

    PhaseRoles roles;
    for (size_t p = 0; p < model.rve.phases.size(); ++p) {
        const std::string material = p < model.phaseMaterials.size() ? model.phaseMaterials[p] : std::string();
        if (material == "void")
            roles.roles.push_back("void");
        else if (feature && (material == feature->materialId || material == feature->substance))
            roles.roles.push_back(feature->kind);
        else
            roles.roles.push_back(feature ? "host" : "phase");
    }
    ArchitectureView view;
    const auto add = [&](FieldDataset d) {
        const std::string id = d.id;
        view.datasets.push_back({id, std::make_shared<const FieldDataset>(std::move(d))});
        return id;
    };
    const multiscale::ResolutionReport resolution = multiscale::resolutionOf(model.rve, options.value("requiredVoxels", 4));
    if (!resolution.resolved)
        view.warnings.push_back("the voxel model does not resolve every phase: refine it (\"voxels\") before reading fields inside the thin phases");

    json levels = json::array();
    std::vector<std::string> cellIds, representativeIds, localIds, componentIds;
    auto cell = microstructureDatasets(model, roles, source, 1);
    if (!cell)
        return R::failure(cell.message());
    for (FieldDataset& d : cell.value())
        cellIds.push_back(add(std::move(d)));
    const int repeat = options.value("repeat", 2);
    if (repeat > 1 && model.rve.periodic) {
        auto rep = microstructureDatasets(model, roles, source, repeat);
        if (!rep)
            return R::failure(rep.message());
        for (FieldDataset& d : rep.value())
            representativeIds.push_back(add(std::move(d)));
    }
    json contribution = nullptr;
    const std::string solve = options.value("solve", std::string());
    if (!solve.empty()) {
        auto local = localFieldDatasets(model, project, options, source);
        if (!local)
            return R::failure(local.message());
        for (FieldDataset& d : local.value().cell)
            cellIds.push_back(add(std::move(d)));
        for (FieldDataset& d : local.value().local)
            localIds.push_back(add(std::move(d)));
        if (solve == "thermal") {
            // How the cell contributes to the component: its periodic homogenization, placed over the host region.
            json h = modelOptions;
            h["property"] = "thermal";
            for (const char* key : {"voidConductivity", "requiredVoxels"})
                if (options.contains(key))
                    h[key] = options[key];
            auto homogenized = homogenizeMicrostructure(a, project, h);
            if (!homogenized)
                return R::failure(homogenized.message());
            const json& t = homogenized.value()["tensor"];
            Eigen::Matrix3d K;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                    K(i, j) = t[static_cast<size_t>(i)][static_cast<size_t>(j)].get<double>();
            K = 0.5 * (K + K.transpose());
            std::array<double, 3> lo{0.0, 0.0, 0.0};
            const auto hi = boxOfRegion(a, host, lo);
            Vec3 mn(0.0, 0.0, 0.0), mx(model.rve.size[0], model.rve.size[1], model.rve.size[2]);
            std::string placed = "over one cell (the host region's extent gives no box)";
            if (hi) {
                mn = Vec3(lo[0], lo[1], lo[2]);
                mx = Vec3((*hi)[0], (*hi)[1], (*hi)[2]);
                placed = "over the host region '" + host + "'";
            }
            const std::vector<std::string> derivation{"periodic homogenization of the cell's voxel model (" + source + "/cell/phase)",
                                                      "placed " + placed};
            auto tensor = tensorBoxDataset(K, {"thermal_conductivity", "thermal conductivity", "W/(m K)"}, mn, mx, options.value("tensorSamples", 3),
                                           "architecture", source, "component", derivation);
            if (!tensor)
                return R::failure(tensor.message());
            componentIds.push_back(add(std::move(tensor.value())));
            if (options.value("directional", true)) {
                auto surface = vis::directionalSurface(K, 3);
                if (!surface)
                    return R::failure(surface.message());
                const Vec3 extent = mx - mn;
                const double radius = 0.25 * extent.minCoeff();
                auto directional = directionalPropertyDataset(surface.value(), {"thermal_conductivity", "thermal conductivity", "W/(m K)"},
                                                              0.5 * (mn + mx), radius / std::max(surface.value().maximum, 1e-300), "architecture", source,
                                                              "homogenized", "component");
                if (!directional)
                    return R::failure(directional.message());
                componentIds.push_back(add(std::move(directional.value())));
            }
            json validity = nullptr;
            if (auto separation = scaleSeparationOf(a, project, modelOptions); separation)
                validity = separation.value();
            else
                validity = {{"status", "not-assessed"}, {"reason", separation.message()}};
            contribution = {{"from", source + "/cell/phase"},
                            {"to", componentIds.front()},
                            {"method", "periodic homogenization of steady conduction through the voxel model"},
                            {"tensor", t},
                            {"unit", "W/(m K)"},
                            {"reliable", homogenized.value().value("reliable", false)},
                            {"validity", validity},
                            {"note", "the component shows the effective tensor only: the cell's local fields are not in it"}};
        } else {
            contribution = {{"status", "not-shown"},
                            {"reason", "the effective permittivity of a cell is derived by the multiscale derivations; the component level shows the "
                                       "conduction tensor only"}};
        }
        json fields = local.value().summary;
        view.navigation["localFields"] = fields;
    }
    // Manufacturing maps for the host region's process (or the one named).
    std::string processId = options.value("process", std::string());
    if (processId.empty())
        if (const matter::FunctionalRegion* r = a.region(host))
            processId = r->process;
    if (const matter::Process* process = processId.empty() ? nullptr : a.process(processId)) {
        auto maps = manufacturingDatasets(model, manufacturingLimitsOf(*process), source);
        if (!maps)
            return R::failure(maps.message());
        for (FieldDataset& d : maps.value().datasets)
            cellIds.push_back(add(std::move(d)));
        view.manufacturing = maps.value().report;
    } else {
        view.manufacturing = {{"status", "not-assessed"},
                              {"reason", processId.empty() ? "the host region names no process" : "the architecture has no process '" + processId + "'"}};
    }
    const auto level = [](const char* scale, const char* representation, const std::vector<std::string>& ids, const std::string& what) {
        return json{{"scale", scale}, {"representation", representation}, {"datasets", ids}, {"shows", what}};
    };
    if (!componentIds.empty())
        levels.push_back(level("component", "homogenized", componentIds, "the host region '" + host + "' with the cell's effective tensor"));
    else
        levels.push_back({{"scale", "component"}, {"representation", "homogenized"}, {"datasets", json::array()},
                          {"shows", "nothing yet: the effective tensor is computed with \"solve\": \"thermal\""}});
    if (!representativeIds.empty())
        levels.push_back(level("representative", "resolved", representativeIds, "the periodic cell repeated " + std::to_string(repeat) + " times per axis"));
    levels.push_back(level("cell", "resolved", cellIds, "the cell's voxel model: phases, interfaces, local fields, manufacturing maps"));
    if (!localIds.empty())
        levels.push_back(level("local", "resolved", localIds, "the local region around the largest flux"));
    view.navigation["levels"] = levels;
    view.navigation["contribution"] = contribution;
    view.navigation["source"] = source;
    view.navigation["resolution"] = resolution.toJson();
    view.navigation["hierarchy"] = "the architecture's levels and references: MatterService evaluate \"hierarchy\"";
    return view;
}

}  // namespace resonant::coupling
