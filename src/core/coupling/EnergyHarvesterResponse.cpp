#include "coupling/EnergyHarvesterResponse.h"

#include "acoustics/SourceExcitation.h"
#include "coupling/CavityResonators.h"
#include "coupling/HandBell.h"
#include "coupling/HarvesterMaterials.h"
#include "coupling/HarvesterStructures.h"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace resonant::coupling {

using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;
const Complex kJ(0.0, 1.0);

json quantity(double value, const char* unit)
{
    return {{"value", value}, {"unit", unit}};
}

json complexJson(Complex c)
{
    return {{"re", c.real()}, {"im", c.imag()}, {"abs", std::abs(c)}};
}

// The device's cantilevers: the first as the solvers see it (its architected layers resolved), then the cavity's others.
std::vector<ElectricBellSystem> cantileversOf(const HarvesterDevice& device, const ElectricBellSystem& system)
{
    std::vector<ElectricBellSystem> all = {system};
    for (const auto& s : device.cavityResonators)
        all.push_back(s);
    return all;
}

// The ratios of the boundary: what each is a ratio of, and whether it is an efficiency.
std::vector<BellRatio> harvesterRatios(const HarvesterDevice& device, const HarvesterHarmonicResult& r, std::vector<std::string>& warnings)
{
    std::vector<BellRatio> out;
    const bool available = device.boundary.incidentReference == "available";
    const double reference = available ? r.availablePower : r.incidentPowerOnAperture;
    const std::string referenceName = available ? "the available power (the most a passive receiver of the aperture takes from the wave)"
                                                : "the incident intensity times the aperture's physical area";
    const std::string interval = "a period of the steady state";
    auto add = [&](const char* id, const char* name, const std::string& numerator, const std::string& denominator, double num, double den, bool efficiency,
                   const std::string& boundary) {
        BellRatio x;
        x.id = id;
        x.name = name;
        x.numerator = numerator;
        x.denominator = denominator;
        x.interval = interval;
        x.boundary = boundary;
        x.value = den > 0.0 ? num / den : 0.0;
        x.efficiency = efficiency;
        out.push_back(std::move(x));
    };
    const bool referenceKnown = reference > 0.0 && (!available || r.availableKnown);
    if (device.boundary.inflow == "aperture" && referenceKnown) {
        add("capture", available ? "Acoustic capture efficiency" : "Acoustic capture ratio", "the power entering the cantilevers (the pressure's work on their faces)",
            referenceName, r.mechanicalInput, reference, available, "the device from its aperture");
        add("overall", available ? "Overall useful efficiency" : "Overall useful ratio", "the power in the load resistors", referenceName, r.loadPower, reference,
            available, "the device from its aperture");
    } else if (device.boundary.inflow == "aperture") {
        warnings.push_back("the capture and overall efficiencies are unavailable: the aperture is not compact, so its available power is not known");
    }
    add("conversion", "Electromechanical conversion efficiency", "the power through the piezoelectric coupling into the circuits",
        "the power entering the cantilevers", r.transferred, r.mechanicalInput, true, "the cantilevers and their transducers");
    add("delivery", "Electrical delivery efficiency", "the power in the load resistors", "the power through the piezoelectric coupling", r.loadPower, r.transferred,
        true, "the circuits");
    if (r.intensity > 0.0) {
        BellRatio area;
        area.id = "effective-area";
        area.name = "Effective collection area of the useful output";
        area.numerator = "the power in the load resistors";
        area.denominator = "the incident intensity (W/m^2): the ratio is an area, m^2";
        area.interval = interval;
        area.boundary = "compare with the aperture's physical area and the largest effective area";
        area.value = r.loadPower / r.intensity;
        area.efficiency = false;
        out.push_back(std::move(area));
    }
    return out;
}

void fillIncident(const HarvesterDevice& device, double f, HarvesterHarmonicResult& out)
{
    HarvesterDevice at = device;
    at.system.source.frequency = f;
    auto d = describeHarvester(at);
    if (!d)
        return;
    out.incidentPressure = d.value().pressureAmplitude;
    out.intensity = d.value().intensity;
    out.availableKnown = d.value().availableKnown;
    out.availablePower = d.value().availablePower;
    out.incidentPowerOnAperture = d.value().incidentPowerOnAperture;
}

