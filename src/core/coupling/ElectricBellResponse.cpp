#include "coupling/ElectricBellResponse.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

// The resonator as modes: what both fidelities hand to the solver.
struct ModalSet {
    std::vector<FaceShape> shapes;
    Eigen::VectorXd mass, stiffness, damping, theta;
    std::vector<double> rootCurvature;  // d^2 phi / d s^2 at the root
    std::vector<double> frequency;      // short circuit, Hz
    double capacitance = 0.0;
    double outerFibre = 0.0;            // the largest distance from the neutral axis, m
    double couplingSquared = 0.0;       // of the first mode
    std::vector<std::string> assumptions;
};

Result<ModalSet> modalSet(const ElectricBellSystem& system, const BellSolveOptions& options)
{
    using R = Result<ModalSet>;
    auto description = describeBell(system);
    if (!description.ok())
        return R::failure(description.message());
    const BellDescription& d = description.value();
    ModalSet out;
    out.capacitance = d.model.capacitance;
    out.outerFibre = std::max(d.model.neutralAxis, system.resonator.thickness() - d.model.neutralAxis);
    if (options.fidelity == BellFidelity::ReducedOrder) {
        if (system.resonator.rootStiffness > 0.0)
            return R::failure("the reduced-order model is rigidly clamped: a support of finite stiffness needs the modal solution");
        out.shapes = {bellStaticShape};
        out.mass = Eigen::VectorXd::Constant(1, d.model.mass);
        out.stiffness = Eigen::VectorXd::Constant(1, d.model.stiffness);
        out.damping = Eigen::VectorXd::Constant(1, d.model.damping);
        out.theta = Eigen::VectorXd::Constant(1, d.model.theta);
        out.rootCurvature = {3.0};
        out.frequency = {d.model.shortCircuitHz};
        out.assumptions = d.model.assumptions;
    } else if (options.fidelity == BellFidelity::Modal) {
        if (options.modes < 1 || options.modes > 8)
            return R::failure("the modal solution keeps 1 to 8 bending modes");
        auto modal = bellModalModel(system, options.modes);
        if (!modal.ok())
            return R::failure(modal.message());
        const auto& m = modal.value();
        const int n = int(m.mass.size());
        out.mass = Eigen::Map<const Eigen::VectorXd>(m.mass.data(), n);
        out.stiffness = Eigen::Map<const Eigen::VectorXd>(m.stiffness.data(), n);
        out.damping = Eigen::Map<const Eigen::VectorXd>(m.damping.data(), n);
        out.theta = Eigen::Map<const Eigen::VectorXd>(m.theta.data(), n);
        for (const auto& shape : m.shapes) {
            out.shapes.push_back([shape](double s) { return shape.value(s); });
            out.rootCurvature.push_back(shape.curvature(0.0));
        }
        out.frequency = m.shortCircuitHz;
        out.assumptions = m.assumptions;
    } else {
        return R::failure("the coupled response is reduced-order or modal: a '" + std::string(toString(options.fidelity)) +
                          "' solution of the whole chain does not exist");
    }
    out.couplingSquared = out.theta[0] * out.theta[0] / (out.stiffness[0] * out.capacitance);
    return out;
}

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

json complexQuantity(const Complex& value, const char* unit)
{
    return {{"amplitude", std::abs(value)}, {"phase", std::arg(value)}, {"real", value.real()}, {"imag", value.imag()}, {"unit", unit}};
}

void commonAssumptions(const ElectricBellSystem& system, const ModalSet& set, const FaceLoad& load, std::vector<std::string>& assumptions,
                       std::vector<std::string>& outside)
{
    assumptions = set.assumptions;
    for (const auto& a : load.assumptions)
        assumptions.push_back(a);
    assumptions.push_back("the source is prescribed: its strength is given and the resonator does not act back on it");
    assumptions.push_back("two-way electromechanical coupling: the circuit's voltage acts on the structure through the same coefficient that "
                          "drives the circuit");
    assumptions.push_back("no dielectric or piezoelectric loss; ideal leads and electrodes");
    outside = {"the source's own dynamics and the power it draws",
               "the sound that passes the face, and reflections from a room or other bodies",
               "the fluid's reactive loading of the face (added mass)",
               "dielectric and piezoelectric losses; lead and electrode resistance"};
    (void)system;
}

std::vector<BellRatio> ratios(double useful, double input, double absorbed, double incidentOnFace, double sourcePower, bool rate, const std::string& interval)
{
    const std::string out = rate ? "the time-averaged power in the load resistor" : "the energy delivered to the load resistor";
    const std::string boundary = "the resonator with its transducer and circuit";
    std::vector<BellRatio> r;
    auto add = [&](const char* id, const char* name, const std::string& denominator, double d, bool efficiency, const std::string& b) {
        BellRatio x;
        x.id = id;
        x.name = name;
        x.numerator = out;
        x.denominator = denominator;
        x.interval = interval;
        x.boundary = b;
        x.value = d > 0.0 ? useful / d : 0.0;
        x.efficiency = efficiency;
        r.push_back(std::move(x));
    };
    add("conversion-efficiency", "Conversion efficiency",
        rate ? "the power the blocked sound pressure delivers to the moving face" : "the work the blocked sound pressure does on the moving face", input, true,
        boundary);
    add("transduction-efficiency", "Transduction efficiency",
        rate ? "the power absorbed by the structure (delivered minus re-radiated)" : "the energy absorbed by the structure (work minus re-radiated)",
        absorbed, true, boundary + ", without the re-radiated sound");
    add("capture-ratio", "Capture ratio",
        rate ? "the incident intensity at the face times the face's area" : "the incident intensity at the face times the face's area and the time", incidentOnFace,
        false, "a reference: a resonant absorber collects from an area of the order of the squared wavelength, so this ratio may exceed one");
    if (sourcePower > 0.0)
        add("source-fraction", "Fraction of the source's radiated power",
            rate ? "the power the source radiates into a free field" : "the energy the source radiates into a free field over the interval", sourcePower, true,
            "the source and the resonator: nearly all of the source's sound passes the resonator by");
    return r;
}

// The terms every pathway of Part V.1 is read from: powers (a steady state) or energies
// over the run (a transient); stored energies in J either way.
struct PathwayTerms {
    bool rate = true;
    double sourceReference = 0.0, incidentOnFace = 0.0;
    double input = 0.0, radiated = 0.0, structuralLoss = 0.0, transferred = 0.0;
    double kinetic = 0.0, elastic = 0.0;
    double field = 0.0, loadCapacitor = 0.0, storage = 0.0;
    double useful = 0.0, circuitLoss = 0.0;
    bool radiationIncluded = true, loadHasCapacitor = false, hasStorage = false;
    double attenuation = 0.0;  // Np/m
    std::string circuit;
    bool externalSource = false;  // the face's pressure given by a source outside the chain
};

