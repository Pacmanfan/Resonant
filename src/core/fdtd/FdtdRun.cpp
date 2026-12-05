#include "fdtd/FdtdRun.h"

#include <chrono>
#include <cmath>

namespace resonant::fdtd {

namespace {

// One way of advancing the grid and reading what run() records: the CPU
// reference (threads) or the CUDA device.
class Stepper {
public:
    virtual ~Stepper() = default;
    virtual bool step(std::string& error) = 0;
    virtual double time() const = 0;
    virtual bool probes(std::vector<double>& values, std::string& error) = 0;
    virtual bool accumulateHarmonic(std::complex<double> kernel, std::string& error) = 0;
    virtual bool harmonic(std::vector<std::complex<double>>& out, std::string& error) = 0;
    virtual bool pressureField(std::vector<float>& out, std::string& error) = 0;
    // Updates each cell's largest |p| and adds p^2 dt to its exposure, from the current field.
    virtual bool accumulateStatistics(std::vector<float>& peak, std::vector<double>& exposure, double dt, std::string& error)
    {
        if (!pressureField(scratch_, error))
            return false;
        for (size_t c = 0; c < scratch_.size(); ++c) {
            const float a = std::abs(scratch_[c]);
            if (a > peak[c])
                peak[c] = a;
            exposure[c] += static_cast<double>(a) * static_cast<double>(a) * dt;
        }
        return true;
    }
    virtual bool energy(double& value, std::string& error) = 0;
    virtual bool pistons(std::vector<PistonState>& out, std::string& error) = 0;
    virtual bool maxAbsPressure(double& value, std::string& error) = 0;
    virtual bool finite() = 0;
    virtual std::string backend() const = 0;

private:
    std::vector<float> scratch_;
};

class CpuStepper final : public Stepper {
public:
    CpuStepper(std::unique_ptr<FdtdSolver> solver, std::vector<std::array<int, 3>> probes) : solver_(std::move(solver)), probes_(std::move(probes)) {}
    bool step(std::string&) override
    {
        solver_->step();
        return true;
    }
    double time() const override { return solver_->time(); }
    bool probes(std::vector<double>& values, std::string&) override
    {
        values.resize(probes_.size());
        for (size_t q = 0; q < probes_.size(); ++q)
            values[q] = solver_->pressure(probes_[q][0], probes_[q][1], probes_[q][2]);
        return true;
    }
    bool accumulateHarmonic(std::complex<double> kernel, std::string&) override
    {
        const GridSpec& g = solver_->spec();
        if (accumulated_.empty())
            accumulated_.assign(g.interiorCells(), {0.0, 0.0});
        forRows([&](int j, int k, size_t first) {
            for (int i = 0; i < g.nx; ++i)
                accumulated_[first + static_cast<size_t>(i)] += solver_->pressure(i, j, k) * kernel;
        });
        return true;
    }
    bool harmonic(std::vector<std::complex<double>>& out, std::string&) override
    {
        if (!accumulated_.empty())
            out = accumulated_;
        return true;
    }
    bool pressureField(std::vector<float>& out, std::string&) override
    {
        const GridSpec& g = solver_->spec();
        out.assign(g.interiorCells(), 0.0f);
        forRows([&](int j, int k, size_t first) {
            for (int i = 0; i < g.nx; ++i)
                out[first + static_cast<size_t>(i)] = static_cast<float>(solver_->pressure(i, j, k));
        });
        return true;
    }
    bool accumulateStatistics(std::vector<float>& peak, std::vector<double>& exposure, double dt, std::string&) override
    {
        const GridSpec& g = solver_->spec();
        forRows([&](int j, int k, size_t first) {
            for (int i = 0; i < g.nx; ++i) {
                const double p = solver_->pressure(i, j, k);
                const size_t c = first + static_cast<size_t>(i);
                const float a = static_cast<float>(std::abs(p));
                if (a > peak[c])
                    peak[c] = a;
                exposure[c] += p * p * dt;
            }
        });
        return true;
    }
    bool energy(double& value, std::string&) override
    {
        value = solver_->energy();
        return true;
    }
    bool pistons(std::vector<PistonState>& out, std::string&) override
    {
        out.resize(solver_->pistonCount());
        for (size_t n = 0; n < out.size(); ++n)
            out[n] = solver_->pistonState(n);
        return true;
    }
    bool maxAbsPressure(double& value, std::string&) override
    {
        value = solver_->maxAbsPressure();
        return true;
    }
    bool finite() override { return solver_->finite(); }
    std::string backend() const override
    {
        const int t = solver_->threads();
        return "CPU, double precision, " + std::to_string(t) + (t == 1 ? " thread" : " threads");
    }

private:
    // Rows (j, k) of the region in parallel; `first` is the row's first cell index.
    template <typename F>
    void forRows(F&& body)
    {
        const GridSpec& g = solver_->spec();
        const size_t rows = static_cast<size_t>(g.ny) * static_cast<size_t>(g.nz);
        solver_->pool().run(rows, [&](size_t begin, size_t end) {
            for (size_t row = begin; row < end; ++row)
                body(static_cast<int>(row % static_cast<size_t>(g.ny)), static_cast<int>(row / static_cast<size_t>(g.ny)), row * static_cast<size_t>(g.nx));
        });
    }

