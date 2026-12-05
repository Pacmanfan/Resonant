#include "coupling/EngineeredStructureVisualization.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <sstream>

namespace resonant::coupling {

namespace vis = resonant::visualization;
using vis::FieldDataset;
using vis::ValueView;

namespace {

constexpr double kPi = std::numbers::pi;

std::string number(double v)
{
    std::ostringstream s;
    s.precision(4);
    s << v;
    return s.str();
}

Status usable(const std::shared_ptr<const fdtd::FocusResult>& r, bool reference)
{
    if (!r)
        return Status::failure("no focusing experiment");
    const size_t cells = static_cast<size_t>(r->nx) * static_cast<size_t>(r->ny);
    if (r->nx < 2 || r->ny < 2 || !(r->dx > 0.0) || !(r->frequencyHz > 0.0))
        return Status::failure("the focusing experiment holds no grid or no frequency");
    if (reference && !r->hasReference)
        return Status::failure("the experiment was run without its reference run");
    const auto& field = reference ? r->referenceField : r->field;
    const auto& fluids = reference ? r->referenceFluids : r->fluids;
    if (field.size() != cells || fluids.density.size() != cells || fluids.bulkModulus.size() != cells)
        return Status::failure("the experiment's field does not match its grid");
    return Status::success();
}

// The cell centres of the experiment's region: a structured grid of points.
vis::StructuredGrid gridOf(const fdtd::FocusResult& r)
{
    vis::StructuredGrid g;
    g.origin = r.origin + Vec3(0.5 * r.dx, 0.5 * r.dx, 0.0);
    g.axisU = Vec3((r.nx - 1) * r.dx, 0.0, 0.0);
    g.axisV = Vec3(0.0, (r.ny - 1) * r.dx, 0.0);
    g.axisW = Vec3::Zero();
    g.nu = r.nx;
    g.nv = r.ny;
    g.nw = 1;
    return g;
}

void common(vis::Metadata& m, const fdtd::FocusResult& r, bool reference)
{
    m.sourceSolver = "fdtd: the full-wave focusing experiment (staggered-grid FDTD, steady field at the operating frequency)";
    m.sourceResult = std::string(reference ? "the reference run (without the structure)" : "the run with the structure") + " at " +
                     number(r.frequencyHz) + " Hz";
    m.declareUnknown("computed-precision", "the focusing experiment does not record its compute backend");
    m.declareUnknown("uncertainty", "the experiment states its grid (" + number(r.dx * 1e3) + " mm cells) and its steadiness (" +
                                        number(r.steadiness) + ") but no uncertainty of the values");
    m.spacing = r.dx;
    m.resolution = std::to_string(r.nx) + " x " + std::to_string(r.ny) + " samples, every cell of the computed region";
    m.provenance = vis::Provenance::Computed;
    m.assumptions = r.assumptions;
}

Result<FieldDataset> checked(FieldDataset d)
{
    if (Status s = d.validate(); !s.ok())
        return Result<FieldDataset>::failure("the dataset is not consistent: " + s.message());
    return d;
}

// Central differences between fluid cells; one-sided beside the region's edge or a cell that is not fluid.
std::array<Complex, 2> gradientAt(const fdtd::FocusResult& r, int i, int j)
{
    const auto at = [&](int a, int b) { return static_cast<size_t>(a) + static_cast<size_t>(r.nx) * static_cast<size_t>(b); };
    const auto fluid = [&](int a, int b) { return a >= 0 && b >= 0 && a < r.nx && b < r.ny && r.fluids.density[at(a, b)] > 0.0; };
    std::array<Complex, 2> g{Complex(0.0, 0.0), Complex(0.0, 0.0)};
    const Complex p = r.field[at(i, j)];
    for (int axis = 0; axis < 2; ++axis) {
        const int di = axis == 0 ? 1 : 0, dj = axis == 0 ? 0 : 1;
        const bool plus = fluid(i + di, j + dj), minus = fluid(i - di, j - dj);
        if (plus && minus)
            g[static_cast<size_t>(axis)] = (r.field[at(i + di, j + dj)] - r.field[at(i - di, j - dj)]) / (2.0 * r.dx);
        else if (plus)
            g[static_cast<size_t>(axis)] = (r.field[at(i + di, j + dj)] - p) / r.dx;
        else if (minus)
            g[static_cast<size_t>(axis)] = (p - r.field[at(i - di, j - dj)]) / r.dx;
    }
    return g;
}

}  // namespace

Result<FieldDataset> focusPressureDataset(std::shared_ptr<const fdtd::FocusResult> r, bool reference)
{
    if (Status s = usable(r, reference); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    FieldDataset d;
    d.id = std::string("focus/") + (reference ? "reference/" : "") + "pressure";
    d.name = std::string("Steady pressure") + (reference ? ", without the structure" : "");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r)));
    d.complex = true;
    common(d.metadata, *r, reference);
    d.metadata.quantity = {"acoustic_pressure", "acoustic pressure", "Pa"};
    d.metadata.time.kind = vis::TimeKind::Harmonic;
    d.metadata.time.frequencyHz = r->frequencyHz;
    d.metadata.time.phaseConvention = "e^{+j omega t}";
    d.metadata.time.amplitude = "peak";
    d.metadata.interpolation = vis::Interpolation::Linear;
    const auto& field = reference ? r->referenceField : r->field;
    d.frames.push_back({0.0, {ValueView::wrap(r, field.data(), field.size())}});
    return checked(std::move(d));
}