std::vector<BellPathway> pathwaysOf(const PathwayTerms& t)
{
    const std::string flow = t.rate ? "W" : "J";
    const std::string held = t.rate ? "time-averaged over a period; a steady state's stored energy does not change, so it is not a term of the rate balance"
                                    : "at the end of the run, which starts at rest: the change of the stored energy, a term of the balance";
    std::vector<BellPathway> out;
    auto add = [&](const char* domain, const char* id, const char* name, const char* role, bool represented, double value, const std::string& unit,
                   const std::string& note) {
        BellPathway p;
        p.domain = domain;
        p.id = id;
        p.name = name;
        p.role = role;
        p.represented = represented;
        p.value = represented ? value : 0.0;
        p.unit = unit;
        p.note = note;
        out.push_back(std::move(p));
    };
    // Acoustic.
    if (t.externalSource) {
        add("acoustic", "source", "Power the source radiates", "outside", false, 0.0, flow,
            "the face's pressure is given by a source outside the chain, whose radiated energy is accounted where it is computed");
        add("acoustic", "incident", "Incident acoustic energy", "outside", false, 0.0, flow,
            "the given pressure is the blocked pressure on the face; its incident part is not separated here");
    } else {
        add("acoustic", "source", "Power the source radiates", "outside", true, t.sourceReference, flow,
            "a reference: the prescribed source radiates it into a free field; the source does not belong to the boundary");
        add("acoustic", "incident", "Incident acoustic energy", "outside", true, t.incidentOnFace, flow,
            "a reference: the incident intensity at the face times its area" + std::string(t.rate ? "" : " and the source's on-time") +
                "; what enters the boundary is the sound's work on the face");
    }
    add("acoustic", "work-on-face", "Work of the sound pressure on the moving face", "input", true, t.input, flow,
        "the blocked pressure integrated over the face with each mode's shape, times the modal velocities: the input of the whole");
    add("acoustic", "reflected", "Reflected acoustic energy", "outside", false, 0.0, flow,
        "the reflection of the incident sound by the face held still is in the blocked pressure (its doubling) but does no work on the face "
        "and is not computed; the moving face's re-radiation is the pathway 'radiated'; reflections from a room or other bodies are not modelled");
    add("acoustic", "radiated", "Sound re-radiated by the moving face", "outgoing", t.radiationIncluded, t.radiated, flow,
        t.radiationIncluded ? "the face's radiation resistance times its mean squared velocity: it leaves the boundary"
                            : "not included in this solution: the acoustic stage is reported as incomplete");
    add("acoustic", "transmitted", "Transmitted acoustic energy", "outside", false, 0.0, flow,
        "the back of the face is shielded (a baffle or a sealed housing): no sound passes through the resonator; the sound passing beside it is outside the boundary");
    add("acoustic", "absorption", "Acoustic absorption in the medium", "outside", false, 0.0, flow,
        t.attenuation > 0.0 ? "the medium attenuates the sound on its way to the face (" + std::to_string(t.attenuation) +
                                  " Np/m), which lowers the incident pressure; the medium lies outside the boundary and its heat is not computed"
                            : "the medium is lossless in this configuration; it lies outside the boundary");
    add("acoustic", "into-mechanical", "Acoustic energy transferred into mechanical motion", "internal", true, t.input - t.radiated, flow,
        "the work on the face minus the re-radiated sound: what the acoustic stage passes to the resonator");
    // Mechanical.
    add("mechanical", "kinetic", "Kinetic energy", "stored", true, t.kinetic, "J", "of the modes, " + held);
    add("mechanical", "elastic", "Elastic strain energy", "stored", true, t.elastic, "J", "of the modes, " + held);
    add("mechanical", "damping", "Mechanical damping", "dissipated", true, t.structuralLoss, flow,
        "the modal damping times the squared modal velocities: heat in the structure");
    add("mechanical", "into-piezoelectric", "Energy transferred into the piezoelectric coupling", "internal", true, t.transferred, flow,
        "the coupling force times the velocity (theta V v): what the resonator passes to the circuit");
    // Electrical.
    add("electrical", "field", "Electrical field energy of the transducer", "stored", true, t.field, "J",
        "in the clamped capacitance of the piezoelectric layers, " + held);
    add("electrical", "capacitive", "Capacitive storage in the load", "stored", true, t.loadCapacitor, "J",
        t.loadHasCapacitor ? "in the load network's capacitor, " + held : "the load network (" + t.circuit + ") has no capacitor: zero");
    add("electrical", "circuit-loss", "Resistive and diode dissipation in the circuit", "dissipated", true, t.circuitLoss, flow,
        t.circuit == "rectifier-storage" ? "the diodes' forward drop times the bridge current; leads and electrodes are ideal"
                                         : "no loss besides the load resistor: zero; leads and electrodes are ideal");
    add("electrical", "load", "Load power", "useful", true, t.useful, flow, "in the load resistor: the useful output");
    add("electrical", "storage", "Energy delivered to storage", "stored", true, t.storage, "J",
        t.hasStorage ? "on the rectifier's storage capacitor at the end of the run"
                     : (t.rate ? "a steady state delivers nothing more to storage over a period, and " : "") + std::string("the load network (") +
                           t.circuit + ") has no storage capacitor: zero");
    add("electrical", "dielectric-loss", "Dielectric and piezoelectric loss", "outside", false, 0.0, flow,
        "not modelled: the material constants are lossless");
    return out;
}

}  // namespace

json BellPathway::toJson() const
{
    json j = {{"domain", domain}, {"id", id}, {"name", name}, {"role", role}, {"represented", represented}, {"unit", unit}, {"note", note}};
    j["value"] = represented ? json(value) : json(nullptr);
    return j;
}

json BellSolveOptions::toJson() const
{
    return {{"fidelity", std::string(toString(fidelity))}, {"modes", fidelity == BellFidelity::Modal ? modes : 1}, {"radiation", radiation},
            {"pointsAlong", pointsAlong}, {"pointsAcross", pointsAcross}, {"tolerances", tolerances.toJson()}};
}

json BellRatio::toJson() const
{
    return {{"id", id}, {"name", name}, {"value", value}, {"numerator", numerator}, {"denominator", denominator},
            {"interval", interval}, {"boundary", boundary}, {"efficiency", efficiency}};
}

