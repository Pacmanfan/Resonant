#include "coupling/VisualizationAdapters.h"

#include "acoustics/FieldGrid.h"
#include "atomistic/Crystal.h"
#include "atomistic/MolecularDynamics.h"
#include "coupling/MatterVisualization.h"
#include "electromagnetics/EmStudy.h"
#include "experiments/MeasurementRecord.h"
#include "fdtd/FdtdSetup.h"
#include "mechanics/LayeredSolid.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace resonant::coupling {

namespace vis = visualization;
using vis::FieldDataset;
using vis::ValueView;

namespace {

constexpr const char* kPhasorConvention = "e^{+j omega t}";

std::string number(double v)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.4g", v);
    return buffer;
}

std::string ordinal(int n)
{
    const int last = n % 10, lastTwo = n % 100;
    const char* suffix = (lastTwo >= 11 && lastTwo <= 13) ? "th" : last == 1 ? "st" : last == 2 ? "nd" : last == 3 ? "rd" : "th";
    return std::to_string(n) + suffix;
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

std::string resolutionOf(const vis::StructuredGrid& g, const std::string& note = {})
{
    return std::to_string(g.nu) + " x " + std::to_string(g.nv) + " x " + std::to_string(g.nw) + " samples, spacing " + number(g.maxSpacing() * 1e3) +
           " mm" + (note.empty() ? "" : ", " + note);
}

std::string resultName(const SimulationResult& r)
{
    return r.name.empty() ? r.id.str() : r.name + (r.id.isNull() ? "" : " (" + r.id.str() + ")");
}

void stateSolver(vis::Metadata& m, const SimulationResult& r, const char* fallbackReason)
{
    m.sourceSolver = r.metadata.solverId;
    if (m.sourceSolver.empty())
        m.declareUnknown("source-solver", fallbackReason);
    m.sourceResult = resultName(r);
    if (m.sourceResult.empty())
        m.declareUnknown("source-result", "the result carries neither a name nor an id");
}

template <typename T>
std::shared_ptr<const void> keep(const std::shared_ptr<T>& p)
{
    return std::static_pointer_cast<const void>(p);
}

Result<FieldDataset> checked(FieldDataset d)
{
    if (Status s = d.validate(); !s)
        return Result<FieldDataset>::failure(s.message());
    return d;
}

Result<vis::ParticleDataset> checked(vis::ParticleDataset d)
{
    if (Status s = d.validate(); !s)
        return Result<vis::ParticleDataset>::failure(s.message());
    return d;
}

std::string fdtdPrecision(const fdtd::FdtdResult& r)
{
    return r.output.backend.empty() ? std::string() : r.output.backend;
}

void fdtdCommon(vis::Metadata& m, const fdtd::FdtdResult& r)
{
    stateSolver(m, r, "the run's metadata names no solver");
    m.computedPrecision = fdtdPrecision(r);
    if (m.computedPrecision.empty())
        m.declareUnknown("computed-precision", "the run did not record its backend");
    m.declareUnknown("uncertainty", "the solver states its dispersion (phase-velocity error " + number(r.plan.phaseVelocityError * 100.0) + " % at " +
                                        number(r.plan.highestFrequency) + " Hz, " + number(r.plan.pointsPerWavelength) +
                                        " cells per wavelength) but no uncertainty of the pressure values");
    m.assumptions = r.plan.assumptions;
}

}  // namespace

// --- acoustics -----------------------------------------------------------------------------------

Result<FieldDataset> acousticFieldDataset(std::shared_ptr<const acoustics::FieldResult> r)
{
    if (!r)
        return Result<FieldDataset>::failure("no acoustic field");
    FieldDataset d;
    d.id = r->id.str();
    d.name = r->name;
    const vis::StructuredGrid grid = gridOf(r->frame);
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    d.complex = true;
    vis::Metadata& m = d.metadata;
    stateSolver(m, *r, "the field's metadata names no solver");
    m.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    m.time.kind = vis::TimeKind::Harmonic;
    m.time.frequencyHz = r->frequencyHz;
    m.time.phaseConvention = kPhasorConvention;
    m.time.amplitude = "peak";
    m.spacing = grid.maxSpacing();
    const double wavelength = r->frequencyHz > 0.0 ? r->medium.soundSpeed / r->frequencyHz : 0.0;
    m.resolution = resolutionOf(grid, wavelength > 0.0 && m.spacing > 0.0 ? number(wavelength / m.spacing) + " samples per wavelength" : std::string());
    m.interpolation = vis::Interpolation::Linear;
    m.computedPrecision = "double (evaluated), stored in single precision";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "the analytical field model states no uncertainty of its values; its assumptions are listed");
    m.assumptions = r->assumptions;
    m.assumptions.push_back("the field was evaluated at the samples only: between them linear interpolation is a display reconstruction");
    if (r->excludedSources > 0)
        m.assumptions.push_back(std::to_string(r->excludedSources) + " source(s) at another frequency are not in this field");
    d.frames.push_back({0.0, {ValueView::wrap(keep(r), r->pressure.data(), r->pressure.size())}});
    if (!r->nearSource.empty())
        d.mask = vis::Mask{ValueView::wrap(keep(r), r->nearSource.data(), r->nearSource.size()), false,
                           "inside a source's near-field limit: the point-source model does not apply there"};
    return checked(std::move(d));
}

// --- full wave -----------------------------------------------------------------------------------

