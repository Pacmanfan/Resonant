#include "coupling/ElectricBellValidation.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

BellValidationCheck check(const char* id, const char* title, const char* kind, const std::string& reference, double expected, double computed,
                          const char* unit, double tolerance)
{
    BellValidationCheck c;
    c.id = id;
    c.title = title;
    c.kind = kind;
    c.reference = reference;
    c.expected = expected;
    c.computed = computed;
    c.unit = unit;
    c.tolerance = tolerance;
    c.error = expected != 0.0 ? std::abs(computed - expected) / std::abs(expected) : std::abs(computed);
    c.passed = std::isfinite(c.error) && c.error <= tolerance;
    return c;
}

BellValidationCheck skipped(const char* id, const char* title, const char* kind, const std::string& why)
{
    BellValidationCheck c;
    c.id = id;
    c.title = title;
    c.kind = kind;
    c.applicable = false;
    c.note = why;
    return c;
}

}  // namespace

json BellValidationCheck::toJson() const
{
    json j = {{"id", id}, {"title", title}, {"kind", kind}, {"applicable", applicable}, {"note", note}};
    if (applicable) {
        j["reference"] = reference;
        j["expected"] = expected;
        j["computed"] = computed;
        j["unit"] = unit;
        j["error"] = error;
        j["tolerance"] = tolerance;
        j["passed"] = passed;
    }
    return j;
}

json BellValidation::toJson() const
{
    json list = json::array();
    for (const auto& c : checks)
        list.push_back(c.toJson());
    return {{"valid", valid}, {"passed", passed}, {"failed", failed}, {"notApplicable", notApplicable}, {"summary", summary}, {"checks", list}};
}