Result<BellHarmonicResult> solveBellHarmonic(const ElectricBellSystem& system, double frequencyHz, const BellSolveOptions& options)
{
    using R = Result<BellHarmonicResult>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    const conversion::LoadCircuit circuit = bellCircuit(system);
    if (!circuit.linear())
        return R::failure("a rectifier is nonlinear: it has no harmonic solution; solve the transient");
    const double f = frequencyHz > 0.0 ? frequencyHz : system.source.frequency;
    if (!(f > 0.0) || !std::isfinite(f))
        return R::failure("the harmonic solution needs a positive frequency");
    auto set = modalSet(system, options);
    if (!set.ok())
        return R::failure(set.message());
    const ModalSet& ms = set.value();
    const int n = int(ms.mass.size());
    const acoustics::Excitation excitation = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const ExposedFace face = bellFace(system);

    BellHarmonicResult out;
    out.frequency = f;
    out.fidelity = options.fidelity;
    out.modes = n;
    Eigen::VectorXcd force(n);
    Eigen::VectorXd areas(n);
    for (int i = 0; i < n; ++i) {
        auto load = faceLoad(excitation, medium, f, face, ms.shapes[size_t(i)], options.pointsAlong, options.pointsAcross);
        if (!load.ok())
            return R::failure(load.message());
        force[i] = load.value().generalizedForce;
        areas[i] = load.value().shapeArea;
        out.forces.push_back(force[i]);
        if (i == 0)
            out.load = load.take();
    }
    auto system2 = conversion::piezoelectricTransduction(ms.mass, ms.stiffness, ms.damping, ms.theta, ms.capacitance, circuit);
    if (!system2.ok())
        return R::failure(system2.message());
    conversion::TransductionSystem ts = system2.take();
    bool radiationMissing = false;
    if (options.radiation) {
        auto radiation = faceRadiation(medium, f, face, areas[0]);
        if (radiation.ok()) {
            out.radiation = radiation.take();
            const double perArea = out.radiation.resistance / (areas[0] * areas[0]);
            ts.radiationDamping = perArea * areas * areas.transpose();
        } else {
            radiationMissing = true;
            out.warnings.push_back("the face's radiation is not included: " + radiation.message());
        }
    }
    auto solved = conversion::solveHarmonic(ts, force, f);
    if (!solved.ok())
        return R::failure(solved.message());
    out.solution = solved.take();
    const double w = 2.0 * kPi * f;
    Complex strain = 0.0;
    for (int i = 0; i < n; ++i) {
        out.tipDisplacement += out.solution.displacement[i];
        strain += out.solution.displacement[i] * ms.rootCurvature[size_t(i)];
    }
    out.tipVelocity = kJ * w * out.tipDisplacement;
    out.maxStrain = std::abs(strain) * ms.outerFibre / (system.resonator.length * system.resonator.length);
    if (circuit.shorted()) {
        // The short carries the transducer's whole current, theta . v.
        Complex current = 0.0;
        for (int i = 0; i < n; ++i)
            current += ms.theta[i] * out.solution.velocity[i];
        out.current = current;
        out.charge = current / (kJ * w);
    } else {
        out.voltage = out.solution.electrical[0];
        out.loadState = conversion::loadPhasors(circuit, w, out.voltage);
        out.current = out.loadState.current;
        out.charge = out.loadState.charge;
    }
    const conversion::HarmonicEnergy& e = out.solution.energy;
    out.inputPower = e.input;
    out.radiatedPower = e.radiated;
    out.absorbedPower = e.input - e.radiated;
    out.structuralLoss = e.structuralLoss;
    out.transferredPower = e.transferred;
    out.terminalPower = 0.5 * std::real(out.voltage * std::conj(out.current));
    out.loadPower = out.loadState.averagePower;
    out.peakLoadPower = out.loadState.peakPower;
    out.kineticEnergy = e.kinetic;
    out.elasticEnergy = e.elastic;
    out.electricalEnergy = e.electrical;
    out.incidentIntensity = out.load.incidentIntensity;
    out.incidentPowerOnFace = out.load.incidentPower;
    out.sourcePower = acoustics::excitationPower(excitation, medium);
    out.linearity = std::abs(out.load.blockedPressure) / system.medium.ambientPressure;
    if (out.linearity > 0.01)
        out.warnings.push_back("the sound pressure on the face is more than 1 % of the ambient pressure: linear acoustics is doubtful");
    if (out.load.nonUniformity > 0.1)
        out.warnings.push_back("the pressure varies by more than 10 % over the face: a uniform-pressure estimate would be wrong; the force is integrated");
    if (out.maxStrain > 5e-4)
        out.warnings.push_back("the bending strain exceeds 5e-4: piezoelectric ceramics are no longer linear, and may crack");
    commonAssumptions(system, ms, out.load, out.assumptions, out.outsideBoundary);
    for (const auto& a : out.radiation.assumptions)
        out.assumptions.push_back(a);
    out.ratios = ratios(out.loadPower, out.inputPower, out.absorbedPower, out.incidentPowerOnFace, out.sourcePower, true,
                        "time-averaged over a period of the steady harmonic state");
    out.capacitance = ms.capacitance;
    out.circuit = system.circuit.kind;
    {
        PathwayTerms t;
        t.rate = true;
        t.sourceReference = out.sourcePower;
        t.incidentOnFace = out.incidentPowerOnFace;
        t.input = out.inputPower;
        t.radiated = out.radiatedPower;
        t.structuralLoss = out.structuralLoss;
        t.transferred = out.transferredPower;
        t.kinetic = out.kineticEnergy;
        t.elastic = out.elasticEnergy;
        t.field = 0.25 * ms.capacitance * std::norm(out.voltage);  // the load's capacitor separately
        t.loadCapacitor = out.loadState.storedAverage;
        t.useful = out.loadPower;
        t.circuitLoss = out.terminalPower - out.loadPower;  // zero for ideal linear elements
        t.radiationIncluded = options.radiation && !radiationMissing;
        t.loadHasCapacitor = circuit.loadCapacitance() > 0.0;
        t.attenuation = system.medium.attenuation;
        t.circuit = system.circuit.kind;
        out.pathways = pathwaysOf(t);
    }

    // The chain: four stages, each balance from independently computed terms.
    using conversion::ConversionStage;
    using conversion::EnergyForm;
    const std::string model = std::string("coupling/ElectricBellResponse (") + std::string(toString(out.fidelity)) + ")";
    ConversionStage loading;
    loading.id = "acoustic-loading";
    loading.name = "Sound pressure working on the face";
    loading.mechanism = "acoustic-pressure-loading";
    loading.model = model;
    loading.inputForm = EnergyForm::Acoustic;
    loading.outputForm = EnergyForm::Mechanical;
    loading.input = e.input;                              // 1/2 Re(F^H v)
    loading.output = e.structuralLoss + e.transferred;    // what the structure does with it
    loading.otherOutputs = {{"sound radiated by the moving face", EnergyForm::Acoustic, e.radiated}};
    loading.coupling = {{"blockedPressureFactor", face.blockedFactor()}, {"radiationResistance", out.radiation.resistance}};
    loading.boundaryConditions = {system.resonator.mounting == "baffle" ? "the face flush in a rigid baffle" : "the face over a small sealed housing"};
    loading.assumptions = out.load.assumptions;
    if (radiationMissing)
        loading.missing.push_back("the sound radiated by the face (not short against the wavelength: no simple-source resistance)");
    if (!options.radiation)
        loading.missing.push_back("the sound radiated by the face (switched off)");
    ConversionStage resonator;
    resonator.id = "resonator";
    resonator.name = "Mechanical resonator";
    resonator.mechanism = "structural-resonance";
    resonator.model = model;
    resonator.inputForm = EnergyForm::Mechanical;
    resonator.outputForm = EnergyForm::Mechanical;
    resonator.input = e.input - e.radiated;
    resonator.dissipated = e.structuralLoss;
    resonator.output = e.transferred;
    resonator.storedPeak = 2.0 * std::max(e.kinetic, e.elastic);
    resonator.coupling = {{"dampingRatio", ms.damping[0] / (2.0 * std::sqrt(ms.stiffness[0] * ms.mass[0]))}};
    resonator.boundaryConditions = {"clamped at the root, free at the tip"};
    resonator.assumptions = ms.assumptions;
    ConversionStage transducer;
    transducer.id = "transducer";
    transducer.name = "Piezoelectric transducer";
    transducer.mechanism = "piezoelectric";
    transducer.model = model;
    transducer.inputForm = EnergyForm::Mechanical;
    transducer.outputForm = EnergyForm::Electrical;
    transducer.input = e.transferred;        // 1/2 Re(v^H theta V)
    transducer.output = out.terminalPower;   // 1/2 Re(V conj(I))
    transducer.storedPeak = 2.0 * e.electrical;
    transducer.coupling = {{"theta", ms.theta[0]}, {"couplingSquared", ms.couplingSquared}, {"capacitance", ms.capacitance}};
    transducer.boundaryConditions = {"equipotential electrodes; " + system.circuit.kind + " circuit at the terminals"};
    transducer.assumptions = {"linear piezoelectricity without dielectric or piezoelectric loss"};
    ConversionStage loadStage;
    loadStage.id = "electrical-load";  // not "load": that is the ledger's own sink
    loadStage.name = "Electrical load";
    loadStage.mechanism = "electrical-load";
    loadStage.model = "conversion/LoadCircuit";
    loadStage.inputForm = EnergyForm::Electrical;
    loadStage.outputForm = EnergyForm::Electrical;
    loadStage.input = out.terminalPower;
    loadStage.output = out.loadPower;        // |V|^2 / (2 R)
    loadStage.storedPeak = out.loadState.storedPeak;
    loadStage.boundaryConditions = {system.circuit.kind};
    loadStage.assumptions = {"ideal elements; the load's capacitor exchanges reactive power and takes none on average"};
    out.chain.id = system.id.empty() ? "electric-bell" : system.id;
    out.chain.title = system.name.empty() ? "Electric bell" : system.name;
    out.chain.rate = true;
    out.chain.stages = {loading, resonator, transducer, loadStage};
    accounting::Tolerances tolerances = options.tolerances;
    tolerances.absolute = std::max(tolerances.absolute, 1e-12 * std::abs(e.input));
    out.report = conversion::evaluateChain(out.chain, tolerances);
    out.verified = out.report.status == accounting::CheckStatus::Verified;
    if (!out.verified)
        out.warnings.push_back("the energy accounting is not verified: " + std::string(accounting::toString(out.report.status)));
    return out;
}

