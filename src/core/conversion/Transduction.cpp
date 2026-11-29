#include "conversion/Transduction.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::conversion {

namespace {

constexpr double kPi = std::numbers::pi;
const std::complex<double> kJ(0.0, 1.0);

bool symmetric(const Eigen::MatrixXd& m)
{
    return m.rows() == m.cols() && (m - m.transpose()).cwiseAbs().maxCoeff() <= 1e-12 * (1.0 + m.cwiseAbs().maxCoeff());
}

}  // namespace

Eigen::MatrixXd TransductionSystem::damping() const
{
    Eigen::MatrixXd d = structuralDamping.asDiagonal();
    if (radiationDamping.size() > 0)
        d += radiationDamping;
    return d;
}

Status TransductionSystem::validate() const
{
    const int n = coordinates(), m = states();
    if (n < 1)
        return Status::failure("the transduction system needs at least one mechanical coordinate");
    if (stiffness.size() != n || structuralDamping.size() != n || coupling.rows() != n)
        return Status::failure("the mechanical matrices do not agree in size");
    for (int i = 0; i < n; ++i) {
        if (!(mass[i] > 0.0) || !(stiffness[i] > 0.0) || !std::isfinite(mass[i]) || !std::isfinite(stiffness[i]))
            return Status::failure("every coordinate needs a positive mass and stiffness");
        if (!(structuralDamping[i] >= 0.0) || !std::isfinite(structuralDamping[i]))
            return Status::failure("a negative damping");
    }
    if (radiationDamping.size() > 0) {
        if (radiationDamping.rows() != n || !symmetric(radiationDamping))
            return Status::failure("the radiation damping is a symmetric n x n matrix");
        Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> es(radiationDamping);
        if (es.eigenvalues().minCoeff() < -1e-12 * (1.0 + es.eigenvalues().cwiseAbs().maxCoeff()))
            return Status::failure("the radiation damping must not be negative: a structure cannot draw power from the fluid at rest");
    }
    if (m == 0)
        return Status::success();
    if (electricalState != "voltage" && electricalState != "current")
        return Status::failure("the electrical state is a voltage or a current");
    if (storage.rows() != m || storage.cols() != m || usefulLoss.rows() != m || usefulLoss.cols() != m || otherLoss.rows() != m || otherLoss.cols() != m)
        return Status::failure("the electrical matrices do not agree in size");
    if (!coupling.allFinite() || !storage.allFinite() || !usefulLoss.allFinite() || !otherLoss.allFinite())
        return Status::failure("the system has values that are not finite");
    if (!symmetric(storage) || !symmetric(usefulLoss) || !symmetric(otherLoss))
        return Status::failure("the electrical storage and loss matrices must be symmetric");
    Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> es(storage);
    if (!(es.eigenvalues().minCoeff() > 0.0))
        return Status::failure("the electrical storage (capacitance or inductance) must be positive");
    for (const Eigen::MatrixXd* a : {&usefulLoss, &otherLoss}) {
        Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> el(*a);
        if (el.eigenvalues().minCoeff() < -1e-12 * (1.0 + el.eigenvalues().cwiseAbs().maxCoeff()))
            return Status::failure("an electrical loss must not be negative");
    }
    return Status::success();
}

