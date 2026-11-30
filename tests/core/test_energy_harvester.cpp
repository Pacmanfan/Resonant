// The Resonant Energy Harvester REH-1 (Prompt 33, REQ-CHAT-20261128-114; RES-REH-001..008,
// ADR-000276): the device's nine stages, its JSON form and validation, the reference device, its
// parameters with the basis of every value, the replacement of one stage, the incident intensity and
// the aperture's available power from the definition, the fidelity labels and the control volume.

#include "coupling/ElectricBell.h"
#include "coupling/EnergyHarvester.h"
#include "coupling/EnergyHarvesterWorkspace.h"
#include "manipulators/Helmholtz.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <set>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;

namespace {

constexpr double kPi = std::numbers::pi;

HarvesterDevice behindABaffle()
{
    HarvesterDevice d = HarvesterDevice::reference();
    auto baffle = withHarvesterStage(d, HarvesterStage::Collection, {{"kind", "baffle"}});
    EXPECT_TRUE(baffle.ok()) << baffle.message();
    return baffle.value();
}

}  // namespace

TEST(EnergyHarvester, TheReferenceDeviceHasNineStagesAndSurvivesItsJsonForm)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    ASSERT_TRUE(d.validate().ok()) << d.validate().message();
    EXPECT_EQ(d.id, "reh-1");
    ASSERT_EQ(harvesterStages().size(), 9u);
    const std::vector<std::string> names = {"source", "collection", "structure", "resonator", "material", "transducer", "load", "conditioning", "boundary"};
    for (size_t i = 0; i < names.size(); ++i) {
        EXPECT_EQ(toString(harvesterStages()[i]), names[i]);
        EXPECT_EQ(harvesterStageFrom(names[i]), harvesterStages()[i]);
    }
    EXPECT_FALSE(harvesterStageFrom("antenna").has_value());
    // The reference: a plane wave of 100 dB on a Helmholtz resonator with the bell's cantilever behind it.
    EXPECT_EQ(d.system.source.model, "plane-wave");
    EXPECT_EQ(d.collector.kind, "helmholtz");
    EXPECT_EQ(d.structure.kind, "none");
    EXPECT_EQ(d.architecture.size(), d.system.resonator.layers.size());
    EXPECT_EQ(d.system.circuit.kind, "resistive");
    const json j = d.toJson();
    EXPECT_EQ(j["format"], "resonant.energy-harvester");
    auto back = HarvesterDevice::fromJson(j);
    ASSERT_TRUE(back.ok()) << back.message();
    EXPECT_EQ(back.value().toJson(), j);
    // Each stage's form reproduces the device when it replaces itself.
    for (HarvesterStage s : harvesterStages()) {
        auto same = withHarvesterStage(d, s, harvesterStageJson(d, s));
        ASSERT_TRUE(same.ok()) << toString(s) << ": " << same.message();
        EXPECT_EQ(same.value().toJson(), j) << toString(s);
    }
}