Result<HarvesterHarmonicResult> solveBehindHelmholtz(const HarvesterDevice& device, const ElectricBellSystem& system, double f,
                                                     const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterHarmonicResult>;
    const auto& spec = device.collector.helmholtz;
    auto analysis = manipulators::analyzeHelmholtz(spec);
    if (!analysis)
        return R::failure("the Helmholtz collector: " + analysis.message());
    const auto& h = analysis.value();
    std::vector<CavityCantilever> beams;
    for (const auto& s : cantileversOf(device, system)) {
        auto b = cavityCantilever(s);
        if (!b)
            return R::failure(b.message());
        beams.push_back(b.take());
    }
    const double w = 2.0 * kPi * f;
    // The blocked pressure at the mouth: twice the incident one in the rigid wall, with the incident wave's phase.
    const acoustics::Excitation e = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const Complex pi = acoustics::excitationPressure(e, medium, f, system.resonator.faceCentre());
    auto state = solveCavitySteadyState(spec, beams, 2.0 * pi, f, options.resistancesAtFrequency);
    if (!state)
        return R::failure(state.message());
    const CavitySteadyState& st = state.value();
    const double M = st.M, C = st.C, Rr = st.Rr, Rv = st.Rv;
    const Complex U = st.U, pc = st.cavityPressure;
    const int n = int(beams.size());

    HarvesterHarmonicResult out;
    out.frequency = f;
    out.collector = "helmholtz";
    fillIncident(device, f, out);
    out.radiationResistance = Rr;
    out.viscousResistance = Rv;
    out.blockedPressure = st.blockedPressure;
    out.apertureVolumeVelocity = U;
    out.cavityPressure = pc;
    out.cavityGain = std::abs(pi) > 0.0 ? std::abs(pc) / std::abs(pi) : 0.0;
    out.apertureWork = 0.5 * std::real(out.blockedPressure * std::conj(U));
    out.reradiated = 0.5 * Rr * std::norm(U);
    out.viscousLoss = 0.5 * Rv * std::norm(U);
    out.absorbed = out.apertureWork - out.reradiated;
    out.acousticStored = 0.25 * M * std::norm(U) + 0.25 * C * std::norm(pc);
    const double intoCavity = 0.5 * std::real(pc * std::conj(U));  // at the neck's inner end
    double faceWorkFromCavity = 0.0, terminal = 0.0, electricalStored = 0.0, kinetic = 0.0, elastic = 0.0;
    for (int i = 0; i < n; ++i) {
        const CavityCantilever& b = beams[size_t(i)];
        HarvesterResonatorResponse rr;
        rr.id = b.id;
        rr.tipDisplacement = st.q[size_t(i)];
        rr.tipVelocity = kJ * w * rr.tipDisplacement;
        rr.tipAcceleration = w * w * std::abs(rr.tipDisplacement);
        const Complex V = st.V[size_t(i)];
        rr.voltage = V;
        // The work of the cavity's pressure on the face (force -a p_c along the deflection).
        rr.mechanicalInput = 0.5 * std::real(-b.a * pc * std::conj(rr.tipVelocity));
        rr.structuralLoss = 0.5 * b.c * std::norm(rr.tipVelocity);
        rr.transferred = 0.5 * std::real(b.theta * V * std::conj(rr.tipVelocity));
        rr.current = st.loadCurrent[size_t(i)];
        terminal += 0.5 * std::real(V * std::conj(rr.current));
        rr.loadPower = 0.5 * b.Au * std::norm(V);
        rr.otherElectricalLoss = 0.5 * b.Ao * std::norm(V);
        rr.kinetic = 0.25 * b.m * std::norm(rr.tipVelocity);
        rr.elastic = 0.25 * b.k * std::norm(rr.tipDisplacement);
        rr.electrical = 0.25 * b.E * std::norm(V);
        rr.maxStrain = 3.0 * std::abs(rr.tipDisplacement) * b.outerFibre / (b.length * b.length);
        rr.maxStress = rr.maxStrain * b.stiffest;
        rr.shortCircuitHz = b.shortCircuitHz;
        rr.openCircuitHz = b.openCircuitHz;
        faceWorkFromCavity += rr.mechanicalInput;
        out.structuralLoss += rr.structuralLoss;
        out.transferred += rr.transferred;
        out.loadPower += rr.loadPower;
        out.otherElectricalLoss += rr.otherElectricalLoss;
        kinetic += rr.kinetic;
        elastic += rr.elastic;
        electricalStored += rr.electrical;
        out.resonators.push_back(std::move(rr));
    }
    out.mechanicalInput = faceWorkFromCavity;

    // The chain: each stage's balance from separately computed terms; every join checked.
    using conversion::ConversionStage;
    using conversion::EnergyForm;
    const std::string model = "coupling/EnergyHarvesterResponse (reduced-order, two-way cavity and cantilevers)";
    ConversionStage collector;
    collector.id = "helmholtz-resonator";
    collector.name = "Helmholtz resonator";
    collector.mechanism = "acoustic-collection";
    collector.model = model;
    collector.inputForm = EnergyForm::Acoustic;
    collector.outputForm = EnergyForm::Acoustic;
    collector.input = out.apertureWork;        // 1/2 Re(p_b U*)
    collector.output = intoCavity;             // 1/2 Re(p_c U*), at the neck's inner end
    collector.dissipated = out.viscousLoss;    // 1/2 R_visc |U|^2
    collector.otherOutputs = {{"sound re-radiated by the mouth", EnergyForm::Acoustic, out.reradiated}};
    collector.storedPeak = 2.0 * out.acousticStored;
    collector.coupling = {{"frequency", h.frequencyHz}, {"quality", h.quality}, {"radiationResistance", Rr}, {"viscousResistance", Rv}};
    collector.boundaryConditions = {"the neck's mouth flush in a rigid wall, the blocked pressure twice the incident"};
    collector.assumptions = {"lumped: the neck, the cavity and the cantilevers small against the wavelength",
                             options.resistancesAtFrequency ? "the radiation and viscous resistances at this frequency"
                                                            : "the radiation and viscous resistances at the resonator's own resonance"};
    ConversionStage resonator;
    resonator.id = "resonator";
    resonator.name = n > 1 ? "Mechanical resonators (in the cavity's back wall)" : "Mechanical resonator (in the cavity's back wall)";
    resonator.mechanism = "structural-resonance";
    resonator.model = model;
    resonator.inputForm = EnergyForm::Mechanical;
    resonator.outputForm = EnergyForm::Mechanical;
    resonator.input = faceWorkFromCavity;      // sum of 1/2 Re(-a p_c v*)
    resonator.dissipated = out.structuralLoss; // sum of 1/2 c |v|^2
    resonator.output = out.transferred;        // sum of 1/2 Re(theta V v*)
    resonator.storedPeak = 2.0 * std::max(kinetic, elastic);
    resonator.boundaryConditions = {"clamped at the root in the cavity's back wall, free at the tip"};
    resonator.assumptions = beams.front().assumptions;
    ConversionStage transducer;
    transducer.id = "transducer";
    transducer.name = "Piezoelectric transducer";
    transducer.mechanism = "piezoelectric";
    transducer.model = model;
    transducer.inputForm = EnergyForm::Mechanical;
    transducer.outputForm = EnergyForm::Electrical;
    transducer.input = out.transferred;
    transducer.output = terminal;              // 1/2 Re(V I*) with I the current into the load network
    transducer.storedPeak = 2.0 * electricalStored;
    transducer.assumptions = {"linear piezoelectricity without dielectric or piezoelectric loss"};
    ConversionStage loadStage;
    loadStage.id = "electrical-load";
    loadStage.name = "Electrical load";
    loadStage.mechanism = "electrical-load";
    loadStage.model = "conversion/LoadCircuit";
    loadStage.inputForm = EnergyForm::Electrical;
    loadStage.outputForm = EnergyForm::Electrical;
    loadStage.input = terminal;
    loadStage.output = out.loadPower;
    loadStage.dissipated = out.otherElectricalLoss;
    loadStage.boundaryConditions = {device.system.circuit.kind};
    out.chain.id = device.id + "-chain";
    out.chain.title = device.name;
    out.chain.rate = true;
    out.chain.stages = {collector, resonator, transducer, loadStage};
    out.report = conversion::evaluateChain(out.chain, options.tolerances);
    out.verified = out.report.status == accounting::CheckStatus::Verified;
    out.fidelity = HarvesterFidelity::PartiallyCoupled;
    out.assumptions = collector.assumptions;
    out.assumptions.insert(out.assumptions.end(), beams.front().assumptions.begin(), beams.front().assumptions.end());
    out.assumptions.push_back("the incident wave is prescribed; the mouth's re-radiation is its only action back on the field");
    if (n > 1)
        out.assumptions.push_back("the cantilevers interact through the cavity's air only (no structural coupling between them); each drives its own load");
    for (const auto& wmsg : h.warnings)
        out.warnings.push_back("the Helmholtz collector: " + wmsg);
    out.ratios = harvesterRatios(device, out, out.warnings);
    return out;
}