Result<FieldDataset> focusEnergyDataset(std::shared_ptr<const fdtd::FocusResult> r, bool reference)
{
    if (Status s = usable(r, reference); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    const acoustics::ScalarMap& map = reference ? r->referenceEnergy : r->energy;
    if (map.values.size() != r->field.size())
        return Result<FieldDataset>::failure("the experiment holds no energy-density map");
    FieldDataset d;
    d.id = std::string("focus/") + (reference ? "reference/" : "") + "energy-density";
    d.name = std::string("Time-averaged energy density") + (reference ? ", without the structure" : "");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r)));
    common(d.metadata, *r, reference);
    d.metadata.quantity = {"acoustic_energy_density", "time-averaged acoustic energy density", "J/m^3"};
    d.metadata.time.kind = vis::TimeKind::Static;
    d.metadata.derivation = {"w = |p|^2 / (4 K) + rho |v|^2 / 4 with v = -grad p / (j w rho), central differences between fluid cells"};
    d.frames.push_back({0.0, {ValueView::wrap(r, map.values.data(), map.values.size())}});
    return checked(std::move(d));
}

Result<FieldDataset> focusIntensityDataset(std::shared_ptr<const fdtd::FocusResult> r, bool reference)
{
    if (Status s = usable(r, reference); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    auto map = acoustics::intensityMap(r->nx, r->ny, r->dx, r->origin, reference ? r->referenceField : r->field,
                                       reference ? r->referenceFluids : r->fluids, r->frequencyHz);
    if (!map)
        return Result<FieldDataset>::failure(map.message());
    FieldDataset d;
    d.id = std::string("focus/") + (reference ? "reference/" : "") + "intensity";
    d.name = std::string("Time-averaged intensity") + (reference ? ", without the structure" : "");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r)));
    d.layout = vis::ComponentLayout::vector();
    common(d.metadata, *r, reference);
    d.metadata.quantity = {"acoustic_intensity", "time-averaged acoustic intensity", "W/m^2"};
    d.metadata.time.kind = vis::TimeKind::Static;
    d.metadata.derivation = {"I = Re(p conj(v)) / 2 with v = -grad p / (j w rho), central differences between fluid cells; zero in cells that "
                             "are not fluid; no component along the invariant direction"};
    d.frames.push_back({0.0,
                        {ValueView::own(std::move(map.value().x)), ValueView::own(std::move(map.value().y)),
                         ValueView::own(std::vector<double>(r->field.size(), 0.0))}});
    return checked(std::move(d));
}

