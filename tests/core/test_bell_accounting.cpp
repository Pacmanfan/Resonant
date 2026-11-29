// The Electric Bell's energy accounting (Prompt 30, Part V; REQ-CHAT-20261128-063; RES-BELL-014,
// -015): every pathway in the one ledger, internal transfers counted once, efficiencies with
// their denominators, time-dependent terms, and diagnostics that report a failed balance.

#include "accounting/Conservation.h"
#include "coupling/AccountingStudies.h"
#include "coupling/ElectricBell.h"
#include "coupling/ElectricBellResponse.h"
#include "coupling/ElectricBellWorkspace.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

}  // namespace

// Every pathway of the boundary, each from its own formula, and the chain through the existing
// accounting: input = radiated + structural loss + load, to rounding.
TEST(ElectricBellAccounting, EveryEnergyPathwayIsAccountedForAndTheChainIsVerified)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto solved = solveBellHarmonic(s);
    ASSERT_TRUE(solved.ok());
    const BellHarmonicResult& r = solved.value();
    EXPECT_GT(r.inputPower, 0.0);
    EXPECT_GT(r.radiatedPower, 0.0);
    EXPECT_GT(r.structuralLoss, 0.0);
    EXPECT_GT(r.loadPower, 0.0);
    EXPECT_NEAR(r.inputPower, r.radiatedPower + r.structuralLoss + r.loadPower, 1e-9 * r.inputPower);
    EXPECT_NEAR(r.absorbedPower, r.inputPower - r.radiatedPower, 1e-15);
    EXPECT_NEAR(r.transferredPower, r.loadPower, 1e-9 * r.inputPower);
    EXPECT_NEAR(r.terminalPower, r.loadPower, 1e-9 * r.inputPower);
    // The radiated power from the tip velocity: 1/2 R |v|^2.
    EXPECT_NEAR(r.radiatedPower, 0.5 * r.radiation.resistance * std::norm(r.tipVelocity), 1e-9 * r.radiatedPower);
    // Stored energies: kinetic and elastic are equal at the resonance of the coupled system and
    // close to equal at the short-circuit resonance; the electrical one is C |V|^2 / 4.
    EXPECT_NEAR(r.kineticEnergy / r.elasticEnergy, 1.0, 0.1);
    EXPECT_NEAR(r.electricalEnergy, 0.25 * describeBell(s).value().model.capacitance * std::norm(r.voltage), 1e-9 * r.electricalEnergy);
    // The chain: four stages in the one ledger, every balance and join verified.
    ASSERT_EQ(r.chain.stages.size(), 4u);
    EXPECT_EQ(r.chain.stages[0].id, "acoustic-loading");
    EXPECT_EQ(r.chain.stages[3].id, "electrical-load");
    EXPECT_TRUE(r.chain.rate);
    EXPECT_EQ(r.report.status, accounting::CheckStatus::Verified);
    EXPECT_TRUE(r.verified);
    for (const auto& link : r.report.links)
        EXPECT_TRUE(link.joined) << link.note;
    for (const auto& stage : r.report.stages)
        EXPECT_EQ(stage.status, accounting::CheckStatus::Verified) << stage.stage;
    EXPECT_NEAR(r.report.overallEfficiency, r.loadPower / r.inputPower, 1e-12);
    // Internal transfers are not counted as inputs of the whole: the ledger's only source feeds the first stage.
    EXPECT_FALSE(r.report.ledger.entities.empty());

    // The ratios name their denominators, intervals and boundaries; the capture ratio is not an efficiency.
    ASSERT_EQ(r.ratios.size(), 4u);
    for (const auto& ratio : r.ratios) {
        EXPECT_FALSE(ratio.denominator.empty());
        EXPECT_FALSE(ratio.interval.empty());
        EXPECT_FALSE(ratio.boundary.empty());
        EXPECT_GT(ratio.value, 0.0);
    }
    EXPECT_EQ(r.ratios[0].id, "conversion-efficiency");
    EXPECT_NEAR(r.ratios[0].value, r.loadPower / r.inputPower, 1e-12);
    EXPECT_LT(r.ratios[0].value, 1.0);
    EXPECT_NEAR(r.ratios[1].value, r.loadPower / r.absorbedPower, 1e-12);
    EXPECT_GT(r.ratios[1].value, r.ratios[0].value);
    EXPECT_EQ(r.ratios[2].id, "capture-ratio");
    EXPECT_FALSE(r.ratios[2].efficiency);
    EXPECT_NEAR(r.ratios[2].value, r.loadPower / r.incidentPowerOnFace, 1e-12);
    // The source radiates 2 pi A^2 / (rho c); the load receives a minute fraction of it.
    EXPECT_NEAR(r.sourcePower, 2 * kPi / s.medium.impedance(), 1e-12);
    EXPECT_LT(r.ratios[3].value, 1e-3);
    // The incident intensity at the face: |p|^2 / (2 rho c) with p = A / r.
    EXPECT_NEAR(r.incidentIntensity, 4.0 / (2 * s.medium.impedance()), 1e-3 * r.incidentIntensity);
}