Result<FieldDataset> fdtdSnapshotDataset(std::shared_ptr<const fdtd::FdtdResult> r)
{
    if (!r)
        return Result<FieldDataset>::failure("no full-wave result");
    if (r->output.snapshots.empty())
        return Result<FieldDataset>::failure("the run recorded no snapshots (Recording::snapshotCount was 0)");
    FieldDataset d;
    d.id = r->id.str() + "/snapshots";
    d.name = r->name + " - instantaneous pressure";
    const vis::StructuredGrid grid = gridOf(r->snapshotFrame());
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    vis::Metadata& m = d.metadata;
    fdtdCommon(m, *r);
    m.quantity = {"acoustic_pressure", "instantaneous acoustic pressure", "Pa"};
    m.time.kind = vis::TimeKind::Series;
    m.time.origin = "simulated time from the start of the run";
    m.spacing = grid.maxSpacing();
    const int stride = std::max(1, r->output.snapshotStride);
    m.resolution = resolutionOf(grid, stride == 1 ? "every cell" : "every " + ordinal(stride) + " cell");
    m.interpolation = vis::Interpolation::Linear;
    m.provenance = vis::Provenance::Computed;
    m.assumptions.insert(m.assumptions.begin(), "the pressure at the cell centres at each snapshot instant; between them linear interpolation "
                                                "(second order, as the scheme) is a display reconstruction");
    if (stride > 1)
        m.assumptions.push_back("snapshots keep every " + ordinal(stride) +
                                " cell: point samples, not averages (finer detail than the stride is not shown and may alias)");
    for (std::size_t i = 0; i < r->output.snapshots.size(); ++i) {
        const std::vector<float>& s = r->output.snapshots[i];
        if (s.size() != grid.pointCount())
            return Result<FieldDataset>::failure("snapshot " + std::to_string(i) + " has " + std::to_string(s.size()) + " samples for a " +
                                                 std::to_string(grid.pointCount()) + "-sample frame");
        d.frames.push_back({r->output.snapshotTimes[i], {ValueView::wrap(keep(r), s.data(), s.size())}});
    }
    return checked(std::move(d));
}

Result<FieldDataset> fdtdStatisticDataset(std::shared_ptr<const fdtd::FdtdResult> r, std::string_view statistic)
{
    if (!r)
        return Result<FieldDataset>::failure("no full-wave result");
    const bool peak = statistic == "peak";
    if (!peak && statistic != "exposure")
        return Result<FieldDataset>::failure("the statistics are 'peak' and 'exposure'");
    const std::vector<float>& values = peak ? r->output.peakMap : r->output.exposure;
    if (values.empty())
        return Result<FieldDataset>::failure("the run recorded no field statistics (Recording::fieldStatistics was off)");
    FieldDataset d;
    d.id = r->id.str() + "/" + std::string(statistic);
    d.name = r->name + (peak ? " - peak |p|" : " - exposure");
    const vis::StructuredGrid grid = gridOf(r->plan.frame);
    if (values.size() != grid.pointCount())
        return Result<FieldDataset>::failure("the statistic has " + std::to_string(values.size()) + " cells for a " +
                                             std::to_string(grid.pointCount()) + "-cell region");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    vis::Metadata& m = d.metadata;
    fdtdCommon(m, *r);
    m.quantity = peak ? vis::QuantityInfo{"acoustic_pressure.peak", "largest |p| over the run", "Pa"}
                      : vis::QuantityInfo{"acoustic_pressure.exposure", "pressure exposure (integral of p^2 dt)", "Pa^2 s"};
    m.time.kind = vis::TimeKind::Static;
    m.time.meaning = peak ? "the largest |p| each cell saw over every time step of the run" : "the integral of p^2 dt of each cell over the whole run";
    m.spacing = grid.maxSpacing();
    m.resolution = resolutionOf(grid, "every cell");
    m.interpolation = vis::Interpolation::Nearest;
    m.provenance = vis::Provenance::Computed;
    m.assumptions.insert(m.assumptions.begin(), "a statistic of each cell over time: not interpolated between cells (the largest value between two "
                                                "cells is not the interpolation of theirs)");
    d.frames.push_back({0.0, {ValueView::wrap(keep(r), values.data(), values.size())}});
    return checked(std::move(d));
}

Result<FieldDataset> fdtdHarmonicDataset(std::shared_ptr<const fdtd::FdtdResult> r)
{
    if (!r)
        return Result<FieldDataset>::failure("no full-wave result");
    if (r->output.harmonic.empty() || !(r->output.harmonicFrequencyHz > 0.0))
        return Result<FieldDataset>::failure("the run recorded no harmonic field (a continuous signal with a harmonic analysis frequency)");
    FieldDataset d;
    d.id = r->id.str() + "/harmonic";
    d.name = r->name + " - steady-state pressure";
    const vis::StructuredGrid grid = gridOf(r->plan.frame);
    if (r->output.harmonic.size() != grid.pointCount())
        return Result<FieldDataset>::failure("the harmonic field does not match the region's cells");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    d.complex = true;
    vis::Metadata& m = d.metadata;
    fdtdCommon(m, *r);
    m.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    m.time.kind = vis::TimeKind::Harmonic;
    m.time.frequencyHz = r->output.harmonicFrequencyHz;
    m.time.phaseConvention = kPhasorConvention;
    m.time.amplitude = "peak";
    m.spacing = grid.maxSpacing();
    m.resolution = resolutionOf(grid, "every cell");
    m.interpolation = vis::Interpolation::Linear;
    m.provenance = vis::Provenance::Computed;
    m.assumptions.insert(m.assumptions.begin(), "the complex amplitude at " + number(r->output.harmonicFrequencyHz) + " Hz from the window " +
                                                    number(r->output.harmonicStart * 1e3) + " .. " + number(r->output.harmonicEnd * 1e3) +
                                                    " ms of the run (steady state assumed there)");
    d.frames.push_back({0.0, {ValueView::wrap(keep(r), r->output.harmonic.data(), r->output.harmonic.size())}});
    return checked(std::move(d));
}

