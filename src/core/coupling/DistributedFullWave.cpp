#include "coupling/DistributedFullWave.h"

#include "fdtd/FdtdGrid.h"
#include "fdtd/FdtdRun.h"
#include "manipulators/Helmholtz.h"

#include <algorithm>
#include <cmath>

namespace resonant::coupling {

using distributed::Domain;
using nlohmann::json;

namespace {

constexpr double kPi = 3.14159265358979323846;

double siOf(const distributed::Quantity& q)
{
    auto v = q.si();
    return v ? v.value() : q.value;
}

json complexJson(Complex c) { return json::array({c.real(), c.imag()}); }
json vecJson(const Vec3& v) { return json::array({v.x(), v.y(), v.z()}); }

double wrap(double a)
{
    while (a > kPi)
        a -= 2.0 * kPi;
    while (a < -kPi)
        a += 2.0 * kPi;
    return a;
}

}  // namespace

Result<FullWaveCheck> fullWaveCheck(const distributed::System& system, double frequencyHz, const std::map<std::string, Complex>& drive,
                                    const FullWaveOptions& options, JobContext* context)
{
    using R = Result<FullWaveCheck>;
    // The operator first: it validates the system and says which apertures exist.
    auto first = solveNetwork(system, frequencyHz, drive, {});
    if (!first)
        return R::failure(first.message());
    for (const auto& c : first.value().couplings)
        if (c.model == "acoustic.duct.plane-wave")
            return R::failure("the full-wave check does not represent ducts (coupling " + c.id + ")");
    std::vector<const PortState*> apertures;
    for (const auto& p : first.value().ports) {
        if (p.domain != Domain::Acoustic)
            continue;
        if (p.model == "acoustic.impedance")
            return R::failure("the full-wave check does not represent lumped-impedance ports (" + p.id + ")");
        apertures.push_back(&p);
    }
    if (apertures.empty())
        return R::failure("the system has no acoustic apertures to simulate");
    const acoustics::Medium medium = first.value().medium;
    const double lambda = medium.wavelength(frequencyHz);
    const double dx = lambda / std::max(options.cellsPerWavelength, 6.0);
    const double margin = options.margin > 0.0 ? options.margin : 0.5 * lambda;

    // The region: every aperture and field point, plus the margin.
    std::array<double, 3> lo{}, hi{};
    for (int d = 0; d < 3; ++d) {
        double a = apertures.front()->position(d), b = a;
        for (const auto* p : apertures) {
            a = std::min(a, p->position(d));
            b = std::max(b, p->position(d));
        }
        for (const auto& q : options.fieldPoints) {
            a = std::min(a, q(d));
            b = std::max(b, q(d));
        }
        lo[static_cast<size_t>(d)] = a - margin;
        hi[static_cast<size_t>(d)] = b + margin;
    }
    fdtd::GridSpec grid;
    grid.nx = std::max(3, static_cast<int>(std::ceil((hi[0] - lo[0]) / dx)));
    grid.ny = std::max(3, static_cast<int>(std::ceil((hi[1] - lo[1]) / dx)));
    grid.nz = std::max(3, static_cast<int>(std::ceil((hi[2] - lo[2]) / dx)));
    grid.dx = dx;
    grid.pmlCells = options.pmlCells;
    grid.materials = {fdtd::CellMaterial{"medium", medium.density, medium.soundSpeed, medium.attenuation, false, false}};
    grid.compute.threads = options.threads;
    const auto total = grid.totalCells();
    const long cells = static_cast<long>(total[0]) * total[1] * total[2];
    if (cells > options.cellLimit)
        return R::failure("the full-wave check would need " + std::to_string(cells) + " cells (limit " + std::to_string(options.cellLimit)
                          + "): fewer cells per wavelength or a smaller extent");
    grid.dt = 0.95 * fdtd::stabilityLimit(dx, medium.soundSpeed, 3);

    const auto cellOf = [&](const Vec3& x) {
        std::array<int, 3> c{};
        for (int d = 0; d < 3; ++d) {
            const int n = d == 0 ? grid.nx : d == 1 ? grid.ny : grid.nz;
            c[static_cast<size_t>(d)] = std::clamp(static_cast<int>(std::floor((x(d) - lo[static_cast<size_t>(d)]) / dx)), 0, n - 1);
        }
        return c;
    };
    const auto centreOf = [&](const std::array<int, 3>& c) {
        return Vec3(lo[0] + dx * (c[0] + 0.5), lo[1] + dx * (c[1] + 0.5), lo[2] + dx * (c[2] + 0.5));
    };

    FullWaveCheck check;
    check.frequency = frequencyHz;
    check.dx = dx;
    check.dt = grid.dt;
    check.cells = {grid.nx, grid.ny, grid.nz};

    // The same system with every aperture at its cell centre.
    distributed::System snapped = system;
    std::map<std::string, std::array<int, 3>> apertureCell;
    for (auto& node : snapped.nodes)
        for (auto& i : node.interfaces) {
            if (i.domain != Domain::Acoustic)
                continue;
            const Vec3 x = node.interfacePosition(i);
            const auto c = cellOf(x);
            const Vec3 centre = centreOf(c);
            check.largestSnap = std::max(check.largestSnap, (centre - x).norm());
            i.position = centre - node.position;
            apertureCell[node.identity.id + "." + i.id] = c;
        }
    std::vector<Vec3> points;
    std::vector<std::array<int, 3>> pointCells;
    for (const auto& q : options.fieldPoints) {
        const auto c = cellOf(q);
        pointCells.push_back(c);
        points.push_back(centreOf(c));
        check.largestSnap = std::max(check.largestSnap, (centreOf(c) - q).norm());
    }
    NetworkOptions no;
    no.fieldPoints = points;
    auto network = solveNetwork(snapped, frequencyHz, drive, no);
    if (!network)
        return R::failure(network.message());
    check.network = network.value();
    const NetworkSolution& net = check.network;

    // Sources and resonators.
    fdtd::Problem problem;
    const double w = 2.0 * kPi * frequencyHz;
    double slowestDecay = 0.0;  // s, the longest amplitude decay time of a resonator
    std::vector<std::string> resonatorPorts;
    for (const auto& p : net.ports) {
        if (p.domain != Domain::Acoustic)
            continue;
        const auto c = apertureCell.at(p.id);
        if (std::abs(p.inputFlow) > 0.0) {
            fdtd::GridSource src;
            src.i = c[0];
            src.j = c[1];
            src.k = c[2];
            // dQ/dt = Re{j w Q e^{jwt}} = w |Q| cos(wt + arg Q + pi/2).
            src.strength = w * std::abs(p.inputFlow);
            src.waveform.kind = fdtd::WaveformKind::Continuous;
            src.waveform.frequencyHz = frequencyHz;
            src.waveform.phase = std::arg(p.inputFlow) + 0.5 * kPi;
            src.waveform.rampCycles = 4.0;
            problem.sources.push_back(src);
        }
        if (p.model == "acoustic.helmholtz") {
            const distributed::Node* node = system.node(p.node);
            const distributed::Interface* iface = node->interface(p.interface);
            manipulators::HelmholtzSpec spec;
            const auto param = [&](const char* name) { return siOf(iface->port->parameters.at(name)); };
            spec.cavityRadius = param("cavity-radius");
            spec.cavityLength = param("cavity-length");
            spec.neckRadius = param("neck-radius");
            spec.neckLength = param("neck-length");
            spec.flanged = false;
            spec.radiationLoss = false;
            spec.density = medium.density;
            spec.soundSpeed = medium.soundSpeed;
            const auto viscosity = system.environment.properties.find("viscosity");
            if (viscosity != system.environment.properties.end())
                spec.viscosity = siOf(viscosity->second);
            const double area = spec.neckArea();
            fdtd::GridResonator res;
            res.i = c[0];
            res.j = c[1];
            res.k = c[2];
            // The neck's whole inertance, outer end correction included; the grid adds its own cell reactance.
            res.acousticMass = spec.density * manipulators::helmholtzEffectiveLength(spec) / area;
            res.resistance = manipulators::helmholtzViscousResistance(spec, frequencyHz);
            res.compliance = spec.volume() / (spec.density * spec.soundSpeed * spec.soundSpeed);
            res.label = p.id;
            const double radiation = medium.density * medium.soundSpeed * std::pow(medium.wavenumber(frequencyHz), 2) / (4.0 * kPi);
            slowestDecay = std::max(slowestDecay, 2.0 * res.acousticMass / std::max(res.resistance + radiation, 1e-30));
            problem.resonators.push_back(res);
            resonatorPorts.push_back(p.id);
        }
    }
    if (problem.sources.empty())
        return R::failure("no aperture is driven: nothing to simulate");

    const double period = 1.0 / frequencyHz;
    const double crossing = std::sqrt(std::pow(hi[0] - lo[0], 2) + std::pow(hi[1] - lo[1], 2) + std::pow(hi[2] - lo[2], 2)) / medium.soundSpeed;
    const double settle = options.settlePeriods > 0.0 ? options.settlePeriods * period
                                                      : std::max(6.0 * crossing, 5.0 * slowestDecay) + 10.0 * period;
    const double duration = 4.0 * period + settle + options.windowPeriods * period;
    problem.grid = grid;
    problem.steps = static_cast<long>(std::ceil(duration / grid.dt));
    problem.recording.harmonicFrequencyHz = frequencyHz;
    problem.recording.harmonicPeriods = options.windowPeriods;
    problem.recording.energySamples = 10;
    if (problem.steps > 200000)
        return R::failure("the full-wave check would need " + std::to_string(problem.steps) + " steps: the resonators ring too long for a check");

    fdtd::RunOutput out;
    const fdtd::RunEnd end = fdtd::run(problem, out, context);
    if (end.kind != fdtd::RunEnd::Kind::Completed)
        return R::failure("the full-wave run did not complete: " + end.message);
    check.steps = out.steps;
    check.simulatedTime = static_cast<double>(out.steps) * out.dt;
    check.elapsedSeconds = out.elapsedSeconds;
    check.backend = out.backend;

    // Field points.
    const size_t firstPoint = net.outputs.size() - points.size();
    for (size_t q = 0; q < points.size(); ++q) {
        FullWavePoint fp;
        fp.requested = options.fieldPoints[q];
        fp.position = points[q];
        fp.network = net.y(static_cast<int>(firstPoint + q));
        const auto c = pointCells[q];
        fp.fullWave = out.harmonic[grid.interiorIndex(c[0], c[1], c[2])];
        if (std::abs(fp.network) > 0.0) {
            fp.magnitudeRatio = std::abs(fp.fullWave) / std::abs(fp.network);
            fp.phaseDifference = wrap(std::arg(fp.fullWave / fp.network));
        }
        check.largestMagnitudeError = std::max(check.largestMagnitudeError, std::abs(fp.magnitudeRatio - 1.0));
        check.largestPhaseError = std::max(check.largestPhaseError, std::abs(fp.phaseDifference));
        check.points.push_back(fp);
    }
    // Resonator flows: the harmonic amplitude over the same window (sample n at (n + 1/2) dt).
    const long window = std::clamp<long>(std::lround(options.windowPeriods / (frequencyHz * out.dt)), 1, out.steps);
    for (size_t r = 0; r < resonatorPorts.size(); ++r) {
        FullWaveResonator fr;
        fr.port = resonatorPorts[r];
        for (const auto& p : net.ports)
            if (p.id == fr.port)
                fr.network = p.deviceFlow;
        const auto& flow = out.resonatorFlow[r];
        Complex sum = 0.0;
        for (long n = out.steps - window; n < out.steps; ++n) {
            const double t = (static_cast<double>(n) + 0.5) * out.dt;
            sum += flow[static_cast<size_t>(n)] * std::polar(2.0 / static_cast<double>(window), -w * t);
        }
        fr.fullWave = sum;
        if (std::abs(fr.network) > 0.0) {
            fr.magnitudeRatio = std::abs(fr.fullWave) / std::abs(fr.network);
            fr.phaseDifference = wrap(std::arg(fr.fullWave / fr.network));
        }
        check.largestMagnitudeError = std::max(check.largestMagnitudeError, std::abs(fr.magnitudeRatio - 1.0));
        check.largestPhaseError = std::max(check.largestPhaseError, std::abs(fr.phaseDifference));
        check.resonators.push_back(fr);
    }
    check.notes = {
        "fdtd::run: " + std::to_string(grid.nx) + " x " + std::to_string(grid.ny) + " x " + std::to_string(grid.nz) + " cells of "
            + std::to_string(dx * 1000.0) + " mm with absorbing layers of " + std::to_string(grid.pmlCells) + " cells",
        "the network operator is solved at the cell centres the grid uses, so the comparison does not include the snapping",
        "the grid adds its own cell reactance (about rho / (4 pi 0.62 dx)) to each resonator's neck inertance rho L_eff / S",
        "the grid couples every pair of apertures, whatever couplings the system declares"};
    if (!net.complete)
        check.notes.push_back("the system does not couple every pair of radiating apertures; the differences include those omitted couplings");
    return check;
}

json FullWaveCheck::toJson() const
{
    json pts = json::array();
    for (const auto& p : points)
        pts.push_back({{"requested", vecJson(p.requested)}, {"position", vecJson(p.position)}, {"network", complexJson(p.network)},
                       {"fullWave", complexJson(p.fullWave)}, {"magnitudeRatio", p.magnitudeRatio}, {"phaseDifference", p.phaseDifference}});
    json res = json::array();
    for (const auto& r : resonators)
        res.push_back({{"port", r.port}, {"network", complexJson(r.network)}, {"fullWave", complexJson(r.fullWave)},
                       {"magnitudeRatio", r.magnitudeRatio}, {"phaseDifference", r.phaseDifference}});
    return {{"format", "resonant.distributed-full-wave-check"}, {"frequency", frequency}, {"dx", dx}, {"dt", dt},
            {"cells", json::array({cells[0], cells[1], cells[2]})}, {"steps", steps}, {"simulatedTime", simulatedTime},
            {"elapsedSeconds", elapsedSeconds}, {"largestSnap", largestSnap}, {"points", pts}, {"resonators", res},
            {"largestMagnitudeError", largestMagnitudeError}, {"largestPhaseError", largestPhaseError}, {"backend", backend},
            {"notes", notes}};
}

}  // namespace resonant::coupling