Result<HarvesterHarmonicResult> solveBehindFace(const HarvesterDevice& device, const ElectricBellSystem& system, double f,
                                                const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterHarmonicResult>;
    BellSolveOptions bellOptions = options.bell;
    bellOptions.tolerances = options.tolerances;
    auto bell = solveBellHarmonic(system, f, bellOptions);
    if (!bell)
        return R::failure(bell.message());
    const BellHarmonicResult& b = bell.value();
    HarvesterHarmonicResult out;
    out.frequency = f;
    out.collector = device.collector.kind;
    fillIncident(device, f, out);
    out.blockedPressure = b.load.blockedPressure;
    const double w = 2.0 * kPi * f;
    out.apertureVolumeVelocity = -kJ * w * b.tipDisplacement * b.load.shapeArea;  // into the device: the face deflects outward along +n
    out.apertureWork = b.inputPower;
    out.reradiated = b.radiatedPower;
    out.absorbed = b.absorbedPower;
    out.mechanicalInput = b.absorbedPower;
    out.structuralLoss = b.structuralLoss;
    out.transferred = b.transferredPower;
    out.loadPower = b.loadPower;
    out.otherElectricalLoss = b.terminalPower - b.loadPower;
    HarvesterResonatorResponse rr;
    rr.id = system.id;
    rr.tipDisplacement = b.tipDisplacement;
    rr.tipVelocity = b.tipVelocity;
    rr.tipAcceleration = w * w * std::abs(b.tipDisplacement);
    rr.voltage = b.voltage;
    rr.current = b.current;
    rr.mechanicalInput = b.absorbedPower;
    rr.structuralLoss = b.structuralLoss;
    rr.transferred = b.transferredPower;
    rr.loadPower = b.loadPower;
    rr.otherElectricalLoss = out.otherElectricalLoss;
    rr.kinetic = b.kineticEnergy;
    rr.elastic = b.elasticEnergy;
    rr.electrical = b.electricalEnergy;
    rr.maxStrain = b.maxStrain;
    double stiffest = 0.0;
    for (const auto& l : system.resonator.layers)
        stiffest = std::max(stiffest, l.youngsModulus);
    rr.maxStress = b.maxStrain * stiffest;
    if (auto d = describeBell(system); d.ok()) {
        rr.shortCircuitHz = d.value().model.shortCircuitHz;
        rr.openCircuitHz = d.value().model.openCircuitHz;
    }
    out.resonators.push_back(std::move(rr));
    out.chain = b.chain;
    out.report = b.report;
    out.verified = b.verified;
    out.fidelity = HarvesterFidelity::PartiallyCoupled;
    out.assumptions = b.assumptions;
    out.warnings = b.warnings;
    out.bell = b;
    out.ratios = harvesterRatios(device, out, out.warnings);
    return out;
}