Result<HarmonicSolution> solveHarmonic(const TransductionSystem& s, const Eigen::VectorXcd& force, double frequencyHz, double tolerance)
{
    using R = Result<HarmonicSolution>;
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    const int n = s.coordinates(), m = s.states();
    if (force.size() != n)
        return R::failure("one force per mechanical coordinate is needed");
    if (!(frequencyHz > 0.0) || !std::isfinite(frequencyHz))
        return R::failure("the harmonic solution needs a positive frequency");
    const double w = 2.0 * kPi * frequencyHz;
    const Eigen::MatrixXd D = s.damping();
    // Scaled unknowns: the electrical rows are divided by j omega so that the matrix is
    // complex symmetric, and both blocks are scaled to comparable size.
    Eigen::MatrixXcd a = Eigen::MatrixXcd::Zero(n + m, n + m);
    Eigen::VectorXcd b = Eigen::VectorXcd::Zero(n + m);
    for (int i = 0; i < n; ++i)
        a(i, i) = s.stiffness[i] - w * w * s.mass[i];
    a.topLeftCorner(n, n) += kJ * w * D.cast<std::complex<double>>();
    b.head(n) = force;
    if (m > 0) {
        a.topRightCorner(n, m) = s.coupling.cast<std::complex<double>>();
        a.bottomLeftCorner(m, n) = s.coupling.transpose().cast<std::complex<double>>();
        // E e' + A e = G^T q'  ->  G^T q - (E + A / (j omega)) e = 0.
        a.bottomRightCorner(m, m) = -(s.storage.cast<std::complex<double>>() + s.loss().cast<std::complex<double>>() / (kJ * w));
    }
    // Row and column equilibration by the diagonal magnitudes (the blocks differ by many orders).
    Eigen::VectorXd scale(n + m);
    for (int i = 0; i < n + m; ++i) {
        const double d = std::abs(a(i, i));
        scale[i] = d > 0.0 ? 1.0 / std::sqrt(d) : 1.0;
    }
    const Eigen::MatrixXcd as = scale.asDiagonal() * a * scale.asDiagonal();
    const Eigen::VectorXcd bs = scale.asDiagonal() * b;
    Eigen::FullPivLU<Eigen::MatrixXcd> lu(as);
    if (!lu.isInvertible())
        return R::failure("the coupled equations are singular at this frequency (an undamped resonance has no finite response)");
    const Eigen::VectorXcd xs = lu.solve(bs);
    HarmonicSolution out;
    out.frequency = frequencyHz;
    const double denominator = as.cwiseAbs().rowwise().sum().maxCoeff() * xs.cwiseAbs().maxCoeff() + bs.cwiseAbs().maxCoeff();
    out.residual = denominator > 0.0 ? (as * xs - bs).cwiseAbs().maxCoeff() / denominator : 0.0;
    out.converged = out.residual <= tolerance;
    if (!out.converged)
        return R::failure("the coupled harmonic solution did not converge: relative residual " + std::to_string(out.residual) + " above " +
                          std::to_string(tolerance));
    const Eigen::VectorXcd x = scale.asDiagonal() * xs;
    out.displacement = x.head(n);
    out.velocity = kJ * w * out.displacement;
    out.electrical = x.tail(m);
    HarmonicEnergy& e = out.energy;
    const Eigen::VectorXcd& v = out.velocity;
    e.input = 0.5 * std::real(force.dot(v));  // conj(f) . v
    for (int i = 0; i < n; ++i) {
        e.structuralLoss += 0.5 * s.structuralDamping[i] * std::norm(v[i]);
        e.kinetic += 0.25 * s.mass[i] * std::norm(v[i]);
        e.elastic += 0.25 * s.stiffness[i] * std::norm(out.displacement[i]);
    }
    if (s.radiationDamping.size() > 0)
        e.radiated = 0.5 * std::real(v.dot(s.radiationDamping.cast<std::complex<double>>() * v));
    if (m > 0) {
        const Eigen::VectorXcd& el = out.electrical;
        e.transferred = 0.5 * std::real(v.dot(s.coupling.cast<std::complex<double>>() * el));
        e.useful = 0.5 * std::real(el.dot(s.usefulLoss.cast<std::complex<double>>() * el));
        e.otherLoss = 0.5 * std::real(el.dot(s.otherLoss.cast<std::complex<double>>() * el));
        e.electrical = 0.25 * std::real(el.dot(s.storage.cast<std::complex<double>>() * el));
    }
    e.mechanicalResidual = e.input - e.structuralLoss - e.radiated - e.transferred;
    e.electricalResidual = e.transferred - e.useful - e.otherLoss;
    return out;
}