json BellHarmonicResult::toJson() const
{
    json pathwaysJson = json::array();
    for (const auto& p : pathways)
        pathwaysJson.push_back(p.toJson());
    json forcesJson = json::array();
    for (const auto& f : forces)
        forcesJson.push_back(complexQuantity(f, "N"));
    json ratiosJson = json::array();
    for (const auto& r : ratios)
        ratiosJson.push_back(r.toJson());
    return {{"frequency", quantity(frequency, "Hz")},
            {"fidelity", std::string(toString(fidelity))},
            {"fidelityStatement", std::string(fidelityStatement(fidelity))},
            {"modes", modes},
            {"acoustic",
             {{"incidentPressure", complexQuantity(load.centrePressure, "Pa")},
              {"blockedPressure", complexQuantity(load.blockedPressure, "Pa")},
              {"nonUniformity", load.nonUniformity},
              {"generalizedForces", forcesJson},
              {"uniformPressureForce", complexQuantity(load.uniformGeneralizedForce, "N")},
              {"incidentIntensity", quantity(incidentIntensity, "W/m^2")},
              {"incidentPowerOnFace", quantity(incidentPowerOnFace, "W")},
              {"sourcePower", quantity(sourcePower, "W")},
              {"radiationResistance", quantity(radiation.resistance, "N s/m")},
              {"addedMassEstimate", quantity(radiation.addedMassEstimate, "kg")},
              {"linearity", linearity}}},
            {"mechanical",
             {{"tipDisplacement", complexQuantity(tipDisplacement, "m")},
              {"tipVelocity", complexQuantity(tipVelocity, "m/s")},
              {"maxStrain", maxStrain},
              {"kineticEnergy", quantity(kineticEnergy, "J")},
              {"elasticEnergy", quantity(elasticEnergy, "J")}}},
            {"electrical",
             {{"voltage", complexQuantity(voltage, "V")},
              {"current", complexQuantity(current, "A")},
              {"charge", complexQuantity(charge, "C")},
              {"averagePower", quantity(loadPower, "W")},
              {"peakPower", quantity(peakLoadPower, "W")},
              {"storedEnergy", quantity(electricalEnergy, "J")}}},
            {"powers",
             {{"input", quantity(inputPower, "W")},
              {"radiated", quantity(radiatedPower, "W")},
              {"absorbed", quantity(absorbedPower, "W")},
              {"structuralLoss", quantity(structuralLoss, "W")},
              {"transferred", quantity(transferredPower, "W")},
              {"terminal", quantity(terminalPower, "W")},
              {"load", quantity(loadPower, "W")}}},
            {"ratios", ratiosJson},
            {"pathways", pathwaysJson},
            {"solver", {{"residual", solution.residual}, {"converged", solution.converged}}},
            {"chain", report.toJson()},
            {"verified", verified},
            {"assumptions", assumptions},
            {"outsideBoundary", outsideBoundary},
            {"warnings", warnings}};
}

Status BellPressureInput::validate() const
{
    if (time.size() < 2 || time.size() != pressure.size())
        return Status::failure("a given pressure needs two or more samples, one value per time");
    for (size_t i = 0; i < time.size(); ++i) {
        if (!std::isfinite(time[i]) || !std::isfinite(pressure[i]))
            return Status::failure("a given pressure must be finite");
        if (i > 0 && !(time[i] > time[i - 1]))
            return Status::failure("the given pressure's times must increase");
    }
    return Status::success();
}

double BellPressureInput::at(double t) const
{
    if (time.empty() || t < time.front() || t > time.back())
        return 0.0;
    const auto it = std::upper_bound(time.begin(), time.end(), t);
    if (it == time.end())
        return pressure.back();
    const size_t i = size_t(it - time.begin());
    if (i == 0)
        return pressure.front();
    const double a = (t - time[i - 1]) / (time[i] - time[i - 1]);
    return pressure[i - 1] + a * (pressure[i] - pressure[i - 1]);
}

namespace {
Result<BellTransientResult> transientOf(const ElectricBellSystem& system, const BellTransientOptions& options, const BellPressureInput* blocked);
}  // namespace

