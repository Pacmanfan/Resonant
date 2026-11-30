#include "fdtd/StructureExperiment.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::fdtd {

namespace {
constexpr double kPi = std::numbers::pi;

// Mean over the rows of a plane, per time step.
std::vector<double> planeMean(const RunOutput& out, size_t first, int rows)
{
    std::vector<double> mean(out.probes.empty() ? 0 : out.probes[first].pressure.size(), 0.0);
    for (int j = 0; j < rows; ++j) {
        const std::vector<double>& p = out.probes[first + static_cast<size_t>(j)].pressure;
        for (size_t n = 0; n < mean.size(); ++n)
            mean[n] += p[n];
    }
    for (double& v : mean)
        v /= rows;
    return mean;
}

Complex component(const std::vector<double>& signal, double dt, double f)
{
    // Sample n is the pressure at (n + 1) dt (FdtdRun.h); the common phase cancels in the ratios.
    Complex sum = 0.0;
    const Complex step = std::polar(1.0, -2.0 * kPi * f * dt);
    Complex phase = step;
    for (double v : signal) {
        sum += v * phase;
        phase *= step;
    }
    return sum;
}
}  // namespace

Status PlaneWaveOptions::validate() const
{
    if (frequenciesHz.empty())
        return Status::failure("the experiment needs the frequencies at which the spectra are evaluated");
    double top = 0.0;
    for (double f : frequenciesHz) {
        if (!(f > 0.0) || !std::isfinite(f))
            return Status::failure("frequencies must be positive");
        top = std::max(top, f);
    }
    if (maxFrequencyHz != 0.0 && maxFrequencyHz < top)
        return Status::failure("maxFrequencyHz lies below a requested frequency");
    if (!(pointsPerWavelength >= 8.0))
        return Status::failure("at least 8 cells per wavelength are needed for a usable spectrum");
    if (cellSize < 0.0 || duration < 0.0 || absorbingCells < 8 || snapshots < 0)
        return Status::failure("cell size and duration cannot be negative; at least 8 absorbing cells");
    if (!(background.density > 0.0) || !(background.soundSpeed > 0.0))
        return Status::failure("the experiment needs the background fluid (density and speed of sound)");
    return Status::success();
}

nlohmann::json PlaneWaveEnergy::toJson() const
{
    return {{"available", available}, {"unit", "J/m"}, {"incident", incident}, {"reflected", reflected}, {"transmitted", transmitted},
            {"absorbed", absorbed}, {"intoResonators", intoResonators}, {"resonatorStored", resonatorStored},
            {"resonatorDissipated", resonatorDissipated}, {"stored", stored}, {"sideWalls", sideWalls}, {"residual", residual},
            {"largestResidual", largestResidual}, {"emptyDuctLoss", emptyDuctLoss},
            {"fractions", {{"reflected", fraction(reflected)}, {"transmitted", fraction(transmitted)}, {"absorbed", fraction(absorbed)},
                           {"intoResonators", fraction(intoResonators)}, {"stored", fraction(stored)}, {"residual", fraction(residual)}}}};
}

nlohmann::json PlaneWaveSpectrum::toJson() const
{
    return {{"frequenciesHz", frequenciesHz}, {"reflectedPower", reflectedPower}, {"transmittedPower", transmittedPower}, {"remainder", remainder},
            {"incidentPower", incidentPower}, {"energy", energy.toJson()},
            {"crossModeCutoffHz", crossModeCutoffHz}, {"mirrorWalls", mirrorWalls}, {"residualEnergyFraction", residualEnergyFraction},
            {"grid", {{"nx", nx}, {"ny", ny}, {"dx", dx}, {"dt", dt}, {"steps", steps}, {"duration", duration}, {"durationBasis", durationBasis},
                      {"structureFirstCell", structureFirstCell}, {"structureLastCell", structureLastCell}, {"sourcePlane", sourcePlane},
                      {"upstreamPlane", upstreamPlane}, {"downstreamPlane", downstreamPlane}}},
            {"structure", grid.toJson()}, {"resonators", resonators}, {"assumptions", assumptions}, {"warnings", warnings}};
}

