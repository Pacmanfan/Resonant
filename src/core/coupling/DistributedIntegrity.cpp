#include "coupling/DistributedIntegrity.h"

#include "coupling/DistributedMessaging.h"
#include "coupling/DistributedNetwork.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <sstream>

namespace resonant::coupling {

using nlohmann::json;
using distributed::Domain;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string fmt(double v, int precision = 3)
{
    if (std::isinf(v))
        return "infinite";
    std::ostringstream s;
    s.precision(precision);
    s << v;
    return s.str();
}

struct Card {
    const char* id;
    const char* title;
    std::vector<std::string> covers;  // the catalogue model ids it describes
    const char* code;
    std::vector<std::string> equations, assumptions;
    const char* boundaries;
    const char* spatial;
    const char* temporal;
    const char* solver;
    const char* coupling;
    const char* stability;
    const char* convergence;
    const char* fidelity;
    std::vector<std::string> limitations, checks, tests;
};

json toJson(const Card& c)
{
    return {{"id", c.id},
            {"title", c.title},
            {"covers", c.covers},
            {"code", c.code},
            {"governingEquations", c.equations},
            {"assumptions", c.assumptions},
            {"boundaryConditions", c.boundaries},
            {"spatialResolution", c.spatial},
            {"temporalResolution", c.temporal},
            {"solver", c.solver},
            {"couplingMethod", c.coupling},
            {"stability", c.stability},
            {"convergence", c.convergence},
            {"fidelity", c.fidelity},
            {"limitations", c.limitations},
            {"checks", c.checks},
            {"tests", c.tests}};
}

json buildCards()
{
    const std::vector<Card> cards{
        {"network-operator", "The acoustic network operator", {}, "coupling/DistributedNetwork",
         {"flow conservation U_i + sum_ducts Y_d p + Y_dev,i p_i = Q_i at every aperture",
          "radiation p_i - sum_j Z_ij U_j = 0, Z_ij = j w rho e^{-jkr} / (4 pi r), Z_ii = rho c k^2 / (4 pi) + j X_i",
          "y(w) = H(w) x(w); time convention e^{+jwt}, peak amplitudes"},
         {"linear acoustics in a homogeneous, quiescent medium", "apertures are compact monopoles (ka < 0.5 warned)",
          "nothing reflects from or passes through structures between the nodes", "steady state at one frequency"},
         "free field around the apertures (no walls); each port's device as its lumped admittance; ducts as two-ports",
         "none: point apertures at their positions; the field anywhere is the sum of the monopoles",
         "none: one frequency, steady state",
         "direct: Eigen FullPivLU of the modified nodal system (one right-hand side per input)",
         "monolithic: every coupling stamped into one matrix, so the feedback between nodes (multiple scattering) is solved",
         "the matrix must be invertible (a lossless closed cavity at resonance is refused); passive ports absorb, one-way couplings can inject",
         "direct solve: no iteration; the relative residual and the reciprocal condition are reported",
         "reduced-order network model (not a spatial simulation)",
         {"no reflection or diffraction by structures", "no transduction between a node's acoustic and mechanical interfaces",
          "apertures closer than twice their size are warned"},
         {"linear-solve", "independent-check", "coupling-stability", "frequency-domain"},
         {"DistributedNetwork.TwoMonopolesRadiateTheClosedFormPowerAndField", "DistributedNetwork.TwoIdenticalScatterersFollowTheSymmetricFoldySolution",
          "DistributedIntegrity.TheNetworkSolveIsConditionedAndItsFarFieldIsItsRadiatedPower"}},
        {"free-field-coupling", "Free-field propagation between apertures", {"acoustic.freefield.point"}, "coupling/DistributedNetwork, acoustics::FreeFieldModel",
         {"G(r) = e^{-jkr} e^{-alpha r} / r, delay r / c, phase -k r"},
         {"the straight line between the apertures: declared waypoints are not followed (noted on the coupling; the propagation-delay check fails it)",
          "homogeneous medium; the medium's attenuation alpha when stated"},
         "free space", "none (point to point)", "none (steady state)", "closed form",
         "a term Z_ij of the operator; one way when the coupling says so",
         "reciprocal pairs are passive; a one-way coupling is warned (the balance is not guaranteed)", "closed form",
         "analytical", {"no ground or wall reflection", "used outside its stated band: warned", "no path around obstacles (waypoints ignored)"},
         {"propagation-delay", "coupling-stability"},
         {"DistributedNetwork.AFreeFieldCouplingStatesItsDelayPhaseAttenuationAndBand", "DistributedIntegrity.EachDelayIsItsPathOverTheSpeedOfSound"}},
        {"duct-coupling", "Plane-wave duct between apertures", {"acoustic.duct.plane-wave"}, "coupling/DistributedNetwork, acoustics::ductWavenumber",
         {"Y = 1 / (j Z sin kL) [cos kL, -1; -1, cos kL], Z = rho w / (k S)", "k with the Kirchhoff wall-loss correction"},
         {"plane waves only (below the first cross mode, warned above it)", "rigid walls with viscothermal boundary layers"},
         "the duct's two ends join apertures", "none (exact two-port)", "none (steady state)", "closed form",
         "stamped into the operator's flow equations", "passive with wall losses", "closed form", "analytical (plane-wave)",
         {"no cross modes", "a lossless duct of an exact number of half wavelengths is singular"},
         {"linear-solve", "energy-drift"}, {"DistributedNetwork.TheDuctCouplingMatchesTheDuctNetworkSolver"}},
        {"full-wave-reference", "The full-wave reference", {"acoustic.fdtd"}, "coupling/DistributedFullWave, fdtd::run",
         {"the linear acoustic equations dp/dt = -rho c^2 div v, rho dv/dt = -grad p on a staggered (Yee) grid",
          "lumped resonators in the grid; driven apertures as volume-velocity sources"},
         {"the network's apertures at grid cells", "absorbing layers stand for the free field"},
         "12-cell absorbing layers half a wavelength beyond the nodes",
         "lambda / max(cellsPerWavelength, 6), 12 cells per wavelength by default",
         "dt = 0.95 dx / (c sqrt 3) (the 3D Courant limit)",
         "explicit FDTD in time; the harmonic pressure from the last 6 periods",
         "monolithic in space; compared with the network at the same points",
         "Courant number 0.95 of the limit; refused above 4e6 cells or 2e5 steps",
         "one resolution: no grid convergence study; settled for max(6 crossings, 5 decay times) + 10 periods",
         "full-wave simulation (reference only)",
         {"systems with ducts or impedance ports are refused", "one resolution only"},
         {"independent-check"}, {"DistributedNetwork.TheFullWaveRunAgreesWithTheNetwork"}},
        {"helmholtz-port", "Helmholtz resonator behind an aperture", {"acoustic.helmholtz"}, "manipulators/Helmholtz",
         {"Z = R_v + j w M + 1 / (j w C), M = rho l_eff / S_neck, C = V / (rho c^2)"},
         {"lumped: the resonator small against the wavelength", "viscous loss in the neck; the network supplies the radiation"},
         "unflanged neck into the free medium", "none (lumped)", "none (steady state)", "closed form",
         "its admittance at the aperture", "passive", "closed form", "lumped (analytical)",
         {"no cavity modes", "thermal loss in the cavity left out"},
         {"time-step-compatibility", "coupling-stability"}, {"DistributedNetwork.AHelmholtzPortAbsorbsTheClosedFormShareAtItsResonance"}},
        {"impedance-port", "Lumped impedance and rigid ports", {"acoustic.impedance", "acoustic.rigid"}, "coupling/DistributedNetwork",
         {"U = p / Z at the aperture (rigid: U = 0)"}, {"a stated impedance at the solved frequency"},
         "the aperture's face", "none", "none", "closed form", "its admittance at the aperture",
         "passive when Re Z >= 0 (checked by the absorbed power)", "closed form", "lumped (stated)",
         {"the impedance is a given, not derived"}, {"coupling-stability"},
         {"DistributedNetwork.AMatchedMonopoleAbsorbsTheUnitaryLimitLambdaSquaredOverFourPi"}},
        {"material-port", "Field-programmable material ports", {"acoustic.piezo-membrane", "mechanical.piezo-shunted"}, "coupling/DistributedMaterials",
         {"shunt command -> actual shunt (transition law) -> Y_eff (piezoelectric shunt stiffness) -> the port's impedance",
          "piston: Z = (c + j w m + (k + k_layer) / (j w)) / S^2"},
         {"linear piezoelectricity of the layer at the operating amplitude", "the shunt is the material's internal state, never a gain"},
         "the piston's face; the layer between electrodes", "none (lumped)",
         "transitions: first order 1 - e^{-t / tau}; instantaneous; threshold and hysteresis laws refused",
         "closed form per state", "its admittance at the aperture (acoustic) or its spring and damper (mechanical)",
         "passive shunts; the voltage envelope warned", "closed form",
         "lumped constitutive chain", {"no amplitude dependence", "shunt changes are static during a coordination run",
                                       "its decay time counts the shunt's loss at the solved state"},
         {"time-step-compatibility", "coupling-stability"},
         {"DistributedMaterials.TheChainRunsFromTheCommandThroughTheMaterialToTheNetwork", "DistributedMaterials.AResistiveShuntTakesTheClosedFormLossAndItsPowerBalances"}},
        {"mechanical-network", "Lumped mechanical network", {"mechanical.lumped", "mechanical.spring", "mechanical.damper"},
         "coupling/DistributedNetwork, oscillators::drivenResponse",
         {"(K - w^2 M + j w C) u = F"}, {"point masses with springs and dampers; small displacements"},
         "its own springs to ground", "none (lumped)", "none (steady state)", "direct: FullPivLU",
         "solved apart from the acoustic network (no transduction)", "positive mass, stiffness and damping",
         "direct; the supplied power against the dampers' dissipation", "lumped (analytical)",
         {"no cross terms between the acoustic and mechanical blocks"}, {"energy-drift"},
         {"DistributedNetwork.MechanicalCouplingsFollowTheTwoMassClosedForm"}},
        {"coordination-engine", "The coordination run", {}, "coupling/DistributedCoordination (CoordinationEngine)",
         {"each epoch: actuators a <- a + (c - a)(1 - e^{-epoch / tau}); the field y = H x quasi-statically; sensors read through their clocks; "
          "messages delivered; laws run; clocks corrected",
          "energy: the epoch's powers times the epoch"},
         {"quasi-static epochs: each epoch is the steady state of its drive", "the epoch long against the delays and the ports' decay times",
          "one operating frequency"},
         "the network's", "the network's", "the epoch (fixed); events at the first epoch at or after their time",
         "operator splitting in a fixed order per epoch (Jacobi clock corrections at the end of the receive step)",
         "the field from the network operator; information through the messaging network; no feedback within an epoch",
         "the epoch against 5 x the longest delay and 5 x the slowest decay; the correction loops' roots",
         "none (fixed epochs); the time-step compatibility check states what the epoch resolves",
         "quasi-static control simulation (not a transient wave simulation)",
         {"no transient of the field within an epoch", "rates faster than the epoch run once per epoch",
          "a duration that is not a whole number of epochs loses its remainder (warned)"},
         {"time-step-compatibility", "energy-drift", "solver-synchronization", "accumulated-error", "coupling-stability"},
         {"DistributedStudio.TheEngineSteppedToItsEndIsTheBatchRunAndAPauseChangesNothing", "DistributedIntegrity.AnEpochShorterThanTheDelaysOrTheRingingFailsTheCompatibilityCheck",
          "DistributedIntegrity.TheRunsBooksCloseEpochByEpochWithDucts"}},
        {"sensing", "Instruments and local estimation", {}, "coupling/DistributedSensing, control::Sensor, control::KalmanFilter",
         {"reading = calibration(gain (1 + error) (low-pass(P e^{-jw delta}) + bias + drift t) + noise), quantized and clipped",
          "Kalman filter on [Re, Im]: random walk Q, R = sigma^2"},
         {"white noise per reading", "the phasor constant between epochs (random walk)"},
         "the sensor's interface", "a point", "one reading per epoch at most; latency rounded up to the epoch grid",
         "closed form per reading; Kalman predict and update", "reads the network's field at its port", "the filter's Q > 0",
         "the estimate's error is measured against the true field", "instrument model (stated characteristics)",
         {"no aliasing model beyond the epoch grid"}, {"solver-synchronization"},
         {"DistributedControl.ASensorMeasuresThroughItsClockAndItsCharacteristics", "DistributedControl.TheLocalEstimateIsNotTheMeasurementAndItsErrorIsMeasured"}},
        {"digital-channel", "Digital information channels", {}, "coupling/DistributedMessaging",
         {"arrival = t + latency + bits / bandwidth (+ a fault's delay)", "loss: Bernoulli with the stated probability", "energy = bits x energy per bit"},
         {"no jitter or queueing"}, "the channel's ends", "none", "delivered at the first epoch after arrival, one epoch at least",
         "event list in true time", "the receive step of each epoch", "acknowledged messages resent after 3 x latency, 3 attempts", "none",
         "protocol model", {"no queueing, contention or jitter"}, {"solver-synchronization"},
         {"DistributedControl.MessagesFollowTheProtocolOnADigitalChannel", "DistributedControl.AReliableMessageIsRepeatedAndTheDuplicateDropped"}},
        {"wave-channel", "Wave-mediated channels", {}, "coupling/DistributedMessaging",
         {"M-FSK: Es / N0 = A^2 Ts fs / (4 var), var = sigma^2 + interference^2",
          "P_s = the noncoherent orthogonal M-ary error probability; success = (1 - P_s)^symbols (1 - loss)",
          "delay = the longest solved coupling delay between the nodes (else |r| / c)"},
         {"the transfer of the medium the run started in", "interference only from the operating tone inside the channel's band"},
         "the channel's couplings", "none", "the symbols' duration; delivery at the first epoch after arrival",
         "closed form", "the network operator's couplings", "none", "closed form",
         "physical-layer model (analytical)", {"no multipath beyond the network's couplings"}, {"solver-synchronization", "propagation-delay"},
         {"DistributedControl.AWaveMediatedChannelDetectsWithTheErrorRateOfItsPhysics"}},
        {"clocks", "Clocks and synchronization", {}, "coupling/DistributedSensing (clock), coupling/DistributedCoordination",
         {"offset(t) = offset + drift t - correction; local = t + offset; jitter per time stamp",
          "reference: correction += g x measured offset; consensus: correction += eps x (neighbours - own)"},
         {"drift constant", "jitter white per stamp"}, "the reference clock or the neighbours", "none",
         "corrections at the synchronization period, applied at the epochs", "closed form (no integration)",
         "synchronization messages through the channels", "reference: z^{d+1} - z^d + g inside the unit circle; consensus: eps lambda_max(L) < 2",
         "the disagreement decays where the loop analysis says", "analytical",
         {"one-way delay compensated by the nominal latency only"}, {"coupling-stability", "solver-synchronization"},
         {"DistributedControl.SynchronizationConvergesWhereTheLoopAnalysisSaysItDoes", "DistributedIntegrity.TheClockLoopIsCheckedWhereItsRootsSayItIsStable"}},
        {"faults", "Faults and recovery", {}, "coupling/DistributedResilience, coupling/DistributedCoordination",
         {"each fault a model active over [time, until): the physics or the information recalculated, never a node removed from a graph"},
         {"faults as stated; no stochastic fault process"}, "as the run's", "as the run's", "as the run's (at epochs)",
         "the run recalculated", "as the run's", "the run's", "the run's",
         "recalculated physics", {"no fault propagation model beyond the stated faults"}, {"energy-drift"},
         {"DistributedResilience.AFailedNodeIsRecalculatedAndItsLossAndCompensationAreTheClosedForms", "DistributedResilience.FaultsChangeTheRunAsTheirModelsSay"}},
        {"optimization", "Distributed optimization", {}, "coupling/DistributedOptimization",
         {"maximize |sum A_i H_i e^{j phi_i}| at the target", "centralized: Nelder-Mead (400 evaluations, 3 starts); decentralized: SPSA a / (k + 1)^0.602, c / (k + 1)^0.101"},
         {"the objective from the network operator"}, "as the network's", "none", "iterations (no time)",
         "Nelder-Mead and SPSA", "the network operator per evaluation", "fixed budgets", "no stopping criterion: the iteration at 95 % of the final value is reported",
         "compared with the closed-form optimum sum A_i |H_i|", {"fixed budgets, no convergence proof"}, {},
         {"DistributedResilience.CentralizedDecentralizedAndIndependentOptimizationAreCompared"}},
        {"energy-ledger", "Network energy accounting", {}, "coupling/DistributedResilience (networkLedger, runEnergyStatement)",
         {"rates: supply = radiated + absorbed + duct loss + shunt circuit (each transfer booked once)",
          "a run: injected = radiated + absorbed + duct loss, epoch by epoch; communication as overhead"},
         {"quasi-static: nothing stored between epochs"}, "the network: its nodes and the medium", "none", "the epochs",
         "sums", "the accounting framework", "none", "verified within 1e-6 (rates) and 1e-9 (a run) of the entering energy",
         "accounting", {"mechanical energy is not part of a coordination run"}, {"energy-drift"},
         {"DistributedResilience.TheNetworkLedgerBooksEveryTransferOnceAndBalances", "DistributedIntegrity.TheRunsBooksCloseEpochByEpochWithDucts"}},
        {"laboratory", "Measurements of several nodes", {}, "coupling/DistributedLaboratory",
         {"clock alignment from a shared event; comparison with the model's prediction; calibration into a new revision"},
         {"records kept per node; the shared event's arrival from the geometry"}, "as measured", "as measured", "the records' sampling",
         "least squares (calibration)", "none", "none", "none", "comparison with measurements (synthetic data labelled)",
         {"nothing called validated without independent measurements"}, {},
         {"DistributedLaboratory.NodeClocksAreAlignedFromASharedEventAndTheRecordsStaySeparate", "DistributedLaboratory.ANodeParameterIsCalibratedIntoANewSystemRevisionAndValidated"}},
    };
    json out = json::array();
    for (const Card& c : cards)
        out.push_back(toJson(c));
    return out;
}

IntegrityCheck check(const std::string& id, const std::string& title)
{
    IntegrityCheck c;
    c.id = id;
    c.title = title;
    return c;
}

MessagingOptions messagingOptions(const CoordinationOptions& o)
{
    MessagingOptions mo;
    mo.frequencyHz = o.frequencyHz;
    mo.network = o.network;
    return mo;
}

double latencyRepresented(double latency, double epoch, bool message)
{
    const double steps = std::ceil(latency / epoch - 1e-9);
    return std::max(steps, message ? 1.0 : 0.0) * epoch;
}

}  // namespace