TEST(EnergyHarvester, AStageIsReplacedWithoutRebuildingTheDevice)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    const json original = d.toJson();
    // The collector becomes the baffle the face is set in: the mounting follows, nothing else changes.
    auto baffle = withHarvesterStage(d, HarvesterStage::Collection, {{"kind", "baffle"}});
    ASSERT_TRUE(baffle.ok()) << baffle.message();
    EXPECT_EQ(baffle.value().system.resonator.mounting, "baffle");
    EXPECT_EQ(baffle.value().system.toJson(), d.system.toJson());
    auto housing = withHarvesterStage(d, HarvesterStage::Collection, {{"kind", "housing"}});
    ASSERT_TRUE(housing.ok()) << housing.message();
    EXPECT_EQ(housing.value().system.resonator.mounting, "housing");
    // Another load, another transducer constant, another resonator length.
    auto rc = withHarvesterStage(d, HarvesterStage::Load, {{"kind", "resistive-capacitive"}, {"resistance", 50e3}, {"capacitance", 10e-9}});
    ASSERT_TRUE(rc.ok()) << rc.message();
    EXPECT_EQ(rc.value().system.circuit.kind, "resistive-capacitive");
    EXPECT_EQ(rc.value().system.circuit.capacitance, 10e-9);
    EXPECT_EQ(rc.value().collector.helmholtz.cavityLength, d.collector.helmholtz.cavityLength);
    json transducer = harvesterStageJson(d, HarvesterStage::Transducer);
    transducer["transducers"][0]["d31"] = -274e-12;
    transducer["transducers"][0]["material"] = "PZT-5H";
    auto pzt5h = withHarvesterStage(d, HarvesterStage::Transducer, transducer);
    ASSERT_TRUE(pzt5h.ok()) << pzt5h.message();
    EXPECT_EQ(pzt5h.value().system.transducers[0].d31, -274e-12);
    // A rectifier into storage: refused behind the Helmholtz resonator (its chain is linear), taken behind a baffle.
    const json storage = {{"kind", "rectifier-storage"}, {"storageCapacitance", 10e-6}, {"diodeDrop", 0.2}};
    auto refused = withHarvesterStage(d, HarvesterStage::Conditioning, storage);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("linear load"), std::string::npos) << refused.message();
    auto stored = withHarvesterStage(baffle.value(), HarvesterStage::Conditioning, storage);
    ASSERT_TRUE(stored.ok()) << stored.message();
    EXPECT_EQ(stored.value().system.circuit.kind, "rectifier-storage");
    EXPECT_EQ(harvesterStageJson(stored.value(), HarvesterStage::Load)["kind"], "resistive");
    EXPECT_EQ(harvesterStageJson(stored.value(), HarvesterStage::Conditioning)["kind"], "rectifier-storage");
    auto unconditioned = withHarvesterStage(stored.value(), HarvesterStage::Conditioning, {{"kind", "none"}});
    ASSERT_TRUE(unconditioned.ok());
    EXPECT_EQ(unconditioned.value().system.circuit.kind, "resistive");
    // What is not implemented is refused by name, and the device stays as it was.
    auto metamaterial = withHarvesterStage(d, HarvesterStage::Structure, {{"kind", "metamaterial"}});
    ASSERT_FALSE(metamaterial.ok());
    EXPECT_NE(metamaterial.message().find("not implemented"), std::string::npos);
    auto lattice = withHarvesterStage(d, HarvesterStage::Material, json::array({{{"layer", 0}, {"kind", "lattice"}}}));
    ASSERT_FALSE(lattice.ok());
    EXPECT_NE(lattice.message().find("not implemented"), std::string::npos);
    auto dcdc = withHarvesterStage(baffle.value(), HarvesterStage::Conditioning, {{"kind", "buck-converter"}});
    EXPECT_FALSE(dcdc.ok());
    EXPECT_EQ(d.toJson(), original);
}

TEST(EnergyHarvester, EveryParameterHasAStatedBasisAndNoneIsCalledMeasured)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    const auto params = harvesterParameters(d);
    std::set<std::string> stages;
    int derived = 0;
    for (const auto& p : params) {
        stages.insert(p.stage);
        ASSERT_TRUE(p.basis.has_value()) << p.parameter.path << " has no stated basis";
        EXPECT_NE(*p.basis, ParameterBasis::Measured) << p.parameter.path << ": nothing of REH-1 is measured";
        EXPECT_FALSE(p.source.empty()) << p.parameter.path;
        if (*p.basis == ParameterBasis::Derived)
            ++derived;
    }
    // The drive, the cavity's length and the load follow from the rest.
    EXPECT_EQ(derived, 3);
    EXPECT_EQ(d.sourceOf("source.frequency")->basis, ParameterBasis::Derived);
    EXPECT_EQ(d.sourceOf("collector.helmholtz.cavityLength")->basis, ParameterBasis::Derived);
    EXPECT_EQ(d.sourceOf("circuit.resistance")->basis, ParameterBasis::Derived);
    EXPECT_EQ(d.sourceOf("transducers.0.d31")->basis, ParameterBasis::Literature);
    EXPECT_EQ(d.sourceOf("source.amplitude")->basis, ParameterBasis::Assumed);
    for (const char* s : {"source", "collection", "resonator", "transducer", "load", "conditioning", "boundary"})
        EXPECT_TRUE(stages.count(s)) << s;
    // Read and changed by path; the collector is filled with the device's medium.
    EXPECT_DOUBLE_EQ(harvesterParameter(d, "collector.helmholtz.neckRadius").value(), 4e-3);
    auto longer = withHarvesterParameter(d, "collector.helmholtz.cavityLength", 0.08);
    ASSERT_TRUE(longer.ok()) << longer.message();
    EXPECT_EQ(longer.value().collector.helmholtz.cavityLength, 0.08);
    auto warmer = withHarvesterParameter(d, "medium.soundSpeed", 349.0);
    ASSERT_TRUE(warmer.ok()) << warmer.message();
    EXPECT_EQ(warmer.value().collector.helmholtz.soundSpeed, 349.0);
    auto shorter = withHarvesterParameter(d, "resonator.length", 0.025);
    ASSERT_TRUE(shorter.ok()) << shorter.message();
    EXPECT_EQ(shorter.value().system.resonator.length, 0.025);
    EXPECT_FALSE(withHarvesterParameter(d, "collector.helmholtz.neckRadius", -1e-3).ok());
    EXPECT_FALSE(withHarvesterParameter(d, "collector.horn.mouthRadius", 0.1).ok());
    EXPECT_EQ(d.collector.helmholtz.cavityLength, HarvesterDevice::reference().collector.helmholtz.cavityLength);
    // A baffle collector has no Helmholtz parameters.
    for (const auto& p : harvesterParameters(behindABaffle()))
        EXPECT_NE(p.stage, "collection") << p.parameter.path;
}