Result<PlaneWaveSpectrum> planeWaveResponse(const metastructure::Assembly& requested, const acoustics::StructureMaterials& materials,
                                            const PlaneWaveOptions& options, JobContext* context)
{
    using R = Result<PlaneWaveSpectrum>;
    using namespace metastructure;
    if (Status s = options.validate(); !s.ok())
        return R::failure(s.message());
    if (requested.cell.lattice.dimensions > 2)
        return R::failure("the plane-wave experiment is two-dimensional: a three-dimensional structure is not supported");
    if (std::abs(requested.cell.lattice.vectors[0].normalized().x()) < 1.0 - 1e-9 ||
        (requested.cell.lattice.dimensions == 2 && std::abs(requested.cell.lattice.vectors[1].normalized().y()) < 1.0 - 1e-9))
        return R::failure("the plane-wave experiment needs a lattice whose translations lie along x and y (chain, square or rectangular): "
                          "the duct's walls must be edges of the structure");
    PlaneWaveSpectrum out;
    out.frequenciesHz = options.frequenciesHz;
    const double fmax = options.maxFrequencyHz > 0.0 ? options.maxFrequencyHz : *std::max_element(options.frequenciesHz.begin(), options.frequenciesHz.end());
    const double fmin = *std::min_element(options.frequenciesHz.begin(), options.frequenciesHz.end());
    double slowest = options.background.soundSpeed, fastest = options.background.soundSpeed;
    Assembly structure = requested;
    {
        auto probe = structure.resolve();
        if (!probe)
            return R::failure(probe.message());
        // Only the materials the structure uses as fluids set the cell size and the time step.
        const auto visit = [&](const UnitCell& cell) -> Status {
            std::vector<std::string> ids{cell.matrixMaterialId};
            for (const CellRegion& r : cell.regions)
                if (r.treatment == "material")
                    ids.push_back(r.materialId);
            for (const std::string& id : ids) {
                const acoustics::StructureMaterial* m = materials.find(id);
                if (!m)
                    return Status::failure("the material '" + id + "' of the structure was not resolved");
                slowest = std::min(slowest, m->soundSpeed);
                fastest = std::max(fastest, m->soundSpeed);
            }
            return Status::success();
        };
        const auto counts = probe.value().counts();
        for (int k = 0; k < counts[2]; ++k)
            for (int j = 0; j < counts[1]; ++j)
                for (int i = 0; i < counts[0]; ++i)
                    if (Status status = visit(probe.value().cell(i, j, k)); !status.ok())
                        return R::failure(status.message());
        for (const PlacedCell& pc : probe.value().placed())
            if (Status status = visit(pc.cell); !status.ok())
                return R::failure(status.message());
        const bool oneD = structure.cell.lattice.dimensions == 1;
        const double height = oneD ? 0.0 : probe.value().extent(1);
        const double length = probe.value().extent(0);
        double dx = options.cellSize > 0.0 ? options.cellSize : slowest / (fmax * options.pointsPerWavelength);
        if (!oneD) {
            // A whole number of cells across the duct, so that the walls are the structure's edges.
            const int rows = std::max(2, static_cast<int>(std::ceil(height / dx - 1e-9)));
            dx = height / rows;
            out.ny = rows;
        } else {
            out.ny = 2;
        }
        if (slowest / (fmax * dx) < options.pointsPerWavelength * (1.0 - 1e-9))
            return R::failure("the cell size " + std::to_string(dx) + " m gives fewer than the " + std::to_string(options.pointsPerWavelength) +
                              " cells per wavelength asked for at " + std::to_string(fmax) + " Hz");
        out.dx = dx;
        const double c0 = options.background.soundSpeed;
        // Lengths before and behind the structure: far enough for near fields to die and for the pulse to fit.
        const double pulseHz = 0.5 * fmax;
        const double pulseLength = 3.0 * c0 / pulseHz;
        const int gap = std::max(8, static_cast<int>(std::ceil(std::max(2.0 * (oneD ? 4.0 * dx : height), 0.25 * c0 / fmin) / dx)));
        const int lead = std::max(8, static_cast<int>(std::ceil(0.5 * pulseLength / dx)));
        const int cells = std::max(1, static_cast<int>(std::lround(length / dx)));
        out.sourcePlane = lead;
        out.upstreamPlane = out.sourcePlane + gap;
        out.structureFirstCell = out.upstreamPlane + gap;
        out.structureLastCell = out.structureFirstCell + cells - 1;
        out.downstreamPlane = out.structureLastCell + 1 + gap;
        out.nx = out.downstreamPlane + gap + lead;
        structure.origin = Vec3(out.structureFirstCell * dx, 0.0, 0.0);
        out.crossModeCutoffHz = oneD ? 0.0 : c0 / (2.0 * height);
        if (!oneD) {
            const std::vector<std::string> symmetries = structure.cell.symmetries();
            out.mirrorWalls = std::find(symmetries.begin(), symmetries.end(), "mirror-y") != symmetries.end() && structure.defects.empty() &&
                              structure.placed.empty() &&
                              std::none_of(structure.gradings.begin(), structure.gradings.end(), [](const Grading& g) { return g.axis == 1; });
        } else {
            out.mirrorWalls = true;
        }
    }
    auto resolved = structure.resolve();
    if (!resolved)
        return R::failure(resolved.message());

    GridSpec empty;
    empty.nx = out.nx;
    empty.ny = out.ny;
    empty.nz = 1;
    empty.dx = out.dx;
    empty.materials = {CellMaterial{options.background.name.empty() ? "background" : options.background.name, options.background.density,
                                    options.background.soundSpeed, options.background.attenuation, false, false}};
    empty.boundary.fill(BoundaryKind::Rigid);
    empty.boundary[XMin] = BoundaryKind::Absorbing;
    empty.boundary[XMax] = BoundaryKind::Absorbing;
    empty.pmlCells = options.absorbingCells;
    empty.compute = options.compute;
    if (options.compute.backend == compute::ComputeBackend::Cpu && options.compute.threads == 0 && out.ny < 16)
        empty.compute.threads = 1;  // a few rows: more threads would only wait for each other (the result is the same for any count)
    empty.dt = 0.9 * stabilityLimit(out.dx, fastest, 2);
    GridSpec loaded = empty;
    auto report = rasterizeStructure(resolved.value(), materials, Vec3::Zero(), loaded);
    if (!report)
        return R::failure(report.message());
    out.grid = report.value();
    out.dt = empty.dt;

    Problem base;
    Waveform pulse;
    pulse.kind = WaveformKind::Ricker;
    pulse.frequencyHz = 0.5 * fmax;
    for (int j = 0; j < out.ny; ++j)
        base.sources.push_back({out.sourcePlane, j, 0, 1.0, 0.0, pulse});
    for (int plane : {out.upstreamPlane, out.downstreamPlane})
        for (int j = 0; j < out.ny; ++j)
            base.probes.push_back({Id(), "", Vec3((plane + 0.5) * out.dx, (j + 0.5) * out.dx, 0.0), plane, j, 0});
    const double transit = out.nx * out.dx / slowest;
    if (options.duration > 0.0) {
        out.duration = options.duration;
        out.durationBasis = "as set";
    } else {
        // The pulse (3 periods of its centre frequency), eight passes of the duct at the slowest speed, and
        // forty periods of the lowest frequency asked for, so that its spectral line is resolved.
        out.duration = 3.0 / pulse.frequencyHz + 8.0 * transit + 40.0 / fmin;
        out.durationBasis = "automatic: the pulse, eight passes of the duct at the slowest speed and forty periods of the lowest frequency";
    }
    base.steps = std::max<long>(1, std::lround(out.duration / empty.dt));
    out.steps = base.steps;
    if (static_cast<double>(base.steps) * out.nx * out.ny > 6e10)
        return R::failure("the experiment needs " + std::to_string(base.steps) + " steps on " + std::to_string(out.nx) + " x " + std::to_string(out.ny) +
                          " cells: too much work; lower the frequency range, the cells per wavelength or the duration");

    Problem reference = base;
    reference.grid = empty;
    Problem with = base;
    with.grid = loaded;
    with.recording.snapshotCount = options.snapshots;
    if (options.coupleResonators) {
        auto resonators = structureResonators(resolved.value(), materials, Vec3::Zero(), loaded);
        if (!resonators)
            return R::failure(resonators.message());
        with.resonators = resonators.value();
        out.resonators = with.resonators.size();
        if (!with.resonators.empty()) {
            auto& list = out.grid.notRepresented;
            list.erase(std::remove_if(list.begin(), list.end(), [](const std::string& s) { return s.find("embedded lumped resonators") == 0; }), list.end());
        }
    }
    const bool audit = options.energyBalance && options.compute.backend == compute::ComputeBackend::Cpu;
    if (audit) {
        // The box between the two measuring planes, over the whole cross-section.
        const EnergyBox box{"between the measuring planes", out.upstreamPlane, out.downstreamPlane + 1, 0, out.ny, 0, 1};
        reference.energyBoxes = {box};
        with.energyBoxes = {box};
    } else if (options.energyBalance) {
        out.warnings.push_back("the energy balance needs the CPU backend: it was not computed");
    }
    RunOutput a, b;
    if (RunEnd end = run(reference, a, context); end.kind != RunEnd::Kind::Completed)
        return R::failure("the run of the empty duct did not complete: " + end.message);
    if (RunEnd end = run(with, b, context); end.kind != RunEnd::Kind::Completed)
        return R::failure("the run with the structure did not complete: " + end.message);

    const size_t rows = static_cast<size_t>(out.ny);
    const std::vector<double> incidentUp = planeMean(a, 0, out.ny), incidentDown = planeMean(a, rows, out.ny);
    std::vector<double> reflected = planeMean(b, 0, out.ny);
    const std::vector<double> transmitted = planeMean(b, rows, out.ny);
    for (size_t n = 0; n < reflected.size(); ++n)
        reflected[n] -= incidentUp[n];
    double peakIncident = 0.0;
    std::vector<Complex> incident;
    for (double f : out.frequenciesHz) {
        incident.push_back(component(incidentUp, out.dt, f));
        peakIncident = std::max(peakIncident, std::abs(incident.back()));
    }
    for (size_t n = 0; n < out.frequenciesHz.size(); ++n) {
        const double f = out.frequenciesHz[n];
        out.incidentPower.push_back(std::norm(incident[n] / peakIncident));
        if (std::abs(incident[n]) < 0.01 * peakIncident)
            out.warnings.push_back(std::to_string(f) + " Hz carries less than 1 % of the pulse's strongest requested component: its ratios are noisy");
        const Complex r = component(reflected, out.dt, f) / incident[n];
        const Complex t = component(transmitted, out.dt, f) / component(incidentDown, out.dt, f);
        out.reflection.push_back(r);
        out.transmission.push_back(t);
        out.reflectedPower.push_back(std::norm(r));
        out.transmittedPower.push_back(std::norm(t));
        out.remainder.push_back(1.0 - std::norm(r) - std::norm(t));
    }
    if (audit && !a.energyBoxes.empty() && !b.energyBoxes.empty()) {
        const EnergyAudit& emptyDuct = a.energyBoxes[0].audit;
        const EnergyAudit& withStructure = b.energyBoxes[0].audit;
        PlaneWaveEnergy& e = out.energy;
        e.available = true;
        // What entered the empty duct's box through its front face is the incident energy.
        e.incident = -emptyDuct.outflow[XMin];
        e.emptyDuctLoss = e.incident - emptyDuct.outflow[XMax] - a.energyBoxes[0].finalStored;
        e.reflected = e.incident + withStructure.outflow[XMin];  // the front face's net outflow is reflected - incident
        e.transmitted = withStructure.outflow[XMax];
        e.sideWalls = withStructure.outflow[YMin] + withStructure.outflow[YMax];
        e.absorbed = withStructure.absorbed;
        e.intoResonators = withStructure.intoResonators;
        for (double v : b.resonatorEnergy)
            e.resonatorStored += v;
        for (double v : b.resonatorDissipated)
            e.resonatorDissipated += v;
        e.stored = b.energyBoxes[0].finalStored;
        e.residual = withStructure.residual(e.stored);
        e.largestResidual = b.energyBoxes[0].largestResidual;
        if (e.incident > 0.0 && std::abs(e.residual) > 1e-6 * e.incident)
            out.warnings.push_back("the energy audit leaves " + std::to_string(e.residual / e.incident) + " of the incident energy unexplained");
    }
    const double peakEnergy = b.energy.empty() ? 0.0 : *std::max_element(b.energy.begin(), b.energy.end());
    out.residualEnergyFraction = peakEnergy > 0.0 ? b.energy.back() / peakEnergy : 0.0;
    if (out.residualEnergyFraction > 1e-3)
        out.warnings.push_back(std::to_string(100.0 * out.residualEnergyFraction) + " % of the largest energy was still in the grid when the run "
                               "ended: narrow features of the spectra are smoothed; lengthen the run");
    out.warnings.insert(out.warnings.end(), out.grid.warnings.begin(), out.grid.warnings.end());
    if (fastest > 4.0 * slowest)
        out.warnings.push_back("the fastest material (" + std::to_string(fastest) + " m/s) sets the time step and the slowest (" +
                               std::to_string(slowest) + " m/s) the cell size: the run is long; a nearly rigid inclusion can be given the "
                               "treatment 'rigid' instead of a stiff material");
    out.assumptions = {"two-dimensional: nothing varies along the third direction",
                       out.mirrorWalls ? "rigid duct walls on mirror planes of the structure: equivalent to the structure repeated without end "
                                         "across the duct, at normal incidence"
                                       : "the structure in a duct with rigid walls at its edges (the walls are not mirror planes of it)",
                       "R and T are the power fractions in the plane-wave order; the remainder 1 - R - T holds absorption, energy still in the "
                       "structure at the end and, above " + std::to_string(out.crossModeCutoffHz) + " Hz, other orders",
                       "solids as fluids with their density and longitudinal speed: no shear waves"};
    out.snapshotTimes = b.snapshotTimes;
    out.snapshots = b.snapshots;
    if (options.snapshots > 0) {
        out.materialMap = loaded.cellMaterial;
        for (const CellMaterial& m : loaded.materials)
            out.materialNames.push_back(m.name);
    }
    return out;
}

}  // namespace resonant::fdtd