Result<PartitionedSolution> solveHarmonicPartitioned(const TransductionSystem& s, const Eigen::VectorXcd& force, double frequencyHz,
                                                     const PartitionedOptions& o, bool requireConvergence)
{
    using R = Result<PartitionedSolution>;
    using C = std::complex<double>;
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    const int n = s.coordinates(), m = s.states();
    if (force.size() != n)
        return R::failure("one force per mechanical coordinate is needed");
    if (!(frequencyHz > 0.0) || !std::isfinite(frequencyHz))
        return R::failure("the harmonic solution needs a positive frequency");
    if (!(o.relaxation > 0.0 && o.relaxation <= 1.0) || o.maxIterations < 1 || !(o.tolerance > 0.0))
        return R::failure("the relaxation lies in (0, 1], with at least one iteration and a positive tolerance");
    const double w = 2.0 * kPi * frequencyHz;
    // The two single-field operators.
    Eigen::MatrixXcd zm = (kJ * w * s.damping()).cast<C>();
    for (int i = 0; i < n; ++i)
        zm(i, i) += s.stiffness[i] - w * w * s.mass[i];
    const Eigen::FullPivLU<Eigen::MatrixXcd> mechanical(zm);
    if (!mechanical.isInvertible())
        return R::failure("the structure alone is singular at this frequency (an undamped resonance)");
    PartitionedSolution out;
    Eigen::VectorXcd q = mechanical.solve(force);
    Eigen::VectorXcd e = Eigen::VectorXcd::Zero(m);
    if (m > 0) {
        const Eigen::MatrixXcd ze = kJ * w * s.storage.cast<C>() + s.loss().cast<C>();
        const Eigen::FullPivLU<Eigen::MatrixXcd> electrical(ze);
        if (!electrical.isInvertible())
            return R::failure("the circuit alone is singular at this frequency");
        const Eigen::MatrixXcd g = s.coupling.cast<C>();
        // One sweep maps e to T e + e0 with T = -Ze^-1 (j omega G^T) Zm^-1 G: its spectral radius decides.
        const Eigen::MatrixXcd t = -electrical.solve(kJ * w * g.transpose() * mechanical.solve(g));
        out.spectralRadius = Eigen::ComplexEigenSolver<Eigen::MatrixXcd>(t, false).eigenvalues().cwiseAbs().maxCoeff();
        double relaxation = o.relaxation;
        Eigen::VectorXcd previousResidual;
        for (int it = 0; it < o.maxIterations; ++it) {
            q = mechanical.solve(force - g * e);                               // the structure, the voltage held
            const Eigen::VectorXcd target = electrical.solve(kJ * w * g.transpose() * q);  // the circuit, the motion held
            const Eigen::VectorXcd residual = target - e;
            if (o.aitken && it > 0) {
                const Eigen::VectorXcd difference = residual - previousResidual;
                const double denominator = difference.squaredNorm();
                if (denominator > 0.0)
                    relaxation = std::clamp(-relaxation * std::real(previousResidual.dot(difference)) / denominator, 1e-3, 1.0);
            }
            previousResidual = residual;
            const double scale = std::max(target.norm(), e.norm());
            const double change = scale > 0.0 ? residual.norm() / scale : 0.0;
            out.history.push_back(change);
            out.iterations = it + 1;
            if (!std::isfinite(change))
                break;
            if (change <= o.tolerance) {
                e = target;
                out.converged = true;
                break;
            }
            e += relaxation * residual;
        }
    } else {
        out.converged = true;
        out.iterations = 1;
        out.history = {0.0};
    }
    if (!out.converged && requireConvergence)
        return R::failure("the partitioned coupling iteration did not converge in " + std::to_string(out.iterations) +
                          " iterations (spectral radius of the plain iteration " + std::to_string(out.spectralRadius) +
                          "): relax it, or solve the coupled equations together");
    if (out.converged) {
        q = m > 0 ? Eigen::VectorXcd(mechanical.solve(force - s.coupling.cast<C>() * e)) : q;
        HarmonicSolution& h = out.solution;
        h.frequency = frequencyHz;
        h.displacement = q;
        h.velocity = kJ * w * q;
        h.electrical = e;
        h.converged = true;
        h.residual = out.history.back();
        HarmonicEnergy& en = h.energy;
        en.input = 0.5 * std::real(force.dot(h.velocity));
        for (int i = 0; i < n; ++i) {
            en.structuralLoss += 0.5 * s.structuralDamping[i] * std::norm(h.velocity[i]);
            en.kinetic += 0.25 * s.mass[i] * std::norm(h.velocity[i]);
            en.elastic += 0.25 * s.stiffness[i] * std::norm(q[i]);
        }
        if (s.radiationDamping.size() > 0)
            en.radiated = 0.5 * std::real(h.velocity.dot(s.radiationDamping.cast<C>() * h.velocity));
        if (m > 0) {
            en.transferred = 0.5 * std::real(h.velocity.dot(s.coupling.cast<C>() * e));
            en.useful = 0.5 * std::real(e.dot(s.usefulLoss.cast<C>() * e));
            en.otherLoss = 0.5 * std::real(e.dot(s.otherLoss.cast<C>() * e));
            en.electrical = 0.25 * std::real(e.dot(s.storage.cast<C>() * e));
        }
        en.mechanicalResidual = en.input - en.structuralLoss - en.radiated - en.transferred;
        en.electricalResidual = en.transferred - en.useful - en.otherLoss;
    }
    return out;
}