// Through an acoustic structure: the channel's mouth is the aperture (a baffled piston), the structure's two-port
// carries the wave to the collector, whose input impedance closes it.
Result<HarvesterHarmonicResult> solveThroughStructure(const HarvesterDevice& device, const ElectricBellSystem& system, double f,
                                                      const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterHarmonicResult>;
    auto network = structureNetwork(device.structure, system.medium);
    if (!network)
        return R::failure(network.message());
    const StructureNetwork& net = network.value();
    std::vector<CavityCantilever> beams;
    for (const auto& s : cantileversOf(device, system)) {
        auto b = cavityCantilever(s);
        if (!b)
            return R::failure(b.message());
        beams.push_back(b.take());
    }
    const double w = 2.0 * kPi * f;
    const bool helmholtz = device.collector.kind == "helmholtz";
    const auto& spec = device.collector.helmholtz;
    // The collector's input impedance at the channel's end.
    Complex Zt;
    Complex Zq;  // the face's cantilever: (-w^2 m + j w c + k + j w theta^2 / (j w E + A)), its force per tip deflection
    const CavityCantilever& b0 = beams.front();
    if (helmholtz) {
        auto unit = solveCavitySteadyState(spec, beams, Complex(1.0), f, options.resistancesAtFrequency, false);
        if (!unit)
            return R::failure(unit.message());
        Zt = 1.0 / unit.value().U;
    } else {
        Zq = -w * w * b0.m + kJ * w * b0.c + b0.k + (b0.voltage ? kJ * w * b0.theta * b0.theta / (kJ * w * b0.E + b0.Au + b0.Ao) : Complex(0.0));
        Zt = Zq / (kJ * w * b0.a * b0.a);
    }
    const acoustics::Excitation e = bellExcitation(system);
    const acoustics::Medium medium = bellMedium(system);
    const Complex pi = acoustics::excitationPressure(e, medium, f, system.resonator.faceCentre());
    const Complex pb = 2.0 * pi;
    const Complex Zrad = manipulators::bafflePistonImpedance(net.mouthRadius, f, system.medium.density, system.medium.soundSpeed);
    const TwoPort T = structureTransfer(net, f);
    const Complex Ut = pb / (T[0] * Zt + T[1] + Zrad * (T[2] * Zt + T[3]));
    const Complex pt = Zt * Ut;
    const Complex pa = T[0] * pt + T[1] * Ut, Ua = T[2] * pt + T[3] * Ut;
    const StructureFlow flow = structureFlow(net, f, pt, Ut);

    HarvesterHarmonicResult out;
    out.frequency = f;
    out.collector = device.collector.kind + " behind a " + device.structure.kind;
    fillIncident(device, f, out);
    out.blockedPressure = pb;
    out.apertureVolumeVelocity = Ua;
    out.throughStructure = true;
    out.structureEndPressure = pt;
    out.structureEndVolumeVelocity = Ut;
    out.apertureWork = 0.5 * std::real(pb * std::conj(Ua));
    out.reradiated = 0.5 * Zrad.real() * std::norm(Ua);
    out.absorbed = out.apertureWork - out.reradiated;
    const double structureIn = 0.5 * std::real(pa * std::conj(Ua));
    out.structureLoss = flow.dissipated;
    double collectorIn = 0.0, intoCavity = 0.0, terminal = 0.0, kinetic = 0.0, elastic = 0.0, electricalStored = 0.0;
    std::vector<Complex> q, V, I;
    Complex pc;
    if (helmholtz) {
        auto st = solveCavitySteadyState(spec, beams, pt, f, options.resistancesAtFrequency, false);
        if (!st)
            return R::failure(st.message());
        const auto& s = st.value();
        collectorIn = 0.5 * std::real(pt * std::conj(s.U));  // the neck's work at its mouth, from the collector's own state
        out.viscousLoss = 0.5 * s.Rv * std::norm(s.U);
        out.viscousResistance = s.Rv;
        pc = s.cavityPressure;
        intoCavity = 0.5 * std::real(pc * std::conj(s.U));
        out.acousticStored = 0.25 * s.M * std::norm(s.U) + 0.25 * s.C * std::norm(pc);
        q = s.q;
        V = s.V;
        I = s.loadCurrent;
        out.cavityPressure = pc;
        out.cavityGain = std::abs(pi) > 0.0 ? std::abs(pc) / std::abs(pi) : 0.0;
    } else {
        const Complex q0 = b0.a * pt / Zq;
        const Complex V0 = b0.voltage ? kJ * w * b0.theta * q0 / (kJ * w * b0.E + b0.Au + b0.Ao) : Complex(0.0);
        q = {q0};
        V = {V0};
        I = {kJ * w * b0.theta * q0 - (b0.voltage ? kJ * w * b0.Cp * V0 : Complex(0.0))};
    }
    for (size_t i = 0; i < beams.size(); ++i) {
        const CavityCantilever& b = beams[i];
        HarvesterResonatorResponse rr;
        rr.id = b.id;
        rr.tipDisplacement = q[i];
        rr.tipVelocity = kJ * w * q[i];
        rr.tipAcceleration = w * w * std::abs(q[i]);
        rr.voltage = V[i];
        rr.current = I[i];
        // The work of the pressure on the face: the cavity's behind the neck, the channel's end pressure on a face that closes it.
        rr.mechanicalInput = helmholtz ? 0.5 * std::real(-b.a * pc * std::conj(rr.tipVelocity)) : 0.5 * std::real(b.a * pt * std::conj(rr.tipVelocity));
        rr.structuralLoss = 0.5 * b.c * std::norm(rr.tipVelocity);
        rr.transferred = 0.5 * std::real(b.theta * V[i] * std::conj(rr.tipVelocity));
        terminal += 0.5 * std::real(V[i] * std::conj(I[i]));
        rr.loadPower = 0.5 * b.Au * std::norm(V[i]);
        rr.otherElectricalLoss = 0.5 * b.Ao * std::norm(V[i]);
        rr.kinetic = 0.25 * b.m * std::norm(rr.tipVelocity);
        rr.elastic = 0.25 * b.k * std::norm(q[i]);
        rr.electrical = 0.25 * b.E * std::norm(V[i]);
        rr.maxStrain = 3.0 * std::abs(q[i]) * b.outerFibre / (b.length * b.length);
        rr.maxStress = rr.maxStrain * b.stiffest;
        rr.shortCircuitHz = b.shortCircuitHz;
        rr.openCircuitHz = b.openCircuitHz;
        out.mechanicalInput += rr.mechanicalInput;
        out.structuralLoss += rr.structuralLoss;
        out.transferred += rr.transferred;
        out.loadPower += rr.loadPower;
        out.otherElectricalLoss += rr.otherElectricalLoss;
        kinetic += rr.kinetic;
        elastic += rr.elastic;
        electricalStored += rr.electrical;
        out.resonators.push_back(std::move(rr));
    }
    if (!helmholtz)
        collectorIn = out.mechanicalInput;
    // The available power of the channel's mouth: the baffled piston's.
    out.availableKnown = true;
    out.availablePower = std::norm(pb) / (8.0 * Zrad.real());
    out.incidentPowerOnAperture = out.intensity * kPi * net.mouthRadius * net.mouthRadius;
    for (const auto& el : net.elements)
        if (w / system.medium.soundSpeed * std::max(el.inRadius, el.outRadius) > 1.84)
            out.warnings.push_back("the " + el.kind + " is wider than a plane wave allows at this frequency (k a above 1.84, its first cross mode): the "
                                   "plane-wave model does not hold");

    using conversion::ConversionStage;
    using conversion::EnergyForm;
    const std::string model = "coupling/EnergyHarvesterResponse (reduced-order; the structure as plane-wave two-ports)";
    ConversionStage aperture;
    aperture.id = "aperture";
    aperture.name = "The channel's mouth in the wall";
    aperture.mechanism = "acoustic-collection";
    aperture.model = model;
    aperture.inputForm = EnergyForm::Acoustic;
    aperture.outputForm = EnergyForm::Acoustic;
    aperture.input = out.apertureWork;  // 1/2 Re(p_b U_a*)
    aperture.output = structureIn;      // 1/2 Re(p_a U_a*)
    aperture.otherOutputs = {{"sound re-radiated by the mouth", EnergyForm::Acoustic, out.reradiated}};
    aperture.boundaryConditions = {"the mouth flush in a rigid wall: the blocked pressure twice the incident, the baffled piston's radiation impedance"};
    ConversionStage structure;
    structure.id = "structure";
    structure.name = "Acoustic structure (" + device.structure.kind + ")";
    structure.mechanism = "acoustic-propagation";
    structure.model = model;
    structure.inputForm = EnergyForm::Acoustic;
    structure.outputForm = EnergyForm::Acoustic;
    structure.input = flow.inflow;      // from the network's state at its mouth
    structure.output = flow.outflow;    // 1/2 Re(p_t U_t*)
    structure.dissipated = flow.dissipated;  // the side branches' losses, each at its branch
    structure.assumptions = net.assumptions;
    std::vector<ConversionStage> stages = {aperture, structure};
    if (helmholtz) {
        ConversionStage collector;
        collector.id = "helmholtz-resonator";
        collector.name = "Helmholtz resonator";
        collector.mechanism = "acoustic-collection";
        collector.model = model;
        collector.inputForm = EnergyForm::Acoustic;
        collector.outputForm = EnergyForm::Acoustic;
        collector.input = collectorIn;
        collector.output = intoCavity;
        collector.dissipated = out.viscousLoss;
        collector.storedPeak = 2.0 * out.acousticStored;
        collector.boundaryConditions = {"the neck's mouth in the channel's end wall"};
        stages.push_back(collector);
    }
    ConversionStage resonator;
    resonator.id = "resonator";
    resonator.name = "Mechanical resonator";
    resonator.mechanism = "structural-resonance";
    resonator.model = model;
    resonator.inputForm = EnergyForm::Mechanical;
    resonator.outputForm = EnergyForm::Mechanical;
    resonator.input = out.mechanicalInput;
    resonator.dissipated = out.structuralLoss;
    resonator.output = out.transferred;
    resonator.storedPeak = 2.0 * std::max(kinetic, elastic);
    resonator.assumptions = beams.front().assumptions;
    ConversionStage transducer;
    transducer.id = "transducer";
    transducer.name = "Piezoelectric transducer";
    transducer.mechanism = "piezoelectric";
    transducer.model = model;
    transducer.inputForm = EnergyForm::Mechanical;
    transducer.outputForm = EnergyForm::Electrical;
    transducer.input = out.transferred;
    transducer.output = terminal;
    transducer.storedPeak = 2.0 * electricalStored;
    ConversionStage loadStage;
    loadStage.id = "electrical-load";
    loadStage.name = "Electrical load";
    loadStage.mechanism = "electrical-load";
    loadStage.model = "conversion/LoadCircuit";
    loadStage.inputForm = EnergyForm::Electrical;
    loadStage.outputForm = EnergyForm::Electrical;
    loadStage.input = terminal;
    loadStage.output = out.loadPower;
    loadStage.dissipated = out.otherElectricalLoss;
    stages.push_back(resonator);
    stages.push_back(transducer);
    stages.push_back(loadStage);
    out.chain.id = device.id + "-chain";
    out.chain.title = device.name;
    out.chain.rate = true;
    out.chain.stages = stages;
    out.report = conversion::evaluateChain(out.chain, options.tolerances);
    out.verified = out.report.status == accounting::CheckStatus::Verified;
    out.fidelity = HarvesterFidelity::PartiallyCoupled;
    out.assumptions = net.assumptions;
    out.assumptions.push_back("the channel's mouth radiates as a baffled piston (uniform velocity over it)");
    if (helmholtz)
        out.assumptions.push_back("the neck opens into the channel's end wall with its flanged end correction (the channel wider than the neck)");
    else
        out.assumptions.push_back("the cantilever's face closes the channel's end; its back faces a rigid, sealed space and no sound");
    out.assumptions.insert(out.assumptions.end(), beams.front().assumptions.begin(), beams.front().assumptions.end());
    out.ratios = harvesterRatios(device, out, out.warnings);
    return out;
}

}  // namespace