    std::unique_ptr<FdtdSolver> solver_;
    std::vector<std::array<int, 3>> probes_;
    std::vector<std::complex<double>> accumulated_;
};

class CudaStepper final : public Stepper {
public:
    CudaStepper(std::unique_ptr<FdtdSolver> solver, FdtdCudaState* state, std::vector<size_t> probeCells)
        : solver_(std::move(solver)), state_(state), probeCells_(std::move(probeCells))
    {
    }
    ~CudaStepper() override { fdtdCudaDestroy(state_); }
    bool step(std::string& error) override
    {
        solver_->advanceSources(increments_);
        if (!fdtdCudaStep(state_, increments_.data(), error))
            return false;
        solver_->advanceClock();
        return true;
    }
    double time() const override { return solver_->time(); }
    bool probes(std::vector<double>& values, std::string& error) override
    {
        values.resize(probeCells_.size());
        return probeCells_.empty() || fdtdCudaGather(state_, probeCells_.data(), static_cast<int>(probeCells_.size()), values.data(), error);
    }
    bool accumulateHarmonic(std::complex<double> kernel, std::string& error) override
    {
        accumulating_ = true;
        return fdtdCudaAccumulateHarmonic(state_, kernel.real(), kernel.imag(), error);
    }
    bool harmonic(std::vector<std::complex<double>>& out, std::string& error) override
    {
        if (!accumulating_)
            return true;
        std::vector<double> re, im;
        if (!fdtdCudaHarmonic(state_, re, im, error))
            return false;
        out.resize(re.size());
        for (size_t n = 0; n < re.size(); ++n)
            out[n] = {re[n], im[n]};
        return true;
    }
    bool pressureField(std::vector<float>& out, std::string& error) override { return fdtdCudaPressureField(state_, out, error); }
    bool accumulateStatistics(std::vector<float>& peak, std::vector<double>& exposure, double dt, std::string& error) override
    {
        // The field comes back from the device once per step; the per-cell work is shared among the CPU threads.
        if (!fdtdCudaPressureField(state_, field_, error))
            return false;
        solver_->pool().run(field_.size(), [&](size_t begin, size_t end) {
            for (size_t c = begin; c < end; ++c) {
                const float a = std::abs(field_[c]);
                if (a > peak[c])
                    peak[c] = a;
                exposure[c] += static_cast<double>(a) * static_cast<double>(a) * dt;
            }
        });
        return true;
    }
    bool energy(double& value, std::string& error) override { return fdtdCudaEnergy(state_, value, error); }
    bool pistons(std::vector<PistonState>& out, std::string& error) override
    {
        // The device holds the state; the ledger's energies are formed as FdtdSolver::pistonState forms them.
        out.resize(pistonMass_.size());
        for (size_t n = 0; n < out.size(); ++n) {
            std::array<double, 7> st{};
            if (!fdtdCudaPistonState(state_, static_cast<int>(n), st, error))
                return false;
            PistonState& q = out[n];
            q.velocity = st[0];
            q.displacement = st[1];
            q.force = st[3];
            q.kinetic = 0.5 * pistonMass_[n] * st[0] * st[0];
            q.spring = 0.5 * pistonStiffness_[n] * st[2] * st[1];
            q.work = st[4];
            q.fieldWork = st[5];
            q.dissipated = st[6];
        }
        return true;
    }
    void setPistons(std::vector<double> mass, std::vector<double> stiffness)
    {
        pistonMass_ = std::move(mass);
        pistonStiffness_ = std::move(stiffness);
    }
    bool maxAbsPressure(double& value, std::string& error) override { return fdtdCudaMaxAbsPressure(state_, value, error); }
    bool finite() override { return true; }  // a non-finite field makes the energy non-finite, which run() checks
    std::string backend() const override { return "CUDA on " + fdtdCudaDeviceName(state_) + ", double precision"; }

private:
    std::unique_ptr<FdtdSolver> solver_;  // keeps the sources' running integrals and the clock
    FdtdCudaState* state_;
    std::vector<double> pistonMass_, pistonStiffness_;
    std::vector<size_t> probeCells_;
    std::vector<double> increments_;
    std::vector<float> field_;
    bool accumulating_ = false;
};

}  // namespace

RunEnd run(const Problem& problem, RunOutput& out, JobContext* context)
{
    constexpr double twoPi = 6.283185307179586476925;
    if (problem.steps < 1)
        return {RunEnd::Kind::Invalid, "the simulation needs at least one time step"};
    if (const Status status = compute::checkBackend(problem.grid.compute, problem.grid.stateBytes()); !status)
        return {RunEnd::Kind::Invalid, status.message()};
    auto created = FdtdSolver::create(problem.grid);
    if (!created)
        return {RunEnd::Kind::Invalid, created.message()};
    std::unique_ptr<FdtdSolver> solver = created.take();
    const GridSpec grid = solver->spec();
    for (const GridSource& s : problem.sources) {
        if (s.i < 0 || s.i >= grid.nx || s.j < 0 || s.j >= grid.ny || s.k < 0 || s.k >= grid.nz)
            return {RunEnd::Kind::Invalid, "a source lies outside the grid"};
        if (const Status status = s.waveform.validate(); !status)
            return {RunEnd::Kind::Invalid, status.message()};
        solver->addSource(s);
    }

    if (!problem.energyBoxes.empty() && grid.compute.backend == compute::ComputeBackend::Cuda)
        return {RunEnd::Kind::Invalid, "energy boxes are audited by the CPU reference only: choose the CPU backend for this run"};
    if (!problem.resonators.empty() && grid.compute.backend == compute::ComputeBackend::Cuda)
        return {RunEnd::Kind::Invalid, "lumped resonators are stepped by the CPU reference only: choose the CPU backend for this run"};
    for (const GridResonator& r : problem.resonators)
        if (const Status status = solver->addResonator(r); !status)
            return {RunEnd::Kind::Invalid, status.message()};
    for (const GridPiston& q : problem.pistons)
        if (const Status status = solver->addPiston(q); !status)
            return {RunEnd::Kind::Invalid, status.message()};
    FdtdSolver* const cpuSolver = solver.get();  // valid for the whole run: the stepper keeps the solver
    for (const EnergyBox& b : problem.energyBoxes)
        if (auto added = solver->addEnergyBox(b); !added)
            return {RunEnd::Kind::Invalid, added.message()};
    out = RunOutput{};
    out.dt = grid.dt;
    out.resonatorFlow.assign(problem.resonators.size(), {});
    for (const GridPiston& q : problem.pistons) {
        out.pistons.push_back({});
        out.pistons.back().label = q.label;
    }
    for (const EnergyBox& b : problem.energyBoxes) {
        out.energyBoxes.push_back({});
        out.energyBoxes.back().label = b.label;
    }
    std::vector<std::array<int, 3>> probeCells;
    std::vector<size_t> paddedProbes;
    for (const ProbeSpec& p : problem.probes) {
        if (p.i < 0 || p.i >= grid.nx || p.j < 0 || p.j >= grid.ny || p.k < 0 || p.k >= grid.nz)
            return {RunEnd::Kind::Invalid, "probe '" + p.label + "' lies outside the grid"};
        out.probes.push_back({p.objectId, p.label, p.position, {}});
        out.probes.back().pressure.reserve(static_cast<size_t>(problem.steps));
        probeCells.push_back({p.i, p.j, p.k});
        paddedProbes.push_back(solver->paddedCell(p.i, p.j, p.k));
    }
    std::unique_ptr<Stepper> stepper;
    if (grid.compute.backend == compute::ComputeBackend::Cuda) {
        std::string error;
        FdtdCudaState* state = fdtdCudaCreate(solver->deviceLayout(), grid.compute.device, error);
        if (!state)
            return {RunEnd::Kind::Invalid, "the CUDA backend could not start: " + error};
        auto cuda = std::make_unique<CudaStepper>(std::move(solver), state, std::move(paddedProbes));
        std::vector<double> mass, stiffness;
        for (const GridPiston& q : problem.pistons) {
            mass.push_back(q.mass);
            stiffness.push_back(q.stiffness);
        }
        cuda->setPistons(std::move(mass), std::move(stiffness));
        stepper = std::move(cuda);
    } else {
        stepper = std::make_unique<CpuStepper>(std::move(solver), std::move(probeCells));
    }
    out.backend = stepper->backend();

    const Recording& rec = problem.recording;
    if (rec.snapshotStride < 1 || rec.snapshotStride > 16)
        return {RunEnd::Kind::Invalid, "the snapshot stride must be between 1 and 16"};
    const int stride = rec.snapshotStride;
    out.snapshotStride = stride;
    out.snapshotCells = {(grid.nx - 1) / stride + 1, (grid.ny - 1) / stride + 1, (grid.nz - 1) / stride + 1};
    std::vector<float> full;      // the pressure of every cell, when a step needs it
    std::vector<double> exposure; // accumulated in double: thousands of small terms per cell
    if (rec.fieldStatistics) {
        out.peakMap.assign(grid.interiorCells(), 0.0f);
        exposure.assign(grid.interiorCells(), 0.0);
    }
    // Snapshot k of N is taken after step round(k * steps / N): evenly spaced, the last one at the end.
    const long snapshotTotal = std::min<long>(rec.snapshotCount, problem.steps);
    long snapshotsTaken = 0;
    const auto snapshotStep = [&](long index) { return std::lround(static_cast<double>(index) * static_cast<double>(problem.steps) / static_cast<double>(snapshotTotal)); };
    const long energyEvery = std::max<long>(1, problem.steps / std::max(1, rec.energySamples));

    long harmonicFirst = problem.steps;  // first step (1-based, after stepping) inside the window
    long harmonicCount = 0;
    if (rec.harmonicFrequencyHz > 0.0) {
        harmonicCount = std::lround(rec.harmonicPeriods / (rec.harmonicFrequencyHz * grid.dt));
        harmonicCount = std::clamp<long>(harmonicCount, 1, problem.steps);
        harmonicFirst = problem.steps - harmonicCount + 1;
        out.harmonic.assign(grid.interiorCells(), {0.0, 0.0});
        out.harmonicFrequencyHz = rec.harmonicFrequencyHz;
        out.harmonicStart = static_cast<double>(harmonicFirst) * grid.dt;
        out.harmonicEnd = static_cast<double>(problem.steps) * grid.dt;
    }

    const auto started = std::chrono::steady_clock::now();
    const auto elapsed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count(); };
    const std::array<int, 3> total = grid.totalCells();
    const double cellsPerStep = static_cast<double>(total[0]) * total[1] * total[2];
    std::string error;
    std::vector<double> probeValues;
    std::vector<PistonState> pistonStates;
    const auto failed = [&](long n) {
        out.elapsedSeconds = elapsed();
        return RunEnd{RunEnd::Kind::Invalid, "the " + out.backend + " backend failed at step " + std::to_string(n) + ": " + error};
    };

