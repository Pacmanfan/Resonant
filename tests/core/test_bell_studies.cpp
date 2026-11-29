// Parameter studies of the Electric Bell (Prompt 30, Part VI.1, VI.2, VI.4; REQ-CHAT-20261128-066,
// RES-BELL-020..022): figures of merit, frequency response, sweeps and design comparison.

#include "coupling/ElectricBellStudies.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

std::vector<double> logspace(double lo, double hi, int n)
{
    std::vector<double> v;
    for (int i = 0; i < n; ++i)
        v.push_back(std::pow(10.0, lo + (hi - lo) * i / (n - 1)));
    return v;
}

}  // namespace

TEST(ElectricBellStudies, TheMetricsOfTheReferenceAreThoseOfItsSolution)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    auto m = bellMetrics(s);
    auto r = solveBellHarmonic(s);
    ASSERT_TRUE(m.ok() && r.ok()) << m.message();
    EXPECT_EQ(m.value().frequency, s.source.frequency);
    EXPECT_EQ(m.value().loadPower, r.value().loadPower);
    EXPECT_EQ(m.value().voltage, std::abs(r.value().voltage));
    EXPECT_NEAR(m.value().conversionEfficiency, r.value().loadPower / r.value().inputPower, 1e-15);
    EXPECT_TRUE(m.value().verified);
    // Mass and piezoelectric volume from the dimensions.
    EXPECT_NEAR(m.value().mass, 0.03 * 0.01 * (0.2e-3 * 8500.0 + 0.2e-3 * 7750.0), 1e-12);
    EXPECT_NEAR(m.value().piezoVolume, 0.03 * 0.01 * 0.2e-3, 1e-18);
    // The stress is the strain times the stiffest layer's modulus (brass, 100 GPa): about 1.5 MPa here.
    EXPECT_NEAR(m.value().maxStress, m.value().maxStrain * 100e9, 1e-6);
    EXPECT_GT(m.value().maxStress, 1e5);
    EXPECT_LT(m.value().maxStress, 1e8);
    EXPECT_EQ(m.value().toJson()["loadPower"]["unit"], "W");
}

// The frequency response of a lightly damped resonator: the half-power bandwidth of the
// short-circuited beam's squared deflection is 2 zeta f_n, and its phase passes -90 degrees at
// resonance. The loaded response is wider (the resistor damps) and peaks higher in frequency.
TEST(ElectricBellStudies, TheFrequencyResponseGivesResonanceBandwidthAndPhase)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    const BellDescription d = describeBell(s).value();
    BellSolveOptions quiet;
    quiet.radiation = false;  // the textbook oscillator, for the textbook bandwidth
    s.circuit.kind = "short";
    auto shorted = bellFrequencyResponse(s, 200.0, 250.0, 201, quiet);
    ASSERT_TRUE(shorted.ok()) << shorted.message();
    const auto& r = shorted.value();
    EXPECT_EQ(r.frequency.size(), 201u);
    EXPECT_NEAR(r.displacementResonance, d.model.shortCircuitHz * std::sqrt(1 - 2 * 1e-4), 1e-3);
    EXPECT_EQ(r.powerResonance, 0.0);  // a short takes no power
    EXPECT_NEAR(r.halfPowerBandwidth, 2 * 0.01 * d.model.shortCircuitHz, 0.01 * r.halfPowerBandwidth);
    EXPECT_NEAR(r.quality, 50.0, 0.5);
    // The phase of the deflection against the force: near 0 below resonance, -pi above, -pi/2 at it.
    EXPECT_GT(r.phase.front(), -0.3);
    EXPECT_LT(r.phase.back(), -kPi + 0.3);
    auto loaded = bellFrequencyResponse(ElectricBellSystem::reference(), 200.0, 250.0, 201, quiet);
    ASSERT_TRUE(loaded.ok());
    EXPECT_GT(loaded.value().powerResonance, r.displacementResonance);
    EXPECT_LT(loaded.value().powerResonance, d.model.openCircuitHz);
    EXPECT_GT(loaded.value().halfPowerBandwidth, 1.5 * r.halfPowerBandwidth);
    EXPECT_GT(loaded.value().peakPower, 0.0);
    EXPECT_NEAR(loaded.value().quality, loaded.value().powerResonance / loaded.value().halfPowerBandwidth, 1e-12);
    // The exploration: open and short circuit bound the loaded resonance; their distance is f_sc (sqrt(1 + k^2) - 1).
    auto explored = bellResonanceExploration(ElectricBellSystem::reference(), 200.0, 250.0, 101, quiet);
    ASSERT_TRUE(explored.ok());
    EXPECT_NEAR(explored.value().shift, d.model.openCircuitHz - d.model.shortCircuitHz, 0.02);
    EXPECT_GT(explored.value().loaded.displacementResonance, explored.value().shorted.displacementResonance);
    EXPECT_LT(explored.value().loaded.displacementResonance, explored.value().open.displacementResonance);
    EXPECT_EQ(explored.value().open.circuit, "open");
    // A range that does not contain the resonance reports no bandwidth, and says where the edge peak was.
    auto beside = bellFrequencyResponse(ElectricBellSystem::reference(), 300.0, 400.0, 51, quiet);
    ASSERT_TRUE(beside.ok());
    EXPECT_EQ(beside.value().displacementResonance, 300.0);
    EXPECT_EQ(beside.value().halfPowerBandwidth, 0.0);
    EXPECT_FALSE(bellFrequencyResponse(s, 250.0, 200.0, 11).ok());
    EXPECT_FALSE(bellFrequencyResponse(s, 200.0, 250.0, 2).ok());
}