json HarvesterSolveOptions::toJson() const
{
    return {{"bell", bell.toJson()}, {"resistancesAtFrequency", resistancesAtFrequency}};
}

json HarvesterResonatorResponse::toJson() const
{
    return {{"id", id},
            {"tipDisplacement", complexJson(tipDisplacement)},
            {"tipVelocity", complexJson(tipVelocity)},
            {"tipAcceleration", quantity(tipAcceleration, "m/s^2")},
            {"voltage", complexJson(voltage)},
            {"current", complexJson(current)},
            {"mechanicalInput", quantity(mechanicalInput, "W")},
            {"structuralLoss", quantity(structuralLoss, "W")},
            {"transferred", quantity(transferred, "W")},
            {"loadPower", quantity(loadPower, "W")},
            {"otherElectricalLoss", quantity(otherElectricalLoss, "W")},
            {"kinetic", quantity(kinetic, "J")},
            {"elastic", quantity(elastic, "J")},
            {"electrical", quantity(electrical, "J")},
            {"maxStrain", maxStrain},
            {"maxStress", quantity(maxStress, "Pa")},
            {"shortCircuitFrequency", quantity(shortCircuitHz, "Hz")},
            {"openCircuitFrequency", quantity(openCircuitHz, "Hz")}};
}

json HarvesterHarmonicResult::toJson() const
{
    json res = json::array();
    for (const auto& r : resonators)
        res.push_back(r.toJson());
    json rat = json::array();
    for (const auto& r : ratios)
        rat.push_back(r.toJson());
    json j = {{"frequency", quantity(frequency, "Hz")},
              {"collector", collector},
              {"fidelity", std::string(toString(fidelity))},
              {"incident",
               {{"pressure", quantity(incidentPressure, "Pa")},
                {"intensity", quantity(intensity, "W/m^2")},
                {"availableKnown", availableKnown},
                {"availablePower", quantity(availablePower, "W")},
                {"incidentPowerOnAperture", quantity(incidentPowerOnAperture, "W")}}},
              {"collectorState",
               {{"blockedPressure", complexJson(blockedPressure)},
                {"apertureVolumeVelocity", complexJson(apertureVolumeVelocity)},
                {"cavityPressure", complexJson(cavityPressure)},
                {"cavityGain", cavityGain},
                {"radiationResistance", quantity(radiationResistance, "Pa s/m^3")},
                {"viscousResistance", quantity(viscousResistance, "Pa s/m^3")}}},
              {"powers",
               {{"apertureWork", quantity(apertureWork, "W")},
                {"reradiated", quantity(reradiated, "W")},
                {"viscousLoss", quantity(viscousLoss, "W")},
                {"structureLoss", quantity(structureLoss, "W")},
                {"absorbed", quantity(absorbed, "W")},
                {"mechanicalInput", quantity(mechanicalInput, "W")},
                {"structuralLoss", quantity(structuralLoss, "W")},
                {"transferred", quantity(transferred, "W")},
                {"loadPower", quantity(loadPower, "W")},
                {"otherElectricalLoss", quantity(otherElectricalLoss, "W")}}},
              {"acousticStored", quantity(acousticStored, "J")},
              {"resonators", res},
              {"ratios", rat},
              {"chain", report.toJson()},
              {"verified", verified},
              {"assumptions", assumptions},
              {"warnings", warnings}};
    return j;
}

Result<HarvesterHarmonicResult> solveHarvesterHarmonic(const HarvesterDevice& device, double frequencyHz, const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterHarmonicResult>;
    if (Status v = device.validate(); !v)
        return R::failure(v.message());
    if (!device.system.circuit.linear())
        return R::failure("a rectifier is nonlinear: it has no harmonic solution; solve the transient");
    const double f = frequencyHz > 0.0 ? frequencyHz : device.system.source.frequency;
    if (!(f > 0.0) || !std::isfinite(f))
        return R::failure("the harmonic solution needs a positive frequency");
    auto system = harvesterSystem(device);
    if (!system)
        return R::failure(system.message());
    if (device.structure.kind != "none")
        return solveThroughStructure(device, system.value(), f, options);
    return device.collector.kind == "helmholtz" ? solveBehindHelmholtz(device, system.value(), f, options) : solveBehindFace(device, system.value(), f, options);
}

// --- resonance characterization ------------------------------------------------------------------

json HarvesterNaturalFrequencies::toJson() const
{
    return {{"shorted", shorted}, {"open", open}, {"helmholtz", helmholtz}, {"cantileverShorted", cantileverShorted}, {"cantileverOpen", cantileverOpen},
            {"unit", "Hz"}};
}

