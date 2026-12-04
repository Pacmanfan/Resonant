#include "coupling/ComputingIntegrity.h"

#include "computing/ComputingDesign.h"
#include "coupling/ComputingProgrammable.h"
#include "fdtd/FdtdGrid.h"
#include "oscillators/TransferMatrix.h"
#include "simulation/Job.h"

#include <Eigen/Eigenvalues>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kRk4Limit = 2.785;  // |omega dt| on the imaginary axis where RK4 stops being stable

bool finite(double v) { return std::isfinite(v); }

IntegrityCheck check(const char* id, const char* title, const std::string& status, const std::string& method, const std::string& statement,
                     double value = std::numeric_limits<double>::quiet_NaN(), double limit = std::numeric_limits<double>::quiet_NaN(),
                     const std::string& unit = {})
{
    IntegrityCheck c;
    c.id = id;
    c.title = title;
    c.status = status;
    c.method = method;
    c.statement = statement;
    c.value = value;
    c.limit = limit;
    c.unit = unit;
    return c;
}

std::string number(double v)
{
    char b[64];
    std::snprintf(b, sizeof b, "%.4g", v);
    return b;
}

// The first harmonic a cos(w t) + b sin(w t) of the samples in [t0, end] by least squares (with a constant).
std::complex<double> toneOf(const std::vector<double>& t, const std::vector<double>& x, double omega, double t0)
{
    Eigen::Matrix3d A = Eigen::Matrix3d::Zero();
    Eigen::Vector3d y = Eigen::Vector3d::Zero();
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] < t0)
            continue;
        const Eigen::Vector3d r(std::cos(omega * t[i]), std::sin(omega * t[i]), 1.0);
        A += r * r.transpose();
        y += r * x[i];
    }
    const Eigen::Vector3d s = A.ldlt().solve(y);
    // x = Re{X e^{j w t}} = Re(X) cos - Im(X) sin.
    return {s(0), -s(1)};
}

// A parameter as a number in SI units: a plain number, or {"value", "unit"}.
double siOf(const json& v)
{
    if (v.is_number())
        return v.get<double>();
    if (v.is_object() && v.contains("value") && v["value"].is_number()) {
        computing::Quantity q;
        q.value = v["value"].get<double>();
        q.unit = v.value("unit", std::string("1"));
        auto s = q.si();
        return s ? s.value() : 0.0;
    }
    return 0.0;
}

// The largest characteristic length of a lumped acoustic network's parts (cavities, necks), m.
double acousticSize(const computing::PhysicalComputingDevice& device)
{
    double d = 0.0;
    for (const auto& n : device.network.nodes) {
        if (n.parameters.contains("volume"))
            d = std::max(d, std::cbrt(siOf(n.parameters["volume"])));
        for (const char* key : {"neckLength", "length"})
            if (n.parameters.contains(key))
                d = std::max(d, siOf(n.parameters[key]));
    }
    for (const auto& c : device.network.couplings)
        if (c.parameters.contains("length"))
            d = std::max(d, siOf(c.parameters["length"]));
    return d;
}

}  // namespace

json IntegrityCheck::toJson() const
{
    json j = {{"id", id}, {"title", title}, {"status", status}, {"method", method}, {"statement", statement}};
    if (finite(value))
        j["value"] = value;
    if (finite(limit))
        j["limit"] = limit;
    if (!unit.empty())
        j["unit"] = unit;
    return j;
}

const std::vector<std::string>& integrityCheckIds()
{
    static const std::vector<std::string> ids = {"solver-convergence", "time-step-stability", "frequency-resolution", "boundary-condition",
                                                 "mesh-discretization", "numerical-dispersion", "energy-conservation", "phase-accuracy",
                                                 "coupling-stability", "transient-settling", "sampling-aliasing", "material-state-validity"};
    return ids;
}

std::string fidelityLabel(const computing::ComputationRecord& record)
{
    std::string s = std::string(computing::toString(record.computation)) + " computation; " + std::string(computing::toString(record.label)) + " data";
    if (!record.modelFidelity.empty())
        s += "; model fidelity " + record.modelFidelity;
    return s;
}