TEST(EnergyHarvester, ThePlaneWaveRelationGivesTheIntensityOnlyForAPlaneWave)
{
    // REH-1: 100 dB re 20 uPa is 2 Pa rms; a plane progressive wave carries p_rms^2 / (rho c).
    const HarvesterDevice d = HarvesterDevice::reference();
    auto desc = describeHarvester(d);
    ASSERT_TRUE(desc.ok()) << desc.message();
    const double rhoC = 1.204 * 343.2;
    EXPECT_NEAR(desc.value().soundPressureLevel, 100.0, 1e-9);
    EXPECT_NEAR(desc.value().pressureRms, 2.0, 1e-12);
    EXPECT_TRUE(desc.value().planeWave);
    EXPECT_NEAR(desc.value().intensity, 4.0 / rhoC, 1e-12 * 4.0 / rhoC);
    EXPECT_NEAR(desc.value().planeWaveIntensity, desc.value().intensity, 1e-12 * desc.value().intensity);
    // A dipole on the face's axis, 0.1 m away (k r about 0.4): its active intensity is the far-field term
    // A^2 cos^2(theta) / (2 rho c r^2), but its pressure carries the near field: p_rms^2 / (rho c) is
    // (1 + 1 / (k r)^2) times the intensity, by hand.
    HarvesterDevice near = behindABaffle();
    near.system.source.model = "dipole";
    near.system.source.amplitude = 1.0;
    near.system.source.position = near.system.resonator.faceCentre() + 0.1 * near.system.resonator.normal;
    near.system.source.direction = near.system.resonator.normal;
    ASSERT_TRUE(near.validate().ok()) << near.validate().message();
    auto dn = describeHarvester(near);
    ASSERT_TRUE(dn.ok()) << dn.message();
    EXPECT_FALSE(dn.value().planeWave);
    const double k = 2 * kPi * near.system.source.frequency / 343.2;
    const double kr = k * 0.1;
    EXPECT_NEAR(dn.value().intensity, 1.0 / (2 * rhoC * 0.01), 1e-9 / (2 * rhoC * 0.01));
    EXPECT_NEAR(dn.value().planeWaveIntensity / dn.value().intensity, 1.0 + 1.0 / (kr * kr), 1e-9);
    bool warned = false;
    for (const auto& w : dn.value().warnings)
        warned = warned || w.find("not a plane progressive wave") != std::string::npos;
    EXPECT_TRUE(warned);
}