Result<HarvesterNaturalFrequencies> harvesterNaturalFrequencies(const HarvesterDevice& device)
{
    using R = Result<HarvesterNaturalFrequencies>;
    if (Status v = device.validate(); !v)
        return R::failure(v.message());
    auto system = harvesterSystem(device);
    if (!system)
        return R::failure(system.message());
    HarvesterNaturalFrequencies out;
    for (const auto& s : cantileversOf(device, system.value())) {
        auto d = describeBell(s);
        if (!d)
            return R::failure(d.message());
        out.cantileverShorted.push_back(d.value().model.shortCircuitHz);
        out.cantileverOpen.push_back(d.value().model.openCircuitHz);
    }
    if (device.collector.kind != "helmholtz") {
        out.shorted = out.cantileverShorted;
        out.open = out.cantileverOpen;
        return out;
    }
    auto a = manipulators::analyzeHelmholtz(device.collector.helmholtz);
    if (!a)
        return R::failure(a.message());
    out.helmholtz = a.value().frequencyHz;
    std::vector<CavityCantilever> beams;
    for (const auto& s : cantileversOf(device, system.value())) {
        auto b = cavityCantilever(s);
        if (!b)
            return R::failure(b.message());
        beams.push_back(b.take());
    }
    auto shorted = cavityNaturalFrequencies(device.collector.helmholtz, beams, false);
    auto open = cavityNaturalFrequencies(device.collector.helmholtz, beams, true);
    if (!shorted || !open)
        return R::failure(!shorted ? shorted.message() : open.message());
    out.shorted = shorted.take();
    out.open = open.take();
    return out;
}

namespace {

// The maximum of g between a and b (golden section; g unimodal there).
template <class G>
double goldenMaximum(G g, double a, double b, int iterations = 60)
{
    const double r = (std::sqrt(5.0) - 1.0) / 2.0;
    double c = b - r * (b - a), d = a + r * (b - a);
    double gc = g(c), gd = g(d);
    for (int i = 0; i < iterations; ++i) {
        if (gc > gd) {
            b = d;
            d = c;
            gd = gc;
            c = b - r * (b - a);
            gc = g(c);
        } else {
            a = c;
            c = d;
            gc = gd;
            d = a + r * (b - a);
            gd = g(d);
        }
    }
    return 0.5 * (a + b);
}

double captureOf(const HarvesterHarmonicResult& r)
{
    for (const auto& x : r.ratios)
        if (x.id == "capture" && x.efficiency)
            return x.value;
    return 0.0;
}

}  // namespace

json HarvesterFrequencyResponse::toJson() const
{
    return {{"frequency", frequency},
            {"apertureWork", apertureWork},
            {"mechanicalInput", mechanicalInput},
            {"loadPower", loadPower},
            {"tipDisplacement", tipDisplacement},
            {"voltage", voltage},
            {"current", current},
            {"cavityGain", cavityGain},
            {"captureEfficiency", captureEfficiency},
            {"powerPeaks", powerPeaks},
            {"powerResonance", quantity(powerResonance, "Hz")},
            {"peakPower", quantity(peakPower, "W")},
            {"displacementResonance", quantity(displacementResonance, "Hz")},
            {"natural", natural.toJson()}};
}

Result<HarvesterFrequencyResponse> harvesterFrequencyResponse(const HarvesterDevice& device, double startHz, double endHz, int points,
                                                              const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterFrequencyResponse>;
    if (!(startHz > 0.0) || !(endHz > startHz) || points < 3)
        return R::failure("a frequency response needs 0 < start < end and at least three points");
    auto natural = harvesterNaturalFrequencies(device);
    if (!natural)
        return R::failure(natural.message());
    HarvesterFrequencyResponse out;
    out.natural = natural.take();
    for (int i = 0; i < points; ++i) {
        const double f = startHz + (endHz - startHz) * i / (points - 1);
        auto r = solveHarvesterHarmonic(device, f, options);
        if (!r)
            return R::failure(r.message());
        out.frequency.push_back(f);
        out.apertureWork.push_back(r.value().apertureWork);
        out.mechanicalInput.push_back(r.value().mechanicalInput);
        out.loadPower.push_back(r.value().loadPower);
        out.tipDisplacement.push_back(std::abs(r.value().resonators.front().tipDisplacement));
        out.voltage.push_back(std::abs(r.value().resonators.front().voltage));
        out.current.push_back(std::abs(r.value().resonators.front().current));
        out.cavityGain.push_back(r.value().cavityGain);
        out.captureEfficiency.push_back(captureOf(r.value()));
    }
    auto power = [&](double f) {
        auto r = solveHarvesterHarmonic(device, f, options);
        return r.ok() ? r.value().loadPower : -1.0;
    };
    auto tip = [&](double f) {
        auto r = solveHarvesterHarmonic(device, f, options);
        return r.ok() ? std::abs(r.value().resonators.front().tipDisplacement) : -1.0;
    };
    for (int i = 1; i + 1 < points; ++i)
        if (out.loadPower[size_t(i)] > out.loadPower[size_t(i - 1)] && out.loadPower[size_t(i)] >= out.loadPower[size_t(i + 1)] &&
            out.loadPower[size_t(i)] > 0.0)
            out.powerPeaks.push_back(goldenMaximum(power, out.frequency[size_t(i - 1)], out.frequency[size_t(i + 1)]));
    for (double f : out.powerPeaks) {
        const double p = power(f);
        if (p > out.peakPower) {
            out.peakPower = p;
            out.powerResonance = f;
        }
    }
    if (out.powerPeaks.empty()) {
        const auto it = std::max_element(out.loadPower.begin(), out.loadPower.end());
        out.peakPower = *it;
        out.powerResonance = out.frequency[size_t(it - out.loadPower.begin())];
    }
    const auto it = std::max_element(out.tipDisplacement.begin(), out.tipDisplacement.end());
    const size_t k = size_t(it - out.tipDisplacement.begin());
    out.displacementResonance = k > 0 && k + 1 < out.frequency.size() ? goldenMaximum(tip, out.frequency[k - 1], out.frequency[k + 1]) : out.frequency[k];
    return out;
}

// --- load matching ---------------------------------------------------------------------------------

json HarvesterLoadSweep::toJson() const
{
    json pts = json::array();
    for (const auto& p : points)
        pts.push_back({{"resistance", p.resistance},
                       {"capacitance", p.capacitance},
                       {"loadPower", p.loadPower},
                       {"mechanicalInput", p.mechanicalInput},
                       {"apertureWork", p.apertureWork},
                       {"voltage", p.voltage},
                       {"conversionEfficiency", p.conversionEfficiency}});
    return {{"frequency", quantity(frequency, "Hz")},
            {"points", pts},
            {"best", best},
            {"mostEfficient", mostEfficient},
            {"optimalResistance", quantity(optimalResistance, "ohm")},
            {"optimalPower", quantity(optimalPower, "W")},
            {"matchedResistance", quantity(matchedResistance, "ohm")},
            {"validity", validity}};
}