const json& distributedModelCards()
{
    static const json cards = buildCards();
    return cards;
}

const std::vector<std::string>& distributedIntegrityCheckIds()
{
    static const std::vector<std::string> ids{"time-step-compatibility", "coupling-stability", "energy-drift",
                                              "solver-synchronization", "propagation-delay", "accumulated-error",
                                              "linear-solve", "frequency-domain", "independent-check"};
    return ids;
}

Result<json> checkDistributedIntegrity(const distributed::System& system, const CoordinationOptions& o, const DistributedIntegrityOptions& io)
{
    using R = Result<json>;
    if (!(o.frequencyHz > 0.0) || !(o.epoch > 0.0) || !(o.duration > 0.0))
        return R::failure("the integrity checks need the run's frequency, epoch and duration");
    if (Status v = system.validate(); !v.ok())
        return R::failure(v.message());
    auto medium = networkMedium(system);
    if (!medium)
        return R::failure(medium.message());
    const double c0 = medium.value().soundSpeed;
    const double lambda = c0 / o.frequencyHz;

    std::vector<std::string> notes;
    std::map<std::string, Complex> drive = o.initialCommands;
    if (drive.empty()) {
        for (const auto& in : networkInputs(system))
            if (in.domain == Domain::Acoustic)
                drive[in.id] = Complex(1.0, 0.0);
        notes.push_back("no initial commands: the network checks drive every acoustic actuator with 1 m^3/s");
    }
    auto solved = solveNetwork(system, o.frequencyHz, drive, o.network);
    if (!solved)
        return R::failure(solved.message());
    const NetworkSolution& base = solved.value();

    std::optional<CoordinationRecord> run;
    std::string runFailure;
    if (io.run) {
        auto r = runCoordination(system, o);
        if (r)
            run = r.take();
        else
            runFailure = r.message();
    }

    std::vector<IntegrityCheck> checks;
    double longestDelay = 0.0;
    std::string longestCoupling;
    for (const auto& c : base.couplings)
        if (c.delay > longestDelay) {
            longestDelay = c.delay;
            longestCoupling = c.id;
        }
    double slowestDecay = 0.0;
    std::string slowestPort;
    for (const PortDecay& d : portDecayTimes(system, o.frequencyHz, &base))
        if (d.time > slowestDecay) {
            slowestDecay = d.time;
            slowestPort = d.port;
        }

    // time-step-compatibility
    {
        IntegrityCheck k = check("time-step-compatibility", "The epoch against the delays, the ports' ringing and the update periods");
        const double scale = std::max(longestDelay, slowestDecay);
        k.value = scale / o.epoch;
        k.limit = 1.0 / io.settleFactor;
        k.unit = "epochs";
        k.method = "max(longest coupling delay, slowest port decay 2 M / R) / epoch; each policy's and sensor's period against the epoch grid; the duration in epochs";
        std::vector<std::string> off;
        for (const auto& n : system.nodes) {
            if (n.control.policy && n.control.policy->updateRateHz > 0.0 && !n.control.policy->controlLaw.empty()) {
                const double ratio = 1.0 / (n.control.policy->updateRateHz * o.epoch);
                if (std::abs(ratio - std::round(ratio)) > 1e-9 * std::max(ratio, 1.0) || ratio < 1.0 - 1e-9)
                    off.push_back("policy " + n.identity.id + "/" + n.control.policy->id + " (" + fmt(1.0 / n.control.policy->updateRateHz) + " s)");
            }
            for (const auto& s : n.control.sensors)
                if (s.characteristics && s.characteristics->sampleRateHz > 0.0) {
                    const double ratio = 1.0 / (s.characteristics->sampleRateHz * o.epoch);
                    if (ratio > 1.0 + 1e-9 && std::abs(ratio - std::round(ratio)) > 1e-9 * ratio)
                        off.push_back("sensor " + n.identity.id + "/" + s.id + " (" + fmt(1.0 / s.characteristics->sampleRateHz) + " s)");
                }
        }
        const double whole = std::floor(o.duration / o.epoch + 1e-9);
        const bool remainder = o.duration - whole * o.epoch > 1e-9 * o.duration;
        const bool ok = std::isfinite(k.value) && k.value <= k.limit && off.empty() && !remainder;
        k.status = ok ? "verified" : "failed";
        std::string text = "longest delay " + fmt(longestDelay) + " s (" + (longestCoupling.empty() ? "none" : longestCoupling) + "), slowest decay "
                           + fmt(slowestDecay) + " s (" + (slowestPort.empty() ? "none" : slowestPort) + "), epoch " + fmt(o.epoch) + " s";
        if (!off.empty()) {
            text += "; off the epoch grid:";
            for (const auto& x : off)
                text += " " + x;
        }
        if (remainder)
            text += "; the duration is not a whole number of epochs";
        k.statement = text;
        checks.push_back(k);
    }

    // coupling-stability
    {
        IntegrityCheck k = check("coupling-stability", "Passive coupling and stable correction loops");
        k.method = "every port's absorbed power >= 0 at the operating tone; the synchronization loop's roots (delayedCorrectionStability, consensusStability)";
        double worstInjection = 0.0;
        std::string worstPort;
        for (const auto& p : base.ports)
            if (-p.absorbed > worstInjection) {
                worstInjection = -p.absorbed;
                worstPort = p.id;
            }
        const double scale = std::max(base.energy.injected, 1e-300);
        const bool passive = worstInjection <= 1e-12 * scale;
        std::string text = passive ? "passive: no port delivers power" : "port " + worstPort + " delivers " + fmt(worstInjection) + " W";
        int oneWay = 0;
        for (const auto& c : base.couplings)
            oneWay += c.oneWay ? 1 : 0;
        if (oneWay > 0)
            text += "; " + std::to_string(oneWay) + " one-way coupling(s): passivity is not guaranteed by the model";
        bool loopStable = true;
        double radius = 0.0;
        if (o.synchronization == "reference") {
            auto messaging = MessageNetwork::create(system, messagingOptions(o));
            double latency = 0.0;
            if (messaging)
                for (const auto& ch : system.channels)
                    if (ch.from == o.referenceClock
                        && std::find(ch.carries.begin(), ch.carries.end(), distributed::MessageKind::Synchronization) != ch.carries.end())
                        latency = std::max(latency, messaging.value().latencyOf(ch.identity.id, 64));
            const double period = std::max(o.synchronizationPeriod, o.epoch);
            const double arrives = latencyRepresented(latency, o.epoch, true);
            const int d = std::max(0, static_cast<int>(std::ceil(arrives / period - 1e-9)) - 1);
            const StabilityResult st = delayedCorrectionStability(o.synchronizationGain, d);
            loopStable = st.stable;
            radius = st.spectralRadius;
            text += "; reference clock loop: gain " + fmt(o.synchronizationGain) + ", delay " + std::to_string(d) + " period(s), spectral radius "
                    + fmt(radius, 4) + (st.stable ? " (stable)" : " (unstable)");
        } else if (o.synchronization == "consensus") {
            const Eigen::MatrixXd L = informationLaplacian(system, distributed::MessageKind::Synchronization);
            const StabilityResult st = consensusStability(L, o.consensusStep);
            loopStable = !st.established || st.stable;
            radius = st.spectralRadius;
            text += "; consensus: step " + fmt(o.consensusStep) + ", spectral radius of the disagreement " + fmt(radius, 4)
                    + (st.stable ? " (stable)" : " (unstable)");
        } else {
            text += "; no clock-correction loop";
        }
        k.value = radius;
        k.limit = 1.0;
        k.status = passive && loopStable ? "verified" : "failed";
        k.statement = text;
        checks.push_back(k);
    }

    // energy-drift
    {
        IntegrityCheck k = check("energy-drift", "The run's energy books, epoch by epoch");
        k.method = "(injected - radiated - absorbed - duct loss) / injected over the run, and the worst epoch";
        k.limit = io.energyTolerance;
        if (!io.run) {
            k.status = "not-evaluated";
            k.statement = "the run was not requested";
        } else if (!run) {
            k.status = "not-evaluated";
            k.statement = "the run failed: " + runFailure;
        } else if (!(run->controlEnergy > 0.0)) {
            k.status = "not-applicable";
            k.statement = "nothing was injected";
        } else {
            double absorbed = 0.0;
            for (const auto& [port, e] : run->absorbedEnergy)
                absorbed += e;
            const double drift = (run->controlEnergy - run->radiatedEnergy - absorbed - run->ductLossEnergy) / run->controlEnergy;
            k.value = std::max(std::abs(drift), run->largestEnergyResidual);
            k.status = k.value <= k.limit ? "verified" : "failed";
            k.statement = "injected " + fmt(run->controlEnergy, 6) + " J, radiated " + fmt(run->radiatedEnergy, 6) + " J, absorbed " + fmt(absorbed, 6)
                          + " J, duct loss " + fmt(run->ductLossEnergy, 6) + " J over " + std::to_string(run->epochsSimulated)
                          + " epochs; relative drift " + fmt(drift, 3) + ", worst epoch " + fmt(run->largestEnergyResidual, 3)
                          + "; quasi-static epochs store nothing, so the rectangle rule is exact for their powers";
        }
        checks.push_back(k);
    }

    // solver-synchronization
    {
        IntegrityCheck k = check("solver-synchronization", "Every subsystem on one epoch grid");
        k.method = "each sensor's and channel's latency as the run represents it (rounded up to the epoch grid, a message one epoch at least) against its stated value";
        k.limit = io.latencyTolerance;
        k.unit = "relative";
        double worst = 0.0;
        std::string worstItem;
        auto consider = [&](const std::string& item, double stated, bool message) {
            const double represented = latencyRepresented(stated, o.epoch, message);
            const double error = stated > 0.0 ? (represented - stated) / stated : (represented > 0.0 ? std::numeric_limits<double>::infinity() : 0.0);
            if (error > worst) {
                worst = error;
                worstItem = item + ": " + fmt(stated) + " s as " + fmt(represented) + " s";
            }
        };
        for (const auto& n : system.nodes)
            for (const auto& s : n.control.sensors)
                if (s.characteristics)
                    consider("sensor " + n.identity.id + "/" + s.id, s.characteristics->latency, false);
        auto messaging = MessageNetwork::create(system, messagingOptions(o));
        if (messaging)
            for (const auto& ch : system.channels)
                consider("channel " + ch.identity.id, messaging.value().latencyOf(ch.identity.id, 64), true);
        else
            notes.push_back("the channels could not be built: " + messaging.message());
        k.value = worst;
        k.status = worst <= k.limit ? "verified" : "failed";
        k.statement = "order per epoch: actuators (exact first-order lag), field (network operator), sensors, messages received, laws, clocks (Jacobi "
                      "corrections); "
                      + (worstItem.empty() ? std::string("every latency on the grid") : "largest latency error " + worstItem)
                      + "; a shorter epoch represents the latencies better";
        checks.push_back(k);
    }

    // propagation-delay
    {
        IntegrityCheck k = check("propagation-delay", "Each free-field delay is its path over the speed of sound");
        k.method = "the declared path (the straight line, or through its waypoints) over c, computed from the positions, against the coupling's delay "
                   "in the solution";
        k.limit = 1e-9;
        k.unit = "relative";
        double worst = 0.0;
        int compared = 0;
        for (const auto& c : system.couplings) {
            if (c.model != "acoustic.freefield.point")
                continue;
            const auto* a = system.node(c.from.node);
            const auto* b = system.node(c.to.node);
            const auto* ia = a ? a->interface(c.from.interface) : nullptr;
            const auto* ib = b ? b->interface(c.to.interface) : nullptr;
            if (!ia || !ib)
                continue;
            std::vector<Vec3> points{a->interfacePosition(*ia)};
            for (const Vec3& w : c.path)
                points.push_back(w);
            points.push_back(b->interfacePosition(*ib));
            double length = 0.0;
            for (size_t i = 1; i < points.size(); ++i)
                length += (points[i] - points[i - 1]).norm();
            for (const auto& s : base.couplings)
                if (s.id == c.identity.id && length > 0.0) {
                    worst = std::max(worst, std::abs(s.delay - length / c0) / (length / c0));
                    ++compared;
                }
        }
        if (compared == 0) {
            k.status = "not-applicable";
            k.statement = "no free-field coupling";
        } else {
            k.value = worst;
            k.status = worst <= k.limit ? "verified" : "failed";
            k.statement = std::to_string(compared) + " free-field coupling(s) compared; within an epoch the field has no delay, only the phase -k r of its steady "
                                                     "state; the longest delay is " + fmt(longestDelay / o.epoch) + " of an epoch";
        }
        checks.push_back(k);
    }

    // accumulated-error
    {
        IntegrityCheck k = check("accumulated-error", "What the quasi-static epochs miss over the run");
        k.method = "changes of the applied drive x (longest delay + slowest decay) / simulated duration: the share of the time in which the true field was still settling";
        k.limit = io.settlingShare;
        if (!io.run || !run) {
            k.status = "not-evaluated";
            k.statement = io.run ? "the run failed: " + runFailure : "the run was not requested";
        } else {
            long changes = 0;
            const size_t epochs = run->time.size();
            for (size_t e = 1; e < epochs; ++e) {
                bool changed = false;
                for (const auto& n : run->nodes)
                    if (e < n.applied.size() && std::abs(n.applied[e] - n.applied[e - 1]) > 1e-12 * std::max(std::abs(n.applied[e - 1]), 1e-30))
                        changed = true;
                changes += changed ? 1 : 0;
            }
            const double simulated = static_cast<double>(epochs) * o.epoch;
            k.value = simulated > 0.0 ? static_cast<double>(changes) * (longestDelay + slowestDecay) / simulated : 0.0;
            k.unit = "share of the run";
            k.status = std::isfinite(k.value) && k.value <= k.limit ? "verified" : "failed";
            k.statement = std::to_string(changes) + " epoch(s) changed the drive; each leaves the field settling for about " + fmt(longestDelay + slowestDecay)
                          + " s; the actuators' lag is integrated exactly (e^{-epoch / tau}) and the clocks are closed forms, so neither accumulates an error";
        }
        checks.push_back(k);
    }

    // linear-solve
    {
        IntegrityCheck k = check("linear-solve", "The network's factorized solve");
        k.method = "|| A T - B || / || B || and the LU's reciprocal condition estimate, at the start and (from the run) in the worst epoch";
        double residual = base.solveResidual, rcond = base.reciprocalCondition;
        if (run) {
            residual = std::max(residual, run->largestSolveResidual);
            rcond = std::min(rcond, run->smallestReciprocalCondition);
        }
        k.value = residual;
        k.limit = io.solveResidual;
        k.unit = "relative";
        const bool ok = residual <= io.solveResidual && rcond >= io.reciprocalCondition;
        k.status = ok ? "verified" : "failed";
        k.statement = "relative residual " + fmt(residual, 3) + ", reciprocal condition " + fmt(rcond, 3) + " (limit " + fmt(io.reciprocalCondition, 3) + ")";
        checks.push_back(k);
    }

    // frequency-domain
    {
        IntegrityCheck k = check("frequency-domain", "Linearity, stationarity and coupling of the network model");
        k.status = "assumed";
        k.method = "stated, not computed";
        int oneWay = 0;
        for (const auto& c : base.couplings)
            oneWay += c.oneWay ? 1 : 0;
        k.value = oneWay;
        k.unit = "one-way couplings";
        k.statement = "linearity: every port and coupling model is linear in the drive (shunts in their actual state; no amplitude dependence); "
                      "stationarity: each solve is the steady state at one frequency, the medium constant within an epoch and changed in steps between "
                      "epochs; coupling: " + std::string(base.reciprocal ? "reciprocal" : std::to_string(oneWay) + " one-way coupling(s)") + ", "
                      + (base.complete ? "every pair of radiating apertures coupled" : "not every pair of radiating apertures coupled (their mutual field is left out)")
                      + ", acoustic and mechanical networks solved apart";
        checks.push_back(k);
    }

    // independent-check
    {
        IntegrityCheck k = check("independent-check", "The field's own far-field power against the radiated power");
        k.method = "|p|^2 / (2 rho c) integrated over a sphere (Gauss-Legendre 48 x 96) against the network's radiated power; the errors of adding "
                   "independent responses and of single scattering";
        k.limit = io.farFieldTolerance;
        k.unit = "relative";
        std::string simpler = "independent responses differ by " + fmt(base.independentResponseError) + ", single scattering by "
                              + fmt(base.singleScatteringError) + " from the solved network";
        if (!base.energy.farFieldComparable) {
            k.status = "not-evaluated";
            k.statement = "the radiated power is not comparable with a far-field integral (a one-way coupling, a pair not coupled, or attenuation); " + simpler;
        } else if (!(base.energy.radiated > 0.0)) {
            k.status = "not-applicable";
            k.statement = "nothing is radiated; " + simpler;
        } else {
            Vec3 centre = Vec3::Zero();
            for (const Vec3& p : base.sourcePositions)
                centre += p;
            centre /= std::max<double>(1.0, static_cast<double>(base.sourcePositions.size()));
            double extent = 0.0;
            for (const Vec3& p : base.sourcePositions)
                extent = std::max(extent, (p - centre).norm());
            const double radius = std::max(io.farFieldWavelengths * lambda, 10.0 * extent);
            const double far = farFieldPower(base, radius);
            k.value = std::abs(far - base.energy.radiated) / base.energy.radiated;
            k.status = k.value <= k.limit ? "verified" : "failed";
            k.statement = "far field " + fmt(far, 6) + " W at " + fmt(radius) + " m, radiated " + fmt(base.energy.radiated, 6) + " W; " + simpler;
        }
        checks.push_back(k);
    }

    json list = json::array();
    std::map<std::string, int> summary;
    for (const auto& k : checks) {
        list.push_back(k.toJson());
        ++summary[k.status];
    }
    json out{{"format", kDistributedIntegrityFormat},
             {"system", system.identity.id},
             {"frequency", o.frequencyHz},
             {"epoch", o.epoch},
             {"duration", o.duration},
             {"checks", list},
             {"summary", summary},
             {"fidelity", base.fidelity},
             {"assumptions", base.assumptions},
             {"notes", notes}};
    if (run) {
        out["runWarnings"] = run->warnings;
        out["runAssumptions"] = run->assumptions;
        out["notExecuted"] = run->notExecuted;
    }
    out["notComputed"] = base.notComputed;
    return out;
}

}  // namespace resonant::coupling