// The rectifier with storage: the capacitor charges towards a steady voltage, the diodes take
// their share, and the ledger closes to the switching resolution - or says that it does not.
TEST(ElectricBellAccounting, ARectifierStoresEnergyAndTheLedgerSaysHowWellItCloses)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    s.source.amplitude = 20.0;  // 20 Pa at 1 m: a loud bell, for volts at the terminals
    s.circuit.kind = "rectifier-storage";
    s.circuit.resistance = 1e6;
    s.circuit.storageCapacitance = 100e-9;
    s.circuit.diodeDrop = 0.2;
    BellTransientOptions o;
    o.duration = 0.25;
    o.stepsPerPeriod = 1000;
    o.samples = 1000;
    o.energyTolerance = 1e-2;
    auto run = solveBellTransient(s, o);
    ASSERT_TRUE(run.ok()) << run.message();
    const auto& r = run.value();
    EXPECT_GT(r.switches, 50);
    EXPECT_GT(r.samples.back().storageVoltage, 0.2);
    EXPECT_GT(r.useful, 0.0);
    EXPECT_GT(r.circuitLoss, 0.0);  // the diodes
    EXPECT_GT(r.storedElectrical, 0.0);
    EXPECT_TRUE(r.balanced) << r.relativeResidual;
    EXPECT_LT(r.relativeResidual, 1e-2);
    // With a tolerance the scheme cannot meet, the result is reported as not verified - not renormalized.
    o.energyTolerance = 1e-12;
    auto strict = solveBellTransient(s, o);
    ASSERT_TRUE(strict.ok());
    EXPECT_FALSE(strict.value().balanced);
    EXPECT_FALSE(strict.value().verified);
    ASSERT_FALSE(strict.value().warnings.empty());
    EXPECT_EQ(strict.value().useful, r.useful);  // the numbers are the same: nothing was adjusted
}

