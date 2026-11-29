// Material assignment in engineered wave structures (RES-META-017): materials by level (cell, region,
// inclusion, layer, interface), the acoustic view of the project's library with provenance and
// uncertainty kept, frequency-dependent values read at a stated frequency, and what the acoustic solvers
// do not represent said in the result.
#include "acoustics/StructureMaterials.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::metastructure;
using namespace resonant::acoustics;

namespace {

bool hasCode(const std::vector<CellIssue>& issues, const std::string& code)
{
    for (const CellIssue& i : issues)
        if (i.code == code && i.severity == "error")
            return true;
    return false;
}

bool mentions(const std::vector<std::string>& notes, const std::string& text)
{
    for (const std::string& n : notes)
        if (n.find(text) != std::string::npos)
            return true;
    return false;
}

// A measured gel: density and speed with uncertainties, attenuation from a table.
Material gel()
{
    Material m(Id("mat-gel"), "Tissue gel");
    PropertyValue density;
    density.value = 1050.0;
    density.provenance = Provenance::Measured;
    density.source = "pycnometer, laboratory note 12";
    density.uncertainty = 5.0;
    PropertyValue speed;
    speed.value = 1540.0;
    speed.provenance = Provenance::Measured;
    speed.source = "time of flight, laboratory note 12";
    speed.uncertainty = 8.0;
    speed.validity.minFrequencyHz = 0.5e6;
    speed.validity.maxFrequencyHz = 5e6;
    PropertyValue attenuation;
    attenuation.value = 5.0;
    attenuation.provenance = Provenance::LiteratureDerived;
    attenuation.source = "handbook table";
    attenuation.frequencyTable = {{1e6, 5.0}, {2e6, 11.0}, {4e6, 25.0}};
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Acoustic, "density", density).ok());
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Acoustic, "soundSpeed", speed).ok());
    EXPECT_TRUE(m.setProperty(PhysicsDomain::Acoustic, "attenuation", attenuation).ok());
    return m;
}

MaterialLibrary library()
{
    MaterialLibrary l = createExampleMaterialLibrary();
    EXPECT_TRUE(l.add(gel()).ok());
    Material optical(Id("mat-coating"), "Optical coating");  // no acoustic properties
    PropertyValue eps;
    eps.value = 2.1;
    EXPECT_TRUE(optical.setProperty(PhysicsDomain::Electromagnetic, "relativePermittivity", eps).ok());
    EXPECT_TRUE(l.add(optical).ok());
    return l;
}

// A 3 x 2 array: a steel inclusion, a layer strip and an interface in every cell.
Assembly array()
{
    Assembly s;
    s.cell = circularInclusionCell(Lattice::square(0.02), 0.005, "mat-air", "mat-steel");
    CellRegion strip;
    strip.id = "strip";
    strip.role = RegionRole::Layer;
    strip.shape.kind = ShapeKind::Slab;
    strip.shape.axis = 1;
    strip.shape.from = 0.0;
    strip.shape.to = 0.1;
    strip.materialId = "mat-water";
    s.cell.regions.insert(s.cell.regions.begin(), strip);
    s.cell.interfaces.push_back({"skin", "inclusion", "", "continuous", {}, ""});
    s.counts = {3, 2, 1};
    return s;
}

}  // namespace