TEST(EnergyHarvester, TheAperturesAvailablePowerIsTheSimpleSourcesAbsorptionLimit)
{
    // The most a compact receiver takes from a plane wave of intensity I: I lambda^2 / (2 pi) in a rigid wall,
    // I lambda^2 / (4 pi) over a housing - here by hand, and from the Electric Bell's own load and radiation
    // resistance of the face: |F|^2 / (8 R) for a matched resonator.
    const HarvesterDevice reh = HarvesterDevice::reference();
    auto dr = describeHarvester(reh);
    ASSERT_TRUE(dr.ok()) << dr.message();
    const double lambda = 343.2 / reh.system.source.frequency;
    const double I = dr.value().intensity;
    ASSERT_TRUE(dr.value().availableKnown);
    EXPECT_NEAR(dr.value().availablePower, I * lambda * lambda / (2 * kPi), 1e-12 * dr.value().availablePower);
    EXPECT_NEAR(dr.value().maximumEffectiveArea, lambda * lambda / (2 * kPi), 1e-12);
    // The physical aperture (the neck's mouth) is thousands of times smaller than that limit.
    EXPECT_NEAR(dr.value().apertureArea, kPi * 16e-6, 1e-15);
    EXPECT_NEAR(dr.value().incidentPowerOnAperture, I * kPi * 16e-6, 1e-15);
    EXPECT_GT(dr.value().maximumEffectiveArea / dr.value().apertureArea, 1000.0);
    for (const char* mounting : {"baffle", "housing"}) {
        auto dev = withHarvesterStage(reh, HarvesterStage::Collection, {{"kind", mounting}});
        ASSERT_TRUE(dev.ok()) << dev.message();
        auto dd = describeHarvester(dev.value());
        ASSERT_TRUE(dd.ok()) << dd.message();
        auto load = bellAcousticLoad(dev.value().system);
        ASSERT_TRUE(load.ok()) << load.message();
        ASSERT_TRUE(load.value().radiationKnown);
        const double F = std::abs(load.value().load.generalizedForce);
        const double fromBell = F * F / (8.0 * load.value().radiation.resistance);
        EXPECT_NEAR(dd.value().availablePower, fromBell, 1e-6 * fromBell) << mounting;
        const double divisor = std::string(mounting) == "baffle" ? 2 * kPi : 4 * kPi;
        EXPECT_NEAR(dd.value().availablePower, I * lambda * lambda / divisor, 1e-9 * dd.value().availablePower) << mounting;
        EXPECT_NEAR(dd.value().apertureArea, 0.03 * 0.01, 1e-15);
    }
}

TEST(EnergyHarvester, TheHelmholtzCollectorIsTunedToTheCantileverAndCompact)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto desc = describeHarvester(d);
    ASSERT_TRUE(desc.ok()) << desc.message();
    ASSERT_TRUE(desc.value().helmholtz.has_value());
    const auto& h = *desc.value().helmholtz;
    const double fsc = desc.value().resonator.model.shortCircuitHz;
    // Tuned by the cavity's length (rounded to 0.1 mm) to the cantilever's short-circuit resonance.
    EXPECT_NEAR(h.frequencyHz, d.system.source.frequency, 0.005 * d.system.source.frequency);
    EXPECT_LT(std::abs(desc.value().detuning), 0.01);
    EXPECT_NEAR(d.system.source.frequency, std::round(fsc), 1e-9);
    // The lumped model holds: the cavity, the neck and the mouth small against the wavelength.
    EXPECT_LT(h.cavityKSize, 0.5);
    EXPECT_LT(h.neckKL, 0.5);
    EXPECT_TRUE(desc.value().fits);
    // The cavity's compliance V / (rho c^2) by hand, and the cantilever's volume compliance (3/8 L b)^2 / k against it.
    const auto& spec = d.collector.helmholtz;
    const double V = kPi * spec.cavityRadius * spec.cavityRadius * spec.cavityLength;
    EXPECT_NEAR(h.compliance, V / (1.204 * 343.2 * 343.2), 1e-12 * h.compliance);
    const double a = 0.375 * 0.03 * 0.01;
    EXPECT_NEAR(desc.value().complianceRatio, a * a / desc.value().resonator.model.stiffness / h.compliance, 1e-12);
    EXPECT_GT(desc.value().complianceRatio, 0.0);
    EXPECT_LT(desc.value().complianceRatio, 0.1);
    // The neck, 4 mm in radius, is the aperture; its k a is small, so the available power is known.
    EXPECT_LT(desc.value().apertureCompactness, 0.1);
}