Result<FieldDataset> fdtdMaterialDataset(std::shared_ptr<const fdtd::FdtdResult> r)
{
    if (!r)
        return Result<FieldDataset>::failure("no full-wave result");
    FieldDataset d;
    d.id = r->id.str() + "/material";
    d.name = r->name + " - materials";
    const vis::StructuredGrid grid = gridOf(r->plan.frame);
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    vis::Metadata& m = d.metadata;
    fdtdCommon(m, *r);
    m.declareUnknown("uncertainty", "a material index is exact; the staircase it makes of curved boundaries is stated in the assumptions");
    m.quantity = {"material", "material of the cell", "1"};
    m.time.kind = vis::TimeKind::Static;
    m.spacing = grid.maxSpacing();
    m.resolution = resolutionOf(grid, "every cell");
    m.interpolation = vis::Interpolation::Nearest;
    m.provenance = vis::Provenance::Computed;
    m.assumptions.insert(m.assumptions.begin(), "each cell takes one material (a staircase of the objects' boundaries): constant over the cell, "
                                                "never blended");
    d.categories = r->materialNames;
    if (r->materialMap.empty()) {
        m.assumptions.push_back("the region holds only the propagation medium");
        d.frames.push_back({0.0, {ValueView::own(std::vector<std::uint8_t>(grid.pointCount(), 0))}});
    } else {
        if (r->materialMap.size() != grid.pointCount())
            return Result<FieldDataset>::failure("the material map does not match the region's cells");
        d.frames.push_back({0.0, {ValueView::wrap(keep(r), r->materialMap.data(), r->materialMap.size())}});
    }
    return checked(std::move(d));
}

// --- electromagnetics ----------------------------------------------------------------------------

Result<FieldDataset> emFieldDataset(std::shared_ptr<const em::EmFieldResult> r, char field)
{
    if (!r)
        return Result<FieldDataset>::failure("no electromagnetic field");
    const bool electric = field == 'E' || field == 'e';
    if (!electric && field != 'H' && field != 'h')
        return Result<FieldDataset>::failure("the fields are 'E' and 'H'");
    if (!electric && !r->hasH)
        return Result<FieldDataset>::failure("the result holds no magnetic field");
    const auto& components = electric ? r->e : r->h;
    FieldDataset d;
    d.id = r->id.str() + (electric ? "/E" : "/H");
    d.name = r->name + (electric ? " - E" : " - H");
    vis::StructuredGrid grid;
    grid.origin = r->grid.origin;
    grid.axisU = r->grid.axisU;
    grid.axisV = r->grid.axisV;
    grid.axisW = r->grid.axisW;
    grid.nu = r->grid.nu;
    grid.nv = r->grid.nv;
    grid.nw = r->grid.nw;
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(grid));
    d.layout = vis::ComponentLayout::vector();
    d.complex = true;
    vis::Metadata& m = d.metadata;
    stateSolver(m, *r, "the field's metadata names no solver");
    m.quantity = electric ? vis::QuantityInfo{"electric_field", "electric field", "V/m"} : vis::QuantityInfo{"magnetic_field", "magnetic field", "A/m"};
    m.time.kind = vis::TimeKind::Harmonic;
    m.time.frequencyHz = r->frequencyHz;
    m.time.phaseConvention = kPhasorConvention;
    m.time.amplitude = "peak";
    m.spacing = grid.maxSpacing();
    m.resolution = resolutionOf(grid);
    m.interpolation = vis::Interpolation::Linear;
    m.computedPrecision = "double (evaluated), stored in single precision";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "the analytical radiator models state no uncertainty of their values; their assumptions are listed");
    m.assumptions = r->assumptions;
    m.assumptions.push_back("components in the world frame; the field was evaluated at the samples only (linear interpolation between them is "
                            "a display reconstruction)");
    vis::FieldFrame frame;
    for (const auto& c : components) {
        if (c.size() != grid.pointCount())
            return Result<FieldDataset>::failure("a field component does not match the sample grid");
        frame.components.push_back(ValueView::wrap(keep(r), c.data(), c.size()));
    }
    d.frames.push_back(std::move(frame));
    if (!r->excluded.empty())
        d.mask = vis::Mask{ValueView::wrap(keep(r), r->excluded.data(), r->excluded.size()), false,
                           "on a source, behind a ground plane or inside a conductor: the radiator models do not apply"};
    return checked(std::move(d));
}

// --- layered solids ------------------------------------------------------------------------------