TEST(StructureMaterials, AssignedAtCellRegionInclusionLayerAndInterfaceLevel)
{
    Assembly s = array();
    ASSERT_TRUE(s.valid());
    // Nothing assigned: the cell's own references.
    EXPECT_EQ(s.cellAt(1, 1).value().matrixMaterialId, "mat-air");
    EXPECT_EQ(s.cellAt(1, 1).value().region("inclusion")->materialId, "mat-steel");

    s.assignments.push_back({"cell", "", std::nullopt, "mat-water", "the array stands in water"});
    s.assignments.push_back({"cell", "", std::array<int, 3>{2, 1, 0}, "mat-gel", "one cell filled with gel"});
    s.assignments.push_back({"inclusion", "", std::nullopt, "mat-aluminum", ""});
    s.assignments.push_back({"region", "inclusion", std::array<int, 3>{0, 0, 0}, "mat-copper", "one copper rod"});
    s.assignments.push_back({"layer", "", std::nullopt, "mat-gel", ""});
    s.assignments.push_back({"interface", "skin", std::nullopt, "mat-rubber", "a rubber film on every rod"});
    ASSERT_TRUE(s.valid());
    const UnitCell general = s.cellAt(1, 0).value();
    EXPECT_EQ(general.matrixMaterialId, "mat-water");
    EXPECT_EQ(general.region("inclusion")->materialId, "mat-aluminum");
    EXPECT_EQ(general.region("strip")->materialId, "mat-gel");  // the layer level reaches layers, not inclusions
    EXPECT_EQ(general.interfaces[0].materialId, "mat-rubber");
    EXPECT_EQ(s.cellAt(2, 1).value().matrixMaterialId, "mat-gel");
    EXPECT_EQ(s.cellAt(0, 0).value().region("inclusion")->materialId, "mat-copper");  // the later, more specific one wins
    EXPECT_EQ(s.cellAt(0, 1).value().region("inclusion")->materialId, "mat-aluminum");
    // Order decides: the same two assignments the other way round leave aluminum everywhere.
    Assembly reordered = s;
    std::swap(reordered.assignments[2], reordered.assignments[3]);
    EXPECT_EQ(reordered.cellAt(0, 0).value().region("inclusion")->materialId, "mat-aluminum");
    // An assignment reaches a graded and a modified cell alike, and a void that is given a material is filled.
    Assembly holes = array();
    holes.cell.regions[1].role = RegionRole::Void;
    holes.cell.regions[1].materialId.clear();
    EXPECT_NEAR(holes.cellAt(0, 0).value().voidFraction(200), 3.14159265 * 25e-6 / 4e-4, 3e-3);
    holes.assignments.push_back({"region", "inclusion", std::nullopt, "mat-water", "the holes are flooded"});
    EXPECT_NEAR(holes.cellAt(0, 0).value().voidFraction(200), 0.0, 1e-12);

    const auto back = Assembly::fromJson(s.toJson());
    ASSERT_TRUE(back) << back.message();
    EXPECT_EQ(back.value().toJson(), s.toJson());
    EXPECT_EQ(back.value().cellAt(0, 0).value().toJson(), s.cellAt(0, 0).value().toJson());

    Assembly bad = array();
    bad.assignments.push_back({"molecule", "", std::nullopt, "mat-water", ""});
    EXPECT_TRUE(hasCode(bad.validate(), "assignment.level"));
    bad = array();
    bad.assignments.push_back({"region", "shell", std::nullopt, "mat-water", ""});
    EXPECT_TRUE(hasCode(bad.validate(), "assignment.target"));
    bad = array();
    bad.assignments.push_back({"layer", "inclusion", std::nullopt, "mat-water", ""});  // the inclusion is not a layer
    EXPECT_TRUE(hasCode(bad.validate(), "assignment.target"));
    bad = array();
    bad.assignments.push_back({"interface", "seam", std::nullopt, "mat-water", ""});
    EXPECT_TRUE(hasCode(bad.validate(), "assignment.target"));
    bad = array();
    bad.assignments.push_back({"cell", "", std::array<int, 3>{3, 0, 0}, "mat-water", ""});
    EXPECT_TRUE(hasCode(bad.validate(), "assignment.cell"));
    bad = array();
    bad.assignments.push_back({"cell", "", std::nullopt, "", ""});
    EXPECT_TRUE(hasCode(bad.validate(), "assignment.material"));
}

TEST(StructureMaterials, AcousticViewKeepsProvenanceUncertaintyAndFrequencyDependence)
{
    const MaterialLibrary lib = library();
    const Material* m = findStructureMaterial(lib, "mat-gel");
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(findStructureMaterial(lib, "Tissue gel"), m);  // by name as well
    EXPECT_EQ(findStructureMaterial(lib, "unobtainium"), nullptr);

    const auto view = acousticStructureMaterial(*m, 3e6);
    ASSERT_TRUE(view) << view.message();
    const StructureMaterial& g = view.value();
    EXPECT_EQ(g.density, 1050.0);
    EXPECT_EQ(g.soundSpeed, 1540.0);
    EXPECT_NEAR(g.attenuation, 18.0, 1e-12);  // between 11 at 2 MHz and 25 at 4 MHz
    EXPECT_TRUE(g.frequencyDependent);
    EXPECT_FALSE(g.outsideValidity);
    // The least certain origin among the values, and each value's own.
    EXPECT_EQ(g.provenance, Provenance::LiteratureDerived);
    EXPECT_EQ(g.provenanceByProperty.at("density"), Provenance::Measured);
    EXPECT_EQ(g.provenanceByProperty.at("attenuation"), Provenance::LiteratureDerived);
    EXPECT_EQ(g.sources.size(), 3u);
    ASSERT_TRUE(g.densityUncertainty && g.soundSpeedUncertainty);
    EXPECT_FALSE(g.attenuationUncertainty);
    EXPECT_EQ(*g.densityUncertainty, 5.0);
    // Z = rho c and K = rho c^2 with independent uncertainties.
    const double ur = 5.0 / 1050.0, uc = 8.0 / 1540.0;
    EXPECT_NEAR(*g.impedanceUncertainty(), 1050.0 * 1540.0 * std::sqrt(ur * ur + uc * uc), 1e-6);
    EXPECT_NEAR(*g.bulkModulusUncertainty(), 1050.0 * 1540.0 * 1540.0 * std::sqrt(ur * ur + 4.0 * uc * uc), 1e-3);
    const nlohmann::json j = g.toJson();
    EXPECT_EQ(j["provenance"], "literature");
    EXPECT_EQ(j["anisotropic"], false);
    EXPECT_TRUE(j["uncertainty"].contains("impedance"));
    EXPECT_TRUE(mentions(g.notes, "frequency-dependent"));

    // Outside the stated range and outside the table: used, and said.
    const auto low = acousticStructureMaterial(*m, 1e5);
    ASSERT_TRUE(low);
    EXPECT_TRUE(low.value().outsideValidity);
    EXPECT_EQ(low.value().attenuation, 5.0);
    EXPECT_TRUE(mentions(low.value().notes, "outside its frequency table"));
    EXPECT_TRUE(mentions(low.value().notes, "outside the range"));
    // Nominal values when no frequency is given.
    EXPECT_EQ(acousticStructureMaterial(*m, 0.0).value().attenuation, 5.0);

    // An illustrative library material states that it is one, and has no uncertainty to propagate.
    const auto steel = acousticStructureMaterial(*findStructureMaterial(lib, "mat-steel"), 1000.0);
    ASSERT_TRUE(steel);
    EXPECT_EQ(steel.value().provenance, Provenance::Illustrative);
    EXPECT_FALSE(steel.value().impedanceUncertainty());
    EXPECT_NEAR(steel.value().impedance(), 7850.0 * 5900.0, 1e-6);
    // No acoustic properties: refused.
    EXPECT_FALSE(acousticStructureMaterial(*findStructureMaterial(lib, "mat-coating"), 1000.0));
}