Result<BellTransientResult> solveBellTransient(const ElectricBellSystem& system, const BellTransientOptions& options)
{
    return transientOf(system, options, nullptr);
}

Result<BellTransientResult> solveBellTransient(const ElectricBellSystem& system, const BellTransientOptions& options, const BellPressureInput& blocked)
{
    if (Status v = blocked.validate(); !v)
        return Result<BellTransientResult>::failure(v.message());
    return transientOf(system, options, &blocked);
}

namespace {

Result<BellTransientResult> transientOf(const ElectricBellSystem& system, const BellTransientOptions& options, const BellPressureInput* blocked)
{
    using R = Result<BellTransientResult>;
    if (Status v = system.validate(); !v)
        return R::failure(v.message());
    if (!(options.duration > 0.0) || !std::isfinite(options.duration))
        return R::failure("the transient needs a positive duration");
    if (options.samples < 2 || options.samples > 2000000)
        return R::failure("between 2 and 2e6 samples can be kept");
    auto set = modalSet(system, options.solve);
    if (!set.ok())
        return R::failure(set.message());
    const ModalSet& ms = set.value();
    const int n = int(ms.mass.size());
    const acoustics::Excitation excitation = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const ExposedFace face = bellFace(system);
    const conversion::LoadCircuit circuit = bellCircuit(system);

    std::vector<FaceLoadSignal> loads;
    Eigen::VectorXd areas(n);
    for (int i = 0; i < n; ++i) {
        if (!blocked) {
            auto signal = FaceLoadSignal::create(excitation, medium, face, ms.shapes[size_t(i)], options.solve.pointsAlong, options.solve.pointsAcross);
            if (!signal.ok())
                return R::failure(signal.message());
            loads.push_back(signal.take());
        }
        std::vector<double> xs, ws;
        gaussLegendre01(16, xs, ws);
        double integral = 0.0;
        for (size_t q = 0; q < xs.size(); ++q)
            integral += ws[q] * ms.shapes[size_t(i)](xs[q]);
        areas[i] = integral * face.length * face.width;
    }
    auto built = conversion::piezoelectricTransduction(ms.mass, ms.stiffness, ms.damping, ms.theta, ms.capacitance, circuit);
    if (!built.ok())
        return R::failure(built.message());
    conversion::TransductionSystem ts = built.take();
    BellTransientResult out;
    out.fidelity = options.solve.fidelity;
    out.modes = n;
    bool radiationMissing = false;
    // The radiation resistance grows with the square of the frequency: in time it is
    // evaluated at the source's centre frequency (a narrow-band approximation).
    const double centre = system.source.waveform == "sweep" ? 0.5 * (system.source.frequency + system.source.endFrequency) : system.source.frequency;
    FaceRadiation faceRad;
    if (options.solve.radiation) {
        auto radiation = faceRadiation(medium, centre, face, areas[0]);
        if (radiation.ok()) {
            faceRad = radiation.take();
            ts.radiationDamping = faceRad.resistance / (areas[0] * areas[0]) * areas * areas.transpose();
        } else {
            radiationMissing = true;
            out.warnings.push_back("the face's radiation is not included: " + radiation.message());
        }
    }
    conversion::TransientOptions to;
    to.duration = options.duration;
    to.stepsPerPeriod = 20.0;
    to.energyTolerance = options.energyTolerance;
    double fastest = 0.0;
    for (int i = 0; i < n; ++i)
        fastest = std::max(fastest, std::sqrt((ms.stiffness[i] + ms.theta[i] * ms.theta[i] / ms.capacitance) / ms.mass[i]) / (2.0 * kPi));
    fastest = std::max(fastest, std::max(system.source.frequency, system.source.endFrequency));
    to.step = 1.0 / (std::max(options.stepsPerPeriod, 20.0) * fastest);
    if (circuit.linear() && !circuit.shorted() && circuit.conductance() > 0.0)
        to.step = std::min(to.step, 0.5 * (ms.capacitance + circuit.loadCapacitance()) / circuit.conductance());
    const double steps = std::ceil(options.duration / to.step);
    to.step = options.duration / steps;
    to.stride = std::max(1, int(steps / options.samples));
    auto force = [&](double t, Eigen::VectorXd& f) {
        if (blocked) {
            // Uniform over the face, pushing into it (against the deflection's positive sense along
            // the face's normal): the generalized force is minus p times the mode's displaced area.
            const double p = blocked->at(t);
            for (int i = 0; i < n; ++i)
                f[i] = -p * areas[i];
            return;
        }
        for (int i = 0; i < n; ++i)
            f[i] = loads[size_t(i)].force(t);
    };
    auto run = conversion::solveTransient(ts, force, to, circuit.linear() ? nullptr : &circuit);
    if (!run.ok())
        return R::failure(run.message());
    const conversion::TransientSolution& sol = run.value();
    out.step = sol.step;
    out.duration = options.duration;
    if (blocked) {
        out.arrival = blocked->time.back();
        for (size_t k = 0; k < blocked->time.size(); ++k)
            if (blocked->pressure[k] != 0.0) {
                out.arrival = blocked->time[k];
                break;
            }
    } else {
        out.arrival = loads[0].firstArrival();
    }
    out.switches = sol.switches;
    for (const auto& s : sol.samples) {
        BellTransientSample p;
        p.time = s.time;
        p.pressure = blocked ? blocked->at(s.time) : loads[0].centrePressure(s.time);
        p.force = s.force0;
        p.tipDisplacement = s.displacement.sum();
        p.tipVelocity = s.velocity.sum();
        p.voltage = s.electrical.size() > 0 ? s.electrical[0] : 0.0;
        p.storageVoltage = s.storage;
        p.inputPower = s.inputPower;
        p.loadPower = s.usefulPower;
        p.work = s.work;
        p.radiated = s.radiated;
        p.structuralLoss = s.structuralLoss;
        p.transferred = s.transferred;
        p.useful = s.useful;
        p.circuitLoss = s.otherLoss;
        p.kinetic = s.kinetic;
        p.elastic = s.elastic;
        p.electricalStored = s.electricalStored;
        p.residual = s.residual;
        out.peakLoadPower = std::max(out.peakLoadPower, p.loadPower);
        out.samples.push_back(p);
    }
    const BellTransientSample& last = out.samples.back();
    out.work = last.work;
    out.radiated = last.radiated;
    out.structuralLoss = last.structuralLoss;
    out.useful = last.useful;
    out.circuitLoss = last.circuitLoss;
    out.storedMechanical = last.kinetic + last.elastic;
    out.storedElectrical = last.electricalStored;
    out.averageLoadPower = out.useful / options.duration;
    out.maxResidual = sol.maxResidual;
    out.relativeResidual = sol.relativeResidual;
    out.transferResidual = sol.transferResidual;
    out.balanced = sol.balanced;
    for (const auto& note : sol.notes)
        out.warnings.push_back(note);

    FaceLoad reference;
    if (!blocked)
        if (auto load = faceLoad(excitation, medium, centre, face, ms.shapes[0], options.solve.pointsAlong, options.solve.pointsAcross); load.ok())
            reference = load.take();
    commonAssumptions(system, ms, reference, out.assumptions, out.outsideBoundary);
    if (blocked) {
        // The system's own source is not the one: its statements go, the given pressure's come.
        out.assumptions.erase(std::remove_if(out.assumptions.begin(), out.assumptions.end(),
                                             [](const std::string& a) { return a.find("the source is prescribed") != std::string::npos; }),
                              out.assumptions.end());
        out.assumptions.push_back("the face's blocked pressure is given in time (" + (blocked->origin.empty() ? std::string("an external source") : blocked->origin) +
                                  "), uniform over the face, linear between its samples");
        out.outsideBoundary.front() = "the source of the given pressure (computed elsewhere, its energy accounted there)";
    }
    for (const auto& a : faceRad.assumptions)
        out.assumptions.push_back(a);
    if (options.solve.radiation && !radiationMissing)
        out.assumptions.push_back("the radiation resistance is evaluated at the source's centre frequency (narrow band)");
    out.assumptions.push_back("fourth-order Runge-Kutta at a fixed step of " + std::to_string(out.step) + " s, from rest");
    // The on-time of the source, for the reference energies.
    const double on = blocked ? 0.0 : std::min(options.duration, system.source.waveform == "harmonic" ? options.duration : system.source.duration);
    out.ratios = ratios(out.useful, out.work, out.work - out.radiated, reference.incidentPower * on,
                        acoustics::excitationPower(excitation, medium) * on, false,
                        "from t = 0 to t = " + std::to_string(options.duration) + " s, starting at rest (the references over the source's on-time)");
    if (blocked)  // no incident intensity or source power of the chain's own: only the efficiencies of the boundary remain
        out.ratios.erase(std::remove_if(out.ratios.begin(), out.ratios.end(), [](const BellRatio& r) { return r.id == "capture-ratio" || r.id == "source-fraction"; }),
                         out.ratios.end());
    out.capacitance = ms.capacitance;
    out.loadCapacitance = circuit.linear() ? circuit.loadCapacitance() : 0.0;
    out.storageCapacitance = circuit.linear() ? 0.0 : system.circuit.storageCapacitance;
    out.circuit = system.circuit.kind;
    {
        // The electrical stored energy split by where it is held, from the end state.
        const double v = circuit.shorted() ? 0.0 : last.voltage;
        PathwayTerms t;
        t.rate = false;
        t.sourceReference = acoustics::excitationPower(excitation, medium) * on;
        t.incidentOnFace = reference.incidentPower * on;
        t.input = last.work;
        t.radiated = last.radiated;
        t.structuralLoss = last.structuralLoss;
        t.transferred = last.transferred;
        t.kinetic = last.kinetic;
        t.elastic = last.elastic;
        t.field = 0.5 * ms.capacitance * v * v;
        t.loadCapacitor = 0.5 * out.loadCapacitance * v * v;
        t.storage = 0.5 * out.storageCapacitance * last.storageVoltage * last.storageVoltage;
        t.useful = last.useful;
        t.circuitLoss = last.circuitLoss;
        t.radiationIncluded = options.solve.radiation && !radiationMissing;
        t.loadHasCapacitor = out.loadCapacitance > 0.0;
        t.hasStorage = out.storageCapacitance > 0.0;
        t.attenuation = system.medium.attenuation;
        t.circuit = system.circuit.kind;
        t.externalSource = blocked != nullptr;
        out.pathways = pathwaysOf(t);
    }

    using conversion::ConversionStage;
    using conversion::EnergyForm;
    const std::string model = std::string("coupling/ElectricBellResponse (") + std::string(toString(out.fidelity)) + ", transient)";
    ConversionStage loading;
    loading.id = "acoustic-loading";
    loading.name = "Sound pressure working on the face";
    loading.mechanism = "acoustic-pressure-loading";
    loading.model = model;
    loading.inputForm = EnergyForm::Acoustic;
    loading.outputForm = EnergyForm::Mechanical;
    loading.input = last.work;
    loading.output = last.structuralLoss + last.transferred + out.storedMechanical;
    loading.otherOutputs = {{"sound radiated by the moving face", EnergyForm::Acoustic, last.radiated}};
    if (radiationMissing || !options.solve.radiation)
        loading.missing.push_back("the sound radiated by the face");
    ConversionStage resonator;
    resonator.id = "resonator";
    resonator.name = "Mechanical resonator";
    resonator.mechanism = "structural-resonance";
    resonator.model = model;
    resonator.inputForm = EnergyForm::Mechanical;
    resonator.outputForm = EnergyForm::Mechanical;
    resonator.input = last.work - last.radiated;
    resonator.dissipated = last.structuralLoss;
    resonator.storedChange = out.storedMechanical;
    resonator.output = last.transferred;
    ConversionStage circuitStage;
    circuitStage.id = "transducer-and-circuit";
    circuitStage.name = "Piezoelectric transducer and circuit";
    circuitStage.mechanism = "piezoelectric";
    circuitStage.model = model;
    circuitStage.inputForm = EnergyForm::Mechanical;
    circuitStage.outputForm = EnergyForm::Electrical;
    circuitStage.input = last.transferred;
    circuitStage.output = last.useful;
    circuitStage.dissipated = last.circuitLoss;
    circuitStage.storedChange = last.electricalStored;
    circuitStage.coupling = {{"theta", ms.theta[0]}, {"couplingSquared", ms.couplingSquared}, {"capacitance", ms.capacitance}};
    circuitStage.boundaryConditions = {system.circuit.kind};
    out.chain.id = system.id.empty() ? "electric-bell" : system.id;
    out.chain.title = (system.name.empty() ? "Electric bell" : system.name) + " (transient)";
    out.chain.rate = false;
    out.chain.stages = {loading, resonator, circuitStage};
    accounting::Tolerances tolerances = options.solve.tolerances;
    tolerances.relative = std::max(tolerances.relative, options.energyTolerance);
    tolerances.absolute = std::max(tolerances.absolute, 1e-12 * std::abs(last.work));
    out.report = conversion::evaluateChain(out.chain, tolerances);
    out.verified = out.balanced && out.report.status == accounting::CheckStatus::Verified;
    if (!out.verified)
        out.warnings.push_back("the energy accounting is not verified: the balance or a stage exceeds its tolerance");
    return out;
}

}  // namespace