// The same ledger through the accounting framework: a steady state as powers, a transient as
// energies with every cumulative term in time, evaluated by the framework's own conservation
// check for the whole system and for a part of it.
TEST(ElectricBellAccounting, TheLedgerCarriesTheChainAndATransientsTermsInTime)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto harmonic = solveBellHarmonic(s);
    ASSERT_TRUE(harmonic.ok());
    const accounting::Ledger steady = bellLedger(harmonic.value());
    ASSERT_TRUE(steady.validate().ok()) << steady.validate().message();
    EXPECT_EQ(steady.basis, accounting::Basis::Rate);
    EXPECT_EQ(steady.sourceKind, "conversion.electric-bell");
    EXPECT_EQ(steady.unit(accounting::Family::Energy), "W");
    // One source feeds the chain; the internal transfers have both ends inside it.
    int sources = 0;
    for (const auto& e : steady.entities)
        sources += e.kind == accounting::EntityKind::Source;
    EXPECT_EQ(sources, 1);
    accounting::AccountingSystem whole;
    whole.id = "bell";
    whole.name = "Resonator, transducer and circuit";
    whole.kind = accounting::SystemKind::Assembly;
    whole.members = {"acoustic-loading", "resonator", "transducer", "electrical-load"};
    const accounting::Report report = accounting::evaluate(steady, whole, {});
    bool found = false;
    for (const auto& check : report.checks)
        if (check.family == accounting::Family::Energy && check.scope == "global") {
            found = true;
            EXPECT_EQ(check.status, accounting::CheckStatus::Verified);
            // For the whole: what enters is the sound's work, once. The three transfers between the
            // stages (absorbed, piezoelectric, terminal) are internal: tracked, and in neither input nor output.
            const auto& r = harmonic.value();
            EXPECT_NEAR(check.input[0], r.inputPower, 1e-9 * r.inputPower);
            EXPECT_NEAR(check.internal[0], r.absorbedPower + r.transferredPower + r.terminalPower, 1e-9 * r.inputPower);
            EXPECT_NEAR(check.output[0] + check.dissipated[0], r.radiatedPower + r.structuralLoss + r.loadPower, 1e-9 * r.inputPower);
        }
    EXPECT_TRUE(found);

    BellTransientOptions o;
    o.duration = 0.3;
    o.stepsPerPeriod = 100;
    o.samples = 600;
    auto transient = solveBellTransient(s, o);
    ASSERT_TRUE(transient.ok());
    const accounting::Ledger run = bellLedger(transient.value());
    ASSERT_TRUE(run.validate().ok()) << run.validate().message();
    EXPECT_EQ(run.basis, accounting::Basis::Interval);
    EXPECT_EQ(run.unit(accounting::Family::Energy), "J");
    EXPECT_EQ(run.t1, 0.3);
    ASSERT_EQ(run.times.size(), transient.value().samples.size());
    int withHistory = 0;
    for (const auto& x : run.exchanges)
        if (!x.history.empty()) {
            ++withHistory;
            EXPECT_EQ(x.history.size(), run.times.size()) << x.id;
            EXPECT_NEAR(x.history.back(), x.amount, 1e-12 * std::abs(x.amount) + 1e-30) << x.id;  // the last cumulative value is the total
        }
    EXPECT_GE(withHistory, 5);  // work, radiated, structural loss, transfer, load
    ASSERT_EQ(run.holdings.size(), 2u);
    for (const auto& h : run.holdings)
        EXPECT_EQ(h.history.size(), run.times.size());
    ASSERT_EQ(run.checks.size(), 1u);
    EXPECT_EQ(run.checks[0].status, accounting::CheckStatus::Verified);
    EXPECT_EQ(run.checks[0].residualHistory.size(), run.times.size());
}

// The diagnostics: the five terms of the balance, the residual absolute and relative, the largest
// imbalance over a run, the transfer residual, and the tolerance with its reason.
TEST(ElectricBellAccounting, DiagnosticsGiveTheBalancesTermsAndTheToleranceWithItsReason)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const auto harmonic = solveBellHarmonic(s).value();
    const BellEnergyDiagnostics steady = bellEnergyDiagnostics(harmonic);
    EXPECT_EQ(steady.basis, "rate");
    EXPECT_EQ(steady.input, harmonic.inputPower);
    EXPECT_EQ(steady.stored, 0.0);
    EXPECT_EQ(steady.useful, harmonic.loadPower);
    EXPECT_EQ(steady.outgoing, harmonic.radiatedPower);
    EXPECT_NEAR(steady.residual, steady.input - steady.useful - steady.dissipated - steady.outgoing, 1e-30);
    EXPECT_LT(steady.relativeResidual, 1e-9);
    EXPECT_LT(std::abs(steady.transferResidual), 1e-9 * steady.input);
    EXPECT_TRUE(steady.withinTolerance);
    EXPECT_FALSE(steady.toleranceBasis.empty());
    EXPECT_EQ(steady.toJson()["unit"], "W");

    BellTransientOptions o;
    o.duration = 0.2;
    o.stepsPerPeriod = 100;
    o.samples = 400;
    const auto transient = solveBellTransient(s, o).value();
    const BellEnergyDiagnostics run = bellEnergyDiagnostics(transient);
    EXPECT_EQ(run.basis, "interval");
    EXPECT_GT(run.stored, 0.0);  // the resonator is still ringing
    EXPECT_NEAR(run.input, run.stored + run.useful + run.dissipated + run.outgoing + run.residual, 1e-12 * run.input);
    EXPECT_GE(run.maxImbalance, std::abs(run.residual) * (1 - 1e-9));
    EXPECT_EQ(run.residualHistory.size(), transient.samples.size());
    EXPECT_TRUE(run.withinTolerance);
    EXPECT_EQ(run.tolerance, 1e-6);
    EXPECT_NE(run.toleranceBasis.find("fourth-order"), std::string::npos);
    EXPECT_EQ(run.toJson()["balance"]["residual"]["unit"], "J");
    // A tolerance the scheme cannot meet: a failed verification, with the same numbers.
    const BellEnergyDiagnostics strict = bellEnergyDiagnostics(transient, 1e-15);
    EXPECT_FALSE(strict.withinTolerance);
    EXPECT_EQ(strict.residual, run.residual);
    EXPECT_EQ(strict.useful, run.useful);
}