Result<FieldDataset> focusFlowDataset(std::shared_ptr<const fdtd::FocusResult> r, double fromX, bool reference)
{
    if (Status s = usable(r, reference); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    const int first = std::max(0, static_cast<int>(std::ceil((fromX - r->origin.x()) / r->dx - 0.5 - 1e-9)));
    const int columns = r->nx - first;
    if (columns < 2)
        return Result<FieldDataset>::failure("the flow's part of the region holds fewer than two columns of cells");
    auto map = acoustics::intensityMap(r->nx, r->ny, r->dx, r->origin, reference ? r->referenceField : r->field,
                                       reference ? r->referenceFluids : r->fluids, r->frequencyHz);
    if (!map)
        return Result<FieldDataset>::failure(map.message());
    std::vector<double> x, y;
    x.reserve(static_cast<size_t>(columns) * static_cast<size_t>(r->ny));
    y.reserve(x.capacity());
    for (int j = 0; j < r->ny; ++j)
        for (int i = first; i < r->nx; ++i) {
            const size_t c = static_cast<size_t>(i) + static_cast<size_t>(r->nx) * static_cast<size_t>(j);
            x.push_back(map.value().x[c]);
            y.push_back(map.value().y[c]);
        }
    vis::StructuredGrid g = gridOf(*r);
    g.origin += Vec3(first * r->dx, 0.0, 0.0);
    g.axisU = Vec3((columns - 1) * r->dx, 0.0, 0.0);
    g.nu = columns;
    FieldDataset d;
    d.id = std::string("focus/") + (reference ? "reference/" : "") + "flow";
    d.name = std::string("Time-averaged intensity downstream of x = ") + number(fromX) + " m" + (reference ? ", without the structure" : "");
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    d.layout = vis::ComponentLayout::vector();
    common(d.metadata, *r, reference);
    d.metadata.quantity = {"acoustic_intensity", "time-averaged acoustic intensity", "W/m^2"};
    d.metadata.time.kind = vis::TimeKind::Static;
    d.metadata.resolution = std::to_string(columns) + " x " + std::to_string(r->ny) + " samples, every cell of the region downstream of x = " +
                            number(fromX) + " m";
    d.metadata.derivation = {"I = Re(p conj(v)) / 2 with v = -grad p / (j w rho), central differences between fluid cells; zero in cells that "
                             "are not fluid; only the cells downstream of the given x (the source lies upstream)"};
    const size_t samples = x.size();
    d.frames.push_back({0.0, {ValueView::own(std::move(x)), ValueView::own(std::move(y)), ValueView::own(std::vector<double>(samples, 0.0))}});
    return checked(std::move(d));
}

Result<FieldDataset> focusMaterialDataset(std::shared_ptr<const fdtd::FocusResult> r)
{
    if (Status s = usable(r, false); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    FieldDataset d;
    d.id = "focus/materials";
    d.name = "Materials of the cells";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r)));
    common(d.metadata, *r, false);
    d.metadata.quantity = {"material", "material of the cell", "1"};
    d.metadata.time.kind = vis::TimeKind::Static;
    d.metadata.interpolation = vis::Interpolation::Nearest;
    d.metadata.assumptions.insert(d.metadata.assumptions.begin(), "each cell takes one material (a staircase of curved boundaries)");
    d.categories = r->materialNames;
    if (r->materialMap.size() == r->field.size())
        d.frames.push_back({0.0, {ValueView::wrap(r, r->materialMap.data(), r->materialMap.size())}});
    else
        d.frames.push_back({0.0, {ValueView::own(std::vector<std::uint8_t>(r->field.size(), 0))}});
    if (d.categories.empty())
        d.categories = {"background"};
    return checked(std::move(d));
}