TEST(EnergyHarvester, FidelityLabelsSayWhatIsCalculatedAndNothingIsCalledValidated)
{
    std::set<std::string> labels, statements;
    for (auto f : {HarvesterFidelity::Analytical, HarvesterFidelity::ReducedOrder, HarvesterFidelity::Homogenized, HarvesterFidelity::SpatiallyResolved,
                   HarvesterFidelity::FullyCoupled, HarvesterFidelity::PartiallyCoupled, HarvesterFidelity::Experimental, HarvesterFidelity::Calibrated,
                   HarvesterFidelity::IndependentlyValidated}) {
        labels.insert(std::string(toString(f)));
        statements.insert(std::string(fidelityStatement(f)));
    }
    EXPECT_EQ(labels.size(), 9u);
    EXPECT_EQ(statements.size(), 9u);
    auto desc = describeHarvester(HarvesterDevice::reference());
    ASSERT_TRUE(desc.ok()) << desc.message();
    const auto& d = desc.value();
    ASSERT_EQ(d.stages.size(), 9u);
    for (size_t i = 0; i < d.stages.size(); ++i) {
        EXPECT_EQ(d.stages[i].stage, harvesterStages()[i]);
        EXPECT_FALSE(d.stages[i].model.empty());
        EXPECT_FALSE(d.stages[i].statement.empty());
        for (auto f : {HarvesterFidelity::FullyCoupled, HarvesterFidelity::SpatiallyResolved, HarvesterFidelity::Experimental, HarvesterFidelity::Calibrated,
                       HarvesterFidelity::IndependentlyValidated})
            EXPECT_NE(d.stages[i].fidelity, f) << toString(d.stages[i].stage);
    }
    // The source is prescribed, the collector two-way with the cantilever: the device is partially coupled.
    EXPECT_EQ(d.stages[0].coupling.rfind("prescribed", 0), 0u);
    EXPECT_EQ(d.stages[1].coupling.rfind("two-way", 0), 0u);
    EXPECT_EQ(d.stages[3].fidelity, HarvesterFidelity::ReducedOrder);
    EXPECT_EQ(d.fidelity, HarvesterFidelity::PartiallyCoupled);
    EXPECT_NE(d.validation.find("unvalidated against experiment"), std::string::npos);
    // What each reduced-order stage leaves out is listed.
    EXPECT_FALSE(d.stages[1].excluded.empty());
    EXPECT_FALSE(d.stages[3].excluded.empty());
    EXPECT_FALSE(d.stages[5].excluded.empty());
}

TEST(EnergyHarvester, TheControlVolumeIsDefinedBeforeAnyEfficiency)
{
    const HarvesterDevice d = HarvesterDevice::reference();
    auto desc = describeHarvester(d);
    ASSERT_TRUE(desc.ok()) << desc.message();
    const auto& b = desc.value();
    EXPECT_EQ(d.boundary.inflow, "aperture");
    EXPECT_NE(b.boundary.find("mouth"), std::string::npos);
    int inputs = 0, useful = 0, internal = 0;
    for (const auto& term : b.insideBoundary) {
        inputs += term.find("(input)") != std::string::npos;
        useful += term.find("(useful)") != std::string::npos;
        internal += term.find("(internal)") != std::string::npos;
    }
    // One input, one useful output; the transfers between stages are internal and counted in no term of the whole.
    EXPECT_EQ(inputs, 1);
    EXPECT_EQ(useful, 1);
    EXPECT_EQ(internal, 2);
    bool sourceOutside = false;
    for (const auto& term : b.outsideBoundary)
        sourceOutside = sourceOutside || term.find("source's power") != std::string::npos;
    EXPECT_TRUE(sourceOutside);
    EXPECT_NE(b.incidentReference.find("bounded by one"), std::string::npos);
    auto aperture = withHarvesterStage(d, HarvesterStage::Boundary, {{"inflow", "aperture"}, {"incidentReference", "aperture"}, {"interval", 0.0}});
    ASSERT_TRUE(aperture.ok()) << aperture.message();
    EXPECT_NE(describeHarvester(aperture.value()).value().incidentReference.find("not efficiencies"), std::string::npos);
    auto face = withHarvesterStage(d, HarvesterStage::Boundary, {{"inflow", "face"}, {"incidentReference", "available"}, {"interval", 0.0}});
    ASSERT_TRUE(face.ok()) << face.message();
    EXPECT_NE(describeHarvester(face.value()).value().boundary.find("the collector is outside"), std::string::npos);
    EXPECT_FALSE(withHarvesterStage(d, HarvesterStage::Boundary, {{"inflow", "room"}}).ok());
    EXPECT_FALSE(withHarvesterStage(d, HarvesterStage::Boundary, {{"interval", -1.0}}).ok());
}