// A load sweep at the fixed drive and with the drive re-tuned: both have an interior optimum, the
// re-tuned sweep delivers at least as much everywhere, and the most efficient load is not the
// most powerful one.
TEST(ElectricBellStudies, ALoadSweepHasDifferentOptimaForPowerAndEfficiency)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    const std::vector<double> loads = logspace(3.0, 7.0, 17);
    auto fixed = bellSweep(s, "circuit.resistance", loads, false);
    auto tuned = bellSweep(s, "circuit.resistance", loads, true);
    ASSERT_TRUE(fixed.ok() && tuned.ok()) << tuned.message();
    EXPECT_EQ(fixed.value().unit, "ohm");
    EXPECT_FALSE(fixed.value().retuned);
    EXPECT_TRUE(tuned.value().retuned);
    ASSERT_EQ(fixed.value().points.size(), 17u);
    for (size_t i = 0; i < loads.size(); ++i) {
        ASSERT_TRUE(fixed.value().points[i].valid);
        ASSERT_TRUE(tuned.value().points[i].valid);
        EXPECT_GE(tuned.value().points[i].metrics.loadPower, fixed.value().points[i].metrics.loadPower * (1 - 1e-9)) << loads[i];
        EXPECT_EQ(fixed.value().points[i].metrics.frequency, s.source.frequency);
        EXPECT_TRUE(fixed.value().points[i].metrics.verified);
    }
    EXPECT_GT(fixed.value().best, 0);
    EXPECT_LT(fixed.value().best, 16);
    EXPECT_NE(fixed.value().best, fixed.value().mostEfficient);
    // Re-tuned, a strongly coupled harvester (k^2 / 2 zeta = 2.3 here) has two loads of equal, highest
    // power, one near each resonance; the sweep's best is one of them, and the drive it chose lies
    // between the short- and the open-circuit resonance.
    const BellDescription d = describeBell(s).value();
    const auto& best = tuned.value().points[size_t(tuned.value().best)];
    EXPECT_GT(best.metrics.frequency, d.model.shortCircuitHz - 1.0);
    EXPECT_LT(best.metrics.frequency, d.model.openCircuitHz + 1.0);
    // The largest power a resonator of this damping can deliver into a matched electrical damper is
    // |F|^2 / (8 c) (half of what the force can deliver at all): the best re-tuned load reaches it.
    const double force = std::abs(solveBellHarmonic(s).value().forces[0]);
    const double radiation = solveBellHarmonic(s).value().radiation.resistance;
    const double limit = force * force / (8 * (d.model.damping + radiation));
    EXPECT_LT(best.metrics.loadPower, limit * (1 + 1e-6));
    EXPECT_GT(best.metrics.loadPower, 0.95 * limit);
    const json j = tuned.value().toJson();
    EXPECT_EQ(j["points"].size(), 17u);
    EXPECT_EQ(j["parameter"], "circuit.resistance");
}