Result<std::shared_ptr<const vis::Geometry>> layeredGeometry(std::shared_ptr<const mechanics::LayeredStaticResult> r,
                                                             const std::vector<std::string>& layerNames)
{
    using R = Result<std::shared_ptr<const vis::Geometry>>;
    if (!r)
        return R::failure("no layered-solid result");
    const mechanics::StructuralModel& model = r->mesh.structure;
    if (model.kind != mechanics::ElementKind::Solid20)
        return R::failure("a layered solid is meshed with 20-node hexahedra");
    vis::CellMesh mesh;
    // The solver's node array, used in place (an aliasing pointer keeps the result alive).
    mesh.points = std::shared_ptr<const std::vector<Vec3>>(r, &model.nodes);
    mesh.offsets.reserve(model.elements.size() + 1);
    mesh.connectivity.reserve(model.elements.size() * 20);
    for (const mechanics::Element& e : model.elements) {
        std::vector<std::uint32_t> nodes(20);
        for (int k = 0; k < 20; ++k)
            nodes[static_cast<std::size_t>(k)] = static_cast<std::uint32_t>(e.nodes[static_cast<std::size_t>(k)]);
        mesh.addCell(vis::CellType::Hexa20, nodes);
    }
    int layers = 0;
    for (int l : r->mesh.elementLayer) {
        mesh.cellRegion.push_back(l);
        layers = std::max(layers, l + 1);
    }
    vis::Geometry g = vis::Geometry::ofMesh(std::move(mesh));
    for (int l = 0; l < layers; ++l) {
        const std::string label = static_cast<std::size_t>(l) < layerNames.size() ? layerNames[static_cast<std::size_t>(l)] : "layer " + std::to_string(l + 1);
        g.regions.push_back({"layer-" + std::to_string(l), label, "", "layer"});
    }
    if (Status s = g.validate(); !s)
        return R::failure(s.message());
    return std::shared_ptr<const vis::Geometry>(std::make_shared<const vis::Geometry>(std::move(g)));
}

namespace {

void layeredCommon(vis::Metadata& m, const mechanics::LayeredStaticResult& r, const vis::Geometry& g)
{
    m.sourceSolver = "mechanics.layered-static (20-node hexahedra" + (r.fidelity.empty() ? std::string() : ", " + r.fidelity) + ")";
    m.declareUnknown("source-result", "a layered-solid solution carries no result identity of its own");
    m.time.kind = vis::TimeKind::Static;
    m.time.meaning = "the static equilibrium under the stated loads";
    m.spacing = g.characteristicSpacing();
    m.resolution = std::to_string(g.cellCount()) + " 20-node elements, " + std::to_string(g.pointCount()) + " nodes";
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "the finite-element solution states no error estimate (mesh convergence is not checked here)");
    m.assumptions = r.assumptions;
    for (const std::string& w : r.warnings)
        m.assumptions.push_back("warning: " + w);
    if (!r.converged)
        m.assumptions.push_back("warning: the contact iteration did not converge");
}

}  // namespace

Result<FieldDataset> layeredDisplacementDataset(std::shared_ptr<const mechanics::LayeredStaticResult> r, std::shared_ptr<const vis::Geometry> geometry)
{
    if (!r)
        return Result<FieldDataset>::failure("no layered-solid result");
    if (!geometry) {
        auto g = layeredGeometry(r);
        if (!g)
            return Result<FieldDataset>::failure(g.message());
        geometry = g.value();
    }
    const std::size_t nodes = r->mesh.structure.nodes.size();
    if (static_cast<std::size_t>(r->displacement.size()) != 3 * nodes || geometry->pointCount() != nodes)
        return Result<FieldDataset>::failure("the displacement does not match the mesh (3 dofs per node)");
    FieldDataset d;
    d.name = "displacement";
    d.geometry = geometry;
    d.layout = vis::ComponentLayout::vector();
    vis::Metadata& m = d.metadata;
    layeredCommon(m, *r, *geometry);
    m.quantity = {"displacement", "displacement", "m"};
    m.interpolation = vis::Interpolation::ElementShape;
    m.assumptions.push_back("the nodal displacement (world axes); inside an element the element's quadratic shape functions");
    vis::FieldFrame frame;
    // Interleaved ux, uy, uz per node: three views into the solver's dof vector.
    for (int c = 0; c < 3; ++c)
        frame.components.push_back(ValueView::wrap(keep(r), r->displacement.data() + c, nodes, 3 * static_cast<std::ptrdiff_t>(sizeof(double))));
    d.frames.push_back(std::move(frame));
    return checked(std::move(d));
}

Result<FieldDataset> layeredStressDataset(std::shared_ptr<const mechanics::LayeredStaticResult> r, std::shared_ptr<const vis::Geometry> geometry)
{
    if (!r)
        return Result<FieldDataset>::failure("no layered-solid result");
    if (!geometry) {
        auto g = layeredGeometry(r);
        if (!g)
            return Result<FieldDataset>::failure(g.message());
        geometry = g.value();
    }
    if (r->elements.size() != geometry->cellCount() || r->elements.empty())
        return Result<FieldDataset>::failure("the element results do not match the mesh");
    FieldDataset d;
    d.name = "stress";
    d.geometry = geometry;
    d.association = vis::Association::Cell;
    d.layout = vis::ComponentLayout::symmetricTensor({"xx", "yy", "zz", "xy", "yz", "zx"});
    vis::Metadata& m = d.metadata;
    layeredCommon(m, *r, *geometry);
    m.quantity = {"stress", "Cauchy stress", "Pa"};
    m.interpolation = vis::Interpolation::CellConstant;
    m.assumptions.push_back("the stress at each element's centre (world axes, Voigt order xx yy zz xy yz zx), constant over the element: the "
                            "solver's resolution; nothing is averaged to the nodes");
    vis::FieldFrame frame;
    const auto stride = static_cast<std::ptrdiff_t>(sizeof(mechanics::LayeredElementResult));
    for (int c = 0; c < 6; ++c)
        frame.components.push_back(ValueView::wrap(keep(r), &r->elements.front().stress(c), r->elements.size(), stride));
    d.frames.push_back(std::move(frame));
    return checked(std::move(d));
}