json BellTransientResult::toJson(bool withSamples) const
{
    json ratiosJson = json::array();
    for (const auto& r : ratios)
        ratiosJson.push_back(r.toJson());
    json pathwaysJson = json::array();
    for (const auto& p : pathways)
        pathwaysJson.push_back(p.toJson());
    json j = {{"fidelity", std::string(toString(fidelity))},
              {"fidelityStatement", std::string(fidelityStatement(fidelity))},
              {"modes", modes},
              {"step", quantity(step, "s")},
              {"duration", quantity(duration, "s")},
              {"arrival", quantity(arrival, "s")},
              {"energies",
               {{"work", quantity(work, "J")},
                {"radiated", quantity(radiated, "J")},
                {"structuralLoss", quantity(structuralLoss, "J")},
                {"useful", quantity(useful, "J")},
                {"circuitLoss", quantity(circuitLoss, "J")},
                {"storedMechanical", quantity(storedMechanical, "J")},
                {"storedElectrical", quantity(storedElectrical, "J")}}},
              {"peakLoadPower", quantity(peakLoadPower, "W")},
              {"averageLoadPower", quantity(averageLoadPower, "W")},
              {"balance",
               {{"maxResidual", quantity(maxResidual, "J")},
                {"relativeResidual", relativeResidual},
                {"transferResidual", quantity(transferResidual, "J")},
                {"balanced", balanced}}},
              {"switches", switches},
              {"ratios", ratiosJson},
              {"pathways", pathwaysJson},
              {"chain", report.toJson()},
              {"verified", verified},
              {"assumptions", assumptions},
              {"outsideBoundary", outsideBoundary},
              {"warnings", warnings}};
    if (withSamples) {
        json t = json::array(), p = json::array(), x = json::array(), v = json::array(), vs = json::array(), pl = json::array(), wk = json::array(),
             us = json::array(), st = json::array(), res = json::array();
        for (const auto& s : samples) {
            t.push_back(s.time);
            p.push_back(s.pressure);
            x.push_back(s.tipDisplacement);
            v.push_back(s.voltage);
            vs.push_back(s.storageVoltage);
            pl.push_back(s.loadPower);
            wk.push_back(s.work);
            us.push_back(s.useful);
            st.push_back(s.kinetic + s.elastic + s.electricalStored);
            res.push_back(s.residual);
        }
        j["series"] = {{"time", {{"unit", "s"}, {"values", t}}},
                       {"pressure", {{"unit", "Pa"}, {"values", p}}},
                       {"tipDisplacement", {{"unit", "m"}, {"values", x}}},
                       {"voltage", {{"unit", "V"}, {"values", v}}},
                       {"storageVoltage", {{"unit", "V"}, {"values", vs}}},
                       {"loadPower", {{"unit", "W"}, {"values", pl}}},
                       {"work", {{"unit", "J"}, {"values", wk}}},
                       {"usefulEnergy", {{"unit", "J"}, {"values", us}}},
                       {"storedEnergy", {{"unit", "J"}, {"values", st}}},
                       {"residual", {{"unit", "J"}, {"values", res}}}};
    }
    return j;
}

