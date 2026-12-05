#include "fdtd/FdtdGrid.h"

#include <algorithm>
#include <cmath>

namespace resonant::fdtd {
namespace {

constexpr double pi = 3.14159265358979323846;

struct BoundaryName {
    BoundaryKind kind;
    std::string_view name;
};
constexpr BoundaryName kBoundaryNames[] = {{BoundaryKind::Rigid, "rigid"},
                                           {BoundaryKind::PressureRelease, "pressureRelease"},
                                           {BoundaryKind::Impedance, "impedance"},
                                           {BoundaryKind::Absorbing, "absorbing"}};

}  // namespace

std::string_view toString(BoundaryKind kind)
{
    for (const BoundaryName& n : kBoundaryNames)
        if (n.kind == kind)
            return n.name;
    return "rigid";
}

Result<BoundaryKind> boundaryKindFromString(std::string_view text)
{
    for (const BoundaryName& n : kBoundaryNames)
        if (n.name == text)
            return n.kind;
    return Result<BoundaryKind>::failure("unknown boundary condition '" + std::string(text) + "'");
}

std::array<int, 3> GridSpec::totalCells() const
{
    const auto pad = [this](Face face) { return boundary[face] == BoundaryKind::Absorbing ? pmlCells : 0; };
    return {nx + pad(XMin) + pad(XMax), ny + pad(YMin) + pad(YMax), is2D() ? 1 : nz + pad(ZMin) + pad(ZMax)};
}

double GridSpec::maxSoundSpeed() const
{
    std::vector<bool> used(materials.size(), false);
    if (!used.empty())
        used[0] = true;  // the background; with no map it is the only material in use
    for (const std::uint8_t m : cellMaterial)
        if (m < used.size())
            used[m] = true;
    double fastest = 0.0;
    for (size_t m = 0; m < materials.size(); ++m)
        if (used[m] && materials[m].isFluid())
            fastest = std::max(fastest, materials[m].soundSpeed);
    return fastest;
}

double GridSpec::minSoundSpeed() const
{
    std::vector<bool> used(materials.size(), false);
    if (!used.empty())
        used[0] = true;  // the background; with no map it is the only material in use
    for (const std::uint8_t m : cellMaterial)
        if (m < used.size())
            used[m] = true;
    double slowest = 0.0;
    for (size_t m = 0; m < materials.size(); ++m)
        if (used[m] && materials[m].isFluid() && (slowest == 0.0 || materials[m].soundSpeed < slowest))
            slowest = materials[m].soundSpeed;
    return slowest;
}

size_t GridSpec::stateBytes() const
{
    const std::array<int, 3> n = totalCells();
    const size_t cells = static_cast<size_t>(n[0]) * static_cast<size_t>(n[1]) * static_cast<size_t>(n[2]);
    // Pressure, its split parts and the velocity components (doubles), and a
    // material index per cell.
    const size_t fields = is2D() ? 5 : 7;
    return cells * (fields * sizeof(double) + 1);
}

Status GridSpec::validate() const
{
    if (nx < 2 || ny < 2 || nz < 1)
        return Status::failure("the grid needs at least 2 x 2 cells");
    if (nz == 2)
        return Status::failure("a three-dimensional grid needs at least 3 cells along its third direction; use 1 for a two-dimensional grid");
    if (!(std::isfinite(dx) && dx > 0.0))
        return Status::failure("the cell size must be positive");
    if (materials.empty() || materials.size() > 255)
        return Status::failure("the grid needs between 1 and 255 materials");
    if (!cellMaterial.empty() && cellMaterial.size() != interiorCells())
        return Status::failure("the material map does not match the grid");
    for (const std::uint8_t m : cellMaterial)
        if (m >= materials.size())
            return Status::failure("the material map refers to a material that does not exist");
    for (const CellMaterial& m : materials) {
        if (!m.isFluid())
            continue;
        if (!(std::isfinite(m.density) && m.density > 0.0) || !(std::isfinite(m.soundSpeed) && m.soundSpeed > 0.0))
            return Status::failure("material '" + m.name + "' needs a positive density and speed of sound");
        if (!(std::isfinite(m.attenuation) && m.attenuation >= 0.0))
            return Status::failure("material '" + m.name + "' has a negative attenuation");
    }
    if (!materials[0].isFluid())
        return Status::failure("the background medium must be a fluid");
    for (int face = 0; face < 6; ++face) {
        if (is2D() && face >= ZMin)
            break;
        if (boundary[static_cast<size_t>(face)] == BoundaryKind::Impedance
            && !(std::isfinite(impedance[static_cast<size_t>(face)]) && impedance[static_cast<size_t>(face)] > 0.0))
            return Status::failure("an impedance boundary needs a positive impedance");
        if (boundary[static_cast<size_t>(face)] == BoundaryKind::Absorbing && (pmlCells < 4 || pmlCells > 200))
            return Status::failure("an absorbing layer must be between 4 and 200 cells thick");
    }
    if (!(pmlTheoreticalReflection > 0.0 && pmlTheoreticalReflection < 1.0))
        return Status::failure("the design reflection of the absorbing layer must be between 0 and 1");
    if (!(std::isfinite(dt) && dt > 0.0))
        return Status::failure("the time step must be positive");
    // The Courant-Friedrichs-Lewy condition of this scheme.
    const double limit = stabilityLimit(dx, maxSoundSpeed(), dimensions());
    if (dt > limit * (1.0 + 1e-12))
        return Status::failure("the time step " + std::to_string(dt) + " s exceeds the stability limit of the scheme, "
                               + std::to_string(limit) + " s (dx / (c_max sqrt(" + std::to_string(dimensions())
                               + "))): the calculation would grow without bound");
    return Status::success();
}

double stabilityLimit(double dx, double maxSoundSpeed, int dimensions)
{
    return dx / (maxSoundSpeed * std::sqrt(static_cast<double>(dimensions)));
}

double axialPhaseVelocityRatio(double pointsPerWavelength, double courant)
{
    // With S = c dt / dx and N = lambda / dx for the TRUE wavelength at the
    // driving frequency, w dt / 2 = pi S / N and the numerical wavenumber
    // satisfies sin(k dx / 2) = sin(pi S / N) / S. Then
    //   v_p / c = w / (c k) = (pi / N) / asin(sin(pi S / N) / S).
    const double x = pi / pointsPerWavelength;
    return x / std::asin(std::min(1.0, std::sin(courant * x) / courant));
}

Result<std::unique_ptr<FdtdSolver>> FdtdSolver::create(GridSpec spec)
{
    if (const Status status = spec.validate(); !status)
        return Result<std::unique_ptr<FdtdSolver>>::failure(status.message());
    const int threads = compute::resolveThreads(spec.compute.threads);
    auto solver = std::unique_ptr<FdtdSolver>(new FdtdSolver(std::move(spec)));
    solver->pool_ = std::make_unique<compute::ThreadPool>(threads);
    return solver;
}

FdtdSolver::FdtdSolver(GridSpec spec) : spec_(std::move(spec))
{
    const std::array<int, 3> total = spec_.totalCells();
    nx_ = total[0];
    ny_ = total[1];
    nz_ = total[2];
    const auto pad = [this](Face face) { return spec_.boundary[face] == BoundaryKind::Absorbing ? spec_.pmlCells : 0; };
    padLo_ = {pad(XMin), pad(YMin), spec_.is2D() ? 0 : pad(ZMin)};

    const size_t cells = static_cast<size_t>(nx_) * static_cast<size_t>(ny_) * static_cast<size_t>(nz_);
    // Materials: the interior map, continued outward into the absorbing
    // layers so that an interface runs on into the layer.
    material_.assign(cells, 0);
    if (!spec_.cellMaterial.empty()) {
        for (int k = 0; k < nz_; ++k)
            for (int j = 0; j < ny_; ++j)
                for (int i = 0; i < nx_; ++i) {
                    const int ii = std::clamp(i - padLo_[0], 0, spec_.nx - 1);
                    const int jj = std::clamp(j - padLo_[1], 0, spec_.ny - 1);
                    const int kk = std::clamp(k - padLo_[2], 0, spec_.nz - 1);
                    material_[index(i, j, k)] = spec_.cellMaterial[spec_.interiorIndex(ii, jj, kk)];
                }
    }

    p_.assign(cells, 0.0);
    px_.assign(cells, 0.0);
    py_.assign(cells, 0.0);
    vx_.assign(static_cast<size_t>(nx_ + 1) * static_cast<size_t>(ny_) * static_cast<size_t>(nz_), 0.0);
    vy_.assign(static_cast<size_t>(nx_) * static_cast<size_t>(ny_ + 1) * static_cast<size_t>(nz_), 0.0);
    if (!spec_.is2D()) {
        pz_.assign(cells, 0.0);
        vz_.assign(static_cast<size_t>(nx_) * static_cast<size_t>(ny_) * static_cast<size_t>(nz_ + 1), 0.0);
    }

    const size_t count = spec_.materials.size();
    kappa_.assign(count, 0.0);
    loss_.assign(count, 1.0);
    cellInverseDensity_.assign(count, 0.0);
    faceCoefficient_.assign(count * count, 0.0);
    for (size_t a = 0; a < count; ++a) {
        const CellMaterial& ma = spec_.materials[a];
        if (ma.isFluid()) {
            kappa_[a] = ma.bulkModulus() * spec_.dt / spec_.dx;
            // p_tt + gamma p_t = c^2 lap p attenuates a plane wave by
            // gamma / (2 c) nepers per metre, so gamma = 2 alpha c.
            loss_[a] = std::exp(-2.0 * ma.attenuation * ma.soundSpeed * spec_.dt);
            cellInverseDensity_[a] = spec_.dt / (spec_.dx * ma.density);
        }
        for (size_t b = 0; b < count; ++b) {
            const CellMaterial& mb = spec_.materials[b];
            if (ma.rigid || mb.rigid)
                continue;  // no motion through the face of a rigid cell
            // A pressure-release cell has no inertia of its own: the face
            // sees the fluid's density on the fluid side only.
            double density = 0.0;
            if (ma.isFluid() && mb.isFluid())
                density = 0.5 * (ma.density + mb.density);
            else if (ma.isFluid())
                density = 0.5 * ma.density;
            else if (mb.isFluid())
                density = 0.5 * mb.density;
            else
                continue;
            faceCoefficient_[a * count + b] = spec_.dt / (spec_.dx * density);
        }
    }

    // Absorbing layers: sigma(d) = sigma_max (d / L)^2, with sigma_max chosen
    // for the design reflection R0 at normal incidence,
    //   R0 = exp(-2 sigma_max L / (3 c))   =>   sigma_max = -3 c ln(R0) / (2 L).
    const double c = spec_.maxSoundSpeed();
    const double thickness = spec_.pmlCells * spec_.dx;
    const double sigmaMax = -3.0 * c * std::log(spec_.pmlTheoreticalReflection) / (2.0 * thickness);
    const auto profile = [&](double depth) {
        if (depth <= 0.0)
            return 1.0;
        const double f = std::min(depth / thickness, 1.0);
        return std::exp(-0.5 * sigmaMax * f * f * spec_.dt);
    };
    const int n[3] = {nx_, ny_, nz_};
    const Face lo[3] = {XMin, YMin, ZMin};
    const Face hi[3] = {XMax, YMax, ZMax};
    for (int axis = 0; axis < 3; ++axis) {
        decayCell_[static_cast<size_t>(axis)].assign(static_cast<size_t>(n[axis]), 1.0);
        decayFace_[static_cast<size_t>(axis)].assign(static_cast<size_t>(n[axis]) + 1, 1.0);
        if (axis == 2 && spec_.is2D())
            continue;
        const bool absorbLo = spec_.boundary[lo[axis]] == BoundaryKind::Absorbing;
        const bool absorbHi = spec_.boundary[hi[axis]] == BoundaryKind::Absorbing;
        const double loEdge = absorbLo ? spec_.pmlCells * spec_.dx : 0.0;  // position where the low layer ends
        const double hiEdge = (n[axis] - (absorbHi ? spec_.pmlCells : 0)) * spec_.dx;
        for (int i = 0; i < n[axis]; ++i) {
            const double x = (i + 0.5) * spec_.dx;
            double depth = 0.0;
            if (absorbLo && x < loEdge)
                depth = loEdge - x;
            if (absorbHi && x > hiEdge)
                depth = x - hiEdge;
            decayCell_[static_cast<size_t>(axis)][static_cast<size_t>(i)] = profile(depth);
        }
        for (int i = 0; i <= n[axis]; ++i) {
            const double x = i * spec_.dx;
            double depth = 0.0;
            if (absorbLo && x < loEdge)
                depth = loEdge - x;
            if (absorbHi && x > hiEdge)
                depth = x - hiEdge;
            decayFace_[static_cast<size_t>(axis)][static_cast<size_t>(i)] = profile(depth);
        }
    }
}

void FdtdSolver::addSource(const GridSource& source)
{
    const size_t cell = index(source.i + padLo_[0], source.j + padLo_[1], source.k + padLo_[2]);
    const CellMaterial& material = spec_.materials[material_[cell]];
    if (!material.isFluid())
        return;  // a source inside a rigid body radiates nothing
    const double cellVolume = spec_.is2D() ? spec_.dx * spec_.dx : spec_.dx * spec_.dx * spec_.dx;
    sources_.push_back({cell, source.strength * material.bulkModulus() * spec_.dt / cellVolume, source.delay, source.waveform, 0.0, 0.0});
}

double GridResonator::naturalFrequencyHz() const
{
    return acousticMass > 0.0 && compliance > 0.0 ? 1.0 / (6.283185307179586476925 * std::sqrt(acousticMass * compliance)) : 0.0;
}

Status FdtdSolver::addResonator(const GridResonator& r)
{
    const std::string name = r.label.empty() ? std::string("a resonator") : "resonator '" + r.label + "'";
    if (r.i < 0 || r.i >= spec_.nx || r.j < 0 || r.j >= spec_.ny || r.k < 0 || r.k >= spec_.nz)
        return Status::failure(name + " lies outside the grid");
    const size_t cell = index(r.i + padLo_[0], r.j + padLo_[1], r.k + padLo_[2]);
    const CellMaterial& material = spec_.materials[material_[cell]];
    if (!material.isFluid())
        return Status::failure(name + " is attached to a cell that is not fluid");
    if (!(r.acousticMass > 0.0) || !(r.compliance > 0.0) || !(r.resistance >= 0.0) || !std::isfinite(r.acousticMass) ||
        !std::isfinite(r.compliance) || !std::isfinite(r.resistance))
        return Status::failure(name + " needs a positive acoustic mass and compliance and a non-negative resistance");
    const double cellVolume = spec_.is2D() ? spec_.dx * spec_.dx : spec_.dx * spec_.dx * spec_.dx;
    // The mass moves against its own compliance and the cell's (K / V_cell), in series with the grid. The
    // leapfrog pair is stable while that frequency times the step stays below 2; a margin is kept.
    const double stiffness = 1.0 / r.compliance + material.bulkModulus() / cellVolume;
    const double limit = 1.6 / std::sqrt(stiffness / r.acousticMass);
    if (spec_.dt > limit)
        return Status::failure(name + ": the time step " + std::to_string(spec_.dt) + " s is too long for it (limit " + std::to_string(limit) +
                               " s): its acoustic mass is too small for the cell it is attached to; use a larger mass (a narrower or "
                               "longer neck) or a coarser cell");
    ActiveResonator a;
    a.cell = cell;
    a.mass = r.acousticMass;
    a.resistance = r.resistance;
    a.compliance = r.compliance;
    a.sink = material.bulkModulus() * spec_.dt / cellVolume;
    resonators_.push_back(a);
    return Status::success();
}

double FdtdSolver::resonatorEnergy(size_t n) const
{
    // Kinetic energy with the flow half a step before and half a step after the stored pressure, as the
    // field's own (see energy()); the later one follows from the present state.
    const ActiveResonator& r = resonators_[n];
    const double a = 0.5 * spec_.dt * r.resistance / r.mass;
    const double next = ((1.0 - a) * r.flow + spec_.dt / r.mass * (p_[r.cell] - r.volume / r.compliance)) / (1.0 + a);
    return 0.5 * r.mass * r.flow * next + 0.5 * r.volume * r.volume / r.compliance;
}

void FdtdSolver::advanceResonatorFlow()
{
    for (ActiveResonator& r : resonators_) {
        // Resistance by the average of the old and the new flow (unconditionally stable in R).
        const double a = 0.5 * spec_.dt * r.resistance / r.mass;
        const double next = ((1.0 - a) * r.flow + spec_.dt / r.mass * (p_[r.cell] - r.volume / r.compliance)) / (1.0 + a);
        const double mean = 0.5 * (next + r.flow);
        r.dissipated += r.resistance * mean * mean * spec_.dt;
        r.flow = next;
    }
}

void FdtdSolver::applyResonators()
{
    for (ActiveResonator& r : resonators_) {
        px_[r.cell] -= r.sink * r.flow;
        p_[r.cell] -= r.sink * r.flow;
        if (!boxes_.empty())
            injections_.push_back({r.cell, -r.sink * r.flow, true});
        r.volume += spec_.dt * r.flow;
    }
}

double GridPiston::naturalFrequencyHz() const
{
    return mass > 0.0 && stiffness > 0.0 ? std::sqrt(stiffness / mass) / 6.283185307179586476925 : 0.0;
}

Status FdtdSolver::addPiston(const GridPiston& q)
{
    const std::string name = q.label.empty() ? std::string("a piston") : "piston '" + q.label + "'";
    if (q.axis < 0 || q.axis > 2 || (spec_.is2D() && q.axis == 2))
        return Status::failure(name + ": the axis must be x, y" + std::string(spec_.is2D() ? "" : " or z") + " of the grid");
    if (q.cells.empty())
        return Status::failure(name + " has no cells");
    if (!(q.mass > 0.0) || !(q.stiffness >= 0.0) || !(q.damping >= 0.0) || !std::isfinite(q.mass) || !std::isfinite(q.stiffness) ||
        !std::isfinite(q.damping))
        return Status::failure(name + " needs a positive mass and a non-negative stiffness and damping");
    const std::array<int, 3> n{spec_.nx, spec_.ny, spec_.nz};
    const int plane = q.cells.front()[static_cast<size_t>(q.axis)];
    if (plane < 1 || plane > n[static_cast<size_t>(q.axis)] - 2)
        return Status::failure(name + " must lie inside the region with a cell of fluid on each side along its axis, not at the region's edge");
    ActivePiston a;
    a.axis = q.axis;
    a.mass = q.mass;
    a.stiffness = q.stiffness;
    a.damping = q.damping;
    a.area = spec_.is2D() ? spec_.dx : spec_.dx * spec_.dx;
    std::vector<size_t> seen;
    double sideStiffness = 0.0;  // N/m per unit of K-weighted volume: sum over cells and sides of K A^2 / V_cell
    const double cellVolume = spec_.is2D() ? spec_.dx * spec_.dx : spec_.dx * spec_.dx * spec_.dx;
    const size_t sx = static_cast<size_t>(nx_ + 1), sy = static_cast<size_t>(nx_), strideZ = static_cast<size_t>(nx_) * static_cast<size_t>(ny_);
    for (const auto& c : q.cells) {
        if (c[static_cast<size_t>(q.axis)] != plane)
            return Status::failure(name + ": its cells must lie in one plane across its axis (one cell thick)");
        for (size_t d = 0; d < 3; ++d)
            if (c[d] < 0 || c[d] >= n[d])
                return Status::failure(name + " has a cell outside the region");
        const int ii = c[0] + padLo_[0], jj = c[1] + padLo_[1], kk = c[2] + padLo_[2];
        const size_t cell = index(ii, jj, kk);
        if (std::find(seen.begin(), seen.end(), cell) != seen.end())
            return Status::failure(name + " lists a cell twice");
        seen.push_back(cell);
        if (!spec_.materials[material_[cell]].rigid)
            return Status::failure(name + ": its cells must be rigid (the piston's body); cell (" + std::to_string(c[0]) + ", " + std::to_string(c[1]) + ", " +
                                   std::to_string(c[2]) + ") is not");
        size_t lower = 0, upper = 0, lowerFace = 0, upperFace = 0;
        if (q.axis == 0) {
            lower = cell - 1;
            upper = cell + 1;
            lowerFace = static_cast<size_t>(ii) + sx * (static_cast<size_t>(jj) + static_cast<size_t>(ny_) * static_cast<size_t>(kk));
            upperFace = lowerFace + 1;
        } else if (q.axis == 1) {
            lower = cell - sy;
            upper = cell + sy;
            lowerFace = static_cast<size_t>(ii) + sy * (static_cast<size_t>(jj) + static_cast<size_t>(ny_ + 1) * static_cast<size_t>(kk));
            upperFace = lowerFace + sy;
        } else {
            lower = cell - strideZ;
            upper = cell + strideZ;
            lowerFace = cell;
            upperFace = cell + strideZ;
        }
        const CellMaterial& lo = spec_.materials[material_[lower]];
        const CellMaterial& hi = spec_.materials[material_[upper]];
        if (!lo.isFluid() || !hi.isFluid())
            return Status::failure(name + ": each of its cells needs fluid on both sides along its axis");
        sideStiffness += (lo.bulkModulus() + hi.bulkModulus()) * a.area * a.area / cellVolume;
        a.lowerCell.push_back(lower);
        a.upperCell.push_back(upper);
        a.lowerFace.push_back(lowerFace);
        a.upperFace.push_back(upperFace);
    }
    for (const AuditedBox& b : boxes_)
        for (size_t m = 0; m < a.lowerCell.size(); ++m)
            if (inBox(b.box, a.lowerCell[m]) || inBox(b.box, a.upperCell[m]) || inBox(b.box, seen[m]))
                return Status::failure(name + " lies in the audited box '" + b.box.label + "': a box's audit does not follow a piston's faces");
    // The piston moves against its suspension and the cells it compresses on both sides; the leapfrog
    // pair is stable while that frequency times the step stays below 2. A margin is kept, as for a resonator.
    const double limit = 1.6 / std::sqrt((q.stiffness + sideStiffness) / q.mass);
    if (spec_.dt > limit)
        return Status::failure(name + ": the time step " + std::to_string(spec_.dt) + " s is too long for it (limit " + std::to_string(limit) +
                               " s): its mass is too small for the cells it moves; use a larger mass or a coarser cell");
    pistons_.push_back(std::move(a));
    return Status::success();
}

PistonState FdtdSolver::pistonState(size_t n) const
{
    const ActivePiston& a = pistons_[n];
    PistonState s;
    s.velocity = a.velocity;
    s.displacement = a.displacement;
    s.force = a.force;
    s.kinetic = 0.5 * a.mass * a.velocity * a.velocity;
    s.spring = 0.5 * a.stiffness * a.previousDisplacement * a.displacement;
    s.work = a.work;
    s.fieldWork = a.fieldWork;
    s.dissipated = a.dissipated;
    return s;
}

void FdtdSolver::advancePistons()
{
    // In this order, operation for operation, on the CUDA backend too (pistonAdvanceKernel).
    for (ActivePiston& a : pistons_) {
        double sum = 0.0;
        for (size_t n = 0; n < a.lowerCell.size(); ++n)
            sum += p_[a.lowerCell[n]] - p_[a.upperCell[n]];
        const double force = a.area * sum;
        // The damper by the mean of the old and the new velocity (unconditionally stable in d).
        const double h = 0.5 * spec_.dt * a.damping / a.mass;
        const double next = ((1.0 - h) * a.velocity + spec_.dt / a.mass * (force - a.stiffness * a.displacement)) / (1.0 + h);
        const double mean = 0.5 * (next + a.velocity);
        a.work += force * mean * spec_.dt;
        a.dissipated += a.damping * mean * mean * spec_.dt;
        a.velocity = next;
        a.force = force;
        std::vector<double>& v = faceVelocities(a.axis);
        for (size_t n = 0; n < a.lowerFace.size(); ++n) {
            v[a.lowerFace[n]] = next;
            v[a.upperFace[n]] = next;
        }
        a.fieldWork += 0.5 * spec_.dt * a.area * next * sum;
    }
}

void FdtdSolver::finishPistons()
{
    for (ActivePiston& a : pistons_) {
        double sum = 0.0;
        for (size_t n = 0; n < a.lowerCell.size(); ++n)
            sum += p_[a.lowerCell[n]] - p_[a.upperCell[n]];
        a.fieldWork += 0.5 * spec_.dt * a.area * a.velocity * sum;
        a.previousDisplacement = a.displacement;
        a.displacement += spec_.dt * a.velocity;
    }
}

void FdtdSolver::updateVelocity()
{
    const size_t count = spec_.materials.size();
    const auto& ax = decayFace_[0];
    const auto& ay = decayFace_[1];
    const auto& az = decayFace_[2];

    // Boundary faces. `inside` is the pressure of the adjacent cell and
    // `sign` is +1 on a maximum face (outward normal along +axis).
    const auto boundaryFace = [&](double& v, Face face, size_t cell, double sign) {
        const std::uint8_t m = material_[cell];
        const double b = cellInverseDensity_[m];  // dt / (dx rho); 0 for a non-fluid cell
        switch (spec_.boundary[face]) {
        case BoundaryKind::Rigid:
        case BoundaryKind::Absorbing:
            v = 0.0;
            break;
        case BoundaryKind::PressureRelease:
            // p = 0 at the face, half a cell from the cell centre.
            v += sign * 2.0 * b * p_[cell];
            break;
        case BoundaryKind::Impedance: {
            // rho dv/dt = -(Z v - p) / (dx / 2), v the outward velocity,
            // with Z v taken as the mean of the old and the new value.
            const double beta = b * spec_.impedance[face];
            const double outward = sign * v;
            v = sign * ((1.0 - beta) * outward + 2.0 * b * p_[cell]) / (1.0 + beta);
            break;
        }
        }
    };

    // The passes split their rows across the pool's threads; every face is
    // computed exactly as in a single-threaded pass.
    const size_t rowsXY = static_cast<size_t>(ny_) * static_cast<size_t>(nz_);
    // vx
    pool_->run(rowsXY, [&](size_t begin, size_t end) {
        for (size_t row = begin; row < end; ++row) {
            const int j = static_cast<int>(row % static_cast<size_t>(ny_)), k = static_cast<int>(row / static_cast<size_t>(ny_));
            const size_t rowP = index(0, j, k);
            const size_t rowV = static_cast<size_t>(nx_ + 1) * (static_cast<size_t>(j) + static_cast<size_t>(ny_) * static_cast<size_t>(k));
            for (int i = 1; i < nx_; ++i) {
                const size_t c = rowP + static_cast<size_t>(i);
                const double b = faceCoefficient_[material_[c - 1] * count + material_[c]];
                const double a = ax[static_cast<size_t>(i)];
                double& v = vx_[rowV + static_cast<size_t>(i)];
                v = a * (a * v - b * (p_[c] - p_[c - 1]));
            }
            boundaryFace(vx_[rowV], XMin, rowP, -1.0);
            boundaryFace(vx_[rowV + static_cast<size_t>(nx_)], XMax, rowP + static_cast<size_t>(nx_ - 1), 1.0);
        }
    });
    // vy
    const size_t strideY = static_cast<size_t>(nx_);
    const size_t interiorRowsY = static_cast<size_t>(std::max(0, ny_ - 1)) * static_cast<size_t>(nz_);
    pool_->run(interiorRowsY, [&](size_t begin, size_t end) {
        for (size_t row = begin; row < end; ++row) {
            const int j = 1 + static_cast<int>(row % static_cast<size_t>(ny_ - 1)), k = static_cast<int>(row / static_cast<size_t>(ny_ - 1));
            const size_t slabV = static_cast<size_t>(nx_) * static_cast<size_t>(ny_ + 1) * static_cast<size_t>(k);
            const double a = ay[static_cast<size_t>(j)];
            const size_t rowP = index(0, j, k);
            const size_t rowV = slabV + static_cast<size_t>(nx_) * static_cast<size_t>(j);
            for (int i = 0; i < nx_; ++i) {
                const size_t c = rowP + static_cast<size_t>(i);
                const double b = faceCoefficient_[material_[c - strideY] * count + material_[c]];
                double& v = vy_[rowV + static_cast<size_t>(i)];
                v = a * (a * v - b * (p_[c] - p_[c - strideY]));
            }
        }
    });
    pool_->run(static_cast<size_t>(nz_), [&](size_t begin, size_t end) {
        for (size_t kk = begin; kk < end; ++kk) {
            const int k = static_cast<int>(kk);
            const size_t slabV = static_cast<size_t>(nx_) * static_cast<size_t>(ny_ + 1) * static_cast<size_t>(k);
            for (int i = 0; i < nx_; ++i) {
                boundaryFace(vy_[slabV + static_cast<size_t>(i)], YMin, index(i, 0, k), -1.0);
                boundaryFace(vy_[slabV + static_cast<size_t>(nx_) * static_cast<size_t>(ny_) + static_cast<size_t>(i)], YMax, index(i, ny_ - 1, k), 1.0);
            }
        }
    });
    // vz
    if (!spec_.is2D()) {
        const size_t strideZ = static_cast<size_t>(nx_) * static_cast<size_t>(ny_);
        const size_t interiorRowsZ = static_cast<size_t>(std::max(0, nz_ - 1)) * static_cast<size_t>(ny_);
        pool_->run(interiorRowsZ, [&](size_t begin, size_t end) {
            for (size_t row = begin; row < end; ++row) {
                const int j = static_cast<int>(row % static_cast<size_t>(ny_)), k = 1 + static_cast<int>(row / static_cast<size_t>(ny_));
                const double a = az[static_cast<size_t>(k)];
                const size_t first = index(0, j, k);
                for (size_t c = first, last = first + static_cast<size_t>(nx_); c < last; ++c) {
                    const double b = faceCoefficient_[material_[c - strideZ] * count + material_[c]];
                    double& v = vz_[c];
                    v = a * (a * v - b * (p_[c] - p_[c - strideZ]));
                }
            }
        });
        pool_->run(strideZ, [&](size_t begin, size_t end) {
            for (size_t c = begin; c < end; ++c) {
                boundaryFace(vz_[c], ZMin, c, -1.0);
                boundaryFace(vz_[strideZ * static_cast<size_t>(nz_) + c], ZMax, strideZ * static_cast<size_t>(nz_ - 1) + c, 1.0);
            }
        });
    }
}

void FdtdSolver::updatePressure()
{
    const auto& ax = decayCell_[0];
    const auto& ay = decayCell_[1];
    const auto& az = decayCell_[2];
    const bool threeD = !spec_.is2D();
    const size_t strideZ = static_cast<size_t>(nx_) * static_cast<size_t>(ny_);
    const size_t rows = static_cast<size_t>(ny_) * static_cast<size_t>(nz_);
    pool_->run(rows, [&](size_t begin, size_t end) {
        for (size_t row = begin; row < end; ++row) {
            const int j = static_cast<int>(row % static_cast<size_t>(ny_)), k = static_cast<int>(row / static_cast<size_t>(ny_));
            const double dz = az[static_cast<size_t>(k)];
            const double dy = ay[static_cast<size_t>(j)];
            const size_t rowP = index(0, j, k);
            const size_t rowVx = static_cast<size_t>(nx_ + 1) * (static_cast<size_t>(j) + static_cast<size_t>(ny_) * static_cast<size_t>(k));
            const size_t rowVy = static_cast<size_t>(nx_) * (static_cast<size_t>(j) + static_cast<size_t>(ny_ + 1) * static_cast<size_t>(k));
            for (int i = 0; i < nx_; ++i) {
                const size_t c = rowP + static_cast<size_t>(i);
                const std::uint8_t m = material_[c];
                const double kappa = kappa_[m];
                if (kappa == 0.0)
                    continue;  // rigid or pressure-release cell: p stays zero
                const double loss = loss_[m];
                const double dxf = ax[static_cast<size_t>(i)];
                const size_t ix = rowVx + static_cast<size_t>(i);
                const size_t iy = rowVy + static_cast<size_t>(i);
                px_[c] = loss * dxf * (dxf * px_[c] - kappa * (vx_[ix + 1] - vx_[ix]));
                py_[c] = loss * dy * (dy * py_[c] - kappa * (vy_[iy + static_cast<size_t>(nx_)] - vy_[iy]));
                double sum = px_[c] + py_[c];
                if (threeD) {
                    pz_[c] = loss * dz * (dz * pz_[c] - kappa * (vz_[c + strideZ] - vz_[c]));
                    sum += pz_[c];
                }
                p_[c] = sum;
            }
        }
    });
}

void FdtdSolver::applySources()
{
    // Pressure is now at time (step_ + 1) dt. The source term K q dt uses the
    // volume velocity at the middle of the step, Q(t + dt / 2), obtained by
    // integrating the volume acceleration with the trapezoidal rule.
    const double tMid = (static_cast<double>(step_) + 0.5) * spec_.dt;
    for (ActiveSource& s : sources_) {
        const double w = s.waveform.value(tMid - s.delay);
        s.integral += 0.5 * (w + s.previous) * spec_.dt;
        s.previous = w;
        px_[s.cell] += s.scale * s.integral;
        p_[s.cell] += s.scale * s.integral;
        if (!boxes_.empty())
            injections_.push_back({s.cell, s.scale * s.integral, false});
    }
}

void FdtdSolver::step()
{
    updateVelocity();  // v from t - dt/2 to t + dt/2, using p(t)
    advanceResonatorFlow();  // lumped resonators: U from t - dt/2 to t + dt/2, using p(t)
    advancePistons();  // pistons: V from t - dt/2 to t + dt/2, using p(t); their faces take it
    if (!boxes_.empty()) {
        previousPressure_ = p_;
        injections_.clear();
    }
    updatePressure();  // p from t to t + dt, using v(t + dt/2)
    finishPistons();   // the field's work through the pistons' faces; X to t + dt
    applySources();
    applyResonators();
    if (!boxes_.empty())
        auditStep();
    ++step_;
}

std::array<double, 3> FdtdSolver::velocity(int i, int j, int k) const
{
    const int ii = i + padLo_[0], jj = j + padLo_[1], kk = k + padLo_[2];
    const size_t ix = static_cast<size_t>(ii) + static_cast<size_t>(nx_ + 1) * (static_cast<size_t>(jj) + static_cast<size_t>(ny_) * static_cast<size_t>(kk));
    const size_t iy = static_cast<size_t>(ii) + static_cast<size_t>(nx_) * (static_cast<size_t>(jj) + static_cast<size_t>(ny_ + 1) * static_cast<size_t>(kk));
    std::array<double, 3> v{0.5 * (vx_[ix] + vx_[ix + 1]), 0.5 * (vy_[iy] + vy_[iy + static_cast<size_t>(nx_)]), 0.0};
    if (!spec_.is2D()) {
        const size_t c = index(ii, jj, kk);
        v[2] = 0.5 * (vz_[c] + vz_[c + static_cast<size_t>(nx_) * static_cast<size_t>(ny_)]);
    }
    return v;
}

Result<size_t> FdtdSolver::addEnergyBox(const EnergyBox& box)
{
    using R = Result<size_t>;
    if (box.i0 < 0 || box.j0 < 0 || box.k0 < 0 || box.i1 > spec_.nx || box.j1 > spec_.ny || box.k1 > spec_.nz || box.i0 >= box.i1 ||
        box.j0 >= box.j1 || box.k0 >= box.k1)
        return R::failure("the energy box '" + box.label + "' is empty or lies outside the region");
    AuditedBox a;
    a.box = box;
    for (int k = box.k0; k < box.k1; ++k)
        for (int j = box.j0; j < box.j1; ++j)
            for (int i = box.i0; i < box.i1; ++i) {
                const size_t c = index(i + padLo_[0], j + padLo_[1], k + padLo_[2]);
                if (kappa_[material_[c]] != 0.0 && loss_[material_[c]] < 1.0)
                    a.lossyCells.push_back(c);
            }
    for (const ActivePiston& q : pistons_)
        for (size_t m = 0; m < q.lowerCell.size(); ++m)
            if (inBox(box, q.lowerCell[m]) || inBox(box, q.upperCell[m]))
                return R::failure("the energy box '" + box.label + "' contains a piston: a box's audit does not follow a piston's faces");
    a.audit.initial = boxEnergy(box);
    boxes_.push_back(std::move(a));
    return boxes_.size() - 1;
}

bool FdtdSolver::inBox(const EnergyBox& box, size_t cell) const
{
    const int i = static_cast<int>(cell % static_cast<size_t>(nx_)) - padLo_[0];
    const int j = static_cast<int>((cell / static_cast<size_t>(nx_)) % static_cast<size_t>(ny_)) - padLo_[1];
    const int k = static_cast<int>(cell / (static_cast<size_t>(nx_) * static_cast<size_t>(ny_))) - padLo_[2];
    return i >= box.i0 && i < box.i1 && j >= box.j0 && j < box.j1 && k >= box.k0 && k < box.k1;
}

double FdtdSolver::boxEnergy(const EnergyBox& box) const
{
    const double cellVolume = spec_.is2D() ? spec_.dx * spec_.dx : spec_.dx * spec_.dx * spec_.dx;
    const size_t count = spec_.materials.size();
    const size_t strideZ = static_cast<size_t>(nx_) * static_cast<size_t>(ny_);
    const auto faceEnergy = [&](double v, size_t lower, size_t upper) {
        const double coefficient = faceCoefficient_[material_[lower] * count + material_[upper]];
        if (coefficient <= 0.0)
            return 0.0;
        return spec_.dt / (spec_.dx * coefficient) * v * (v - coefficient * (p_[upper] - p_[lower]));
    };
    double total = 0.0;
    for (int kk = box.k0; kk < box.k1; ++kk)
        for (int jj = box.j0; jj < box.j1; ++jj) {
            const int j = jj + padLo_[1], k = kk + padLo_[2];
            double row = 0.0;
            for (int ii = box.i0; ii < box.i1; ++ii) {
                const int i = ii + padLo_[0];
                const size_t c = index(i, j, k);
                const CellMaterial& m = spec_.materials[material_[c]];
                if (m.isFluid())
                    row += p_[c] * p_[c] / m.bulkModulus();
                if (ii > box.i0)
                    row += faceEnergy(vx_[static_cast<size_t>(i) + static_cast<size_t>(nx_ + 1) * (static_cast<size_t>(j) + static_cast<size_t>(ny_) * static_cast<size_t>(k))],
                                      c - 1, c);
                if (jj > box.j0)
                    row += faceEnergy(vy_[static_cast<size_t>(i) + static_cast<size_t>(nx_) * (static_cast<size_t>(j) + static_cast<size_t>(ny_ + 1) * static_cast<size_t>(k))],
                                      c - static_cast<size_t>(nx_), c);
                if (!spec_.is2D() && kk > box.k0)
                    row += faceEnergy(vz_[c], c - strideZ, c);
            }
            total += row;
        }
    return 0.5 * cellVolume * total;
}

void FdtdSolver::auditStep()
{
    // Called after the fields were stepped: p_ is p(t + dt), previousPressure_ is p(t), the velocities are at t + dt/2.
    const bool twoD = spec_.is2D();
    const double cellVolume = twoD ? spec_.dx * spec_.dx : spec_.dx * spec_.dx * spec_.dx;
    const double faceArea = cellVolume / spec_.dx;
    const size_t strideZ = static_cast<size_t>(nx_) * static_cast<size_t>(ny_);
    const auto mean = [&](size_t c) { return 0.5 * (p_[c] + previousPressure_[c]); };
    for (AuditedBox& a : boxes_) {
        const EnergyBox& b = a.box;
        std::array<double, 6> out{};
        for (int kk = b.k0; kk < b.k1; ++kk) {
            const int k = kk + padLo_[2];
            for (int jj = b.j0; jj < b.j1; ++jj) {
                const int j = jj + padLo_[1];
                const size_t rowV = static_cast<size_t>(nx_ + 1) * (static_cast<size_t>(j) + static_cast<size_t>(ny_) * static_cast<size_t>(k));
                const int lo = b.i0 + padLo_[0], hi = b.i1 + padLo_[0];
                out[XMin] -= vx_[rowV + static_cast<size_t>(lo)] * mean(index(lo, j, k));
                out[XMax] += vx_[rowV + static_cast<size_t>(hi)] * mean(index(hi - 1, j, k));
            }
            for (int ii = b.i0; ii < b.i1; ++ii) {
                const int i = ii + padLo_[0];
                const size_t slabV = static_cast<size_t>(nx_) * static_cast<size_t>(ny_ + 1) * static_cast<size_t>(k);
                const int lo = b.j0 + padLo_[1], hi = b.j1 + padLo_[1];
                out[YMin] -= vy_[slabV + static_cast<size_t>(nx_) * static_cast<size_t>(lo) + static_cast<size_t>(i)] * mean(index(i, lo, k));
                out[YMax] += vy_[slabV + static_cast<size_t>(nx_) * static_cast<size_t>(hi) + static_cast<size_t>(i)] * mean(index(i, hi - 1, k));
            }
        }
        if (!twoD)
            for (int jj = b.j0; jj < b.j1; ++jj)
                for (int ii = b.i0; ii < b.i1; ++ii) {
                    const int i = ii + padLo_[0], j = jj + padLo_[1];
                    const int lo = b.k0 + padLo_[2], hi = b.k1 + padLo_[2];
                    out[ZMin] -= vz_[index(i, j, lo)] * mean(index(i, j, lo));
                    out[ZMax] += vz_[index(i, j, hi - 1) + strideZ] * mean(index(i, j, hi - 1));
                }
        for (size_t f = 0; f < 6; ++f)
            a.audit.outflow[f] += spec_.dt * faceArea * out[f];
        // Per cell with attenuation, a source or a resonator: with p' the pressure before the loss factor L
        // and the injections s of this step, and G = V (p(t) - p') / K the volume the cell gave to its faces
        // times ... (the divergence term of the update),
        //   absorbed    = V (1 - L^2) p'^2 / (2 K) + G (1 - L) p' / 2
        //   source work = V (2 p* s + s^2) / (2 K) + G s / 2,        p* the pressure before the injection.
        const auto injected = [&](size_t cell) {
            double sum = 0.0;
            for (const Injection& n : injections_)
                if (n.cell == cell)
                    sum += n.amount;
            return sum;
        };
        for (size_t c : a.lossyCells) {
            const std::uint8_t m = material_[c];
            const double loss = loss_[m], modulus = spec_.materials[m].bulkModulus();
            const double before = (p_[c] - injected(c)) / loss;
            const double g = cellVolume * (previousPressure_[c] - before) / modulus;
            a.audit.absorbed += cellVolume * (1.0 - loss * loss) * before * before / (2.0 * modulus) + 0.5 * g * (1.0 - loss) * before;
        }
        // Injections in the order they were applied; `after` walks back from the final pressure.
        for (size_t n = injections_.size(); n-- > 0;) {
            const Injection& s = injections_[n];
            if (!inBox(b, s.cell))
                continue;
            const std::uint8_t m = material_[s.cell];
            const double loss = loss_[m], modulus = spec_.materials[m].bulkModulus();
            double later = 0.0;  // injections applied to this cell after this one
            for (size_t q = n + 1; q < injections_.size(); ++q)
                if (injections_[q].cell == s.cell)
                    later += injections_[q].amount;
            const double star = p_[s.cell] - later - s.amount;  // the pressure before this injection
            const double g = cellVolume * (previousPressure_[s.cell] - (p_[s.cell] - injected(s.cell)) / loss) / modulus;
            const double work = cellVolume * (2.0 * star * s.amount + s.amount * s.amount) / (2.0 * modulus) + 0.5 * g * s.amount;
            if (s.resonator)
                a.audit.intoResonators -= work;
            else
                a.audit.sourceWork += work;
        }
    }
}

double FdtdSolver::energy() const
{
    // A partial sum per row (j, k), added in row order: the same value for
    // any number of threads (and on the CUDA backend).
    const double cellVolume = spec_.is2D() ? spec_.dx * spec_.dx : spec_.dx * spec_.dx * spec_.dx;
    const size_t count = spec_.materials.size();
    // Kinetic energy. The stored velocity is half a step BEFORE the stored
    // pressure. The leapfrog scheme conserves p(t)^2 / K together with
    // rho v(t - dt/2) . v(t + dt/2) exactly, and
    // v(t + dt/2) = v(t - dt/2) - coefficient * (difference of p(t)) needs
    // no stored history. (Inside an absorbing layer this is approximate.)
    const auto faceEnergy = [&](double v, size_t lower, size_t upper) {
        const double coefficient = faceCoefficient_[material_[lower] * count + material_[upper]];
        if (coefficient <= 0.0)
            return 0.0;
        const double density = spec_.dt / (spec_.dx * coefficient);
        return density * v * (v - coefficient * (p_[upper] - p_[lower]));
    };
    const size_t strideZ = static_cast<size_t>(nx_) * static_cast<size_t>(ny_);
    const size_t rows = static_cast<size_t>(ny_) * static_cast<size_t>(nz_);
    std::vector<double> partial(rows, 0.0);
    pool_->run(rows, [&](size_t begin, size_t end) {
        for (size_t row = begin; row < end; ++row) {
            const int j = static_cast<int>(row % static_cast<size_t>(ny_)), k = static_cast<int>(row / static_cast<size_t>(ny_));
            double potential = 0.0, kinetic = 0.0;
            for (int i = 0; i < nx_; ++i) {
                const size_t c = index(i, j, k);
                const CellMaterial& m = spec_.materials[material_[c]];
                if (m.isFluid())
                    potential += p_[c] * p_[c] / m.bulkModulus();
                if (i >= 1)
                    kinetic += faceEnergy(vx_[static_cast<size_t>(i) + static_cast<size_t>(nx_ + 1) * (static_cast<size_t>(j) + static_cast<size_t>(ny_) * static_cast<size_t>(k))],
                                          c - 1, c);
                if (j >= 1)
                    kinetic += faceEnergy(vy_[static_cast<size_t>(i) + static_cast<size_t>(nx_) * (static_cast<size_t>(j) + static_cast<size_t>(ny_ + 1) * static_cast<size_t>(k))],
                                          c - static_cast<size_t>(nx_), c);
                if (!spec_.is2D() && k >= 1)
                    kinetic += faceEnergy(vz_[c], c - strideZ, c);
            }
            partial[row] = potential + kinetic;
        }
    });
    double total = 0.0;
    for (const double p : partial)
        total += p;
    return 0.5 * cellVolume * total;
}

FdtdDeviceLayout FdtdSolver::deviceLayout() const
{
    FdtdDeviceLayout l;
    l.nx = nx_;
    l.ny = ny_;
    l.nz = nz_;
    l.is2D = spec_.is2D() ? 1 : 0;
    for (int a = 0; a < 3; ++a) {
        l.padLo[a] = padLo_[static_cast<size_t>(a)];
        l.decayCell[a] = decayCell_[static_cast<size_t>(a)];
        l.decayFace[a] = decayFace_[static_cast<size_t>(a)];
    }
    l.interior[0] = spec_.nx;
    l.interior[1] = spec_.ny;
    l.interior[2] = spec_.nz;
    l.dx = spec_.dx;
    l.dt = spec_.dt;
    l.material = material_.data();
    l.p = p_.data();
    l.px = px_.data();
    l.py = py_.data();
    l.pz = spec_.is2D() ? nullptr : pz_.data();
    l.vx = vx_.data();
    l.vy = vy_.data();
    l.vz = spec_.is2D() ? nullptr : vz_.data();
    l.kappa = kappa_;
    l.loss = loss_;
    l.cellInverseDensity = cellInverseDensity_;
    l.faceCoefficient = faceCoefficient_;
    for (const CellMaterial& m : spec_.materials)
        l.bulkModulus.push_back(m.isFluid() ? m.bulkModulus() : 0.0);
    for (int f = 0; f < 6; ++f) {
        l.boundary[f] = static_cast<int>(spec_.boundary[static_cast<size_t>(f)]);
        l.impedance[f] = spec_.impedance[static_cast<size_t>(f)];
    }
    for (const ActiveSource& a : sources_)
        l.sourceCell.push_back(a.cell);
    for (const ActivePiston& a : pistons_) {
        FdtdDevicePiston q;
        q.axis = a.axis;
        q.lowerCell = a.lowerCell;
        q.upperCell = a.upperCell;
        q.lowerFace = a.lowerFace;
        q.upperFace = a.upperFace;
        q.area = a.area;
        q.mass = a.mass;
        q.stiffness = a.stiffness;
        q.damping = a.damping;
        q.state = {a.velocity, a.displacement, a.previousDisplacement, a.force, a.work, a.fieldWork, a.dissipated};
        l.pistons.push_back(std::move(q));
    }
    return l;
}

void FdtdSolver::advanceSources(std::vector<double>& increments)
{
    const double tMid = (static_cast<double>(step_) + 0.5) * spec_.dt;
    increments.resize(sources_.size());
    for (size_t i = 0; i < sources_.size(); ++i) {
        ActiveSource& s = sources_[i];
        const double w = s.waveform.value(tMid - s.delay);
        s.integral += 0.5 * (w + s.previous) * spec_.dt;
        s.previous = w;
        increments[i] = s.scale * s.integral;
    }
}

double FdtdSolver::maxAbsPressure() const
{
    // The largest value is the same whatever the order: a partial per row.
    const size_t rows = static_cast<size_t>(spec_.ny) * static_cast<size_t>(spec_.nz);
    std::vector<double> partial(rows, 0.0);
    pool_->run(rows, [&](size_t begin, size_t end) {
        for (size_t row = begin; row < end; ++row) {
            const int j = static_cast<int>(row % static_cast<size_t>(spec_.ny)), k = static_cast<int>(row / static_cast<size_t>(spec_.ny));
            double largest = 0.0;
            for (int i = 0; i < spec_.nx; ++i)
                largest = std::max(largest, std::abs(pressure(i, j, k)));
            partial[row] = largest;
        }
    });
    double largest = 0.0;
    for (const double p : partial)
        largest = std::max(largest, p);
    return largest;
}

bool FdtdSolver::finite() const
{
    // A growing instability reaches every cell quickly; sampling is enough
    // and keeps the check cheap.
    const size_t stride = std::max<size_t>(1, p_.size() / 4096);
    for (size_t c = 0; c < p_.size(); c += stride)
        if (!std::isfinite(p_[c]))
            return false;
    return std::isfinite(p_[p_.size() / 2]);
}

}  // namespace resonant::fdtd