namespace {

Result<HarvesterDevice> withResistor(const HarvesterDevice& device, double resistance)
{
    HarvesterDevice d = device;
    d.system.circuit.kind = d.system.circuit.capacitance > 0.0 ? "resistive-capacitive" : "resistive";
    d.system.circuit.resistance = resistance;
    if (Status v = d.validate(); !v)
        return Result<HarvesterDevice>::failure(v.message());
    return d;
}

}  // namespace

Result<HarvesterLoadSweep> harvesterLoadSweep(const HarvesterDevice& device, double frequencyHz, const std::vector<double>& resistances,
                                              const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterLoadSweep>;
    if (!device.system.circuit.linear())
        return R::failure("a load sweep needs a linear load: the rectifier has no steady solution");
    if (resistances.size() < 3)
        return R::failure("a load sweep needs at least three resistances");
    for (size_t i = 0; i < resistances.size(); ++i)
        if (!(resistances[i] > 0.0) || (i > 0 && !(resistances[i] > resistances[i - 1])))
            return R::failure("the resistances are positive and increasing");
    HarvesterLoadSweep out;
    out.frequency = frequencyHz > 0.0 ? frequencyHz : device.system.source.frequency;
    auto evaluate = [&](double resistance) -> Result<HarvesterHarmonicResult> {
        auto d = withResistor(device, resistance);
        if (!d)
            return Result<HarvesterHarmonicResult>::failure(d.message());
        return solveHarvesterHarmonic(d.value(), out.frequency, options);
    };
    double bestPower = -1.0, bestEfficiency = -1.0;
    for (double resistance : resistances) {
        auto r = evaluate(resistance);
        if (!r)
            return R::failure(r.message());
        HarvesterLoadPoint p;
        p.resistance = resistance;
        p.capacitance = device.system.circuit.capacitance;
        p.loadPower = r.value().loadPower;
        p.mechanicalInput = r.value().mechanicalInput;
        p.apertureWork = r.value().apertureWork;
        p.voltage = std::abs(r.value().resonators.front().voltage);
        p.conversionEfficiency = p.mechanicalInput > 0.0 ? p.loadPower / p.mechanicalInput : 0.0;
        out.points.push_back(p);
        if (p.loadPower > bestPower) {
            bestPower = p.loadPower;
            out.best = int(out.points.size()) - 1;
        }
        if (p.conversionEfficiency > bestEfficiency) {
            bestEfficiency = p.conversionEfficiency;
            out.mostEfficient = int(out.points.size()) - 1;
        }
    }
    const int b = out.best;
    const double lo = std::log(out.points[size_t(std::max(b - 1, 0))].resistance);
    const double hi = std::log(out.points[size_t(std::min(b + 1, int(out.points.size()) - 1))].resistance);
    auto power = [&](double logR) {
        auto r = evaluate(std::exp(logR));
        return r.ok() ? r.value().loadPower : -1.0;
    };
    out.optimalResistance = hi > lo ? std::exp(goldenMaximum(power, lo, hi)) : out.points[size_t(b)].resistance;
    out.optimalPower = std::max(power(std::log(out.optimalResistance)), bestPower);
    if (auto d = describeBell(device.system); d.ok())
        out.matchedResistance = 1.0 / (2.0 * kPi * out.frequency * d.value().model.capacitance);
    out.validity = "at " + std::to_string(out.frequency).substr(0, 7) +
                   " Hz for the stated incident wave and device: the optimum does not depend on the incident level (the model is linear) but moves "
                   "with the frequency, the collector's tuning and the cantilever's damping and coupling";
    if (b == 0 || b + 1 == int(out.points.size()))
        out.validity += "; the largest power is at an end of the swept range, so the optimum may lie outside it";
    return out;
}

// --- excitation spectra -------------------------------------------------------------------------------

json HarvesterBandResponse::toJson() const
{
    return {{"band", {{"start", band.startHz}, {"end", band.endHz}, {"pressureRms", band.pressureRms}, {"points", band.points}}},
            {"intensity", quantity(intensity, "W/m^2")},
            {"availablePower", quantity(availablePower, "W")},
            {"apertureWork", quantity(apertureWork, "W")},
            {"mechanicalInput", quantity(mechanicalInput, "W")},
            {"loadPower", quantity(loadPower, "W")},
            {"captureEfficiency", captureEfficiency},
            {"overallEfficiency", overallEfficiency},
            {"frequency", frequency},
            {"loadPowerDensity", loadPowerDensity}};
}

Result<HarvesterBandResponse> harvesterBandResponse(const HarvesterDevice& device, const HarvesterBand& band, const HarvesterSolveOptions& options)
{
    using R = Result<HarvesterBandResponse>;
    if (!(band.startHz > 0.0) || !(band.endHz > band.startHz) || band.points < 3 || !(band.pressureRms > 0.0))
        return R::failure("a band needs 0 < start < end, a positive RMS pressure and at least three points");
    if (device.system.source.model != "plane-wave")
        return R::failure("a band of noise is a plane wave's: the source must be a plane wave");
    HarvesterBandResponse out;
    out.band = band;
    const double psd = band.pressureRms * band.pressureRms / (band.endHz - band.startHz);  // Pa^2/Hz (RMS)
    out.intensity = band.pressureRms * band.pressureRms / device.system.medium.impedance();
    HarvesterDevice unit = device;
    unit.system.source.amplitude = 1.0;  // Pa, peak: every power below is per squared peak pascal
    const double df = (band.endHz - band.startHz) / (band.points - 1);
    bool availableKnown = true;
    for (int i = 0; i < band.points; ++i) {
        const double f = band.startHz + df * i;
        const double weight = (i == 0 || i == band.points - 1) ? 0.5 : 1.0;
        auto r = solveHarvesterHarmonic(unit, f, options);
        if (!r)
            return R::failure(r.message());
        // A spectral line of RMS pressure sqrt(psd df) has the peak amplitude sqrt(2 psd df).
        const double scale = 2.0 * psd;
        out.frequency.push_back(f);
        out.loadPowerDensity.push_back(scale * r.value().loadPower);
        out.apertureWork += weight * df * scale * r.value().apertureWork;
        out.mechanicalInput += weight * df * scale * r.value().mechanicalInput;
        out.loadPower += weight * df * scale * r.value().loadPower;
        out.availablePower += weight * df * scale * r.value().availablePower;
        availableKnown = availableKnown && r.value().availableKnown;
    }
    if (!availableKnown)
        out.availablePower = 0.0;
    if (out.availablePower > 0.0) {
        out.captureEfficiency = out.mechanicalInput / out.availablePower;
        out.overallEfficiency = out.loadPower / out.availablePower;
    }
    return out;
}