// --- the ledger and its diagnostics -----------------------------------------------------------

accounting::Ledger bellLedger(const BellHarmonicResult& result)
{
    accounting::Ledger l = conversion::chainLedger(result.chain);
    l.sourceKind = "conversion.electric-bell";
    l.solver = "coupling/ElectricBellResponse (" + std::string(toString(result.fidelity)) + ", harmonic)";
    l.notes.push_back(std::string(fidelityStatement(result.fidelity)));
    l.notes.push_back("the accounting boundary is the resonator with its transducer and circuit; the source's own power (" +
                      std::to_string(result.sourcePower) + " W) and the sound passing the face are outside it");
    for (const auto& o : result.outsideBoundary)
        l.notes.push_back("outside the boundary: " + o);
    return l;
}

accounting::Ledger bellLedger(const BellTransientResult& result)
{
    accounting::Ledger l = conversion::chainLedger(result.chain);
    l.sourceKind = "conversion.electric-bell";
    l.solver = "coupling/ElectricBellResponse (" + std::string(toString(result.fidelity)) + ", transient)";
    l.basis = accounting::Basis::Interval;
    l.t0 = 0.0;
    l.t1 = result.duration;
    for (const auto& s : result.samples)
        l.times.push_back(s.time);
    auto series = [&](double BellTransientSample::* field) {
        std::vector<double> out;
        out.reserve(result.samples.size());
        for (const auto& s : result.samples)
            out.push_back(s.*field);
        return out;
    };
    // The cumulative terms in time, on the exchanges they belong to.
    for (auto& x : l.exchanges) {
        if (x.id == "in")
            x.history = series(&BellTransientSample::work);
        else if (x.id == "acoustic-loading.out0")
            x.history = series(&BellTransientSample::radiated);
        else if (x.id == "resonator.dissipation")
            x.history = series(&BellTransientSample::structuralLoss);
        else if (x.id == "resonator->transducer-and-circuit")
            x.history = series(&BellTransientSample::transferred);
        else if (x.id == "transducer-and-circuit->load")
            x.history = series(&BellTransientSample::useful);
        else if (x.id == "transducer-and-circuit.dissipation")
            x.history = series(&BellTransientSample::circuitLoss);
    }
    for (auto& h : l.holdings) {
        if (h.entity == "resonator") {
            h.form = "kinetic and elastic";
            for (const auto& s : result.samples)
                h.history.push_back(s.kinetic + s.elastic);
        } else if (h.entity == "transducer-and-circuit") {
            h.form = "field.electric";
            h.history = series(&BellTransientSample::electricalStored);
        }
    }
    // The balance in time, as a check of the ledger's own.
    accounting::Check c;
    c.model = "energy-balance";
    c.title = "Work of the sound against losses, load and stored energy";
    c.system = l.id;
    c.family = accounting::Family::Energy;
    c.scope = "global";
    c.unit = "J";
    c.times = l.times;
    c.residualHistory = series(&BellTransientSample::residual);
    c.residual = {result.samples.empty() ? 0.0 : result.samples.back().residual, 0.0, 0.0};
    c.input = {result.work, 0.0, 0.0};
    c.scale = std::max(std::abs(result.work), result.storedMechanical + result.storedElectrical);
    c.relative = result.relativeResidual;
    c.numericalError = result.maxResidual;
    c.status = result.balanced ? accounting::CheckStatus::Verified : accounting::CheckStatus::Exceeded;
    c.notes.push_back("the largest imbalance over the run is " + std::to_string(result.maxResidual) + " J");
    l.checks.push_back(c);
    l.notes.push_back(std::string(fidelityStatement(result.fidelity)));
    l.notes.push_back("the accounting boundary is the resonator with its transducer and circuit; the source's own power and the sound passing the face are outside it");
    for (const auto& o : result.outsideBoundary)
        l.notes.push_back("outside the boundary: " + o);
    return l;
}