Result<std::vector<FieldDataset>> layeredInterfaceDatasets(std::shared_ptr<const mechanics::LayeredStaticResult> r, const std::vector<std::string>& names)
{
    if (!r)
        return Result<std::vector<FieldDataset>>::failure("no layered-solid result");
    if (r->interfacePoints.empty())
        return Result<std::vector<FieldDataset>>::failure("the result has no interface points (a body of one layer)");
    const std::size_t n = r->interfacePoints.size();
    const auto stride = static_cast<std::ptrdiff_t>(sizeof(mechanics::LayeredInterfaceResult));
    const auto& first = r->interfacePoints.front();
    auto geometry = std::make_shared<vis::Geometry>(
        vis::Geometry::ofPoints(std::shared_ptr<const std::vector<Vec3>>(std::make_shared<std::vector<Vec3>>([&] {
            std::vector<Vec3> p;
            p.reserve(n);
            for (const auto& i : r->interfacePoints)
                p.push_back(i.position);
            return p;
        }()))));
    int interfaces = 0;
    for (const auto& i : r->interfacePoints)
        interfaces = std::max(interfaces, i.interface + 1);
    for (int k = 0; k < interfaces; ++k)
        geometry->regions.push_back({"interface-" + std::to_string(k),
                                     k < static_cast<int>(names.size()) ? names[static_cast<std::size_t>(k)] : "interface " + std::to_string(k), "",
                                     "interface"});
    std::shared_ptr<const vis::Geometry> shared = geometry;
    const auto base = [&](const std::string& name, vis::QuantityInfo quantity) {
        FieldDataset d;
        d.name = name;
        d.geometry = shared;
        vis::Metadata& m = d.metadata;
        layeredCommon(m, *r, *shared);
        m.spacing = shared->characteristicSpacing();
        m.resolution = std::to_string(n) + " interface Gauss points (9 per interface element)";
        m.quantity = std::move(quantity);
        m.interpolation = vis::Interpolation::None;
        m.assumptions.push_back("values at the Gauss points of the interface elements, where the solver evaluates the interface law");
        return d;
    };
    std::vector<FieldDataset> out;
    // The state, as categories.
    static const std::vector<std::string> states = {"bonded", "stick", "slip", "open", "debonded"};
    std::vector<std::int32_t> state(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto it = std::find(states.begin(), states.end(), r->interfacePoints[i].state);
        if (it == states.end())
            return Result<std::vector<FieldDataset>>::failure("unknown interface state '" + r->interfacePoints[i].state + "'");
        state[i] = static_cast<std::int32_t>(it - states.begin());
    }
    FieldDataset s = base("interface state", {"interface_state", "interface state", "1"});
    s.categories = states;
    s.frames.push_back({0.0, {ValueView::own(std::move(state))}});
    out.push_back(std::move(s));
    const auto wrapped = [&](const std::string& name, vis::QuantityInfo q, const double* field) {
        FieldDataset d = base(name, std::move(q));
        d.frames.push_back({0.0, {ValueView::wrap(keep(r), field, n, stride)}});
        out.push_back(std::move(d));
    };
    wrapped("normal traction", {"normal_traction", "normal traction (positive in tension)", "Pa"}, &first.normalTraction);
    wrapped("shear traction", {"shear_traction", "shear traction", "Pa"}, &first.shearTraction);
    wrapped("opening", {"opening", "interface opening (normal jump)", "m"}, &first.opening);
    wrapped("slip", {"slip", "interface slip", "m"}, &first.slip);
    // The failure index where the interface states its strengths.
    std::vector<double> failure(n, 0.0);
    std::vector<std::uint8_t> known(n, 0);
    bool any = false;
    for (std::size_t i = 0; i < n; ++i)
        if (r->interfacePoints[i].failureIndex) {
            failure[i] = *r->interfacePoints[i].failureIndex;
            known[i] = 1;
            any = true;
        }
    if (any) {
        FieldDataset f = base("failure index", {"failure_index", "interface failure index (max(t_n, 0) / N)^2 + (t_s / S)^2", "1"});
        f.frames.push_back({0.0, {ValueView::own(std::move(failure))}});
        f.mask = vis::Mask{ValueView::own(std::move(known)), true, "the interface states no strengths"};
        out.push_back(std::move(f));
    }
    for (FieldDataset& d : out)
        if (Status st = d.validate(); !st)
            return Result<std::vector<FieldDataset>>::failure(d.name + ": " + st.message());
    return out;
}

// --- the matter view -----------------------------------------------------------------------------