// --- in time --------------------------------------------------------------------------------------------

json HarvesterTransientResult::toJson(bool withSeries) const
{
    json j = {{"collector", collector},
              {"energies",
               {{"apertureWork", quantity(apertureWork, "J")},
                {"reradiated", quantity(reradiated, "J")},
                {"viscousLoss", quantity(viscousLoss, "J")},
                {"mechanicalInput", quantity(mechanicalInput, "J")},
                {"structuralLoss", quantity(structuralLoss, "J")},
                {"useful", quantity(useful, "J")},
                {"otherElectricalLoss", quantity(otherElectricalLoss, "J")},
                {"storedAtEnd", quantity(storedAtEnd, "J")},
                {"residual", quantity(residual, "J")}}},
              {"averageLoadPower", quantity(averageLoadPower, "W")},
              {"peakLoadPower", quantity(peakLoadPower, "W")},
              {"chain", report.toJson()},
              {"verified", verified},
              {"assumptions", assumptions},
              {"warnings", warnings}};
    if (withSeries)
        j["series"] = {{"time", time},       {"incidentPressure", incidentPressure}, {"cavityPressure", cavityPressure},
                       {"tipDisplacement", tipDisplacement}, {"voltage", voltage}, {"loadPower", loadPower}};
    return j;
}

Result<HarvesterTransientResult> solveHarvesterTransient(const HarvesterDevice& device, const HarvesterTransientOptions& options)
{
    using R = Result<HarvesterTransientResult>;
    if (Status v = device.validate(); !v)
        return R::failure(v.message());
    if (!(options.duration > 0.0) || !std::isfinite(options.duration))
        return R::failure("a transient needs a positive duration");
    if (device.structure.kind != "none")
        return R::failure("a device with an acoustic structure is solved in the frequency domain: its two-ports are steady");
    auto effective = harvesterSystem(device);
    if (!effective)
        return R::failure(effective.message());
    HarvesterTransientResult out;
    out.collector = device.collector.kind;
    const ElectricBellSystem& s = effective.value();
    if (device.collector.kind != "helmholtz") {
        BellTransientOptions bo;
        bo.solve = options.bell;
        bo.duration = options.duration;
        bo.stepsPerPeriod = options.stepsPerPeriod;
        bo.samples = options.samples;
        auto r = solveBellTransient(s, bo);
        if (!r)
            return R::failure(r.message());
        const BellTransientResult& b = r.value();
        for (const auto& x : b.samples) {
            out.time.push_back(x.time);
            out.incidentPressure.push_back(x.pressure);
            out.cavityPressure.push_back(0.0);
            out.tipDisplacement.push_back(x.tipDisplacement);
            out.voltage.push_back(x.voltage);
            out.loadPower.push_back(x.loadPower);
        }
        out.apertureWork = b.work;
        out.reradiated = b.radiated;
        out.mechanicalInput = b.work - b.radiated;
        out.structuralLoss = b.structuralLoss;
        out.useful = b.useful;
        out.otherElectricalLoss = b.circuitLoss;
        out.storedAtEnd = b.storedMechanical + b.storedElectrical;
        out.peakLoadPower = b.peakLoadPower;
        out.chain = b.chain;
        out.report = b.report;
        out.verified = b.verified;
        out.assumptions = b.assumptions;
        out.warnings = b.warnings;
    } else {
        if (!device.cavityResonators.empty())
            return R::failure("in time the cavity is solved with one cantilever (coupling/HandBell solveCavityChain): use the steady response for several");
        // The blocked pressure at the mouth: twice the incident wave at the aperture's centre, sampled finely enough for the
        // source's highest frequency (the chain is linear between the samples).
        auto signal = FaceLoadSignal::create(bellExcitation(s), bellMedium(s), bellFace(s), bellStaticShape);
        if (!signal)
            return R::failure(signal.message());
        const double fmax = std::max(s.source.frequency, s.source.endFrequency);
        const double dt = 1.0 / (64.0 * fmax);
        const size_t count = size_t(std::ceil(options.duration / dt)) + 1;
        BellPressureInput mouth;
        mouth.origin = "twice the incident plane wave at the neck's mouth (the rigid wall's blocked pressure)";
        for (size_t i = 0; i < count; ++i) {
            const double t = std::min(double(i) * dt, options.duration);
            if (i > 0 && !(t > mouth.time.back()))
                break;
            mouth.time.push_back(t);
            mouth.pressure.push_back(2.0 * signal.value().centrePressure(t));
        }
        auto r = solveCavityChain(s, device.collector.helmholtz, mouth, s.source.frequency, options.samples, std::max(options.stepsPerPeriod, 20.0));
        if (!r)
            return R::failure(r.message());
        const HandBellHelmholtz& h = r.value().helmholtz;
        const BellTransientResult& b = r.value().chain;
        for (const auto& x : b.samples) {
            out.time.push_back(x.time);
            out.incidentPressure.push_back(0.5 * mouth.at(x.time));
            out.cavityPressure.push_back(x.pressure);
            out.tipDisplacement.push_back(x.tipDisplacement);
            out.voltage.push_back(x.voltage);
            out.loadPower.push_back(x.loadPower);
        }
        out.apertureWork = h.mouthWork;
        out.reradiated = h.reradiated;
        out.viscousLoss = h.viscousLoss;
        out.mechanicalInput = h.workOnBeam;
        out.structuralLoss = b.structuralLoss;
        out.useful = b.useful;
        out.otherElectricalLoss = b.circuitLoss;
        out.storedAtEnd = h.stored + b.storedMechanical + b.storedElectrical;
        out.peakLoadPower = b.peakLoadPower;
        out.chain = b.chain;
        out.report = b.report;
        out.verified = b.verified;
        out.assumptions = h.assumptions;
        out.assumptions.insert(out.assumptions.end(), b.assumptions.begin(), b.assumptions.end());
        out.warnings = b.warnings;
    }
    out.residual = out.apertureWork - out.reradiated - out.viscousLoss - out.structuralLoss - out.useful - out.otherElectricalLoss - out.storedAtEnd;
    out.averageLoadPower = out.useful / options.duration;
    return out;
}

}  // namespace resonant::coupling