    for (long n = 1; n <= problem.steps; ++n) {
        if (!stepper->step(error))
            return failed(n);
        const double t = stepper->time();
        for (size_t r = 0; r < problem.resonators.size(); ++r)
            out.resonatorFlow[r].push_back(cpuSolver->resonatorVolumeVelocity(r));
        if (!problem.pistons.empty()) {
            if (!stepper->pistons(pistonStates, error))
                return failed(n);
            for (size_t q = 0; q < pistonStates.size(); ++q) {
                out.pistons[q].velocity.push_back(pistonStates[q].velocity);
                out.pistons[q].displacement.push_back(pistonStates[q].displacement);
                out.pistons[q].force.push_back(pistonStates[q].force);
            }
        }
        if (!problem.probes.empty()) {
            if (!stepper->probes(probeValues, error))
                return failed(n);
            for (size_t q = 0; q < problem.probes.size(); ++q)
                out.probes[q].pressure.push_back(probeValues[q]);
        }

        if (n >= harmonicFirst && harmonicCount > 0) {
            const std::complex<double> kernel = std::polar(2.0 / static_cast<double>(harmonicCount), -twoPi * rec.harmonicFrequencyHz * t);
            if (!stepper->accumulateHarmonic(kernel, error))
                return failed(n);
        }

        const bool snapshotDue = snapshotsTaken < snapshotTotal && n >= snapshotStep(snapshotsTaken + 1);
        // p is known at the integer steps: the rectangle rule over them is the
        // trapezoidal rule, the field being zero at the start.
        if (rec.fieldStatistics && !stepper->accumulateStatistics(out.peakMap, exposure, grid.dt, error))
            return failed(n);
        if (snapshotDue && !stepper->pressureField(full, error))
            return failed(n);
        if (snapshotDue) {
            ++snapshotsTaken;
            if (stride == 1) {
                out.snapshots.push_back(full);
            } else {
                std::vector<float> snapshot;
                snapshot.reserve(static_cast<size_t>(out.snapshotCells[0]) * out.snapshotCells[1] * out.snapshotCells[2]);
                for (int k = 0; k < grid.nz; k += stride)
                    for (int j = 0; j < grid.ny; j += stride)
                        for (int i = 0; i < grid.nx; i += stride)
                            snapshot.push_back(full[grid.interiorIndex(i, j, k)]);
                out.snapshots.push_back(std::move(snapshot));
            }
            out.snapshotTimes.push_back(t);
        }

        if (n % energyEvery == 0 || n == problem.steps) {
            double energy = 0.0, peak = 0.0;
            if (!stepper->energy(energy, error) || !stepper->maxAbsPressure(peak, error))
                return failed(n);
            out.energyTimes.push_back(t);
            out.energy.push_back(energy);
            for (size_t b = 0; b < problem.energyBoxes.size(); ++b) {
                const double stored = cpuSolver->boxEnergy(b);
                out.energyBoxes[b].stored.push_back(stored);
                out.energyBoxes[b].largestResidual = std::max(out.energyBoxes[b].largestResidual, std::abs(cpuSolver->energyAudit(b).residual(stored)));
            }
            out.peakPressure = std::max(out.peakPressure, peak);
            out.steps = n;
            if (!std::isfinite(energy) || !stepper->finite()) {
                out.elapsedSeconds = elapsed();
                return {RunEnd::Kind::Unstable,
                        "the field stopped being finite at step " + std::to_string(n) + " (t = " + std::to_string(t)
                            + " s): the calculation is numerically unstable and its results are not usable"};
            }
            if (context) {
                if (context->cancelRequested()) {
                    out.elapsedSeconds = elapsed();
                    return {RunEnd::Kind::Cancelled, "cancelled"};
                }
                context->reportProgress(static_cast<double>(n) / static_cast<double>(problem.steps),
                                        "step " + std::to_string(n) + " of " + std::to_string(problem.steps));
            }
        }
    }
    if (harmonicCount > 0 && !stepper->harmonic(out.harmonic, error))
        return failed(problem.steps);
    for (size_t b = 0; b < problem.energyBoxes.size(); ++b) {
        out.energyBoxes[b].audit = cpuSolver->energyAudit(b);
        out.energyBoxes[b].finalStored = cpuSolver->boxEnergy(b);
    }
    if (!problem.pistons.empty()) {
        if (!stepper->pistons(pistonStates, error))
            return failed(problem.steps);
        for (size_t q = 0; q < pistonStates.size(); ++q)
            out.pistons[q].final = pistonStates[q];
    }
    for (size_t r = 0; r < problem.resonators.size(); ++r) {
        out.resonatorEnergy.push_back(cpuSolver->resonatorEnergy(r));
        out.resonatorDissipated.push_back(cpuSolver->resonatorDissipated(r));
    }
    out.exposure.assign(exposure.begin(), exposure.end());
    out.steps = problem.steps;
    out.elapsedSeconds = elapsed();
    out.cellUpdatesPerSecond = out.elapsedSeconds > 0.0 ? cellsPerStep * static_cast<double>(problem.steps) / out.elapsedSeconds : 0.0;
    return {};
}

}  // namespace resonant::fdtd