Result<FieldDataset> focusPropagationDataset(std::shared_ptr<const fdtd::FocusResult> r, int frames)
{
    if (Status s = usable(r, false); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    if (frames < 2 || frames > 360)
        return Result<FieldDataset>::failure("frames: 2 to 360 instants over one period");
    FieldDataset d;
    d.id = "focus/propagation";
    d.name = "Instantaneous pressure over one period";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r)));
    common(d.metadata, *r, false);
    d.metadata.quantity = {"acoustic_pressure", "instantaneous acoustic pressure", "Pa"};
    d.metadata.time.kind = vis::TimeKind::Series;
    d.metadata.time.origin = "the phase of the steady field (t = 0: the real part of the phasor)";
    d.metadata.derivation = {"p(t) = Re(P e^{j w t}) from the steady phasor P, at " + std::to_string(frames) + " instants of one period: the "
                             "steady state repeated, not a record of the run's transient"};
    const double period = 1.0 / r->frequencyHz;
    for (int k = 0; k < frames; ++k) {
        const double t = period * k / frames;
        const Complex turn = std::polar(1.0, 2.0 * kPi * r->frequencyHz * t);
        std::vector<double> values(r->field.size());
        for (size_t c = 0; c < values.size(); ++c)
            values[c] = (r->field[c] * turn).real();
        d.frames.push_back({t, {ValueView::own(std::move(values))}});
    }
    return checked(std::move(d));
}

Result<FieldDataset> focusGainDataset(std::shared_ptr<const fdtd::FocusResult> r)
{
    if (Status s = usable(r, true); !s.ok())
        return Result<FieldDataset>::failure(s.message());
    if (r->energy.values.size() != r->field.size() || r->referenceEnergy.values.size() != r->field.size())
        return Result<FieldDataset>::failure("the experiment holds no energy-density maps");
    double peak = 0.0;
    for (double w : r->referenceEnergy.values)
        peak = std::max(peak, w);
    if (!(peak > 0.0))
        return Result<FieldDataset>::failure("the reference run holds no energy");
    FieldDataset d;
    d.id = "focus/gain";
    d.name = "Energy density over the run without the structure";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*r)));
    common(d.metadata, *r, false);
    d.metadata.quantity = {"energy_gain", "energy density with the structure / without it", "1"};
    d.metadata.time.kind = vis::TimeKind::Static;
    d.metadata.derivation = {"w(with) / w(without), cell by cell; invalid where the reference holds less than 1e-6 of its peak"};
    std::vector<double> gain(r->field.size(), 0.0);
    std::vector<std::uint8_t> valid(r->field.size(), 0);
    for (size_t c = 0; c < gain.size(); ++c)
        if (r->referenceEnergy.values[c] > 1e-6 * peak) {
            gain[c] = r->energy.values[c] / r->referenceEnergy.values[c];
            valid[c] = 1;
        }
    d.frames.push_back({0.0, {ValueView::own(std::move(gain))}});
    d.mask = vis::Mask{ValueView::own(std::move(valid)), true, "the reference run holds (almost) no energy here: no ratio"};
    return checked(std::move(d));
}

// The energy density of one focusing experiment minus another's on the same grid (REQ-CHAT-20261128-091, Scene 6):
// the engineered structure against its reference geometry, signed, in J/m^3. Both runs must share the grid and the source.
Result<FieldDataset> focusEnergyDifferenceDataset(std::shared_ptr<const fdtd::FocusResult> a, std::shared_ptr<const fdtd::FocusResult> b)
{
    using R = Result<FieldDataset>;
    if (Status s = usable(a, false); !s.ok())
        return R::failure(s.message());
    if (Status s = usable(b, false); !s.ok())
        return R::failure(s.message());
    if (a->nx != b->nx || a->ny != b->ny || std::abs(a->dx - b->dx) > 1e-12 * a->dx || std::abs(a->frequencyHz - b->frequencyHz) > 1e-9 * a->frequencyHz)
        return R::failure("a difference needs two experiments on the same grid at the same frequency");
    if (a->energy.values.size() != a->field.size() || b->energy.values.size() != b->field.size())
        return R::failure("the experiments hold no energy-density maps");
    FieldDataset d;
    d.id = "focus/energy-difference";
    d.name = "Energy density, the structure minus the reference geometry";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(gridOf(*a)));
    common(d.metadata, *a, false);
    d.metadata.quantity = {"energy_density_difference", "time-averaged energy density, this structure minus the other", "J/m^3"};
    d.metadata.time.kind = vis::TimeKind::Static;
    d.metadata.derivation = {"w(structure) - w(reference geometry), cell by cell, both steady fields of the same source and grid"};
    std::vector<double> difference(a->field.size());
    for (size_t c = 0; c < difference.size(); ++c)
        difference[c] = a->energy.values[c] - b->energy.values[c];
    d.frames.push_back({0.0, {ValueView::own(std::move(difference))}});
    return checked(std::move(d));
}

