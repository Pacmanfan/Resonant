#include "fdtd/FocusExperiment.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace resonant::fdtd {

Status FocusOptions::validate() const
{
    if (!(frequencyHz > 0.0))
        return Status::failure("the focusing experiment needs its operating frequency");
    if (!(pointsPerWavelength >= 8.0) || cellSize < 0.0)
        return Status::failure("at least 8 cells per wavelength; the cell size cannot be negative");
    if (!(regionMax.x() > regionMin.x()) || !(regionMax.y() > regionMin.y()))
        return Status::failure("the computed region needs a positive width and height");
    if (source != "plane" && source != "point")
        return Status::failure("the source is 'plane' (a line of sources) or 'point'");
    if (!(std::abs(incidenceAngle) < 80.0 * 3.14159265358979323846 / 180.0))
        return Status::failure("the incidence angle must lie within 80 degrees of the x axis");
    if (incidenceAngle != 0.0 && source != "plane")
        return Status::failure("an incidence angle needs the 'plane' source (a line of sources)");
    if (!(background.density > 0.0) || !(background.soundSpeed > 0.0))
        return Status::failure("the experiment needs the background fluid");
    if (Status s = target.validate(); !s.ok())
        return s;
    if (Status s = reference.validate(); !s.ok())
        return s;
    if (settleTime < 0.0 || !(analysisPeriods >= 1.0) || absorbingCells < 8 || snapshots < 0)
        return Status::failure("settle time cannot be negative; at least one analysis period and 8 absorbing cells");
    return Status::success();
}

nlohmann::json FocusResult::toJson(bool withFields) const
{
    nlohmann::json j{{"grid", {{"nx", nx}, {"ny", ny}, {"dx", dx}, {"dt", dt}, {"steps", steps}, {"origin", {origin.x(), origin.y(), origin.z()}}}},
                     {"frequencyHz", frequencyHz}, {"metrics", metrics.toJson()}, {"gain", gain}, {"peakGain", peakGain},
                     {"steadiness", steadiness}, {"structure", grid.toJson()}, {"resonators", resonators}, {"assumptions", assumptions},
                     {"warnings", warnings}, {"definitions", acoustics::focusMetricDefinitions()}};
    if (hasReference)
        j["referenceMetrics"] = referenceMetrics.toJson();
    if (withFields) {
        std::vector<double> magnitude, phase;
        for (const std::complex<double>& p : field) {
            magnitude.push_back(std::abs(p));
            phase.push_back(std::arg(p));
        }
        j["field"] = {{"magnitude", magnitude}, {"phase", phase}, {"energyDensity", energy.values}};
        if (hasReference)
            j["referenceField"] = {{"energyDensity", referenceEnergy.values}};
    }
    return j;
}