// Through the accounting studies: the bell is a source kind like a network or a coupled run, named
// by its id in the project or given inline.
TEST(ElectricBellAccounting, TheAccountingStudiesRunTheBellAsASource)
{
    bool listed = false;
    for (const auto& k : accountingSourceKinds())
        listed = listed || k.value("kind", std::string()) == "electric-bell";
    EXPECT_TRUE(listed);
    auto project = Project::createNew("bell");
    BellWorkspace w;
    ASSERT_TRUE(w.put(ElectricBellSystem::reference()).ok());
    storeBellWorkspace(*project, w);
    ASSERT_TRUE(bellWorkspaceOf(*project).ok());
    json study = {{"id", "bell-steady"},
                  {"name", "Electric bell, steady state"},
                  {"source", {{"kind", "electric-bell"}, {"system", "electric-bell-reference"}, {"analysis", "harmonic"}}},
                  {"systems", json::array({{{"id", "circuit"}, {"name", "Transducer and load"}, {"kind", "assembly"}, {"members", {"transducer", "electrical-load"}}}})}};
    ASSERT_TRUE(validateAccountingStudy(study).ok()) << validateAccountingStudy(study).message();
    auto result = runAccountingStudy(study, *project, nullptr);
    ASSERT_TRUE(result.ok()) << result.message();
    EXPECT_EQ(result.value()["status"], "verified") << result.value().dump(1).substr(0, 2000);
    EXPECT_EQ(result.value()["ledger"]["sourceKind"], "conversion.electric-bell");
    // The solution and its diagnostics travel with the result: pathways, domains, transfers, power.
    ASSERT_TRUE(result.value().contains("diagnostics"));
    EXPECT_TRUE(result.value()["diagnostics"]["withinTolerance"].get<bool>());
    EXPECT_GE(result.value()["diagnostics"]["pathways"].size(), 14u);
    EXPECT_EQ(result.value()["diagnostics"]["domains"].size(), 3u);
    EXPECT_FALSE(result.value()["diagnostics"]["efficiency"]["denominator"].get<std::string>().empty());
    EXPECT_TRUE(result.value().contains("electricBell"));
    // A transient, inline, at modal fidelity.
    json run = study;
    run["id"] = "bell-run";
    run["source"] = {{"kind", "electric-bell"}, {"inline", ElectricBellSystem::reference().toJson()}, {"analysis", "transient"},
                     {"duration", 0.1}, {"stepsPerPeriod", 100}, {"samples", 200}};
    run["systems"] = json::array();
    auto transient = runAccountingStudy(run, *project, nullptr);
    ASSERT_TRUE(transient.ok()) << transient.message();
    EXPECT_EQ(transient.value()["status"], "verified");
    EXPECT_FALSE(transient.value()["ledger"]["times"].empty());
    EXPECT_EQ(transient.value()["diagnostics"]["basis"], "interval");
    EXPECT_FALSE(transient.value()["diagnostics"]["balance"]["residual"]["values"].empty());
    // Refused: an unknown system, an unknown analysis, a fidelity that does not exist.
    json bad = study;
    bad["source"]["system"] = "no-such-bell";
    EXPECT_FALSE(runAccountingStudy(bad, *project, nullptr).ok());
    bad = study;
    bad["source"]["analysis"] = "static";
    EXPECT_FALSE(runAccountingStudy(bad, *project, nullptr).ok());
    bad = study;
    bad["source"]["fidelity"] = "fully coupled spatial multiphysics";
    auto refused = runAccountingStudy(bad, *project, nullptr);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("reduced-order or modal"), std::string::npos);
}

