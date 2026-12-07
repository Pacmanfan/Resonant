// Material profiles (REQ-CHAT-20261206-027, RES-OFAB-003): the catalogue's materials keep the
// catalogue's optics; the casting resins carry their own nominal index, labelled; processing
// values measured on one machine are set aside for another; profiles are validated and
// round-trip.
#include "optics/MaterialProfile.h"

#include <gtest/gtest.h>

using namespace resonant;
using namespace resonant::optics;

TEST(MaterialProfiles, TheCataloguesMaterialsKeepItsOpticsAndTheResinsSayTheirIndexIsNominal)
{
    const auto& list = materialProfiles();
    ASSERT_EQ(list.size(), 11u);
    for (const MaterialProfile& m : list) {
        EXPECT_TRUE(validateMaterialProfile(m)) << m.id;
        EXPECT_EQ(m.provenance, "generic") << m.id;
        EXPECT_TRUE(m.density.known()) << m.id;
        EXPECT_EQ(m.density.basis, "nominal") << m.id;
        EXPECT_FALSE(m.processes.empty()) << m.id;
        auto back = materialProfileFromJson(m.toJson());
        ASSERT_TRUE(back) << m.id << ": " << back.message();
        EXPECT_EQ(back.value().toJson(), m.toJson()) << m.id;
    }
    // PMMA's index is the catalogue's (Sultanova): 1.4906 near 589 nm.
    const MaterialProfile* pmma = findMaterialProfile(list, "pmma");
    ASSERT_NE(pmma, nullptr);
    EXPECT_EQ(pmma->reference, "pmma");
    auto n = materialIndex(*pmma, 589e-9);
    ASSERT_TRUE(n);
    EXPECT_NEAR(n.value().real(), findReferenceOpticalMaterial("pmma")->model.index(589e-9).real(), 1e-12);
    EXPECT_NEAR(n.value().real(), 1.49, 0.01);
    std::string how;
    auto medium = materialMedium(*pmma, 589e-9, &how);
    ASSERT_TRUE(medium) << medium.message();
    EXPECT_EQ(medium.value().origin(), "reference catalogue");
    EXPECT_NE(how.find("Sultanova"), std::string::npos) << how;

    // PDMS is not in the catalogue: one nominal index, a constant medium, and a limitation that says so.
    const MaterialProfile* pdms = findMaterialProfile(list, "pdms");
    ASSERT_NE(pdms, nullptr);
    EXPECT_TRUE(pdms->reference.empty());
    ASSERT_TRUE(pdms->dispersion.has_value());
    EXPECT_NEAR(materialIndex(*pdms, 633e-9).value().real(), 1.41, 1e-12);
    medium = materialMedium(*pdms, 633e-9, &how);
    ASSERT_TRUE(medium);
    EXPECT_EQ(medium.value().origin(), "constant");
    EXPECT_NE(how.find("633 nm"), std::string::npos) << how;
    EXPECT_NE(pdms->limitations.back().find("Not in the reference catalogue"), std::string::npos);
    EXPECT_TRUE(pdms->cureShrinkage.known());
    const MaterialProfile* resin = findMaterialProfile(list, "photopolymer-resin");
    EXPECT_NE(resin->limitations.front().find("not an optical-grade material specification"), std::string::npos);
}

TEST(MaterialProfiles, ProcessingValuesBelongToTheMachineTheyWereMeasuredOn)
{
    MaterialProfile steel = *findMaterialProfile(materialProfiles(), "stainless-steel");
    steel.provenance = "measured";
    steel.processedOn = "fiber-laser-20w-1064";
    steel.ablationThreshold = {2.5e4, "measured", "coupon 2026-12-07"};
    steel.laserAbsorptance = {0.35, "measured", "coupon 2026-12-07"};
    ASSERT_TRUE(validateMaterialProfile(steel));
    MaterialUse same = materialForDevice(steel, "fiber-laser-20w-1064");
    EXPECT_TRUE(same.material.ablationThreshold.known());
    MaterialUse other = materialForDevice(steel, "another-fiber-laser");
    EXPECT_FALSE(other.material.ablationThreshold.known());
    EXPECT_FALSE(other.material.laserAbsorptance.known());
    ASSERT_EQ(other.statements.size(), 1u);
    EXPECT_NE(other.statements[0].find("set aside"), std::string::npos);
    // The optics and thermal values are the material's, not the machine's: kept.
    EXPECT_TRUE(other.material.conductivity.known());

    // Measured processing values without their machine are refused.
    steel.processedOn.clear();
    EXPECT_FALSE(validateMaterialProfile(steel));
}

TEST(MaterialProfiles, BadProfilesAreRefused)
{
    MaterialProfile m = *findMaterialProfile(materialProfiles(), "pmma");
    m.reference = "unobtainium";
    EXPECT_FALSE(validateMaterialProfile(m));
    m = *findMaterialProfile(materialProfiles(), "pdms");
    m.reference = "pmma";  // both the catalogue's and its own
    EXPECT_FALSE(validateMaterialProfile(m));
    m = *findMaterialProfile(materialProfiles(), "pdms");
    m.dispersion->maxWavelength = 0.0;
    EXPECT_FALSE(validateMaterialProfile(m));
    m = *findMaterialProfile(materialProfiles(), "pdms");
    m.dispersion->coefficients = {0.5, 0.0};
    EXPECT_FALSE(validateMaterialProfile(m));  // an index below 1
    m = *findMaterialProfile(materialProfiles(), "pdms");
    m.provenance = "rumour";
    EXPECT_FALSE(validateMaterialProfile(m));
    m = *findMaterialProfile(materialProfiles(), "pdms");
    m.replicationRoles = {"stamp"};
    EXPECT_FALSE(validateMaterialProfile(m));
    nlohmann::json j = findMaterialProfile(materialProfiles(), "pmma")->toJson();
    j["density"]["basis"] = "guessed";
    EXPECT_FALSE(materialProfileFromJson(j));
    MaterialProfile bare;
    bare.id = "bare";
    EXPECT_TRUE(validateMaterialProfile(bare));
    EXPECT_FALSE(materialIndex(bare, 633e-9));
    EXPECT_FALSE(materialMedium(bare, 633e-9));
}