Result<visualization::ParticleDataset> focusDisplacementTracers(std::shared_ptr<const fdtd::FocusResult> r, const TracerOptions& options)
{
    using R = Result<visualization::ParticleDataset>;
    if (Status s = usable(r, false); !s.ok())
        return R::failure(s.message());
    if (options.stride < 1 || options.frames < 2 || options.frames > 360 || options.magnification < 0.0)
        return R::failure("tracers: a stride of at least one cell, 2 to 360 frames, a magnification not below zero");
    const double w = 2.0 * kPi * r->frequencyHz;
    std::vector<Vec3> rest;
    std::vector<std::array<Complex, 2>> xi;  // xi = grad p / (w^2 rho), m (peak)
    double largest = 0.0;
    for (int j = options.stride / 2; j < r->ny; j += options.stride)
        for (int i = options.stride / 2; i < r->nx; i += options.stride) {
            const size_t c = static_cast<size_t>(i) + static_cast<size_t>(r->nx) * static_cast<size_t>(j);
            const double rho = r->fluids.density[c];
            if (!(rho > 0.0))
                continue;
            const auto g = gradientAt(*r, i, j);
            const std::array<Complex, 2> x{g[0] / (w * w * rho), g[1] / (w * w * rho)};
            rest.push_back(r->origin + Vec3((i + 0.5) * r->dx, (j + 0.5) * r->dx, 0.0));
            xi.push_back(x);
            largest = std::max(largest, std::sqrt(std::norm(x[0]) + std::norm(x[1])));
        }
    if (rest.empty())
        return R::failure("no fluid cell to place a tracer in");
    if (!(largest > 0.0))
        return R::failure("the fluid does not move: the field holds no pressure gradient");
    const double magnification = options.magnification > 0.0 ? options.magnification : (options.stride * r->dx / 3.0) / largest;
    visualization::ParticleDataset d;
    d.id = "focus/tracers";
    d.name = "Fluid particle tracers (displacement magnified " + number(magnification) + " times)";
    d.simulated = false;
    d.tracedField = "acoustic particle displacement xi = grad p / (w^2 rho) of the steady field";
    d.persistentIdentity = true;
    common(d.metadata, *r, false);
    d.metadata.quantity = {"position", "tracer position", "m"};
    d.metadata.time.kind = vis::TimeKind::Series;
    d.metadata.time.origin = "the phase of the steady field";
    d.metadata.derivation = {"position = rest + " + number(magnification) + " Re(xi e^{j w t}), xi = grad p / (w^2 rho) by central differences"};
    d.metadata.assumptions.insert(d.metadata.assumptions.begin(),
                                  "visualization tracers: each marks the oscillation of the fluid about one rest position, magnified; they do not "
                                  "travel with the energy and do not stand for it");
    const double period = 1.0 / r->frequencyHz;
    for (int k = 0; k < options.frames; ++k) {
        const double t = period * k / options.frames;
        const Complex turn = std::polar(1.0, w * t);
        std::vector<double> x(rest.size()), y(rest.size()), z(rest.size(), 0.0);
        for (size_t n = 0; n < rest.size(); ++n) {
            x[n] = rest[n].x() + magnification * (xi[n][0] * turn).real();
            y[n] = rest[n].y() + magnification * (xi[n][1] * turn).real();
        }
        visualization::ParticleFrame f;
        f.time = t;
        f.count = rest.size();
        f.position = {ValueView::own(std::move(x)), ValueView::own(std::move(y)), ValueView::own(std::move(z))};
        d.frames.push_back(std::move(f));
    }
    visualization::ParticleAttribute amplitude;
    amplitude.quantity = {"acoustic_displacement", "displacement amplitude of the fluid (not magnified)", "m"};
    std::vector<double> a;
    for (const auto& x : xi)
        a.push_back(std::sqrt(std::norm(x[0]) + std::norm(x[1])));
    amplitude.frames = {{ValueView::own(std::move(a))}};
    d.attributes.push_back(std::move(amplitude));
    if (Status s = d.validate(); !s.ok())
        return R::failure("the tracers are not consistent: " + s.message());
    return d;
}

