#include "fdtd/CavityExperiment.h"

#include <algorithm>
#include <cmath>

namespace resonant::fdtd {

Status RingdownOptions::validate() const
{
    if (!(minHz > 0.0) || !(maxHz > minHz))
        return Status::failure("the ring-down needs a band of interest 0 < minHz < maxHz");
    if (!(pointsPerWavelength >= 8.0) || cellSize < 0.0 || duration < 0.0)
        return Status::failure("at least 8 cells per wavelength; the cell size and the duration cannot be negative");
    if (!(regionMax.x() > regionMin.x()) || !(regionMax.y() > regionMin.y()))
        return Status::failure("the computed region needs a positive width and height");
    if (!(background.density > 0.0) || !(background.soundSpeed > 0.0))
        return Status::failure("the experiment needs the background fluid");
    if (absorbingCells < 8)
        return Status::failure("at least 8 absorbing cells");
    return Status::success();
}

nlohmann::json RingdownResult::toJson(bool withRecord) const
{
    nlohmann::json r = nlohmann::json::array();
    for (const dsp::IdentifiedResonance& m : resonances)
        r.push_back({{"frequencyHz", m.frequencyHz},
                     {"decayRate", m.decayRate},
                     {"quality", std::isfinite(m.quality) ? nlohmann::json(m.quality) : nlohmann::json("infinite")},
                     {"bandwidthHz", m.bandwidthHz},
                     {"frequencyUncertainty", m.frequencyUncertainty},
                     {"qualityUncertainty", m.qualityUncertainty},
                     {"overlapping", m.overlapping}});
    nlohmann::json j{{"resonances", r},
                     {"relativeResidual", relativeResidual},
                     {"grid", {{"nx", nx}, {"ny", ny}, {"dx", dx}, {"dt", dt}, {"steps", steps}}},
                     {"pulseLength", pulseLength},
                     {"structure", grid.toJson()},
                     {"resonators", resonators},
                     {"assumptions", assumptions},
                     {"warnings", warnings}};
    if (withRecord)
        j["probe"] = probe;
    return j;
}

Result<RingdownResult> cavityRingdown(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials,
                                      const RingdownOptions& options, JobContext* context)
{
    using R = Result<RingdownResult>;
    if (Status s = options.validate(); !s.ok())
        return R::failure(s.message());
    if (structure.cell.lattice.dimensions > 2)
        return R::failure("the ring-down experiment is two-dimensional");
    auto resolved = structure.resolve();
    if (!resolved)
        return R::failure(resolved.message());
    RingdownResult out;
    double slowest = options.background.soundSpeed, fastest = options.background.soundSpeed;
    for (const std::string& id : resolved.value().materialIds()) {
        const acoustics::StructureMaterial* m = materials.find(id);
        if (!m)
            return R::failure("the material '" + id + "' of the structure was not resolved");
        slowest = std::min(slowest, m->soundSpeed);
        fastest = std::max(fastest, m->soundSpeed);
    }
    const double wavelength = slowest / options.maxHz;
    out.dx = options.cellSize > 0.0 ? options.cellSize : wavelength / options.pointsPerWavelength;
    if (wavelength / out.dx < options.pointsPerWavelength * (1.0 - 1e-9))
        return R::failure("the cell size " + std::to_string(out.dx) + " m gives fewer than the " + std::to_string(options.pointsPerWavelength) +
                          " cells per wavelength asked for");
    const Vec3 origin(options.regionMin.x(), options.regionMin.y(), 0.0);
    out.nx = std::max(2, static_cast<int>(std::lround((options.regionMax.x() - options.regionMin.x()) / out.dx)));
    out.ny = std::max(2, static_cast<int>(std::lround((options.regionMax.y() - options.regionMin.y()) / out.dx)));
    const size_t cells = static_cast<size_t>(out.nx) * static_cast<size_t>(out.ny);
    if (cells > 20000000)
        return R::failure("the region needs " + std::to_string(cells) + " cells: too many; shrink it or lower the frequency");
    GridSpec grid;
    grid.nx = out.nx;
    grid.ny = out.ny;
    grid.nz = 1;
    grid.dx = out.dx;
    grid.materials = {CellMaterial{options.background.name.empty() ? "background" : options.background.name, options.background.density,
                                   options.background.soundSpeed, options.background.attenuation, false, false}};
    grid.boundary.fill(BoundaryKind::Absorbing);
    grid.pmlCells = options.absorbingCells;
    grid.compute = options.compute;
    grid.dt = 0.9 * stabilityLimit(out.dx, fastest, 2);
    out.dt = grid.dt;
    auto report = rasterizeStructure(resolved.value(), materials, origin, grid);
    if (!report)
        return R::failure(report.message());
    out.grid = report.value();
    out.warnings = out.grid.warnings;
    const auto cellOf = [&](const Vec3& p, int& i, int& j) {
        i = static_cast<int>(std::floor((p.x() - origin.x()) / out.dx));
        j = static_cast<int>(std::floor((p.y() - origin.y()) / out.dx));
        return i >= 0 && j >= 0 && i < out.nx && j < out.ny;
    };
    int si = 0, sj = 0, pi = 0, pj = 0;
    if (!cellOf(options.sourcePosition, si, sj) || !cellOf(options.probePosition, pi, pj))
        return R::failure("the source and the probe must lie inside the computed region");
    const auto isFluid = [&](int i, int j) {
        const size_t c = static_cast<size_t>(i) + static_cast<size_t>(out.nx) * static_cast<size_t>(j);
        return grid.materials[grid.cellMaterial.empty() ? 0 : grid.cellMaterial[c]].isFluid();
    };
    if (!isFluid(si, sj) || !isFluid(pi, pj))
        return R::failure("the source and the probe must lie in a fluid cell, not inside a rigid or pressure-release region");

    Problem problem;
    problem.grid = grid;
    Waveform pulse;
    pulse.kind = WaveformKind::GaussianPulse;
    pulse.frequencyHz = 0.5 * (options.minHz + options.maxHz);
    pulse.fractionalBandwidth = std::clamp((options.maxHz - options.minHz) / pulse.frequencyHz, 0.05, 2.0);
    if (Status s = pulse.validate(); !s.ok())
        return R::failure("the pulse: " + s.message());
    out.pulseLength = pulse.length();
    problem.sources.push_back({si, sj, 0, 1.0, 0.0, pulse});
    ProbeSpec probe;
    probe.label = "probe";
    probe.position = origin + Vec3((pi + 0.5) * out.dx, (pj + 0.5) * out.dx, 0.0);
    probe.i = pi;
    probe.j = pj;
    problem.probes.push_back(probe);
    if (options.coupleResonators) {
        auto resonators = structureResonators(resolved.value(), materials, origin, problem.grid);
        if (!resonators)
            return R::failure(resonators.message());
        problem.resonators = resonators.value();
        out.resonators = problem.resonators.size();
    }
    // After the pulse: long enough for the identification to resolve the band's lowest frequency many times
    // over, and for the field the pulse left in the open region to leave it (a few crossings).
    const double crossing = std::hypot(out.nx * out.dx, out.ny * out.dx) / slowest;
    const double record = options.duration > 0.0 ? options.duration : 300.0 / options.minHz;
    problem.steps = std::max<long>(1, std::lround((out.pulseLength + crossing + record) / grid.dt));
    out.steps = problem.steps;
    if (static_cast<double>(problem.steps) * static_cast<double>(cells) > 2e11)
        return R::failure("the ring-down needs " + std::to_string(problem.steps) + " steps on " + std::to_string(cells) + " cells: too much work");
    RunOutput run;
    if (RunEnd end = fdtd::run(problem, run, context); end.kind != RunEnd::Kind::Completed)
        return R::failure("the run did not complete: " + end.message);
    if (run.probes.empty())
        return R::failure("the run returned no probe record");
    out.probe = run.probes.front().pressure;
    dsp::PencilOptions pencil;
    pencil.minHz = options.minHz;
    pencil.maxHz = options.maxHz;
    pencil.skipSamples = static_cast<size_t>(std::lround((out.pulseLength + crossing) / grid.dt));
    pencil.maxSamples = 1200;
    auto found = dsp::identifyByMatrixPencil(out.probe, grid.dt, pencil);
    if (!found)
        return R::failure("no resonance could be identified from the probe's record: " + found.message());
    out.resonances = found.value().resonances;
    out.relativeResidual = found.value().relativeResidual;
    for (const std::string& w : found.value().warnings)
        out.warnings.push_back(w);
    out.assumptions = {"two-dimensional: nothing varies along the third direction", "open on all sides (absorbing layers)",
                       "a Gaussian pulse centred at " + std::to_string(pulse.frequencyHz) + " Hz excites the band; the record starts once it "
                       "and its direct field have passed (" + std::to_string(out.pulseLength + crossing) + " s)",
                       "the decay is everything that leaves the structure or is absorbed in it: leakage through its outer cells and "
                       "material loss together",
                       "resonances by the matrix pencil, with their spread over sub-windows as the uncertainty"};
    if (out.resonances.empty())
        out.warnings.push_back("nothing rings inside [" + std::to_string(options.minHz) + ", " + std::to_string(options.maxHz) +
                               "] Hz at the probe: the structure holds no resonance there that the probe sees");
    return out;
}

}  // namespace resonant::fdtd