TEST(StructureMaterials, ResolvedForAStructureWithUsesByLevelAndStatedLimits)
{
    const MaterialLibrary lib = library();
    Assembly s = array();
    s.assignments.push_back({"region", "inclusion", std::array<int, 3>{0, 0, 0}, "mat-gel", ""});
    s.assignments.push_back({"interface", "skin", std::nullopt, "mat-rubber", ""});
    const auto resolved = s.resolve();
    ASSERT_TRUE(resolved) << resolved.message();
    const auto materials = resolveStructureMaterials(lib, resolved.value(), 2e6);
    ASSERT_TRUE(materials) << materials.message();
    const StructureMaterials& m = materials.value();
    EXPECT_EQ(m.byId.size(), 5u);  // air, steel, water, gel, rubber
    ASSERT_NE(m.find("mat-gel"), nullptr);
    EXPECT_NEAR(m.find("mat-gel")->attenuation, 11.0, 1e-12);
    EXPECT_EQ(m.find("mat-gel")->frequencyHz, 2e6);
    const auto use = [&](const std::string& material, const std::string& level, const std::string& target) -> size_t {
        for (const MaterialUse& u : m.uses)
            if (u.materialId == material && u.level == level && u.target == target)
                return u.cells;
        return 0;
    };
    EXPECT_EQ(use("mat-air", "cell", ""), 6u);
    EXPECT_EQ(use("mat-steel", "inclusion", "inclusion"), 5u);
    EXPECT_EQ(use("mat-gel", "inclusion", "inclusion"), 1u);
    EXPECT_EQ(use("mat-water", "layer", "strip"), 6u);
    EXPECT_EQ(use("mat-rubber", "interface", "skin"), 6u);
    EXPECT_TRUE(mentions(m.notes, "isotropic"));
    EXPECT_TRUE(mentions(m.notes, "read at one frequency"));
    EXPECT_TRUE(mentions(m.notes, "interface materials are listed"));
    EXPECT_EQ(m.toJson()["materials"].size(), 5u);

    // A rigid region needs no material; a void needs a material or a treatment.
    Assembly rigid = array();
    rigid.cell.regions[1].treatment = "rigid";
    rigid.cell.regions[1].materialId.clear();
    const auto rr = resolveStructureMaterials(lib, rigid.resolve().value(), 1000.0);
    ASSERT_TRUE(rr) << rr.message();
    EXPECT_EQ(rr.value().find("mat-steel"), nullptr);
    EXPECT_TRUE(mentions(rr.value().notes, "rigid or pressure-release"));
    Assembly hole = array();
    hole.cell.regions[1].role = RegionRole::Void;
    hole.cell.regions[1].materialId.clear();
    const auto rh = resolveStructureMaterials(lib, hole.resolve().value(), 1000.0);
    ASSERT_FALSE(rh);
    EXPECT_NE(rh.message().find("has no material"), std::string::npos);

    // An unknown reference and a material without acoustic properties fail, saying where they are used.
    Assembly unknown = array();
    unknown.assignments.push_back({"region", "inclusion", std::array<int, 3>{1, 1, 0}, "mat-unobtainium", ""});
    const auto ru = resolveStructureMaterials(lib, unknown.resolve().value(), 1000.0);
    ASSERT_FALSE(ru);
    EXPECT_NE(ru.message().find("mat-unobtainium"), std::string::npos);
    EXPECT_NE(ru.message().find("cell (1, 1, 0)"), std::string::npos);
    Assembly optical = array();
    optical.assignments.push_back({"layer", "", std::nullopt, "mat-coating", ""});
    const auto ro = resolveStructureMaterials(lib, optical.resolve().value(), 1000.0);
    ASSERT_FALSE(ro);
    EXPECT_NE(ro.message().find("no acoustic density"), std::string::npos);
}