Result<FocusResult> focusingResponse(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials,
                                     const FocusOptions& options, JobContext* context)
{
    using R = Result<FocusResult>;
    using namespace metastructure;
    if (Status s = options.validate(); !s.ok())
        return R::failure(s.message());
    if (structure.cell.lattice.dimensions > 2)
        return R::failure("the focusing experiment is two-dimensional");
    auto resolved = structure.resolve();
    if (!resolved)
        return R::failure(resolved.message());
    FocusResult out;
    out.frequencyHz = options.frequencyHz;
    double slowest = options.background.soundSpeed, fastest = options.background.soundSpeed;
    for (const std::string& id : resolved.value().materialIds()) {
        const acoustics::StructureMaterial* m = materials.find(id);
        if (!m)
            return R::failure("the material '" + id + "' of the structure was not resolved");
        slowest = std::min(slowest, m->soundSpeed);
        fastest = std::max(fastest, m->soundSpeed);
    }
    const double wavelength = slowest / options.frequencyHz;
    out.dx = options.cellSize > 0.0 ? options.cellSize : wavelength / options.pointsPerWavelength;
    if (wavelength / out.dx < options.pointsPerWavelength * (1.0 - 1e-9))
        return R::failure("the cell size " + std::to_string(out.dx) + " m gives fewer than the " + std::to_string(options.pointsPerWavelength) +
                          " cells per wavelength asked for");
    out.origin = Vec3(options.regionMin.x(), options.regionMin.y(), 0.0);
    out.nx = std::max(2, static_cast<int>(std::lround((options.regionMax.x() - options.regionMin.x()) / out.dx)));
    out.ny = std::max(2, static_cast<int>(std::lround((options.regionMax.y() - options.regionMin.y()) / out.dx)));
    const size_t cells = static_cast<size_t>(out.nx) * static_cast<size_t>(out.ny);
    if (cells > 40000000)
        return R::failure("the region needs " + std::to_string(cells) + " cells: too many; shrink it or lower the frequency");

    GridSpec empty;
    empty.nx = out.nx;
    empty.ny = out.ny;
    empty.nz = 1;
    empty.dx = out.dx;
    empty.materials = {CellMaterial{options.background.name.empty() ? "background" : options.background.name, options.background.density,
                                    options.background.soundSpeed, options.background.attenuation, false, false}};
    empty.boundary.fill(BoundaryKind::Absorbing);
    empty.pmlCells = options.absorbingCells;
    empty.compute = options.compute;
    empty.dt = 0.9 * stabilityLimit(out.dx, fastest, 2);
    out.dt = empty.dt;
    GridSpec loaded = empty;
    auto report = rasterizeStructure(resolved.value(), materials, out.origin, loaded);
    if (!report)
        return R::failure(report.message());
    out.grid = report.value();
    out.warnings = out.grid.warnings;

    Problem base;
    Waveform tone;
    tone.kind = WaveformKind::Continuous;
    tone.frequencyHz = options.frequencyHz;
    const int si = static_cast<int>(std::floor((options.sourcePosition.x() - out.origin.x()) / out.dx));
    if (si < 0 || si >= out.nx)
        return R::failure("the source lies outside the computed region");
    if (options.source == "plane") {
        // Delays (y - y0) sin(angle) / c, counted from the end that fires first, so that none is negative.
        const double slope = std::sin(options.incidenceAngle) / options.background.soundSpeed;
        for (int j = 0; j < out.ny; ++j) {
            const double rows = slope >= 0.0 ? static_cast<double>(j) : static_cast<double>(j - (out.ny - 1));
            base.sources.push_back({si, j, 0, 1.0, rows * out.dx * slope, tone});
        }
    } else {
        const int sj = static_cast<int>(std::floor((options.sourcePosition.y() - out.origin.y()) / out.dx));
        if (sj < 0 || sj >= out.ny)
            return R::failure("the source lies outside the computed region");
        base.sources.push_back({si, sj, 0, 1.0, 0.0, tone});
    }
    const double diagonal = std::hypot(out.nx * out.dx, out.ny * out.dx);
    const double settle = options.settleTime > 0.0 ? options.settleTime : 3.0 * diagonal / slowest;
    base.steps = std::max<long>(1, std::lround((settle + options.analysisPeriods / options.frequencyHz) / empty.dt));
    out.steps = base.steps;
    if (static_cast<double>(base.steps) * static_cast<double>(cells) > 2e11)
        return R::failure("the experiment needs " + std::to_string(base.steps) + " steps on " + std::to_string(cells) + " cells: too much work");
    base.recording.harmonicFrequencyHz = options.frequencyHz;
    base.recording.harmonicPeriods = options.analysisPeriods;

    const auto fluidsOf = [&](const GridSpec& g) {
        acoustics::CellFluids f;
        f.density.resize(cells);
        f.bulkModulus.resize(cells);
        for (size_t c = 0; c < cells; ++c) {
            const CellMaterial& m = g.materials[g.cellMaterial.empty() ? 0 : g.cellMaterial[c]];
            f.density[c] = m.isFluid() ? m.density : 0.0;
            f.bulkModulus[c] = m.isFluid() ? m.bulkModulus() : 0.0;
        }
        return f;
    };
    const auto measure = [&](const std::vector<std::complex<double>>& field, const acoustics::CellFluids& fluids, acoustics::ScalarMap& energy,
                             acoustics::FocusMetrics& metrics) -> Status {
        auto map = acoustics::energyDensityMap(out.nx, out.ny, out.dx, out.origin, field, fluids, options.frequencyHz);
        if (!map)
            return Status::failure(map.message());
        energy = std::move(map.value());
        // The peak is the focus the target looks for: it is searched inside the target region.
        auto m = acoustics::focusMetrics(energy, options.target, options.reference, &options.target);
        if (!m)
            return Status::failure(m.message());
        metrics = m.value();
        return Status::success();
    };

    Problem with = base;
    with.grid = loaded;
    with.recording.snapshotCount = options.snapshots;
    if (options.coupleResonators) {
        auto resonators = structureResonators(resolved.value(), materials, out.origin, loaded);
        if (!resonators)
            return R::failure(resonators.message());
        with.resonators = resonators.value();
        out.resonators = with.resonators.size();
    }
    RunOutput b;
    if (RunEnd end = run(with, b, context); end.kind != RunEnd::Kind::Completed)
        return R::failure("the run with the structure did not complete: " + end.message);
    out.field = b.harmonic;
    out.fluids = fluidsOf(loaded);
    if (Status s = measure(out.field, out.fluids, out.energy, out.metrics); !s.ok())
        return R::failure(s.message());
    // Steadiness: the drift of the grid's energy between the last two tenths of the run. Each tenth is a
    // mean over many samples, so the ripple of a standing wave's energy within a period does not count.
    if (b.energy.size() >= 40) {
        const size_t tenth = b.energy.size() / 10;
        double last = 0.0, previous = 0.0;
        for (size_t n = 0; n < tenth; ++n) {
            last += b.energy[b.energy.size() - 1 - n];
            previous += b.energy[b.energy.size() - 1 - tenth - n];
        }
        out.steadiness = last > 0.0 ? std::abs(last - previous) / last : 0.0;
        if (out.steadiness > 0.05)
            out.warnings.push_back("the grid's energy still drifted by " + std::to_string(100.0 * out.steadiness) +
                                   " % between the last two tenths of the run: the field is not steady; lengthen the settle time");
    }
    out.snapshotTimes = b.snapshotTimes;
    out.snapshots = b.snapshots;
    out.materialMap = loaded.cellMaterial;
    for (const CellMaterial& m : loaded.materials)
        out.materialNames.push_back(m.name);

    if (options.referenceRun) {
        Problem reference = base;
        reference.grid = empty;
        RunOutput a;
        if (RunEnd end = run(reference, a, context); end.kind != RunEnd::Kind::Completed)
            return R::failure("the reference run did not complete: " + end.message);
        out.referenceField = a.harmonic;
        out.referenceFluids = fluidsOf(empty);
        if (Status s = measure(out.referenceField, out.referenceFluids, out.referenceEnergy, out.referenceMetrics); !s.ok())
            return R::failure("reference run: " + s.message());
        out.hasReference = true;
        out.gain = out.referenceMetrics.targetMean > 0.0 ? out.metrics.targetMean / out.referenceMetrics.targetMean : 0.0;
        out.peakGain = out.referenceMetrics.peak > 0.0 ? out.metrics.peak / out.referenceMetrics.peak : 0.0;
    }
    out.assumptions = {"two-dimensional: nothing varies along the third direction", "open on all sides (absorbing layers)",
                       options.source == "plane" ? "the source is a line of equal sources across the region: plane near its middle only; the "
                                                   "reference run shows its field"
                                                 : "the source is a line source along the invariant direction (a point in the plane)",
                       "the steady field is the complex amplitude at the operating frequency over the last " +
                           std::to_string(options.analysisPeriods) + " periods",
                       "solids as fluids with their density and longitudinal speed, or rigid where treated so: no shear waves"};
    if (options.incidenceAngle != 0.0)
        out.assumptions.push_back("oblique incidence at " + std::to_string(options.incidenceAngle * 180.0 / 3.14159265358979323846) +
                                  " degrees: the line's sources are delayed by (y - y0) sin(angle) / c; the line also sends the mirror wave "
                                  "away from the structure, into the absorbing layer behind it");
    return out;
}