Result<BellValidation> validateBell(const ElectricBellSystem& system, const BellValidationOptions& options)
{
    using R = Result<BellValidation>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    auto description = describeBell(system);
    if (!description.ok())
        return R::failure(description.message());
    const mechanics::HarvesterModel& m = description.value().model;
    BellValidation out;
    const bool linear = system.circuit.kind != "rectifier-storage";
    const bool resistive = system.circuit.kind == "resistive" || system.circuit.kind == "resistive-capacitive";

    // A linear copy of the design for the checks that need one.
    ElectricBellSystem design = system;
    if (!linear) {
        design.circuit.kind = "resistive";
        out.checks.push_back(skipped("rectifier", "The rectifier", "analytical",
                                     "the frequency-domain checks use the rectifier's load resistor alone; the rectifier itself is checked by its energy balance in each transient"));
    }
    const double f = design.source.frequency, w = 2.0 * kPi * f;
    auto solved = solveBellHarmonic(design);
    if (!solved.ok())
        return R::failure(solved.message());
    const BellHarmonicResult& r = solved.value();
    const double radiation = r.radiation.resistance;
    const double load = design.circuit.kind == "resistive" || design.circuit.kind == "resistive-capacitive" ? 1.0 / design.circuit.resistance : 0.0;
    const double extraC = design.circuit.kind == "capacitive" || design.circuit.kind == "resistive-capacitive" ? design.circuit.capacitance : 0.0;

    // 1. The forced response against the scalar closed form of one mode.
    {
        Complex x;
        if (design.circuit.kind == "short") {
            x = r.forces[0] / (m.stiffness - w * w * m.mass + kJ * w * (m.damping + radiation));
        } else {
            const Complex y = kJ * w * (m.capacitance + extraC) + load;
            x = r.forces[0] / (m.stiffness - w * w * m.mass + kJ * w * (m.damping + radiation) + kJ * w * m.theta * m.theta / y);
        }
        out.checks.push_back(check("forced-response", "Forced response of the coupled resonator", "analytical",
                                   "x = F / (k - w^2 m + j w (c + R_rad) + j w theta^2 / (j w C + 1/R)), written out as a scalar formula", std::abs(x),
                                   std::abs(r.tipDisplacement), "m", 1e-9));
    }
    // 1b. The damped harmonic oscillator: the free decay of the design's resonator (short
    // circuit, its structural and radiation damping), integrated in time, against the closed
    // form. N damped periods apart the energy falls by exactly e^{-2 zeta omega_n N T_d}.
    if (options.transients) {
        const double c = m.damping + radiation;
        const double wn = std::sqrt(m.stiffness / m.mass), zeta = c / (2.0 * std::sqrt(m.stiffness * m.mass));
        if (zeta < 0.5) {
            ElectricBellSystem free = design;
            free.circuit.kind = "short";
            Eigen::VectorXd mass = Eigen::VectorXd::Constant(1, m.mass), stiffness = Eigen::VectorXd::Constant(1, m.stiffness),
                            damping = Eigen::VectorXd::Constant(1, c), theta = Eigen::VectorXd::Constant(1, m.theta);
            auto ts = conversion::piezoelectricTransduction(mass, stiffness, damping, theta, m.capacitance, bellCircuit(free));
            if (!ts.ok())
                return R::failure(ts.message());
            const double td = 2.0 * kPi / (wn * std::sqrt(1.0 - zeta * zeta));
            const int periods = std::clamp(int(std::lround(1.0 / (4.0 * kPi * zeta))), 4, 200);  // about one e-fold of the energy
            const int perPeriod = 400, start = 5;
            conversion::TransientOptions o;
            o.step = td / perPeriod;
            o.duration = (start + periods + 1) * td;
            auto kick = [&](double t, Eigen::VectorXd& f) { f[0] = t < 0.5 * td ? std::abs(r.forces[0]) * std::sin(wn * t) : 0.0; };
            auto run = conversion::solveTransient(ts.value(), kick, o);
            if (!run.ok())
                return R::failure(run.message());
            const auto& samples = run.value().samples;
            auto energyAt = [&](int index) { return samples[size_t(index)].kinetic + samples[size_t(index)].elastic; };
            const int i0 = start * perPeriod, i1 = (start + periods) * perPeriod;
            if (size_t(i1) < samples.size() && energyAt(i0) > 0.0) {
                BellValidationCheck d = check("damped-oscillator", "Free decay of the damped resonator", "analytical",
                                              "E(t + N T_d) / E(t) = exp(-2 zeta omega_n N T_d) for the design's m, k and c (structural and radiation damping), N = " +
                                                  std::to_string(periods),
                                              std::exp(-2.0 * zeta * wn * periods * td), energyAt(i1) / energyAt(i0), "", 1e-6);
                d.note = "fourth-order Runge-Kutta at " + std::to_string(perPeriod) + " steps per period; zeta = " + std::to_string(zeta);
                out.checks.push_back(d);
            }
        } else {
            out.checks.push_back(skipped("damped-oscillator", "Free decay of the damped resonator", "analytical",
                                         "the resonator is too strongly damped (zeta >= 0.5) for a decay over several periods"));
        }
    }
    // 2. Charge and voltage against the constitutive relations of the transducer.
    {
        ElectricBellSystem shorted = design, open = design;
        shorted.circuit.kind = "short";
        open.circuit.kind = "open";
        auto s = solveBellHarmonic(shorted), o = solveBellHarmonic(open);
        if (!s.ok() || !o.ok())
            return R::failure(s.ok() ? o.message() : s.message());
        out.checks.push_back(check("charge-generation", "Charge on shorted electrodes", "analytical", "Q = theta x (the direct effect at zero field)",
                                   std::abs(m.theta * s.value().tipDisplacement), std::abs(s.value().charge), "C", 1e-9));
        out.checks.push_back(check("open-circuit-voltage", "Open-circuit voltage", "analytical", "V = theta x / C (no charge leaves the electrodes)",
                                   std::abs(m.theta * o.value().tipDisplacement) / m.capacitance, std::abs(o.value().voltage), "V", 1e-9));
        // The stiffening of the open circuit: the resonance ratio sqrt(1 + k^2), located on the two responses.
        auto peak = [&](const ElectricBellSystem& sys, double centre) {
            const double g = (std::sqrt(5.0) - 1.0) / 2.0;
            double a = 0.97 * centre, b = 1.03 * centre;
            auto amp = [&](double ff) {
                BellSolveOptions quiet;
                quiet.radiation = false;
                auto q = solveBellHarmonic(sys, ff, quiet);
                return q.ok() ? std::abs(q.value().tipDisplacement) : 0.0;
            };
            double x1 = b - g * (b - a), x2 = a + g * (b - a), f1 = amp(x1), f2 = amp(x2);
            for (int i = 0; i < 60; ++i) {
                if (f1 > f2) {
                    b = x2;
                    x2 = x1;
                    f2 = f1;
                    x1 = b - g * (b - a);
                    f1 = amp(x1);
                } else {
                    a = x1;
                    x1 = x2;
                    f1 = f2;
                    x2 = a + g * (b - a);
                    f2 = amp(x2);
                }
            }
            return 0.5 * (a + b);
        };
        const double zeta = m.dampingRatio;
        const double ratio = peak(open, m.openCircuitHz) / peak(shorted, m.shortCircuitHz);
        // Damped peaks sit at f_n sqrt(1 - 2 zeta_n^2); the open circuit's damping ratio is smaller by sqrt(1 + k^2).
        const double expected = std::sqrt(1.0 + m.couplingSquared) * std::sqrt((1.0 - 2.0 * zeta * zeta / (1.0 + m.couplingSquared)) / (1.0 - 2.0 * zeta * zeta));
        out.checks.push_back(check("open-short-resonance", "Open- against short-circuit resonance", "analytical",
                                   "f_oc / f_sc = sqrt(1 + k^2), with the damped peaks' corrections", expected, ratio, "", 1e-5));
    }
    // 3. The power in the resistor.
    if (resistive)
        out.checks.push_back(check("load-power", "Power in the load resistor", "analytical", "P = |V|^2 / (2 R), against the coupling power 1/2 Re(v* theta V)",
                                   r.transferredPower, r.loadPower, "W", 1e-9));
    else
        out.checks.push_back(skipped("load-power", "Power in the load resistor", "analytical", "the circuit has no resistor"));
    // 4. Load and radiation together: the largest absorption cross-section of a simple source.
    if (r.radiation.resistance > 0.0) {
        const double lambda = design.medium.soundSpeed / f;
        const double crossSection = lambda * lambda / ((design.resonator.mounting == "baffle" ? 2.0 : 4.0) * kPi);
        // With the uniform-pressure force, so that the identity is exact: |F|^2 / (8 R_rad) = I sigma.
        const double absorbed = std::norm(r.load.uniformGeneralizedForce) / (8.0 * r.radiation.resistance);
        const double intensity = std::norm(r.load.centrePressure) / (2.0 * design.medium.impedance());
        out.checks.push_back(check("absorption-cross-section", "Reciprocity of load and radiation", "independent",
                                   "a matched resonator absorbs I lambda^2 / (2 pi) in a baffle, / (4 pi) in free space: from the separately computed force and radiation resistance",
                                   intensity * crossSection, absorbed, "W", 1e-9));
    } else {
        out.checks.push_back(skipped("absorption-cross-section", "Reciprocity of load and radiation", "independent",
                                     "the face is not short against the wavelength at this frequency: no simple-source resistance"));
    }
    // 5. Energy conservation of the harmonic solution, through the existing chain evaluation.
    {
        const double residual = r.inputPower - r.radiatedPower - r.structuralLoss - r.loadPower;
        BellValidationCheck c = check("harmonic-balance", "Energy balance of the steady state", "conservation",
                                      "input = radiated + structural loss + load, each from its own formula", 0.0,
                                      r.inputPower > 0.0 ? residual / r.inputPower : 0.0, "", 1e-9);
        c.passed = c.passed && r.verified;
        out.checks.push_back(c);
    }
    // 6. Coupling convergence: the partitioned iteration against the direct solve.
    if (design.circuit.kind != "short") {
        Eigen::VectorXd mass = Eigen::VectorXd::Constant(1, m.mass), stiffness = Eigen::VectorXd::Constant(1, m.stiffness),
                        damping = Eigen::VectorXd::Constant(1, m.damping + radiation), theta = Eigen::VectorXd::Constant(1, m.theta);
        auto ts = conversion::piezoelectricTransduction(mass, stiffness, damping, theta, m.capacitance, bellCircuit(design));
        if (!ts.ok())
            return R::failure(ts.message());
        conversion::PartitionedOptions po;
        po.aitken = true;
        po.relaxation = 0.3;
        po.maxIterations = 500;
        const Eigen::VectorXcd force = Eigen::VectorXcd::Constant(1, r.forces[0]);
        auto staggered = conversion::solveHarmonicPartitioned(ts.value(), force, f, po, false);
        if (!staggered.ok())
            return R::failure(staggered.message());
        if (staggered.value().converged) {
            BellValidationCheck c = check("coupling-convergence", "Partitioned against direct coupling", "independent",
                                          "a staggered iteration between structure and circuit (Aitken relaxation), converged to 1e-10", std::abs(r.tipDisplacement),
                                          std::abs(staggered.value().solution.displacement[0]), "m", 1e-7);
            c.note = std::to_string(staggered.value().iterations) + " iterations; the plain iteration's spectral radius is " +
                     std::to_string(staggered.value().spectralRadius) + (staggered.value().spectralRadius > 1.0 ? " (it would diverge unrelaxed)" : "");
            out.checks.push_back(c);
        } else {
            BellValidationCheck c = check("coupling-convergence", "Partitioned against direct coupling", "independent",
                                          "a staggered iteration between structure and circuit (Aitken relaxation)", std::abs(r.tipDisplacement), 0.0, "m", 1e-7);
            c.passed = false;
            c.note = "the partitioned iteration did not converge in " + std::to_string(staggered.value().iterations) + " iterations";
            out.checks.push_back(c);
        }
    } else {
        out.checks.push_back(skipped("coupling-convergence", "Partitioned against direct coupling", "independent", "a short circuit has no electrical state to couple"));
    }
    // 6b. Spatial resolution: the quadrature of the pressure over the face, refined twofold
    // in each direction. The reduced-order and modal resonators have no mesh.
    {
        BellSolveOptions fine;
        fine.pointsAlong = 2 * fine.pointsAlong;
        fine.pointsAcross = 2 * fine.pointsAcross;
        auto refined = solveBellHarmonic(design, 0.0, fine);
        if (!refined.ok())
            return R::failure(refined.message());
        BellValidationCheck c = check("face-quadrature", "Spatial resolution of the face's load", "convergence",
                                      "the tip response with the pressure integrated on twice as many points in each direction", std::abs(refined.value().tipDisplacement),
                                      std::abs(r.tipDisplacement), "m", 1e-6);
        c.note = std::to_string(BellSolveOptions{}.pointsAlong) + " x " + std::to_string(BellSolveOptions{}.pointsAcross) + " against " +
                 std::to_string(fine.pointsAlong) + " x " + std::to_string(fine.pointsAcross) + " Gauss points";
        out.checks.push_back(c);
        out.checks.push_back(skipped("mesh-resolution", "Mesh refinement of the resonator", "convergence",
                                     "the reduced-order and modal resonators have no mesh; the spatially resolved resonator is compared with them separately"));
    }
    // 7. Modal truncation: the tip response at the drive frequency with 1 .. n modes.
    {
        std::vector<double> tips;
        for (int count = 1; count <= std::max(2, options.modes); ++count) {
            BellSolveOptions o;
            o.fidelity = BellFidelity::Modal;
            o.modes = count;
            auto s = solveBellHarmonic(design, 0.0, o);
            if (!s.ok())
                return R::failure(s.message());
            tips.push_back(std::abs(s.value().tipDisplacement));
        }
        const double last = tips.back(), before = tips[tips.size() - 2];
        BellValidationCheck c = check("modal-truncation", "Modal truncation", "convergence",
                                      "the tip response with n modes against n - 1 modes (n = " + std::to_string(tips.size()) + ")", before, last, "m", 1e-2);
        auto um = [](double metres) {
            std::ostringstream o;
            o << std::setprecision(4) << metres * 1e6 << " um";
            return o.str();
        };
        c.note = "one mode: " + um(tips.front()) + "; the lumped model: " + um(std::abs(r.tipDisplacement)) +
                 " (the two resonate at slightly different frequencies, so at a fixed drive they differ by their detuning)";
        out.checks.push_back(c);
    }
    // 8-10. Time domain: the transient against the harmonic solution, its balance, and its order.
    if (options.transients) {
        ElectricBellSystem steady = design;
        steady.source.waveform = "harmonic";
        steady.source.duration = 0.0;
        steady.source.endFrequency = 0.0;
        if (steady.medium.attenuation != 0.0) {
            out.checks.push_back(skipped("time-against-frequency", "Time domain against frequency domain", "independent",
                                         "a transient field needs a lossless medium"));
        } else {
            // Long enough for the start to decay to 1e-5: zeta_total omega t = 11.5.
            const double zetaTotal = (m.damping + radiation) / (2.0 * std::sqrt(m.stiffness * m.mass));
            const double settle = 11.5 / (zetaTotal * 2.0 * kPi * m.shortCircuitHz);
            BellTransientOptions to;
            to.duration = std::min(settle, 20.0) + 0.5 / f;
            to.stepsPerPeriod = 100;
            to.samples = 200000;
            auto fine = solveBellTransient(steady, to);
            to.stepsPerPeriod = 50;
            auto coarse = solveBellTransient(steady, to);
            if (!fine.ok() || !coarse.ok())
                return R::failure(fine.ok() ? coarse.message() : fine.message());
            auto envelope = [&](const BellTransientResult& t) {
                double a = 0.0;
                for (const auto& p : t.samples)
                    if (p.time > t.duration - 2.0 / f)
                        a = std::max(a, std::abs(p.tipDisplacement));
                return a;
            };
            out.checks.push_back(check("time-against-frequency", "Time domain against frequency domain", "independent",
                                       "the steady amplitude of the Runge-Kutta transient against the harmonic solution", std::abs(r.tipDisplacement),
                                       envelope(fine.value()), "m", 2e-3));
            BellValidationCheck balance = check("transient-balance", "Energy balance of the transient", "conservation",
                                                "work = radiated + structural loss + load + stored, each integrated separately", 0.0,
                                                fine.value().relativeResidual, "", 1e-6);
            balance.passed = balance.passed && fine.value().balanced;
            out.checks.push_back(balance);
            const double ratio = fine.value().maxResidual > 0.0 ? coarse.value().maxResidual / fine.value().maxResidual : 0.0;
            BellValidationCheck order = check("time-step-refinement", "Time-step refinement", "convergence",
                                              "halving the step divides the energy residual by 2^4 or more (a fourth-order scheme)", 16.0, ratio, "", 1.0);
            order.passed = ratio >= 12.0;
            order.error = 0.0;
            order.note = "observed order " + std::to_string(ratio > 0.0 ? std::log2(ratio) : 0.0);
            out.checks.push_back(order);
        }
        if (!linear) {
            BellTransientOptions to;
            to.duration = 40.0 / f;
            to.stepsPerPeriod = 2000;
            to.samples = 4000;
            to.energyTolerance = 1e-2;
            auto rect = solveBellTransient(system, to);
            if (!rect.ok())
                return R::failure(rect.message());
            BellValidationCheck c = check("rectifier-balance", "Energy balance with the rectifier", "conservation",
                                          "work = losses + load + diodes + stored, to the switching resolution", 0.0, rect.value().relativeResidual, "", 1e-2);
            out.checks.push_back(c);
        }
    }
    for (const auto& c : out.checks) {
        if (!c.applicable)
            ++out.notApplicable;
        else if (c.passed)
            ++out.passed;
        else
            ++out.failed;
    }
    out.valid = out.failed == 0;
    out.summary = std::to_string(out.passed) + " of " + std::to_string(out.passed + out.failed) + " checks passed" +
                  (out.notApplicable ? ", " + std::to_string(out.notApplicable) + " not applicable" : "") +
                  (out.valid ? "" : ": the design's results are not validated");
    return out;
}

}  // namespace resonant::coupling