json BellEnergyDiagnostics::toJson() const
{
    const char* unit = basis == "rate" ? "W" : "J";
    json j = {{"basis", basis},
              {"unit", unit},
              {"input", input},
              {"stored", stored},
              {"useful", useful},
              {"dissipated", dissipated},
              {"outgoing", outgoing},
              {"residual", residual},
              {"relativeResidual", relativeResidual},
              {"maxImbalance", maxImbalance},
              {"transferResidual", transferResidual},
              {"tolerance", tolerance},
              {"toleranceBasis", toleranceBasis},
              {"withinTolerance", withinTolerance}};
    if (!times.empty())
        j["balance"] = {{"time", {{"unit", "s"}, {"values", times}}}, {"residual", {{"unit", "J"}, {"values", residualHistory}}}};
    json domainsJson = json::array();
    for (const auto& x : domains)
        domainsJson.push_back({{"domain", x.domain},
                               {"held", {{"value", x.held}, {"unit", "J"}}},
                               {"received", x.received},
                               {"stored", x.stored},
                               {"passedOn", x.passedOn},
                               {"dissipated", x.dissipated},
                               {"outgoing", x.outgoing},
                               {"residual", x.residual},
                               {"unit", unit}});
    j["domains"] = domainsJson;
    json transfersJson = json::array();
    for (const auto& l : transfers)
        transfersJson.push_back({{"from", l.from}, {"to", l.to}, {"leaving", l.leaving}, {"entering", l.entering},
                                 {"residual", l.leaving - l.entering}, {"joined", l.joined}, {"unit", unit}, {"note", l.note}});
    j["transfers"] = transfersJson;
    json pathwaysJson = json::array();
    for (const auto& p : pathways)
        pathwaysJson.push_back(p.toJson());
    j["pathways"] = pathwaysJson;
    json power = {{"average", {{"value", averagePower}, {"unit", "W"}}},
                  {"peak", {{"value", peakPower}, {"unit", "W"}}},
                  {"intervalEnergy", {{"value", intervalEnergy}, {"unit", "J"}}},
                  {"interval", interval}};
    if (!loadPowerHistory.empty())
        power["instantaneous"] = {{"time", {{"unit", "s"}, {"values", times}}}, {"power", {{"unit", "W"}, {"values", loadPowerHistory}}}};
    j["loadPower"] = power;
    j["efficiency"] = efficiency.toJson();
    return j;
}

namespace {

BellRatio conversionEfficiency(const std::vector<BellRatio>& ratios)
{
    for (const auto& r : ratios)
        if (r.id == "conversion-efficiency")
            return r;
    return {};
}

double pathwayValue(const std::vector<BellPathway>& pathways, const char* id)
{
    for (const auto& p : pathways)
        if (p.id == id)
            return p.value;
    return 0.0;
}

}  // namespace

BellEnergyDiagnostics bellEnergyDiagnostics(const BellHarmonicResult& r, double tolerance)
{
    BellEnergyDiagnostics d;
    d.basis = "rate";
    d.input = r.inputPower;
    d.stored = 0.0;  // a steady state: the stored energy does not change over a period
    d.useful = r.loadPower;
    d.dissipated = r.structuralLoss;
    d.outgoing = r.radiatedPower;
    d.residual = d.input - d.stored - d.useful - d.dissipated - d.outgoing;
    d.relativeResidual = d.input != 0.0 ? std::abs(d.residual) / std::abs(d.input) : 0.0;
    d.maxImbalance = std::abs(d.residual);
    d.transferResidual = r.transferredPower - r.loadPower;
    d.tolerance = tolerance;
    d.toleranceBasis = "the rounding of one scaled linear solve: far below the tolerance when the solve has converged";
    d.withinTolerance = d.relativeResidual <= tolerance && r.verified;
    // By domain: the sound's work passes through the structure into the circuit; a steady
    // state stores nothing more over a period, so its holdings are not terms of the balance.
    const double held = pathwayValue(r.pathways, "field") + pathwayValue(r.pathways, "capacitive");
    d.domains = {{"acoustic", 0.0, r.inputPower, 0.0, r.absorbedPower, 0.0, r.radiatedPower, 0.0},
                 {"mechanical", r.kineticEnergy + r.elasticEnergy, r.absorbedPower, 0.0, r.transferredPower, r.structuralLoss, 0.0, 0.0},
                 {"electrical", held, r.transferredPower, 0.0, r.loadPower, r.terminalPower - r.loadPower, 0.0, 0.0}};
    for (auto& x : d.domains)
        x.residual = x.received - x.stored - x.passedOn - x.dissipated - x.outgoing;
    d.transfers = r.report.links;
    d.pathways = r.pathways;
    d.averagePower = r.loadPower;
    d.peakPower = r.peakLoadPower;
    d.intervalEnergy = r.frequency > 0.0 ? r.loadPower / r.frequency : 0.0;
    d.interval = "one period of the steady state (" + std::to_string(r.frequency > 0.0 ? 1.0 / r.frequency : 0.0) + " s)";
    d.efficiency = conversionEfficiency(r.ratios);
    return d;
}

BellEnergyDiagnostics bellEnergyDiagnostics(const BellTransientResult& r, double tolerance)
{
    BellEnergyDiagnostics d;
    d.basis = "interval";
    d.input = r.work;
    d.stored = r.storedMechanical + r.storedElectrical;
    d.useful = r.useful;
    d.dissipated = r.structuralLoss + r.circuitLoss;
    d.outgoing = r.radiated;
    d.residual = d.input - d.stored - d.useful - d.dissipated - d.outgoing;
    d.relativeResidual = r.relativeResidual;
    d.maxImbalance = r.maxResidual;
    d.transferResidual = r.transferResidual;
    for (const auto& s : r.samples) {
        d.times.push_back(s.time);
        d.residualHistory.push_back(s.residual);
    }
    if (tolerance > 0.0) {
        d.tolerance = tolerance;
        d.toleranceBasis = "stated by the caller";
        d.withinTolerance = d.relativeResidual <= tolerance;
    } else {
        d.tolerance = r.switches > 0 ? 1e-2 : 1e-6;
        d.toleranceBasis = r.switches > 0 ? "the rectifier's switching instants are resolved to one time step"
                                          : "the fourth-order step error of the Runge-Kutta integration at the step used";
        d.withinTolerance = r.balanced;
    }
    // By domain, over the run from rest: the stored terms are the energies held at the end.
    const double transferred = r.samples.empty() ? 0.0 : r.samples.back().transferred;
    d.domains = {{"acoustic", 0.0, r.work, 0.0, r.work - r.radiated, 0.0, r.radiated, 0.0},
                 {"mechanical", r.storedMechanical, r.work - r.radiated, r.storedMechanical, transferred, r.structuralLoss, 0.0, 0.0},
                 {"electrical", r.storedElectrical, transferred, r.storedElectrical, r.useful, r.circuitLoss, 0.0, 0.0}};
    for (auto& x : d.domains)
        x.residual = x.received - x.stored - x.passedOn - x.dissipated - x.outgoing;
    d.transfers = r.report.links;
    d.pathways = r.pathways;
    d.averagePower = r.averageLoadPower;
    d.peakPower = r.peakLoadPower;
    d.intervalEnergy = r.useful;
    d.interval = "from t = 0 to t = " + std::to_string(r.duration) + " s, starting at rest";
    for (const auto& s : r.samples)
        d.loadPowerHistory.push_back(s.loadPower);
    d.efficiency = conversionEfficiency(r.ratios);
    return d;
}

}  // namespace resonant::coupling