namespace {

// The state of the transient: q, v, e, the rectifier's storage voltage, and the six
// energy integrals (work, structural, radiated, transferred, useful, other).
struct State {
    Eigen::VectorXd q, v, e;
    double storage = 0.0;
    double energy[6] = {0, 0, 0, 0, 0, 0};
};

State axpy(const State& a, double h, const State& d)
{
    State r = a;
    r.q += h * d.q;
    r.v += h * d.v;
    r.e += h * d.e;
    r.storage += h * d.storage;
    for (int i = 0; i < 6; ++i)
        r.energy[i] += h * d.energy[i];
    return r;
}

}  // namespace

Result<TransientSolution> solveTransient(const TransductionSystem& s, const std::function<void(double, Eigen::VectorXd&)>& force,
                                         const TransientOptions& o, const LoadCircuit* port)
{
    using R = Result<TransientSolution>;
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    const int n = s.coordinates(), m = s.states();
    if (!(o.step > 0.0) || !(o.duration > o.step) || !std::isfinite(o.step) || !std::isfinite(o.duration))
        return R::failure("the transient needs a positive step shorter than its duration");
    if (o.stride < 1)
        return R::failure("the stride is at least 1");
    if (port) {
        if (Status v = port->validate(); !v)
            return R::failure(v.message());
        if (m != 1 || s.electricalState != "voltage")
            return R::failure("a nonlinear load connects to a single voltage state");
    }
    // The time-step constraint: the fastest mode (stiffened by the open circuit, the
    // upper bound of every load) and the fastest electrical relaxation.
    double fastest = 0.0;
    for (int i = 0; i < n; ++i) {
        double k = s.stiffness[i];
        if (m > 0)
            k += (s.coupling.row(i) * s.storage.ldlt().solve(s.coupling.row(i).transpose()))(0, 0);
        fastest = std::max(fastest, std::sqrt(k / s.mass[i]) / (2.0 * kPi));
    }
    const double limit = 1.0 / (o.stepsPerPeriod * fastest);
    if (o.step > limit * (1.0 + 1e-12))
        return R::failure("the time step " + std::to_string(o.step) + " s does not resolve the fastest mode (" + std::to_string(fastest) +
                          " Hz): at most " + std::to_string(limit) + " s");
    Eigen::MatrixXd A = s.loss();
    if (m > 0 && !port) {
        // E e' = -A e: the explicit rule is stable below 2.78 E / A; ask for a margin.
        Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> es(A, s.storage);
        const double rate = es.eigenvalues().maxCoeff();
        if (rate > 0.0 && o.step > 1.0 / rate)
            return R::failure("the time step " + std::to_string(o.step) + " s does not resolve the fastest electrical time constant (" +
                              std::to_string(1.0 / rate) + " s)");
    }
    if (port && port->kind == LoadCircuit::Kind::RectifierStorage && o.step > port->resistance * port->storageCapacitance)
        return R::failure("the time step does not resolve the storage capacitor's discharge time R C_s");
    const size_t steps = size_t(std::llround(o.duration / o.step));
    if (steps > 50000000)
        return R::failure("more than 5e7 steps: lengthen the step or shorten the run");
    const Eigen::MatrixXd D = s.damping();
    const Eigen::LDLT<Eigen::MatrixXd> storageSolver = m > 0 ? s.storage.ldlt() : Eigen::LDLT<Eigen::MatrixXd>();
    const bool shorted = port && port->kind == LoadCircuit::Kind::Short;
    const double cp = m > 0 ? s.storage(0, 0) : 0.0;
    PortState portState;
    Eigen::VectorXd f(n);

    auto derivative = [&](double t, const State& y) {
        State d;
        force(t, f);
        Eigen::VectorXd rhs = f - D * y.v - s.stiffness.cwiseProduct(y.q);
        if (m > 0)
            rhs -= s.coupling * y.e;
        d.q = y.v;
        d.v = rhs.cwiseQuotient(s.mass);
        d.e = Eigen::VectorXd::Zero(m);
        d.energy[0] = f.dot(y.v);
        d.energy[1] = y.v.dot(s.structuralDamping.cwiseProduct(y.v));
        d.energy[2] = s.radiationDamping.size() > 0 ? y.v.dot(s.radiationDamping * y.v) : 0.0;
        if (m > 0) {
            const Eigen::VectorXd source = s.coupling.transpose() * y.v;  // G^T q'
            d.energy[3] = y.e.dot(source);
            if (!port) {
                d.e = storageSolver.solve(source - A * y.e);
                d.energy[4] = y.e.dot(s.usefulLoss * y.e);
                d.energy[5] = y.e.dot(s.otherLoss * y.e);
            } else {
                PortState ps = portState;
                ps.voltage = y.e[0];
                ps.storage = y.storage;
                const PortRates r = portRates(*port, cp, ps, source[0]);
                d.e[0] = r.dVoltage;
                d.storage = r.dStorage;
                d.energy[4] = r.loadPower;
                d.energy[5] = r.diodePower;
            }
        }
        return d;
    };

    TransientSolution out;
    out.step = o.step;
    State y;
    y.q = Eigen::VectorXd::Zero(n);
    y.v = Eigen::VectorXd::Zero(n);
    y.e = Eigen::VectorXd::Zero(m);
    double peakStored = 0.0;
    auto record = [&](double t, bool keep) {
        TransientSample p;
        p.time = t;
        p.displacement = y.q;
        p.velocity = y.v;
        p.electrical = y.e;
        p.storage = y.storage;
        force(t, f);
        p.force0 = f[0];
        p.work = y.energy[0];
        p.structuralLoss = y.energy[1];
        p.radiated = y.energy[2];
        p.transferred = y.energy[3];
        p.useful = y.energy[4];
        p.otherLoss = y.energy[5];
        p.kinetic = 0.5 * y.v.dot(s.mass.cwiseProduct(y.v));
        p.elastic = 0.5 * y.q.dot(s.stiffness.cwiseProduct(y.q));
        if (m > 0) {
            p.electricalStored = 0.5 * y.e.dot(s.storage * y.e);
            if (port) {
                PortState ps = portState;
                ps.voltage = y.e[0];
                ps.storage = y.storage;
                p.electricalStored = (shorted ? 0.0 : 0.5 * cp * y.e[0] * y.e[0]) + portStoredEnergy(*port, ps);
            }
        }
        p.inputPower = f.dot(y.v);
        if (m > 0 && !port)
            p.usefulPower = y.e.dot(s.usefulLoss * y.e);
        else if (port)
            p.usefulPower = port->kind == LoadCircuit::Kind::RectifierStorage ? y.storage * y.storage / port->resistance
                                                                               : port->conductance() * y.e[0] * y.e[0];
        const double stored = p.kinetic + p.elastic + p.electricalStored;
        p.residual = p.work - p.structuralLoss - p.radiated - p.useful - p.otherLoss - stored;
        peakStored = std::max(peakStored, stored);
        out.maxResidual = std::max(out.maxResidual, std::abs(p.residual));
        out.transferResidual = p.transferred - p.useful - p.otherLoss - p.electricalStored;
        if (keep)
            out.samples.push_back(std::move(p));
    };
    for (size_t i = 0; i < steps; ++i) {
        const double t = double(i) * o.step;
        if (port) {
            if (shorted) {
                y.e[0] = 0.0;
            } else if (port->kind == LoadCircuit::Kind::RectifierStorage) {
                portState.voltage = y.e[0];
                portState.storage = y.storage;
                const double source = (s.coupling.transpose() * y.v)[0];
                if (portSwitch(*port, cp, portState, source))
                    ++out.switches;
                y.e[0] = portState.voltage;
            }
        }
        record(t, i % size_t(o.stride) == 0);
        const State k1 = derivative(t, y);
        const State k2 = derivative(t + 0.5 * o.step, axpy(y, 0.5 * o.step, k1));
        const State k3 = derivative(t + 0.5 * o.step, axpy(y, 0.5 * o.step, k2));
        const State k4 = derivative(t + o.step, axpy(y, o.step, k3));
        y = axpy(axpy(axpy(axpy(y, o.step / 6.0, k1), o.step / 3.0, k2), o.step / 3.0, k3), o.step / 6.0, k4);
        if (!y.q.allFinite() || !y.v.allFinite() || !y.e.allFinite())
            return R::failure("the transient diverged at t = " + std::to_string(t) + " s: the step is too long for this system");
    }
    record(double(steps) * o.step, true);
    const double scale = std::max(std::abs(y.energy[0]), peakStored);
    out.relativeResidual = scale > 0.0 ? out.maxResidual / scale : 0.0;
    out.balanced = out.relativeResidual <= o.energyTolerance;
    if (!out.balanced)
        out.notes.push_back("the energy balance does not close within its tolerance (" + std::to_string(out.relativeResidual) + " > " +
                            std::to_string(o.energyTolerance) + "): the result is not verified; shorten the step");
    if (port && port->kind == LoadCircuit::Kind::RectifierStorage)
        out.notes.push_back("the rectifier switches between steps: its switching instants are resolved to one step, and the balance shows the cost");
    return out;
}