nlohmann::json Redirection::toJson(bool withSpectra) const
{
    constexpr double deg = 180.0 / 3.14159265358979323846;
    nlohmann::json j{{"incident", incident.toJson(withSpectra)},
                     {"incidentDirectionDeg", incidentDirection * deg},
                     {"lines", {{"upstreamX", upstreamX}, {"downstreamX", downstreamX}, {"yMin", yMin}, {"yMax", yMax}}},
                     {"notes", notes},
                     {"definition", "directions in degrees from +x; shares are powers through the lines' spans over the incident power "
                                    "through the upstream span (a beam leaving a span is not counted)"}};
    if (hasReflected) {
        j["reflected"] = reflected.toJson(withSpectra);
        j["reflectedDirectionDeg"] = reflectedDirection * deg;
        j["reflectedShare"] = reflectedShare;
    }
    if (hasTransmitted) {
        j["transmitted"] = transmitted.toJson(withSpectra);
        j["transmittedDirectionDeg"] = transmittedDirection * deg;
        j["transmittedShare"] = transmittedShare;
    }
    return j;
}

Result<Redirection> redirection(const FocusResult& result, double upstreamX, double downstreamX, double yMin, double yMax)
{
    using R = Result<Redirection>;
    if (!result.hasReference)
        return R::failure("the directions of the reflected and transmitted waves need the experiment's reference run");
    if (!(yMax > yMin) || !(downstreamX > upstreamX))
        return R::failure("the lines need yMax > yMin and the downstream line behind the upstream one");
    const auto column = [&](double x) { return static_cast<int>(std::floor((x - result.origin.x()) / result.dx)); };
    const int iu = column(upstreamX), id = column(downstreamX);
    const int j0 = static_cast<int>(std::ceil((yMin - result.origin.y()) / result.dx - 0.5));
    const int j1 = static_cast<int>(std::floor((yMax - result.origin.y()) / result.dx - 0.5));
    if (iu < 0 || id >= result.nx || j0 < 0 || j1 >= result.ny || j1 - j0 < 7)
        return R::failure("the lines must lie inside the computed region and span at least 8 cells");
    // Both lines in one fluid: the spectra need its wavenumber.
    const auto cellOf = [&](int i, int j) { return static_cast<size_t>(i) + static_cast<size_t>(result.nx) * static_cast<size_t>(j); };
    const double rho = result.fluids.density[cellOf(iu, j0)], bulk = result.fluids.bulkModulus[cellOf(iu, j0)];
    for (int i : {iu, id})
        for (int j = j0; j <= j1; ++j) {
            const size_t c = cellOf(i, j);
            if (std::abs(result.fluids.density[c] - rho) > 1e-12 * rho || std::abs(result.fluids.bulkModulus[c] - bulk) > 1e-12 * bulk)
                return R::failure("the lines must lie in one fluid, outside the structure: the cell at x = " +
                                  std::to_string(result.origin.x() + (i + 0.5) * result.dx) + " m, y = " +
                                  std::to_string(result.origin.y() + (j + 0.5) * result.dx) + " m is not the background");
        }
    if (!(rho > 0.0) || !(bulk > 0.0))
        return R::failure("the lines must lie in a fluid");
    const double speed = std::sqrt(bulk / rho);
    std::vector<Complex> incident, reflected, transmitted;
    for (int j = j0; j <= j1; ++j) {
        incident.push_back(result.referenceField[cellOf(iu, j)]);
        reflected.push_back(result.field[cellOf(iu, j)] - result.referenceField[cellOf(iu, j)]);
        transmitted.push_back(result.field[cellOf(id, j)]);
    }
    Redirection out;
    out.upstreamX = result.origin.x() + (iu + 0.5) * result.dx;
    out.downstreamX = result.origin.x() + (id + 0.5) * result.dx;
    out.yMin = result.origin.y() + (j0 + 0.5) * result.dx;
    out.yMax = result.origin.y() + (j1 + 0.5) * result.dx;
    auto in = acoustics::angularSpectrum(incident, result.dx, result.frequencyHz, rho, speed, Vec3::UnitX(), Vec3::UnitY());
    if (!in)
        return R::failure("the incident wave on the upstream line: " + in.message());
    out.incident = in.value();
    out.incidentDirection = out.incident.worldAngle(out.incident.dominantAngle);
    // The reflected wave travels back: the line's normal for it is -x (angles from -x toward +y).
    if (auto back = acoustics::angularSpectrum(reflected, result.dx, result.frequencyHz, rho, speed, -Vec3::UnitX(), Vec3::UnitY())) {
        out.reflected = back.value();
        out.hasReflected = true;
        out.reflectedDirection = out.reflected.worldAngle(out.reflected.dominantAngle);
        out.reflectedShare = out.reflected.power / out.incident.power;
    } else {
        out.notes.push_back("no reflected wave on the upstream line: " + back.message());
    }
    if (auto through = acoustics::angularSpectrum(transmitted, result.dx, result.frequencyHz, rho, speed, Vec3::UnitX(), Vec3::UnitY())) {
        out.transmitted = through.value();
        out.hasTransmitted = true;
        out.transmittedDirection = out.transmitted.worldAngle(out.transmitted.dominantAngle);
        out.transmittedShare = out.transmitted.power / out.incident.power;
    } else {
        out.notes.push_back("no transmitted wave on the downstream line: " + through.message());
    }
    out.notes.push_back("the spectra assume that each line's waves cross it one way: the incident and transmitted waves toward +x, "
                        "the reflected wave toward -x");
    return out;
}

