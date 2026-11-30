// Field-programmable constitutive materials: the architecture and its material-state foundation
// (Prompt 36, REQ-CHAT-20261128-153, RES-FPCM-001..006): a material is a referenced material with
// a mechanism; its state is spatial (one point per addressable cell), belongs to one content
// revision and is commanded, actual or measured; the operating envelope classifies every value;
// the mechanisms catalogue claims no change without a stated physical relation.
#include "fpcm/FieldProgrammableMaterial.h"
#include "fpcm/Mechanisms.h"
#include "project/Project.h"
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <set>

using namespace resonant;
using namespace resonant::fpcm;
using nlohmann::json;

namespace {

FieldResponsiveMaterial pztPatch()
{
    FieldResponsiveMaterial m;
    m.id = "pzt5a-patch";
    m.name = "PZT-5A patch (illustrative)";
    m.material = {"library", "mat-pzt5a", ""};
    m.mechanism = "piezoelectric.induced-strain";
    m.state = {{"electricField", "Electric field through the thickness", "V/m", materialstate::VariableClass::Reversible, "from the electrodes' potentials"},
               {"prestress", "Induced in-plane stress", "Pa", materialstate::VariableClass::Reversible, "the restrained converse strain"}};
    m.controls = {{"voltage", "electric-potential", "V", "the top electrode's potential against the ground electrode"}};
    m.parameters["d31"] = {-1.71e-10, "C/N", "illustrative", "handbook value of PZT-5A", 0.05e-10, {}};
    m.transition.kind = "first-order";
    m.transition.parameters["tau"] = {1e-6, "s", "assumed", "the drive circuit's RC time constant", std::nullopt, {}};
    Limit field;
    field.quantity = "electric-potential";
    field.unit = "V";
    field.validatedMin = -50.0;
    field.validatedMax = 100.0;
    field.documentedMin = -100.0;
    field.documentedMax = 200.0;
    field.hardMin = -150.0;  // depolarization (illustrative)
    field.hardMax = 400.0;   // dielectric breakdown (illustrative)
    field.source = "illustrative limits for a 0.5 mm layer";
    m.envelope.limits = {field};
    return m;
}

Workspace plate()
{
    Workspace w;
    w.materials = {pztPatch()};
    ControlChannel c;
    c.id = "ch-1";
    c.input = "voltage";
    c.minimum = -50.0;
    c.maximum = 100.0;
    w.channels = {c};
    ProgrammableRegion r;
    r.id = "patches";
    r.material = "pzt5a-patch";
    r.object = "plate";
    r.length = 0.2;
    r.width = 0.1;
    r.thickness = 0.5e-3;
    r.cellsX = 4;
    r.cellsY = 2;
    r.electrodes = {{"e-1", "patches", "top", 0.0, 0.0, 0.05, 0.05, "ch-1"}, {"e-ground", "patches", "bottom", 0.0, 0.0, 0.2, 0.1, "ground"}};
    w.regions = {r};
    StateSnapshot s;
    s.id = "commanded-1";
    s.region = "patches";
    s.kind = "commanded";
    s.materialRevision = w.materials[0].revision();
    s.modelConfiguration = "reduced-order, one-way";
    s.cells.assign(8, materialstate::PointState{{"electricField", {0.0}}});
    s.cells[0]["electricField"] = {2e5};
    s.controls["ch-1"] = 100.0;
    w.history = {s};
    return w;
}

}  // namespace

TEST(FpcmArchitecture, AMaterialIsAReferenceWithAMechanismAndItsStateIsSpatialAndRevisioned)
{
    Workspace w = plate();
    ASSERT_TRUE(w.validate().ok()) << w.validate().message();
    // Serialization round-trips, through the project as well.
    auto again = Workspace::fromJson(w.toJson());
    ASSERT_TRUE(again.ok()) << again.message();
    EXPECT_EQ(again.value().toJson(), w.toJson());
    auto project = Project::createNew("fpcm");
    storeWorkspace(*project, w);
    auto loaded = deserializeProject(serializeProject(*project));
    ASSERT_TRUE(loaded.ok()) << loaded.message();
    auto stored = workspaceOf(*loaded.value().project);
    ASSERT_TRUE(stored.ok());
    EXPECT_EQ(stored.value().toJson(), w.toJson());
    // The revision follows the definition, not the state: a snapshot names it, and a change of
    // the definition makes the snapshot stale (it is reported, never reinterpreted).
    EXPECT_TRUE(w.staleSnapshots().empty());
    const std::string before = w.materials[0].revision();
    w.history.push_back(w.history[0]);
    w.history[1].id = "commanded-2";
    EXPECT_EQ(w.materials[0].revision(), before);
    w.materials[0].parameters["d31"].value = -1.9e-10;
    EXPECT_NE(w.materials[0].revision(), before);
    EXPECT_EQ(w.staleSnapshots().size(), 2u);
    // The calibration's status is a record about the content.
    Workspace c = plate();
    c.materials[0].calibration = {"cal-1", {"ds-1"}, "", "calibrated"};
    EXPECT_EQ(c.materials[0].revision(), plate().materials[0].revision());
}