Result<TransductionSystem> piezoelectricTransduction(const Eigen::VectorXd& mass, const Eigen::VectorXd& stiffness, const Eigen::VectorXd& damping,
                                                     const Eigen::VectorXd& theta, double capacitance, const LoadCircuit& load)
{
    using R = Result<TransductionSystem>;
    if (Status v = load.validate(); !v)
        return R::failure(v.message());
    if (!(capacitance > 0.0) || !std::isfinite(capacitance))
        return R::failure("the transducer needs a positive capacitance");
    const int n = int(mass.size());
    if (theta.size() != n)
        return R::failure("one coupling coefficient per mode is needed");
    TransductionSystem s;
    s.mechanism = "piezoelectric";
    s.electricalState = "voltage";
    s.mass = mass;
    s.stiffness = stiffness;
    s.structuralDamping = damping;
    if (load.shorted() && load.linear()) {
        s.coupling = Eigen::MatrixXd::Zero(n, 0);  // V = 0: no electrical state
    } else {
        s.coupling = theta;
        s.storage = Eigen::MatrixXd::Constant(1, 1, capacitance + (load.linear() ? load.loadCapacitance() : 0.0));
        s.usefulLoss = Eigen::MatrixXd::Constant(1, 1, load.linear() ? load.conductance() : 0.0);
        s.otherLoss = Eigen::MatrixXd::Zero(1, 1);
    }
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    return s;
}