Result<FieldDataset> matterViewDataset(std::shared_ptr<const MatterView> view)
{
    if (!view)
        return Result<FieldDataset>::failure("no material view");
    if (!view->field)
        return Result<FieldDataset>::failure("the view holds no field (its geometry only)");
    const ViewField& f = *view->field;
    if (f.values.size() != f.positions.size())
        return Result<FieldDataset>::failure("the view's field has a value count different from its positions");
    vis::CellMesh mesh;
    mesh.points = std::shared_ptr<const std::vector<Vec3>>(view, &f.positions);
    for (const auto& t : f.triangles)
        mesh.addCell(vis::CellType::Triangle, {t[0], t[1], t[2]});
    vis::Geometry g = vis::Geometry::ofMesh(std::move(mesh));
    for (const ViewSurface& s : view->regions)
        g.regions.push_back({s.id, s.label, s.material, ""});  // the view does not say what kind its regions are
    vis::Feature boundaries{vis::FeatureKind::LayerBoundary, "layer-boundaries", "layer boundaries", "lines on the outer surface where two layers meet", {}};
    for (const ViewLine& l : view->layerBoundaries)
        boundaries.segments.push_back({l.from, l.to});
    if (!boundaries.segments.empty())
        g.features.push_back(std::move(boundaries));
    for (const ViewInterface& i : view->interfaces) {
        vis::Feature feature{vis::FeatureKind::Interface, i.id, i.id, "mechanical: " + i.mechanical + "; thermal: " + i.thermal, {}};
        for (const ViewLine& l : i.outline)
            feature.segments.push_back({l.from, l.to});
        g.features.push_back(std::move(feature));
    }
    for (std::size_t k = 0; k < view->directions.size(); ++k) {
        const ViewGlyph& glyph = view->directions[k];
        g.features.push_back({vis::FeatureKind::Direction, "direction-" + std::to_string(k), glyph.layer, glyph.basis, {{glyph.at, glyph.at + glyph.direction}}});
    }
    FieldDataset d;
    d.id = view->architecture + "/" + view->stack + "/" + f.key;
    d.name = f.label;
    const bool perElement = f.sampling == "per element";
    vis::Metadata& m = d.metadata;
    m.sourceSolver = f.source;
    if (m.sourceSolver.empty())
        m.declareUnknown("source-solver", "the view's field names no solver");
    m.sourceResult = view->architecture + " / " + view->stack;
    m.quantity = {f.key, f.label, f.unit};
    m.frame = "stack";
    m.time.kind = vis::TimeKind::Static;
    m.spacing = g.characteristicSpacing();
    m.resolution = std::to_string(view->elements) + " elements, " + std::to_string(f.triangles.size()) + " surface triangles, " + f.sampling;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "the stack analyses state no uncertainty of their values");
    m.assumptions = view->notes;
    m.assumptions.push_back("positions in the stack's frame: x along its length, y across it, z its normal from the base");
    if (perElement) {
        // The view repeats the element's value at every vertex of its faces: one value per triangle (copied).
        d.association = vis::Association::Cell;
        m.interpolation = vis::Interpolation::CellConstant;
        std::vector<double> perTriangle;
        perTriangle.reserve(f.triangles.size());
        for (const auto& t : f.triangles)
            perTriangle.push_back(f.values[t[0]]);
        d.geometry = std::make_shared<const vis::Geometry>(std::move(g));
        d.frames.push_back({0.0, {ValueView::own(std::move(perTriangle))}});
        m.assumptions.push_back("one value per element at its centre, constant over the element's surface faces");
    } else {
        m.interpolation = vis::Interpolation::Linear;
        d.geometry = std::make_shared<const vis::Geometry>(std::move(g));
        d.frames.push_back({0.0, {ValueView::wrap(std::static_pointer_cast<const void>(view), f.values.data(), f.values.size())}});
        m.assumptions.push_back("the solver's nodal values on the triangulated quadratic faces (face centres from the serendipity face): linear "
                                "between them");
    }
    return checked(std::move(d));
}

// --- measurements --------------------------------------------------------------------------------

namespace {

vis::UncertaintyCategory categoryOf(experiments::UncertaintyType type)
{
    switch (type) {
    case experiments::UncertaintyType::Model: return vis::UncertaintyCategory::Model;
    case experiments::UncertaintyType::NumericalSimulation: return vis::UncertaintyCategory::Numerical;
    default: return vis::UncertaintyCategory::Measurement;
    }
}

vis::Provenance provenanceOf(const experiments::MeasurementRecord& r)
{
    using C = experiments::DataCategory;
    if (r.simulatedDevice)
        return vis::Provenance::Synthetic;
    switch (r.category) {
    case C::Raw:
    case C::Calibrated: return vis::Provenance::Measured;
    case C::Processed:
    case C::Reconstructed: return vis::Provenance::Derived;
    case C::Simulated: return vis::Provenance::Computed;
    case C::Command: return vis::Provenance::Synthetic;
    }
    return vis::Provenance::Measured;
}

}  // namespace