TEST(ElectricBellStudies, SweepsOfGeometryDampingFrequencyAndMaterial)
{
    const ElectricBellSystem s = ElectricBellSystem::reference();
    // Length at the fixed drive: only the reference length is in tune; the power collapses beside it.
    auto length = bellSweep(s, "resonator.length", {0.027, 0.030, 0.033}, false);
    ASSERT_TRUE(length.ok());
    EXPECT_EQ(length.value().best, 1);
    EXPECT_LT(length.value().points[0].metrics.loadPower, 0.05 * length.value().points[1].metrics.loadPower);
    // Re-tuned, each length works at its own resonance, which falls as L^-2.
    auto retuned = bellSweep(s, "resonator.length", {0.027, 0.030, 0.033}, true);
    ASSERT_TRUE(retuned.ok());
    EXPECT_GT(retuned.value().points[0].metrics.loadPower, 0.2 * retuned.value().points[1].metrics.loadPower);
    EXPECT_NEAR(retuned.value().points[0].metrics.shortCircuitHz / retuned.value().points[2].metrics.shortCircuitHz, std::pow(33.0 / 27.0, 2), 1e-9);
    // Damping: the power at resonance falls as the damping rises.
    auto damping = bellSweep(s, "resonator.dampingRatio", {0.005, 0.01, 0.02, 0.04}, true);
    ASSERT_TRUE(damping.ok());
    for (size_t i = 1; i < 4; ++i)
        EXPECT_LT(damping.value().points[i].metrics.loadPower, damping.value().points[i - 1].metrics.loadPower);
    // Piezoelectric thickness and electrode coverage: both valid sweeps with an effect.
    auto thickness = bellSweep(s, "resonator.layers.1.thickness", {0.1e-3, 0.2e-3, 0.3e-3}, true);
    ASSERT_TRUE(thickness.ok());
    EXPECT_LT(thickness.value().points[0].metrics.shortCircuitHz, thickness.value().points[2].metrics.shortCircuitHz);
    auto electrode = bellSweep(s, "transducers.0.electrodeEnd", {0.25, 0.5, 1.0}, true);
    ASSERT_TRUE(electrode.ok());
    EXPECT_LT(electrode.value().points[0].metrics.couplingSquared, electrode.value().points[2].metrics.couplingSquared);
    // The drive frequency.
    auto frequency = bellSweep(s, "frequency", {200.0, 224.0, 250.0});
    ASSERT_TRUE(frequency.ok());
    EXPECT_EQ(frequency.value().unit, "Hz");
    EXPECT_EQ(frequency.value().best, 1);
    EXPECT_FALSE(bellSweep(s, "frequency", {200.0}, true).ok());
    // The material: three ceramics, three devices; the softest couples most.
    auto material = bellMaterialSweep(s, 0, {"PZT-4", "PZT-5A", "PZT-5H", "unobtainium"});
    ASSERT_TRUE(material.ok());
    ASSERT_EQ(material.value().points.size(), 4u);
    EXPECT_FALSE(material.value().points[3].valid);
    EXPECT_NE(material.value().points[3].failure.find("tabulated"), std::string::npos);
    EXPECT_LT(material.value().points[0].metrics.couplingSquared, material.value().points[2].metrics.couplingSquared);
    EXPECT_EQ(material.value().points[2].label, "PZT-5H");
    // A value the definition refuses is an invalid point with its reason, and the sweep goes on.
    auto mixed = bellSweep(s, "resonator.length", {0.03, -1.0, 2.0}, false);
    ASSERT_TRUE(mixed.ok());
    EXPECT_TRUE(mixed.value().points[0].valid);
    EXPECT_FALSE(mixed.value().points[1].valid);
    EXPECT_FALSE(mixed.value().points[2].valid);  // two metres: longer than the source is far
    EXPECT_FALSE(mixed.value().points[1].failure.empty());
    EXPECT_FALSE(bellSweep(s, "resonator.colour", {1.0}).ok());
    EXPECT_FALSE(bellSweep(s, "circuit.resistance", {}).ok());
}