Result<json> checkNumericalIntegrity(const computing::PhysicalComputingDesign& source, std::string_view configurationId, const IntegrityOptions& options,
                                     const fpcm::Workspace* workspace, JobContext* context)
{
    using R = Result<json>;
    auto normalized = computing::normalizeDesign(source);
    if (!normalized)
        return R::failure(normalized.message());
    computing::PhysicalComputingDesign design = normalized.take();
    const computing::Configuration* cfg = design.configuration(configurationId);
    if (!cfg)
        return R::failure("the design has no configuration '" + std::string(configurationId) + "'");
    const std::string configuration(configurationId);
    std::vector<IntegrityCheck> checks;
    json material = json();
    const bool programmed = !cfg->materialStates.empty();
    if (programmed) {
        if (!workspace)
            return R::failure(configuration + ": a programmed configuration's network is computed from its materials: the materials' workspace is needed");
        auto resolved = resolveMaterialConfiguration(design, *workspace, 0.0);
        if (!resolved)
            return R::failure(resolved.message());
        if (resolved.value().unresolved.contains(configuration)) {
            if (!(options.frequencyHz > 0.0))
                return R::failure(configuration + ": its material state is frequency dependent (" +
                                  resolved.value().unresolved[configuration].get<std::string>() + "): give the frequency of the check");
            resolved = resolveMaterialConfiguration(design, *workspace, options.frequencyHz);
            if (!resolved)
                return R::failure(resolved.message());
        }
        material = resolved.value().materials.value(configuration, json());
        design = resolved.value().design;
    }
    auto built = buildComputingModel(design, configuration, options.model);
    if (!built)
        return R::failure(built.message());
    const ComputingModel& m = built.value();
    const computing::PhysicalComputingDevice* device = design.device(m.device);
    const bool lumped = m.backend == "mechanical.lumped-network" || m.backend == "acoustic.helmholtz-network";
    const bool fdtd = m.backend == "acoustic.fdtd";

    // The modes of a lumped model: frequencies, decay, the narrowest bandwidth, the slowest decay.
    std::vector<oscillators::NetworkMode> modes;
    if (lumped) {
        auto md = computingModes(m);
        if (!md)
            return R::failure(md.message());
        modes = md.take();
    }
    double fLow = 0.0, fHigh = 0.0, slowest = std::numeric_limits<double>::infinity(), narrowest = std::numeric_limits<double>::infinity();
    bool growing = false, undamped = false;
    for (const auto& md : modes) {
        fLow = fLow > 0.0 ? std::min(fLow, md.undampedHz) : md.undampedHz;
        fHigh = std::max(fHigh, md.undampedHz);
        if (md.decayRate < -1e-12 * 2.0 * kPi * md.undampedHz)
            growing = true;
        if (md.decayRate <= 1e-12 * 2.0 * kPi * md.undampedHz)
            undamped = true;
        else
            slowest = std::min(slowest, md.decayRate);
        narrowest = std::min(narrowest, md.decayRate / kPi);  // half-power bandwidth, Hz
    }
    const double tone = options.frequencyHz > 0.0 ? options.frequencyHz : fLow;
    double top = std::max(tone, fHigh);
    for (double f : options.frequenciesHz)
        top = std::max(top, f);
    double fs = options.sampleRateHz;
    if (!(fs > 0.0))
        for (const auto& r : design.readouts)
            if (r.device == m.device && r.sampling.contains("rate") && r.sampling["rate"].is_number())
                fs = std::max(fs, r.sampling["rate"].get<double>());

    // --- time domain: a tone at the input, integrated at a step and at half of it ------------------
    struct ToneRun {
        bool done = false;
        std::string why;
        double dt = 0.0, residual = 0.0;
        std::complex<double> amplitude;
    };
    std::complex<double> phasor;
    ToneRun coarse, fine;
    const double settling = slowest < std::numeric_limits<double>::infinity() ? std::log(1.0 / options.settlingTolerance) / slowest : 0.0;
    if (lumped && !undamped && !growing && tone > 0.0 && !m.inputs.empty() && settling <= options.maximumDuration) {
        // The coordinate the first input moves most, its phasor from the frequency-domain solution of the same
        // (frozen-resistance) network the integrator steps.
        oscillators::TransferSpec spec = m.spec;
        spec.damping = nullptr;
        auto tm = oscillators::transferMatrix(m.network, spec, {tone});
        if (!tm)
            return R::failure(tm.message());
        const Eigen::MatrixXcd& Q = tm.value().front().Q;
        Eigen::Index coordinate = 0;
        Q.col(0).cwiseAbs().maxCoeff(&coordinate);
        phasor = Q(coordinate, 0);
        const double omega = 2.0 * kPi * tone, periods = 20.0;
        const double duration = settling + periods / tone;
        for (int k = 0; k < 2; ++k) {
            ToneRun& run = k == 0 ? coarse : fine;
            if (context && context->cancelRequested())
                return R::failure("cancelled");
            oscillators::TransientOptions o;
            o.duration = duration;
            o.dt = 1.0 / (200.0 * top) / (k == 0 ? 1.0 : 2.0);
            o.samples = static_cast<int>(std::ceil(duration * tone * 64.0)) + 1;
            const Eigen::VectorXd b = m.spec.B.col(0);
            o.force = [b, omega](double t) {
                std::vector<double> f(static_cast<size_t>(b.size()));
                for (Eigen::Index i = 0; i < b.size(); ++i)
                    f[static_cast<size_t>(i)] = b(i) * std::cos(omega * t);
                return f;
            };
            auto rec = oscillators::integrate(m.network, o, context);
            if (!rec) {
                run.why = rec.message();
                continue;
            }
            run.done = true;
            run.dt = rec.value().dt;
            run.residual = rec.value().residual;
            run.amplitude = toneOf(rec.value().time, rec.value().displacement[static_cast<size_t>(coordinate)], omega, duration - periods / tone);
        }
    }
    const bool timeDomain = coarse.done && fine.done && std::abs(phasor) > 0.0;
    const std::string timeWhy = !lumped ? "the " + m.backend + " model is solved in the frequency domain; it has no time step"
                                : undamped ? "an undamped mode never settles: a steady tone cannot be read from the transient"
                                : growing  ? "a mode grows: the network is unstable"
                                : !(tone > 0.0) ? "no frequency to drive the network at"
                                : settling > options.maximumDuration
                                    ? "the slowest mode needs " + number(settling) + " s to settle, more than the check's " + number(options.maximumDuration) + " s"
                                    : (coarse.why.empty() ? fine.why : coarse.why);

    // 1 solver convergence
    if (timeDomain) {
        const double change = std::abs(coarse.amplitude - fine.amplitude) / std::abs(fine.amplitude);
        checks.push_back(check("solver-convergence", "Solver convergence", change <= 1e-6 ? "verified" : "failed",
                               "the tone's amplitude integrated at dt = " + number(coarse.dt) + " s and at dt / 2 (fourth-order Runge-Kutta)",
                               "the relative change between the two steps; the frequency-domain solution is a direct linear solve", change, 1e-6));
    } else {
        checks.push_back(check("solver-convergence", "Solver convergence", lumped ? "not-evaluated" : "not-applicable",
                               lumped ? "a tone integrated at two steps" : "a direct frequency-domain solution", timeWhy));
    }
    // 2 time-step stability
    if (timeDomain) {
        const double ratio = 2.0 * kPi * fHigh * coarse.dt / kRk4Limit;
        checks.push_back(check("time-step-stability", "Time-step stability", ratio <= 0.5 ? "verified" : "failed",
                               "omega_max dt against the RK4 stability limit 2.785 on the imaginary axis",
                               "the fraction of the stability limit the step uses", ratio, 0.5));
    } else {
        checks.push_back(check("time-step-stability", "Time-step stability", lumped ? "not-evaluated" : "not-applicable", "omega_max dt against the method's limit", timeWhy));
    }
    // 3 frequency resolution
    if (options.frequenciesHz.size() >= 2 && lumped && narrowest < std::numeric_limits<double>::infinity()) {
        std::vector<double> f = options.frequenciesHz;
        std::sort(f.begin(), f.end());
        double spacing = 0.0;
        for (size_t i = 1; i < f.size(); ++i)
            spacing = std::max(spacing, f[i] - f[i - 1]);
        const double points = spacing > 0.0 ? narrowest / spacing : 0.0;
        checks.push_back(check("frequency-resolution", "Frequency resolution", points >= 3.0 ? "verified" : "failed",
                               "the grid's largest spacing against the narrowest half-power bandwidth (decay / pi)",
                               points >= 3.0 ? "every resonance is resolved by at least three points per bandwidth"
                                             : "the grid can miss or flatten the narrowest resonance: refine it",
                               points, 3.0, "points per bandwidth"));
    } else {
        checks.push_back(check("frequency-resolution", "Frequency resolution", "not-applicable", "the grid's spacing against the narrowest bandwidth",
                               options.frequenciesHz.size() < 2 ? "no frequency grid was given to check" : "the model has no resonance whose bandwidth a grid must resolve"));
    }
    // 4 boundary conditions
    if (m.backend == "mechanical.lumped-network") {
        checks.push_back(check("boundary-condition", "Boundary-condition validity", "not-applicable", "-",
                               "a lumped mechanical network has no spatial boundary: its supports are its grounded springs and dampers"));
    } else if (m.backend == "acoustic.helmholtz-network") {
        const double size = device ? acousticSize(*device) : 0.0;
        const double kd = 2.0 * kPi * top / m.medium.soundSpeed * size;
        checks.push_back(check("boundary-condition", "Boundary-condition validity", size > 0.0 ? (kd <= 0.5 ? "verified" : "failed") : "not-evaluated",
                               "k D at the highest frequency, D the largest cavity (cube root of its volume) or neck length",
                               kd <= 0.5 ? "the cavities and necks are small against the wavelength: the lumped (uniform-pressure) model holds"
                                         : "a part is not small against the wavelength: the lumped model's walls and necks are outside their range",
                               kd, 0.5));
    } else if (m.backend == "acoustic.free-field") {
        checks.push_back(check("boundary-condition", "Boundary-condition validity", "assumed", "-",
                               "the free field - no reflecting surface - is the model's stated assumption; it is not verified against a bounded space"));
    } else {
        checks.push_back(check("boundary-condition", "Boundary-condition validity", "assumed", "-",
                               "absorbing boundaries close the FDTD grid; their residual reflection is not quantified by this check"));
    }
    // 5, 6 mesh and dispersion (the FDTD only)
    if (fdtd) {
        const double frequency = top > 0.0 ? top : tone;
        if (frequency > 0.0) {
            const double ppw = m.fdtdCellSize > 0.0 ? m.medium.soundSpeed / (frequency * m.fdtdCellSize) : m.fdtdPointsPerWavelength;
            checks.push_back(check("mesh-discretization", "Mesh discretization", ppw >= 10.0 ? "verified" : "failed",
                                   "cells per wavelength at the highest frequency", "at least ten cells per wavelength", ppw, 10.0, "cells"));
            const double courant = 0.95 / std::sqrt(3.0);
            const double error = std::abs(1.0 - fdtd::axialPhaseVelocityRatio(ppw, courant));
            checks.push_back(check("numerical-dispersion", "Numerical dispersion", error <= 0.01 ? "verified" : "failed",
                                   "the Yee scheme's axial phase-velocity error at that resolution (the worst direction)",
                                   "the phase velocity is slower than the medium's by this fraction along a grid axis", error, 0.01));
        } else {
            for (const char* id : {"mesh-discretization", "numerical-dispersion"})
                checks.push_back(check(id, id, "not-evaluated", "-", "no frequency was given to check the grid at"));
        }
    } else {
        checks.push_back(check("mesh-discretization", "Mesh discretization", "not-applicable", "-", "the " + m.backend + " model has no mesh"));
        checks.push_back(check("numerical-dispersion", "Numerical dispersion", "not-applicable", "-",
                               "the " + m.backend + " model is solved without a spatial grid: it has no numerical dispersion"));
    }
    // 7 energy conservation
    {
        double balance = std::numeric_limits<double>::quiet_NaN();
        std::string why;
        if (tone > 0.0 && !m.inputs.empty() && lumped) {
            computing::HarmonicSet in;
            in.frequencyHz = tone;
            in.channels.push_back({m.inputs.front(), {1.0, 0.0}});
            auto h = computingHarmonic(m, in, context);
            if (h)
                balance = h.value().balanceResidual;
            else
                why = h.message();
        }
        const double ledger = timeDomain ? fine.residual : std::numeric_limits<double>::quiet_NaN();
        const double worst = std::max(finite(balance) ? balance : 0.0, finite(ledger) ? ledger : 0.0);
        if (finite(balance) || finite(ledger))
            checks.push_back(check("energy-conservation", "Energy conservation", worst <= 1e-6 ? "verified" : "failed",
                                   std::string("the harmonic power balance (supplied against dissipated)") + (finite(ledger) ? " and the integrated ledger" : ""),
                                   "harmonic residual " + (finite(balance) ? number(balance) : std::string("-")) + ", ledger residual " +
                                       (finite(ledger) ? number(ledger) : std::string("-")),
                                   worst, 1e-6));
        else
            checks.push_back(check("energy-conservation", "Energy conservation", lumped ? "not-evaluated" : "not-applicable", "the power balance",
                                   !why.empty() ? why
                                   : fdtd       ? "the FDTD run's own balance is reported by the full-wave check, not here"
                                   : !lumped    ? "the free field's radiated power is computed from the supplied source strengths: equal by construction, not a check"
                                                : "no frequency to evaluate it at"));
    }
    // 8 phase accuracy
    if (timeDomain) {
        const double phase = std::abs(std::arg(fine.amplitude / phasor));
        const double amplitude = std::abs(std::abs(fine.amplitude) / std::abs(phasor) - 1.0);
        checks.push_back(check("phase-accuracy", "Phase accuracy", phase <= 1e-3 && amplitude <= 1e-3 ? "verified" : "failed",
                               "the steady tone in time against the frequency-domain phasor of the same network",
                               "phase error " + number(phase) + " rad, amplitude error " + number(amplitude), phase, 1e-3, "rad"));
    } else {
        checks.push_back(check("phase-accuracy", "Phase accuracy", lumped ? "not-evaluated" : "not-applicable", "time against phasor",
                               lumped ? timeWhy : "the model's phase is computed directly in the frequency domain"));
    }
    // 9 coupling stability
    if (lumped) {
        Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> eig(0.5 * (m.network.K() + m.network.K().transpose()));
        const double lowest = eig.eigenvalues().size() > 0 ? eig.eigenvalues().minCoeff() : 0.0;
        const double scale = eig.eigenvalues().size() > 0 ? eig.eigenvalues().cwiseAbs().maxCoeff() : 1.0;
        const bool negative = lowest < -1e-12 * scale;
        checks.push_back(check("coupling-stability", "Coupling stability", growing || negative ? "failed" : "verified",
                               "the network's modes (no growing mode) and its stiffness matrix (no negative eigenvalue)",
                               growing ? "a mode grows: the coupled network is unstable"
                                       : negative ? "a negative stiffness: the network has no stable rest position"
                                                  : "every mode decays or is neutral and the stiffness is positive semidefinite",
                               lowest / scale, 0.0));
    } else {
        checks.push_back(check("coupling-stability", "Coupling stability", "not-applicable", "-",
                               "the field model superposes sources in a passive medium: it has no coupled dynamics to destabilize"));
    }
    // 10 transient settling
    if (lumped) {
        checks.push_back(check("transient-settling", "Transient settling", undamped || growing ? "failed" : "verified",
                               "ln(1 / tolerance) / the slowest decay rate",
                               undamped || growing ? "a mode does not decay: the response never settles"
                                                   : "the response settles to " + number(options.settlingTolerance) + " of its start in " + number(settling) + " s",
                               undamped || growing ? std::numeric_limits<double>::infinity() : settling, std::numeric_limits<double>::quiet_NaN(), "s"));
    } else {
        checks.push_back(check("transient-settling", "Transient settling", "not-applicable", "-", "a steady frequency-domain model has no transient"));
    }
    // 11 sampling and aliasing
    if (fs > 0.0 && top > 0.0) {
        const double ratio = top / (0.5 * fs);
        checks.push_back(check("sampling-aliasing", "Sampling and aliasing", ratio < 1.0 ? "verified" : "failed",
                               "the highest frequency the model carries (its modes and the analysis) against half the sample rate " + number(fs) + " Hz",
                               ratio < 1.0 ? "below the Nyquist frequency" : "above the Nyquist frequency: a sampled signal aliases", ratio, 1.0));
    } else {
        checks.push_back(check("sampling-aliasing", "Sampling and aliasing", "not-applicable", "-", "nothing is sampled: no sample rate was given and the device has no readout"));
    }
    // 12 material-state validity
    if (programmed) {
        double ratio = 0.0;
        std::string resonance;
        for (const auto& e : material.value("elements", json::array())) {
            const double fl = e.value("longitudinalResonanceHz", 0.0);
            if (fl > 0.0 && top / fl > ratio) {
                ratio = top / fl;
                resonance = e.value("id", std::string()) + " (" + number(fl) + " Hz)";
            }
        }
        const bool dependent = material.value("frequencyDependent", false);
        checks.push_back(check("material-state-validity", "Material-state validity", ratio <= 1.0 / 3.0 ? "verified" : "failed",
                               "the material state resolved stage by stage (control, state, constitutive, element); the quasi-static strips' highest frequency "
                               "against their first longitudinal resonance",
                               std::string(ratio <= 1.0 / 3.0 ? "within the quasi-static range" : "too close to the strips' own resonance: the quasi-static model fails") +
                                   (resonance.empty() ? "" : "; lowest resonance " + resonance) +
                                   (dependent ? "; the state is frequency dependent: resolved at " + number(options.frequencyHz) + " Hz only, and never in time" : ""),
                               ratio, 1.0 / 3.0));
    } else {
        checks.push_back(check("material-state-validity", "Material-state validity", "not-applicable", "-", "the configuration sets no material state"));
    }

    // The claims the result's record permits.
    json claims = json::array();
    const computing::ComputationRecord& rec = m.record;
    const bool measured = rec.computation == computing::ComputationClass::Physical || rec.label == computing::DataLabel::ImportedExperimental ||
                          rec.label == computing::DataLabel::LiveExperimental;
    claims.push_back({{"id", "computed-not-measured"},
                      {"status", measured ? "failed" : "verified"},
                      {"statement", "the model's transfer functions and outputs are labelled " + fidelityLabel(rec) + ": computed, never presented as measured"}});
    const bool nonlinear = m.backend.find("nonlinear") != std::string::npos;
    claims.push_back({{"id", "linear-not-validating-nonlinear"},
                      {"status", "verified"},
                      {"statement", nonlinear ? "the model is nonlinear; a linearization of it is labelled linearized and validates nothing beyond small amplitudes"
                                              : "the model is linear: it represents linear operation only; nonlinear operations are refused by this backend, never "
                                                "approximated (RES-PHC-031), and a linear result is not the validation of a nonlinear one"}});
    const bool reduced = rec.computation == computing::ComputationClass::ReducedOrder;
    claims.push_back({{"id", "omitted-effects-disclosed"},
                      {"status", !reduced ? "not-applicable" : (rec.omittedEffects.empty() ? "failed" : "verified")},
                      {"statement", reduced ? "a reduced-order model; it omits: " + (rec.omittedEffects.empty() ? std::string("(not stated)") : [&] {
                          std::string s;
                          for (const auto& o : rec.omittedEffects)
                              s += (s.empty() ? "" : "; ") + o;
                          return s;
                      }())
                                            : std::string("not a reduced-order model")}});
    claims.push_back({{"id", "realizable-material-configuration"},
                      {"status", programmed ? "verified" : "not-applicable"},
                      {"statement", programmed ? "every material state was resolved by an implemented mechanism of a current material revision; a configuration the "
                                                 "materials cannot produce is refused before any result exists"
                                               : "the configuration sets no material state"}});
    if (Status s = computing::validate(rec); !s)
        claims.push_back({{"id", "record-valid"}, {"status", "failed"}, {"statement", s.message()}});
    else
        claims.push_back({{"id", "record-valid"}, {"status", "verified"}, {"statement", "the computation record claims only what its class allows (RES-PHC-004)"}});

    json list = json::array();
    std::map<std::string, int> summary;
    for (const auto& c : checks) {
        list.push_back(c.toJson());
        ++summary[c.status];
    }
    json out = {{"format", kIntegrityFormat},
                {"configuration", configuration},
                {"device", m.device},
                {"backend", m.backend},
                {"configurationKey", m.configurationKey},
                {"fidelity", fidelityLabel(rec)},
                {"record", computing::toJson(rec)},
                {"frequencyHz", tone},
                {"highestFrequencyHz", top},
                {"checks", list},
                {"summary", summary},
                {"claims", claims},
                {"statement", "each check states what it computed; not-applicable and not-evaluated checks say why; nothing here is a measurement"}};
    if (programmed)
        out["materialState"] = material;
    return out;
}

}  // namespace resonant::coupling