Result<TransductionSystem> electromagneticTransduction(double mass, double stiffness, double damping, double forceFactor, double inductance,
                                                       double coilResistance, double loadResistance)
{
    using R = Result<TransductionSystem>;
    if (!(coilResistance >= 0.0) || !(loadResistance >= 0.0) || !(coilResistance + loadResistance > 0.0))
        return R::failure("the generator's circuit needs resistance (a coil or a load)");
    TransductionSystem s;
    s.mechanism = "electromagnetic";
    s.electricalState = "current";
    s.mass = Eigen::VectorXd::Constant(1, mass);
    s.stiffness = Eigen::VectorXd::Constant(1, stiffness);
    s.structuralDamping = Eigen::VectorXd::Constant(1, damping);
    // m x'' + c x' + k x + B l i = f;  L i' + (R_c + R_l) i = B l x'.
    s.coupling = Eigen::MatrixXd::Constant(1, 1, forceFactor);
    s.storage = Eigen::MatrixXd::Constant(1, 1, inductance);
    s.usefulLoss = Eigen::MatrixXd::Constant(1, 1, loadResistance);
    s.otherLoss = Eigen::MatrixXd::Constant(1, 1, coilResistance);
    if (Status v = s.validate(); !v)
        return R::failure(v.message());
    return s;
}

}  // namespace resonant::conversion