nlohmann::json FocusSweep::toJson() const
{
    nlohmann::json j{{"frequenciesHz", frequenciesHz}, {"gain", gain}, {"concentrationRatio", concentrationRatio}, {"targetMean", targetMean}};
    if (rangeAvailable)
        j["operatingRange"] = {{"bestFrequencyHz", range.bestFrequencyHz}, {"bestGain", range.bestValue}, {"lowHz", range.lowHz},
                               {"highHz", range.highHz}, {"boundedLow", range.boundedLow}, {"boundedHigh", range.boundedHigh},
                               {"relativeBandwidth", range.relativeBandwidth()}};
    return j;
}

Result<FocusSweep> focusingSweep(const metastructure::Assembly& structure, const acoustics::StructureMaterials& materials, FocusOptions options,
                                 const std::vector<double>& frequenciesHz, JobContext* context)
{
    using R = Result<FocusSweep>;
    if (frequenciesHz.size() < 2)
        return R::failure("a sweep needs at least two frequencies");
    for (size_t n = 1; n < frequenciesHz.size(); ++n)
        if (!(frequenciesHz[n] > frequenciesHz[n - 1]))
            return R::failure("the sweep's frequencies must ascend");
    // One grid for the whole sweep, fine enough for the highest frequency, so that the points are comparable.
    if (options.cellSize == 0.0) {
        double slowest = options.background.soundSpeed;
        for (const auto& [id, m] : materials.byId)
            slowest = std::min(slowest, m.soundSpeed);
        options.cellSize = slowest / (frequenciesHz.back() * options.pointsPerWavelength);
    }
    options.referenceRun = true;
    FocusSweep sweep;
    for (double f : frequenciesHz) {
        options.frequencyHz = f;
        auto point = focusingResponse(structure, materials, options, context);
        if (!point)
            return R::failure("at " + std::to_string(f) + " Hz: " + point.message());
        sweep.frequenciesHz.push_back(f);
        sweep.gain.push_back(point.value().gain);
        sweep.concentrationRatio.push_back(point.value().metrics.concentrationRatio);
        sweep.targetMean.push_back(point.value().metrics.targetMean);
        sweep.peakPosition.push_back(point.value().metrics.peakPosition);
    }
    auto range = acoustics::operatingRange(sweep.frequenciesHz, sweep.gain, 0.5);
    if (range) {
        sweep.range = range.value();
        sweep.rangeAvailable = true;
    }
    return sweep;
}