TEST(ElectricBellAccounting, AProjectKeepsItsBellSystems)
{
    auto project = Project::createNew("bell");
    EXPECT_TRUE(bellWorkspaceOf(*project).value().systems.empty());
    BellWorkspace w;
    const ElectricBellSystem reference = ElectricBellSystem::reference();
    ASSERT_TRUE(w.put(reference).ok());
    ElectricBellSystem second = withBellParameter(reference, "circuit.resistance", 18e3).value();
    second.id = "bell-half-load";
    ASSERT_TRUE(w.put(second).ok());
    ElectricBellSystem unnamed = reference;
    unnamed.id.clear();
    EXPECT_FALSE(w.put(unnamed).ok());
    storeBellWorkspace(*project, w);
    auto loaded = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loaded.ok()) << loaded.message();
    auto back = bellWorkspaceOf(*loaded.value().project);
    ASSERT_TRUE(back.ok()) << back.message();
    ASSERT_EQ(back.value().systems.size(), 2u);
    EXPECT_EQ(back.value().find("electric-bell-reference")->toJson(), reference.toJson());
    EXPECT_EQ(back.value().find("bell-half-load")->circuit.resistance, 18e3);
    // Replacing by id; damaged data is an error, not an empty workspace; an empty workspace leaves no trace.
    second.circuit.resistance = 9e3;
    BellWorkspace again = back.value();
    ASSERT_TRUE(again.put(second).ok());
    EXPECT_EQ(again.systems.size(), 2u);
    EXPECT_EQ(again.find("bell-half-load")->circuit.resistance, 9e3);
    loaded.value().project->extensions[kBellExtension]["format"] = "something-else";
    EXPECT_FALSE(bellWorkspaceOf(*loaded.value().project).ok());
    storeBellWorkspace(*project, BellWorkspace{});
    EXPECT_FALSE(project->extensions.contains(kBellExtension));
}