Result<FieldDataset> measurementDataset(const experiments::MeasurementRecord& r, std::shared_ptr<const experiments::MeasurementData> data)
{
    using K = experiments::MeasurementKind;
    if (!data)
        return Result<FieldDataset>::failure("no measurement data");
    vis::SampledAxis axis;
    const std::size_t n = data->size();
    axis.count = n;
    switch (r.kind) {
    case K::TimeSeries:
        if (!(r.timeBase.sampleRateHz > 0.0))
            return Result<FieldDataset>::failure("the time series states no sample rate");
        axis.quantity = {"time", "time from the first sample", "s"};
        axis.start = 0.0;
        axis.step = 1.0 / r.timeBase.sampleRateHz;
        break;
    case K::Spectrum:
    case K::PowerSpectrum:
    case K::TransferFunction:
        axis.quantity = {"frequency", "frequency", "Hz"};
        axis.values = ValueView::wrap(std::static_pointer_cast<const void>(data), data->axis.data(), data->axis.size());
        break;
    case K::Sweep: {
        const nlohmann::json described = r.acquisition.contains("axis") ? r.acquisition.at("axis") : nlohmann::json::object();
        const std::string quantity = described.value("quantity", std::string()), unit = described.value("unit", std::string());
        if (quantity.empty() || unit.empty())
            return Result<FieldDataset>::failure("the sweep does not state its swept quantity and unit (acquisition.axis)");
        axis.quantity = {quantity, described.value("name", quantity), unit};
        axis.values = ValueView::wrap(std::static_pointer_cast<const void>(data), data->axis.data(), data->axis.size());
        break;
    }
    default:
        return Result<FieldDataset>::failure("a " + std::string(experiments::toString(r.kind)) +
                                             " record is not a series on one axis (network parameters, single values and named vectors are not mapped)");
    }
    if (axis.values && axis.values->size() != n)
        return Result<FieldDataset>::failure("the record's axis has " + std::to_string(axis.values->size()) + " values for " + std::to_string(n) + " samples");
    FieldDataset d;
    d.id = r.id;
    d.name = r.quantity.describe() + " (" + std::string(experiments::toString(r.kind)) + ")";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofAxis(std::move(axis)));
    d.complex = data->isComplex();
    vis::Metadata& m = d.metadata;
    m.sourceSolver = r.simulatedDevice ? "simulated device " + r.deviceId : r.deviceId.empty() ? std::string() : "instrument " + r.deviceId + "/" + r.channelId;
    if (m.sourceSolver.empty())
        m.declareUnknown("source-solver", "the record names no device");
    m.sourceResult = r.id;
    if (m.sourceResult.empty())
        m.declareUnknown("source-result", "the record has no id");
    std::string id(experiments::toString(r.quantity.quantity));
    if (r.quantity.per)
        id += "_per_" + std::string(experiments::toString(*r.quantity.per));
    if (r.quantity.spectralDensity)
        id += "_psd";
    m.quantity = {id, r.quantity.describe(), r.quantity.unit()};
    m.frame = r.pose ? r.pose->frame : "sensor";
    m.time.kind = vis::TimeKind::Static;
    m.time.meaning = std::string("a ") + std::string(experiments::toString(r.kind)) + " on its axis";
    m.resolution = std::to_string(n) + " samples" + (r.kind == K::TimeSeries ? " at " + number(r.timeBase.sampleRateHz) + " Hz" : std::string());
    m.interpolation = vis::Interpolation::None;
    m.computedPrecision = std::string(experiments::toString(r.nativeFormat)) + " readings, stored in double precision";
    m.provenance = provenanceOf(r);
    for (const experiments::UncertaintyComponent& u : r.uncertainty.components)
        m.uncertainty.push_back({categoryOf(u.type), std::string(experiments::toString(u.source)) + (u.description.empty() ? "" : ": " + u.description) +
                                                         " (" + u.distribution + ")",
                                 u.absolute, u.relative, std::nullopt});
    if (r.acquisition.value("auxiliary", std::string()) == "standard-uncertainty" && data->auxiliary.size() == n)
        m.uncertainty.push_back({vis::UncertaintyCategory::Measurement, "standard uncertainty of every sample, as recorded", 0.0, 0.0,
                                 ValueView::wrap(std::static_pointer_cast<const void>(data), data->auxiliary.data(), n)});
    if (m.uncertainty.empty())
        m.declareUnknown("uncertainty", "the record states no uncertainty budget");
    else
        m.assumptions.push_back("standard uncertainties; the record's expanded uncertainty uses k = " + number(r.uncertainty.coverageFactor) + ", " +
                                r.uncertainty.correlation);
    m.assumptions.push_back(std::string("data category: ") + std::string(experiments::toString(r.category)) +
                            (r.category == experiments::DataCategory::Command ? " (what was commanded, not what the actuator produced)" : ""));
    if (r.category == experiments::DataCategory::Reconstructed)
        m.assumptions.push_back("reconstructed between measured points: not measured there");
    if (r.pose)
        m.assumptions.push_back("taken at (" + number(r.pose->x) + ", " + number(r.pose->y) + ", " + number(r.pose->z) + ") m in the frame '" +
                                r.pose->frame + "'");
    if (!r.quality.clean())
        m.assumptions.push_back("data quality: " + r.quality.summary());
    if (d.complex)
        d.frames.push_back({0.0, {ValueView::wrap(std::static_pointer_cast<const void>(data), data->complex.data(), n)}});
    else
        d.frames.push_back({0.0, {ValueView::wrap(std::static_pointer_cast<const void>(data), data->real.data(), n)}});
    return checked(std::move(d));
}

// --- atoms ---------------------------------------------------------------------------------------

namespace {

vis::ParticleAttribute speciesAttribute(const std::vector<std::string>& perAtom)
{
    vis::ParticleAttribute a;
    a.quantity = {"species", "species", "1"};
    std::map<std::string, int> index;
    for (const std::string& s : perAtom)
        index.emplace(s, 0);
    int k = 0;
    for (auto& [name, i] : index) {
        i = k++;
        a.categories.push_back(name);
    }
    std::vector<std::int32_t> values;
    values.reserve(perAtom.size());
    for (const std::string& s : perAtom)
        values.push_back(index.at(s));
    a.frames.push_back({ValueView::own(std::move(values))});
    return a;
}

}  // namespace