nlohmann::json PowerBox::Flow::toJson() const
{
    return {{"frontInW", front},   {"rearOutW", rear},         {"lowerSideOutW", lowerSide}, {"upperSideOutW", upperSide},
            {"outW", out()},       {"residualW", residual()}, {"relativeResidual", relativeResidual()}};
}

nlohmann::json PowerBox::toJson() const
{
    nlohmann::json j = {{"lowerM", {lower.x(), lower.y()}}, {"upperM", {upper.x(), upper.y()}}, {"frequencyHz", frequencyHz},
                        {"unit", "W per metre of depth (time-averaged)"},
                        {"intensity", "Im(p_a conj(p_b)) / (2 omega rho dx) across cell faces, conserved by the steady discrete field"},
                        {"withStructure", with.toJson()}};
    if (hasWithout)
        j["withoutStructure"] = without.toJson();
    return j;
}

Result<PowerBox> powerBox(const FocusResult& r, const Vec3& lower, const Vec3& upper)
{
    using R = Result<PowerBox>;
    const size_t cells = static_cast<size_t>(r.nx) * static_cast<size_t>(r.ny);
    if (r.nx < 3 || r.ny < 3 || !(r.dx > 0.0) || !(r.frequencyHz > 0.0) || r.field.size() != cells || r.fluids.density.size() != cells)
        return R::failure("the focusing experiment holds no steady field on its grid");
    // Snap the sides to cell faces: face index f lies at origin + f dx, between cells f - 1 and f.
    const auto face = [&](double at, double origin) { return static_cast<int>(std::lround((at - origin) / r.dx)); };
    const int i0 = face(lower.x(), r.origin.x()), i1 = face(upper.x(), r.origin.x());
    const int j0 = face(lower.y(), r.origin.y()), j1 = face(upper.y(), r.origin.y());
    if (!(i0 >= 1 && i1 <= r.nx - 1 && j0 >= 1 && j1 <= r.ny - 1 && i1 - i0 >= 2 && j1 - j0 >= 2))
        return R::failure("the rectangle must lie inside the computed region, at least two cells from its edges, and span two cells or more");
    const double omega = 2.0 * std::acos(-1.0) * r.frequencyHz;
    const auto at = [&](int i, int j) { return static_cast<size_t>(i) + static_cast<size_t>(r.nx) * static_cast<size_t>(j); };
    const auto evaluate = [&](const std::vector<std::complex<double>>& p, const acoustics::CellFluids& fluids, PowerBox::Flow& flow) -> Status {
        // Power across the face between cells a and b, from a to b, per metre of depth (the face is dx long).
        const auto across = [&](size_t a, size_t b, double& sum) -> bool {
            const double ra = fluids.density[a], rb = fluids.density[b];
            if (!(ra > 0.0 && rb > 0.0))
                return false;
            sum += std::imag(p[a] * std::conj(p[b])) / (2.0 * omega * 0.5 * (ra + rb));
            return true;
        };
        for (int j = j0; j < j1; ++j)
            if (!across(at(i0 - 1, j), at(i0, j), flow.front) || !across(at(i1 - 1, j), at(i1, j), flow.rear))
                return Status::failure("a side of the rectangle crosses a cell that is not fluid");
        for (int i = i0; i < i1; ++i) {
            double down = 0.0;
            if (!across(at(i, j0 - 1), at(i, j0), down) || !across(at(i, j1 - 1), at(i, j1), flow.upperSide))
                return Status::failure("a side of the rectangle crosses a cell that is not fluid");
            flow.lowerSide -= down;  // out through the lower side is flow along -y
        }
        return Status::success();
    };
    PowerBox box;
    box.lower = Vec3(r.origin.x() + i0 * r.dx, r.origin.y() + j0 * r.dx, 0.0);
    box.upper = Vec3(r.origin.x() + i1 * r.dx, r.origin.y() + j1 * r.dx, 0.0);
    box.frequencyHz = r.frequencyHz;
    if (Status s = evaluate(r.field, r.fluids, box.with); !s)
        return R::failure(s.message());
    if (r.hasReference && r.referenceField.size() == cells && r.referenceFluids.density.size() == cells) {
        if (Status s = evaluate(r.referenceField, r.referenceFluids, box.without); !s)
            return R::failure("the run without the structure: " + s.message());
        box.hasWithout = true;
    }
    return box;
}

}  // namespace resonant::fdtd