TEST(EnergyHarvester, WhatTheModelsCannotRepresentIsRefused)
{
    const HarvesterDevice reference = HarvesterDevice::reference();
    auto refuses = [](HarvesterDevice d, const char* phrase) {
        const Status v = d.validate();
        EXPECT_FALSE(v.ok()) << phrase;
        EXPECT_NE(v.message().find(phrase), std::string::npos) << v.message();
    };
    HarvesterDevice small = reference;
    small.collector.helmholtz.cavityRadius = 0.01;
    refuses(small, "does not fit");
    HarvesterDevice compliant = reference;
    compliant.system.resonator.rootStiffness = 5.0;
    refuses(compliant, "rigidly clamped");
    HarvesterDevice rectified = reference;
    rectified.system.circuit.kind = "rectifier-storage";
    rectified.system.circuit.storageCapacitance = 1e-6;
    rectified.system.circuit.diodeDrop = 0.2;
    refuses(rectified, "linear load");
    HarvesterDevice water = reference;
    water.collector.helmholtz.density = 998.0;
    refuses(water, "device's medium");
    HarvesterDevice horn = reference;
    horn.collector.kind = "horn";
    refuses(horn, "'baffle', 'housing' or 'helmholtz'");
    HarvesterDevice open = reference;
    open.collector.helmholtz.flanged = false;
    refuses(open, "flanged");
    HarvesterDevice housed = reference;
    housed.system.resonator.mounting = "housing";
    refuses(housed, "mounting is 'baffle'");
    HarvesterDevice unknownPath = reference;
    unknownPath.sources.push_back({"collector.horn.length", ParameterBasis::Measured, "a tape measure"});
    refuses(unknownPath, "no such parameter");
    HarvesterDevice twice = reference;
    twice.sources.push_back(twice.sources.front());
    refuses(twice, "stated twice");
    HarvesterDevice layer = reference;
    layer.architecture.push_back({7, "homogeneous", ""});
    refuses(layer, "layer the resonator does not have");
    // The JSON form of an unknown version or format is not read.
    json j = reference.toJson();
    j["version"] = 2;
    EXPECT_FALSE(HarvesterDevice::fromJson(j).ok());
    j = reference.toJson();
    j["format"] = "resonant.electric-bell";
    EXPECT_FALSE(HarvesterDevice::fromJson(j).ok());
    j = reference.toJson();
    j["parameterSources"][0]["basis"] = "hearsay";
    EXPECT_FALSE(HarvesterDevice::fromJson(j).ok());
}

TEST(EnergyHarvester, AProjectKeepsItsDevicesAndRevisionsThroughSaveAndLoad)
{
    auto project = Project::createNew("harvester");
    auto empty = harvesterWorkspaceOf(*project);
    ASSERT_TRUE(empty.ok());
    EXPECT_TRUE(empty.value().devices.empty());
    HarvesterWorkspace w;
    const HarvesterDevice reh = HarvesterDevice::reference();
    ASSERT_TRUE(w.put(reh).ok());
    auto baffled = withHarvesterStage(reh, HarvesterStage::Collection, {{"kind", "baffle"}});
    ASSERT_TRUE(baffled.ok());
    HarvesterDevice changed = baffled.value();
    changed.revision = "2";
    ASSERT_TRUE(w.keep({"reh-1-r1", "REH-1", "", "original", reh}).ok());
    ASSERT_TRUE(w.keep({"reh-1-r2", "REH-1 behind a baffle", "reh-1-r1", "stage collection replaced", changed}).ok());
    const Status again = w.keep({"reh-1-r1", "again", "", "original", reh});
    ASSERT_FALSE(again.ok());
    EXPECT_NE(again.message().find("never overwritten"), std::string::npos);
    EXPECT_FALSE(w.keep({"reh-1-r9", "orphan", "reh-1-missing", "manual edit", reh}).ok());
    HarvesterDevice unnamed = reh;
    unnamed.id.clear();
    EXPECT_FALSE(w.put(unnamed).ok());
    storeHarvesterWorkspace(*project, w);
    auto loadedProject = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loadedProject.ok()) << loadedProject.message();
    std::unique_ptr<Project> loaded = std::move(loadedProject.value().project);
    auto back = harvesterWorkspaceOf(*loaded);
    ASSERT_TRUE(back.ok()) << back.message();
    ASSERT_EQ(back.value().devices.size(), 1u);
    EXPECT_EQ(back.value().devices[0].toJson(), reh.toJson());
    ASSERT_EQ(back.value().revisions.size(), 2u);
    EXPECT_EQ(back.value().revision("reh-1-r2")->parent, "reh-1-r1");
    EXPECT_EQ(back.value().revision("reh-1-r2")->device.collector.kind, "baffle");
    EXPECT_EQ(back.value().revision("reh-1-r1")->device.collector.kind, "helmholtz");
    loaded->extensions[kHarvesterExtension]["format"] = "something-else";
    EXPECT_FALSE(harvesterWorkspaceOf(*loaded).ok());
    storeHarvesterWorkspace(*project, HarvesterWorkspace{});
    EXPECT_FALSE(project->extensions.contains(kHarvesterExtension));
}