Result<vis::ParticleDataset> crystalParticles(const atomistic::Crystal& c, vis::Provenance provenance)
{
    if (Status s = c.validate(); !s)
        return Result<vis::ParticleDataset>::failure(s.message());
    vis::ParticleDataset d;
    d.id = c.name;
    d.name = c.name.empty() ? "atoms" : c.name;
    d.simulated = true;
    d.representation = "atom";
    vis::Metadata& m = d.metadata;
    m.declareUnknown("source-solver", "a structure is an input of the atomistic models, not a solver's result");
    m.sourceResult = c.name;
    if (m.sourceResult.empty())
        m.declareUnknown("source-result", "the structure has no name");
    m.quantity = {"position", "atom position", "m"};
    m.time.kind = vis::TimeKind::Static;
    m.resolution = std::to_string(c.atoms.size()) + " atoms";
    m.interpolation = vis::Interpolation::None;
    m.computedPrecision = "double";
    m.provenance = provenance;
    m.declareUnknown("uncertainty", "the structure states no positional uncertainty");
    m.assumptions.push_back("an atomistic representation: discrete atoms, not a continuum approximation");
    if (c.periodic)
        m.assumptions.push_back("one periodic cell (Cartesian positions of its atoms); the crystal repeats it");
    auto positions = std::make_shared<const std::vector<Eigen::Vector3d>>(c.cartesian());  // computed from fractional coordinates
    vis::ParticleFrame frame;
    frame.count = positions->size();
    for (int k = 0; k < 3; ++k)
        frame.position[static_cast<std::size_t>(k)] =
            ValueView::wrap(std::static_pointer_cast<const void>(positions), positions->data()->data() + k, frame.count, sizeof(Eigen::Vector3d));
    d.frames.push_back(std::move(frame));
    std::vector<std::string> species;
    for (const atomistic::Atom& a : c.atoms)
        species.push_back(a.species);
    d.attributes.push_back(speciesAttribute(species));
    return checked(std::move(d));
}

Result<vis::ParticleDataset> mdTrajectoryParticles(std::shared_ptr<const atomistic::MdResult> r, const std::string& name)
{
    if (!r)
        return Result<vis::ParticleDataset>::failure("no molecular-dynamics result");
    if (r->trajectory.empty())
        return Result<vis::ParticleDataset>::failure("the run recorded no trajectory (MdSettings::trajectoryEvery was 0)");
    vis::ParticleDataset d;
    d.id = name;
    d.name = name.empty() ? "molecular dynamics" : name;
    d.simulated = true;
    d.representation = "atom";
    vis::Metadata& m = d.metadata;
    m.sourceSolver = "atomistic.md-nve (velocity Verlet, shifted-force pair potential)";
    m.sourceResult = name;
    if (m.sourceResult.empty())
        m.declareUnknown("source-result", "the run was given no name");
    m.quantity = {"position", "atom position", "m"};
    m.time.kind = r->trajectory.size() > 1 ? vis::TimeKind::Series : vis::TimeKind::Static;
    m.time.origin = "simulated time from the start of the run";
    m.resolution = std::to_string(r->atoms) + " atoms, " + std::to_string(r->trajectory.size()) + " frames";
    m.interpolation = vis::Interpolation::None;
    m.computedPrecision = "double";
    m.provenance = vis::Provenance::Computed;
    m.declareUnknown("uncertainty", "one NVE run (energy drift " + number(r->energyDrift) +
                                        " of the mean kinetic energy): no statistical uncertainty of the positions");
    m.assumptions.push_back("classical NVE molecular dynamics of a pair potential: an atomistic representation, not a continuum approximation");
    m.assumptions.push_back("positions wrapped into the periodic cell [0, L) with L = (" + number(r->cell.x()) + ", " + number(r->cell.y()) + ", " +
                            number(r->cell.z()) + ") m: an atom leaving through one face enters through the opposite one (not interpolated "
                            "between frames)");
    const auto owner = std::static_pointer_cast<const void>(r);
    vis::ParticleAttribute velocity;
    velocity.quantity = {"velocity", "velocity", "m/s"};
    velocity.layout = vis::ComponentLayout::vector();
    for (const atomistic::MdFrame& f : r->trajectory) {
        if (f.position.size() != static_cast<std::size_t>(r->atoms) || f.velocity.size() != f.position.size())
            return Result<vis::ParticleDataset>::failure("a trajectory frame does not hold every atom");
        vis::ParticleFrame frame;
        frame.time = f.time;
        frame.count = f.position.size();
        std::vector<ValueView> v;
        for (int k = 0; k < 3; ++k) {
            frame.position[static_cast<std::size_t>(k)] = ValueView::wrap(owner, f.position.data()->data() + k, frame.count, sizeof(Eigen::Vector3d));
            v.push_back(ValueView::wrap(owner, f.velocity.data()->data() + k, frame.count, sizeof(Eigen::Vector3d)));
        }
        d.frames.push_back(std::move(frame));
        velocity.frames.push_back(std::move(v));
    }
    d.attributes.push_back(std::move(velocity));
    vis::ParticleAttribute mass;
    mass.quantity = {"mass", "mass", "kg"};
    mass.frames.push_back({ValueView::wrap(owner, r->mass.data(), r->mass.size())});
    d.attributes.push_back(std::move(mass));
    d.attributes.push_back(speciesAttribute(r->species));
    return checked(std::move(d));
}

}  // namespace resonant::coupling