std::string tracerLegend(const visualization::ParticleDataset& tracers)
{
    if (tracers.simulated)
        return "simulated particles: their motion is computed physics";
    return "Tracers: fluid particles oscillating about their rest positions (" + tracers.tracedField +
           "), magnified for visibility. They show how the fluid moves; they do not carry or represent the acoustic energy.";
}

Result<FieldDataset> blochModeDataset(const acoustics::BlochModeReport& mode, const metastructure::UnitCell& cell)
{
    const int n = mode.gridSize;
    if (n < 2 || mode.real.size() != static_cast<size_t>(n) * (cell.lattice.dimensions == 1 ? 1u : static_cast<size_t>(n)) ||
        mode.imaginary.size() != mode.real.size())
        return Result<FieldDataset>::failure("the mode holds no field on its cell (inspect it with a grid)");
    if (cell.lattice.dimensions > 2)
        return Result<FieldDataset>::failure("a mode field is shown on one- and two-dimensional cells");
    vis::StructuredGrid g;
    g.origin = Vec3::Zero();
    g.nu = n;
    g.nv = cell.lattice.dimensions == 1 ? 1 : n;
    g.nw = 1;
    // The samples are at fractional coordinates (i + 0.5) / n of the cell's translations.
    const Vec3 a1 = cell.lattice.vectors[0], a2 = cell.lattice.dimensions > 1 ? cell.lattice.vectors[1] : Vec3::Zero();
    g.origin = Vec3((0.5 / n) * a1 + (0.5 / n) * a2);  // a2 is zero for a chain
    g.axisU = ((n - 1.0) / n) * a1;
    g.axisV = cell.lattice.dimensions > 1 ? Vec3(((n - 1.0) / n) * a2) : Vec3::UnitY();
    g.axisW = Vec3::Zero();
    std::vector<Complex> values(mode.real.size());
    for (size_t c = 0; c < values.size(); ++c)
        values[c] = Complex(mode.real[c], mode.imaginary[c]);
    FieldDataset d;
    d.id = "bloch-mode/" + std::to_string(mode.band);
    d.name = "Bloch mode " + std::to_string(mode.band + 1) + " at " + number(mode.frequencyHz) + " Hz";
    d.geometry = std::make_shared<const vis::Geometry>(vis::Geometry::ofGrid(g));
    d.complex = true;
    vis::Metadata& m = d.metadata;
    m.sourceSolver = std::string(acoustics::kBlochModelId);
    m.sourceResult = "mode inspection at k = (" + number(mode.wavevector.x()) + ", " + number(mode.wavevector.y()) + ") 1/m";
    m.computedPrecision = "double";
    m.declareUnknown("uncertainty", "the band's convergence is stated by the band analysis; the field's own uncertainty is not");
    m.quantity = {"acoustic_pressure", "Bloch mode pressure (normalized to a largest magnitude of one)", "1"};
    m.time.kind = vis::TimeKind::Harmonic;
    m.time.frequencyHz = mode.frequencyHz;
    m.time.phaseConvention = "e^{-j omega t} (the Bloch expansion's)";
    m.time.amplitude = "peak";
    m.spacing = a1.norm() / n;
    m.resolution = std::to_string(n) + " x " + std::to_string(g.nv) + " samples of the cell";
    m.provenance = vis::Provenance::Computed;
    m.assumptions = {"one cell of the infinitely repeated structure; the field of the next cell is this one times exp(i k . a)"};
    d.frames.push_back({0.0, {ValueView::own(std::move(values))}});
    return checked(std::move(d));
}

}  // namespace resonant::coupling