TEST(FpcmArchitecture, WhatDoesNotFitIsRefusedWithItsReason)
{
    auto refused = [](Workspace w, const char* expected) {
        Status s = w.validate();
        EXPECT_FALSE(s.ok()) << expected;
        EXPECT_NE(s.message().find(expected), std::string::npos) << s.message();
    };
    Workspace w = plate();
    w.materials[0].mechanism = "voltage-to-stiffness";  // no such mechanism: a property changes only through a stated one
    refused(w, "no known mechanism");
    w = plate();
    w.materials[0].controls[0].kind = "magnetic-field";  // the piezoelectric mechanism has no relation for it
    refused(w, "does not respond to magnetic-field");
    w = plate();
    w.history[0].cells.pop_back();  // one point per addressable cell
    refused(w, "has 7 cells");
    w = plate();
    w.history[0].cells[0]["stiffness"] = {1e9};  // not a state variable of the material
    refused(w, "not a state variable");
    w = plate();
    w.history[0].materialRevision.clear();
    refused(w, "names no material revision");
    w = plate();
    w.history[0].kind = "hoped-for";
    refused(w, "commanded, actual or measured");
    w = plate();
    w.regions[0].electrodes[0].x1 = 0.3;  // beyond the region
    refused(w, "not a rectangle inside");
    w = plate();
    w.channels[0].maximum = 500.0;  // beyond the breakdown limit
    refused(w, "beyond the hard limit");
    w = plate();
    w.channels[0].input = "temperature";
    refused(w, "not a control input of the material");
    w = plate();
    w.materials[0].transition.parameters.erase("tau");
    refused(w, "time constant tau");
    w = plate();
    w.materials[0].envelope.limits[0].validatedMax = 300.0;  // validated beyond the documented range
    refused(w, "outside its documented range");
}

TEST(FpcmArchitecture, TheEnvelopeClassifiesEveryValueAndExtrapolatesNothing)
{
    const OperatingEnvelope& e = pztPatch().envelope;
    EXPECT_EQ(e.classify("electric-potential", 50.0), Envelope::Validated);
    EXPECT_EQ(e.classify("electric-potential", 150.0), Envelope::DocumentedUnvalidated);
    EXPECT_EQ(e.classify("electric-potential", 300.0), Envelope::OutsideKnown);
    EXPECT_EQ(e.classify("electric-potential", 450.0), Envelope::Unsupported);   // beyond breakdown
    EXPECT_EQ(e.classify("electric-potential", -120.0), Envelope::OutsideKnown);
    EXPECT_EQ(e.classify("temperature", 300.0), Envelope::Unsupported);          // no range stated: nothing is extrapolated
    EXPECT_EQ(e.classify("electric-potential", std::nan("")), Envelope::Unsupported);
}

TEST(FpcmArchitecture, TheMechanismsCatalogueClaimsNoChangeWithoutAPhysicalRelation)
{
    std::set<std::string> ids, families(fpcm::families().begin(), fpcm::families().end());
    for (const auto& m : mechanisms()) {
        EXPECT_TRUE(ids.insert(m.id).second) << m.id;
        EXPECT_TRUE(families.count(m.family)) << m.id << ": " << m.family;
        EXPECT_TRUE(m.status == "implemented" || m.status == "interface") << m.id;
        EXPECT_FALSE(m.controls.empty()) << m.id;
        EXPECT_FALSE(m.changes.empty()) << m.id;
        for (const auto& c : m.changes) {
            EXPECT_TRUE(changeKindFromString(c.kind).has_value()) << m.id << ": " << c.kind;
            EXPECT_FALSE(c.relation.empty()) << m.id << ": every change states its physical relation";
        }
        // An interface is honest about what is missing; an implemented mechanism misses nothing.
        if (m.status == "interface") {
            EXPECT_FALSE(m.missing.empty()) << m.id;
        } else {
            EXPECT_TRUE(m.missing.empty()) << m.id;
        }
    }
    // Every family of Prompt 36, sections 4.1-4.5, has its entry.
    for (const auto& f : fpcm::families())
        EXPECT_TRUE(std::any_of(mechanisms().begin(), mechanisms().end(), [&](const Mechanism& m) { return m.family == f; })) << f;
    // The distinctions of section 3: a piezoelectric actuator's prestress and a shunt's stiffness are
    // effective changes, not intrinsic ones; the free converse strain is geometric.
    const Mechanism* strain = findMechanism("piezoelectric.induced-strain");
    ASSERT_NE(strain, nullptr);
    for (const auto& c : strain->changes) {
        if (c.property == "mechanical.prestress") {
            EXPECT_EQ(c.kind, "effective");
        }
        if (c.property == "mechanical.strain") {
            EXPECT_EQ(c.kind, "geometric");
        }
    }
    const Mechanism* shunt = findMechanism("piezoelectric.shunt-stiffness");
    ASSERT_NE(shunt, nullptr);
    EXPECT_EQ(shunt->changes.front().kind, "effective");
    EXPECT_EQ(toString(ChangeKind::Configuration), "configuration");
}