// Two revisions: the original and one with a thicker piezoelectric layer, a different load and
// the modal solver. The comparison lists what was changed, how each was solved and what came out;
// the original stays what it was.
TEST(ElectricBellStudies, RevisionsKeepTheOriginalAndTheComparisonListsWhatChanged)
{
    const ElectricBellSystem reference = ElectricBellSystem::reference();
    auto original = makeRevision("rev-a", "Reference", reference, "", "original");
    ASSERT_TRUE(original.ok()) << original.message();
    ElectricBellSystem changed = withBellParameter(reference, "resonator.layers.1.thickness", 0.25e-3).value();
    changed = withBellParameter(changed, "circuit.resistance", 50e3).value();
    changed.resonator.mounting = "housing";
    BellSolveOptions modal;
    modal.fidelity = BellFidelity::Modal;
    modal.modes = 2;
    auto modified = makeRevision("rev-b", "Thicker PZT", changed, "rev-a", "manual edit", modal);
    ASSERT_TRUE(modified.ok()) << modified.message();
    // The original revision holds its own copy.
    EXPECT_EQ(original.value().system.resonator.layers[1].thickness, 0.2e-3);
    EXPECT_EQ(original.value().system.toJson(), reference.toJson());
    const BellComparison c = compareRevisions(original.value(), modified.value());
    EXPECT_EQ(c.original, "rev-a");
    EXPECT_EQ(c.modified, "rev-b");
    auto find = [](const std::vector<BellDifference>& list, const std::string& name) -> const BellDifference* {
        for (const auto& d : list)
            if (d.name == name)
                return &d;
        return nullptr;
    };
    ASSERT_EQ(c.parameters.size(), 3u);  // exactly the three changes
    const auto* thickness = find(c.parameters, "resonator.layers.1.thickness");
    ASSERT_NE(thickness, nullptr);
    EXPECT_EQ(thickness->original, 0.2e-3);
    EXPECT_EQ(thickness->modified, 0.25e-3);
    EXPECT_NEAR(thickness->relativeChange, 0.25, 1e-12);
    EXPECT_EQ(thickness->unit, "m");
    ASSERT_NE(find(c.parameters, "circuit.resistance"), nullptr);
    const auto* mounting = find(c.parameters, "resonator.mounting");
    ASSERT_NE(mounting, nullptr);
    EXPECT_EQ(mounting->originalText, "baffle");
    EXPECT_EQ(mounting->modifiedText, "housing");
    // Settings: the fidelity, the mode count and the provenance differ.
    ASSERT_NE(find(c.settings, "fidelity"), nullptr);
    EXPECT_EQ(find(c.settings, "fidelity")->modifiedText, "modal");
    ASSERT_NE(find(c.settings, "modes"), nullptr);
    EXPECT_EQ(find(c.settings, "provenance")->modifiedText, "manual edit");
    // Results: every metric is listed with both values.
    const auto* power = find(c.metrics, "loadPower");
    ASSERT_NE(power, nullptr);
    EXPECT_EQ(power->original, original.value().metrics.loadPower);
    EXPECT_EQ(power->modified, modified.value().metrics.loadPower);
    EXPECT_NE(power->original, power->modified);
    EXPECT_GT(find(c.metrics, "piezoVolume")->relativeChange, 0.2);
    // A revision survives its JSON form; its results are recomputed, not trusted.
    json stored = modified.value().toJson();
    stored["metrics"]["loadPower"]["value"] = 1.0;  // a tampered result
    auto restored = BellRevision::fromJson(stored);
    ASSERT_TRUE(restored.ok()) << restored.message();
    EXPECT_EQ(restored.value().metrics.loadPower, modified.value().metrics.loadPower);
    EXPECT_EQ(restored.value().parent, "rev-a");
    EXPECT_EQ(restored.value().options.fidelity, BellFidelity::Modal);
    EXPECT_EQ(restored.value().options.modes, 2);
    EXPECT_EQ(c.toJson()["parameters"].size(), 3u);
    // Identical revisions differ in nothing but their ids.
    auto same = makeRevision("rev-c", "Copy", reference, "rev-a", "original");
    const BellComparison none = compareRevisions(original.value(), same.value());
    EXPECT_TRUE(none.parameters.empty());
    EXPECT_TRUE(none.settings.empty());
    // A revision without an id or a provenance is refused.
    EXPECT_FALSE(makeRevision("", "x", reference, "", "original").ok());
    EXPECT_FALSE(makeRevision("rev-d", "x", reference, "", "").ok());
}