// Part V.1 pathway by pathway: each one requested is in the balance with its role, an internal
// transfer, or named as outside the boundary; the electrical storage is split by where it is held,
// and the per-domain balances add up to the whole with the internal transfers counted once.
TEST(ElectricBellAccounting, EveryRequestedPathwayHasItsPlaceOrIsOutsideTheBoundary)
{
    const std::vector<std::string> requested = {"incident", "reflected", "transmitted", "absorption", "into-mechanical",       // acoustic
                                                "kinetic", "elastic", "damping", "into-piezoelectric",                       // mechanical
                                                "field", "capacitive", "circuit-loss", "load", "storage"};                   // electrical
    const std::vector<std::string> roles = {"input", "stored", "useful", "dissipated", "outgoing", "internal", "outside"};
    auto find = [](const std::vector<BellPathway>& ps, const std::string& id) -> const BellPathway* {
        for (const auto& p : ps)
            if (p.id == id)
                return &p;
        return nullptr;
    };
    auto check = [&](const std::vector<BellPathway>& ps) {
        for (const auto& id : requested)
            EXPECT_NE(find(ps, id), nullptr) << id;
        for (const auto& p : ps) {
            EXPECT_NE(std::find(roles.begin(), roles.end(), p.role), roles.end()) << p.id;
            EXPECT_FALSE(p.note.empty()) << p.id;
            if (!p.represented)
                EXPECT_EQ(p.role, "outside") << p.id;  // what the model does not compute is outside the boundary
        }
        for (const char* id : {"reflected", "transmitted", "absorption", "dielectric-loss"}) {
            ASSERT_NE(find(ps, id), nullptr);
            EXPECT_EQ(find(ps, id)->role, "outside") << id;
            EXPECT_TRUE(find(ps, id)->toJson()["value"].is_null()) << id;
        }
    };
    auto sumOf = [](const std::vector<BellPathway>& ps, const std::string& role) {
        double s = 0.0;
        for (const auto& p : ps)
            if (p.role == role)
                s += p.value;
        return s;
    };

    // A steady state with a resistive-capacitive load: powers, and holdings in J.
    ElectricBellSystem s = ElectricBellSystem::reference();
    s.circuit.kind = "resistive-capacitive";
    s.circuit.capacitance = 20e-9;
    const auto h = solveBellHarmonic(s).value();
    check(h.pathways);
    EXPECT_EQ(find(h.pathways, "work-on-face")->value, h.inputPower);
    EXPECT_EQ(find(h.pathways, "into-mechanical")->role, "internal");
    EXPECT_NEAR(find(h.pathways, "into-mechanical")->value, h.absorbedPower, 1e-15);
    EXPECT_EQ(find(h.pathways, "into-piezoelectric")->value, h.transferredPower);
    EXPECT_EQ(find(h.pathways, "incident")->value, h.incidentPowerOnFace);
    // The rate balance from the pathways: stored energies are holdings, not terms of a steady balance.
    const BellEnergyDiagnostics hd = bellEnergyDiagnostics(h);
    EXPECT_NEAR(sumOf(h.pathways, "input") - sumOf(h.pathways, "useful") - sumOf(h.pathways, "dissipated") - sumOf(h.pathways, "outgoing"), hd.residual,
                1e-12 * h.inputPower);
    // The electrical holdings split: C_p |V|^2 / 4 in the transducer, C_L |V|^2 / 4 in the load.
    const double cp = describeBell(s).value().model.capacitance;
    EXPECT_NEAR(h.capacitance, cp, 1e-12 * cp);
    EXPECT_NEAR(find(h.pathways, "field")->value, 0.25 * cp * std::norm(h.voltage), 1e-12 * h.electricalEnergy);
    EXPECT_NEAR(find(h.pathways, "capacitive")->value / find(h.pathways, "field")->value, 20e-9 / cp, 1e-9);
    EXPECT_NEAR(find(h.pathways, "field")->value + find(h.pathways, "capacitive")->value, h.electricalEnergy, 1e-12 * h.electricalEnergy);
    EXPECT_EQ(find(h.pathways, "storage")->value, 0.0);
    // By domain: the residuals of the three add up to the whole's, the transfers counted once.
    ASSERT_EQ(hd.domains.size(), 3u);
    double sum = 0.0;
    for (const auto& d : hd.domains) {
        sum += d.residual;
        EXPECT_LT(std::abs(d.residual), 1e-9 * h.inputPower) << d.domain;
    }
    EXPECT_NEAR(sum, hd.residual, 1e-12 * h.inputPower);
    EXPECT_EQ(hd.domains[1].held, h.kineticEnergy + h.elasticEnergy);
    EXPECT_NEAR(hd.domains[2].held, h.electricalEnergy, 1e-12 * h.electricalEnergy);
    ASSERT_EQ(hd.transfers.size(), h.report.links.size());
    for (const auto& t : hd.transfers) {
        EXPECT_TRUE(t.joined) << t.from << " -> " << t.to;
        EXPECT_LT(std::abs(t.leaving - t.entering), 1e-9 * h.inputPower);
    }
    // Power: average, peak (twice the average for a sinusoidal voltage on a resistor), the energy per period.
    EXPECT_EQ(hd.averagePower, h.loadPower);
    EXPECT_NEAR(hd.peakPower, 2.0 * h.loadPower, 1e-12 * h.loadPower);
    EXPECT_NEAR(hd.intervalEnergy * h.frequency, h.loadPower, 1e-12 * h.loadPower);
    EXPECT_NE(hd.interval.find("period"), std::string::npos);
    EXPECT_EQ(hd.efficiency.id, "conversion-efficiency");
    EXPECT_FALSE(hd.efficiency.denominator.empty());
    const json hj = hd.toJson();
    EXPECT_EQ(hj["pathways"].size(), h.pathways.size());
    EXPECT_EQ(hj["domains"][1]["domain"], "mechanical");
    EXPECT_EQ(hj["loadPower"]["peak"]["unit"], "W");

    // An attenuating medium is named, and still outside the boundary.
    ElectricBellSystem lossy = ElectricBellSystem::reference();
    lossy.medium.attenuation = 0.01;
    const auto hl = solveBellHarmonic(lossy).value();
    EXPECT_NE(find(hl.pathways, "absorption")->note.find("Np/m"), std::string::npos);
    EXPECT_LT(hl.inputPower, solveBellHarmonic(ElectricBellSystem::reference()).value().inputPower);

    // A rectifier charging its storage: the energies over the run, the storage at the end.
    ElectricBellSystem r = ElectricBellSystem::reference();
    r.source.amplitude = 20.0;
    r.circuit.kind = "rectifier-storage";
    r.circuit.resistance = 1e6;
    r.circuit.storageCapacitance = 100e-9;
    r.circuit.diodeDrop = 0.2;
    BellTransientOptions o;
    o.duration = 0.1;
    o.stepsPerPeriod = 1000;
    o.samples = 500;
    o.energyTolerance = 1e-2;
    const auto t = solveBellTransient(r, o).value();
    check(t.pathways);
    const BellTransientSample& end = t.samples.back();
    EXPECT_NEAR(find(t.pathways, "storage")->value, 0.5 * 100e-9 * end.storageVoltage * end.storageVoltage, 1e-15);
    EXPECT_GT(find(t.pathways, "storage")->value, 0.0);
    EXPECT_GT(find(t.pathways, "circuit-loss")->value, 0.0);  // the diodes
    EXPECT_EQ(find(t.pathways, "capacitive")->value, 0.0);    // the bridge's load is a resistor
    EXPECT_NEAR(find(t.pathways, "field")->value + find(t.pathways, "capacitive")->value + find(t.pathways, "storage")->value, t.storedElectrical,
                1e-12 * t.work);
    const BellEnergyDiagnostics td = bellEnergyDiagnostics(t);
    // The interval balance from the pathways: here the stored energies are terms.
    EXPECT_NEAR(sumOf(t.pathways, "input") - sumOf(t.pathways, "stored") - sumOf(t.pathways, "useful") - sumOf(t.pathways, "dissipated") -
                    sumOf(t.pathways, "outgoing"),
                td.residual, 1e-12 * t.work);
    sum = 0.0;
    for (const auto& d : td.domains)
        sum += d.residual;
    EXPECT_NEAR(sum, td.residual, 1e-12 * t.work);
    EXPECT_NEAR(td.domains[2].residual, t.transferResidual, 1e-12 * t.work);  // the electrical domain's balance is the transfer residual
    EXPECT_LT(std::abs(td.domains[1].residual), 1e-2 * t.work);
    // Power: instantaneous in time, its peak and average, the energy over the run.
    ASSERT_EQ(td.loadPowerHistory.size(), t.samples.size());
    EXPECT_EQ(*std::max_element(td.loadPowerHistory.begin(), td.loadPowerHistory.end()), td.peakPower);
    EXPECT_EQ(td.intervalEnergy, t.useful);
    EXPECT_NEAR(td.averagePower * t.duration, t.useful, 1e-12 * t.useful);
    EXPECT_GT(td.peakPower, td.averagePower);
    EXPECT_EQ(td.toJson()["loadPower"]["instantaneous"]["power"]["values"].size(), t.samples.size());
}