// --- the project workspace -------------------------------------------------------------

#include "coupling/ElectricBellWorkspace.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

TEST(ElectricBellStudies, AProjectKeepsItsSystemsAndRevisionsThroughSaveAndLoad)
{
    auto project = Project::createNew("bell");
    auto empty = bellWorkspaceOf(*project);
    ASSERT_TRUE(empty.ok());
    EXPECT_TRUE(empty.value().systems.empty());
    BellWorkspace w;
    const ElectricBellSystem reference = ElectricBellSystem::reference();
    ASSERT_TRUE(w.put(reference).ok());
    auto original = makeRevision("rev-a", "Reference", reference, "", "original");
    auto modified = makeRevision("rev-b", "Half the load", withBellParameter(reference, "circuit.resistance", 18e3).value(), "rev-a", "manual edit");
    ASSERT_TRUE(original.ok() && modified.ok());
    ASSERT_TRUE(w.keep(original.value()).ok());
    ASSERT_TRUE(w.keep(modified.value()).ok());
    // A kept revision is never overwritten, and a revision cannot name a parent that is not kept.
    Status again = w.keep(original.value());
    ASSERT_FALSE(again.ok());
    EXPECT_NE(again.message().find("never overwritten"), std::string::npos);
    auto orphan = makeRevision("rev-z", "Orphan", reference, "rev-missing", "manual edit");
    EXPECT_FALSE(w.keep(orphan.value()).ok());
    ElectricBellSystem unnamed = reference;
    unnamed.id.clear();
    EXPECT_FALSE(w.put(unnamed).ok());
    storeBellWorkspace(*project, w);
    // Through the project's own serialization.
    auto loadedProject = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loadedProject.ok()) << loadedProject.message();
    std::unique_ptr<Project> loaded = std::move(loadedProject.value().project);
    auto back = bellWorkspaceOf(*loaded);
    ASSERT_TRUE(back.ok()) << back.message();
    ASSERT_EQ(back.value().systems.size(), 1u);
    EXPECT_EQ(back.value().systems[0].toJson(), reference.toJson());
    ASSERT_EQ(back.value().revisions.size(), 2u);
    EXPECT_EQ(back.value().revision("rev-b")->parent, "rev-a");
    EXPECT_EQ(back.value().revision("rev-b")->system.circuit.resistance, 18e3);
    EXPECT_EQ(back.value().revision("rev-a")->system.circuit.resistance, reference.circuit.resistance);
    EXPECT_EQ(back.value().revision("rev-b")->metrics.loadPower, modified.value().metrics.loadPower);
    // Damaged data is an error, not an empty workspace; an empty workspace leaves no trace.
    loaded->extensions[kBellExtension]["format"] = "something-else";
    EXPECT_FALSE(bellWorkspaceOf(*loaded).ok());
    storeBellWorkspace(*project, BellWorkspace{});
    EXPECT_FALSE(project->extensions.contains(kBellExtension));
}
