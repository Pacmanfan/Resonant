// The piezoelectric constitutive model of the Electric Bell's transducer (Prompt 30, Parts II.4 and
// II.5; REQ-CHAT-20261128-060, RES-BELL-009, ADR-000242): tabulated ceramics, the two constitutive
// forms, the reduction to a bending layer, and the electrical boundary conditions.

#include "coupling/ElectricBell.h"
#include "mechanics/PiezoelectricBeam.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::mechanics;
using namespace resonant::coupling;

namespace {

constexpr double kEps0 = 8.8541878128e-12;

// A brass shim between two piezoelectric layers.
ElectricBellSystem bimorph(const char* connection, int polingTop)
{
    ElectricBellSystem s = ElectricBellSystem::reference();
    const BellLayer pzt = s.resonator.layers[1];
    s.resonator.layers = {pzt, s.resonator.layers[0], pzt};
    BellTransducer bottom = s.transducers[0], top = s.transducers[0];
    bottom.layer = 0;
    bottom.poling = +1;
    top.layer = 2;
    top.poling = polingTop;
    s.transducers = {bottom, top};
    s.connection = connection;
    return s;
}

}  // namespace

// The catalog is tabulated in the strain-charge form and converted. The stress-charge constants
// that come out are compared with the separately published stress-charge tables of the same
// ceramics (c^E in GPa, e in C/m^2, relative eps^S).
TEST(PiezoelectricMaterials, TheCatalogConvertsToThePublishedStressChargeTables)
{
    struct Published {
        const char* name;
        double c11, c12, c13, c33, c44, e31, e33, e15, eps11S, eps33S, k31;
    };
    const Published tables[] = {
        {"PZT-5H", 126.0, 79.5, 84.1, 117.0, 23.0, -6.5, 23.3, 17.0, 1700.0, 1470.0, 0.39},
        {"PZT-4", 139.0, 77.8, 74.3, 115.0, 25.6, -5.2, 15.1, 12.7, 730.0, 635.0, 0.33},
        {"PZT-5A", 121.0, 75.4, 75.2, 111.0, 21.1, -5.4, 15.8, 12.3, 916.0, 830.0, 0.34},
    };
    for (const auto& t : tables) {
        auto k = piezoelectricMaterial(t.name);
        ASSERT_TRUE(k.ok()) << k.message();
        const auto& c = k.value();
        ASSERT_TRUE(c.validate().ok());
        EXPECT_NEAR(c.cE(0, 0) / 1e9, t.c11, 0.02 * t.c11) << t.name;
        EXPECT_NEAR(c.cE(0, 1) / 1e9, t.c12, 0.02 * t.c12) << t.name;
        EXPECT_NEAR(c.cE(0, 2) / 1e9, t.c13, 0.02 * t.c13) << t.name;
        EXPECT_NEAR(c.cE(2, 2) / 1e9, t.c33, 0.02 * t.c33) << t.name;
        EXPECT_NEAR(c.cE(4, 4) / 1e9, t.c44, 0.02 * t.c44) << t.name;
        EXPECT_NEAR(c.e(2, 0), t.e31, 0.03 * std::abs(t.e31)) << t.name;
        EXPECT_NEAR(c.e(2, 2), t.e33, 0.03 * t.e33) << t.name;
        EXPECT_NEAR(c.e(0, 5), t.e15, 0.03 * t.e15) << t.name;
        EXPECT_NEAR(c.epsS(0, 0) / kEps0, t.eps11S, 0.05 * t.eps11S) << t.name;
        EXPECT_NEAR(c.epsS(2, 2) / kEps0, t.eps33S, 0.05 * t.eps33S) << t.name;
        auto beam = beamReduction(c);
        ASSERT_TRUE(beam.ok()) << beam.message();
        EXPECT_NEAR(std::sqrt(beam.value().k31Squared), t.k31, 0.01) << t.name;
        // The tensor orientation: 3 is the poling axis; E3 couples to the in-plane strains with one sign
        // and to the thickness strain with the other; E1 and E2 couple to the shears only.
        EXPECT_LT(c.e(2, 0), 0.0);
        EXPECT_GT(c.e(2, 2), 0.0);
        EXPECT_NEAR(c.e(2, 0), c.e(2, 1), 1e-9);
        EXPECT_NEAR(c.e(0, 5), c.e(1, 4), 1e-9);
        EXPECT_NEAR(c.e(0, 0), 0.0, 1e-9);
        EXPECT_NEAR(c.e(2, 5), 0.0, 1e-9);
    }
    // The materials differ: nothing assumes common coefficients.
    const double d5h = beamReduction(piezoelectricMaterial("PZT-5H").value()).value().d31;
    const double d4 = beamReduction(piezoelectricMaterial("PZT-4").value()).value().d31;
    EXPECT_GT(d5h / d4, 2.0);
    auto unknown = piezoelectricMaterial("unobtainium");
    ASSERT_FALSE(unknown.ok());
    EXPECT_NE(unknown.message().find("PZT-5H"), std::string::npos);  // it names what is tabulated
}

// The two forms describe one material: T = c^E S - e^T E and D = e S + eps^S E against
// S = s^E T + d^T E and D = d T + eps^T E, for an arbitrary strain and field.
TEST(PiezoelectricMaterials, TheStressChargeAndStrainChargeFormsAgree)
{
    for (const auto& c : piezoelectricCatalog()) {
        Eigen::Matrix<double, 6, 1> strain;
        strain << 1e-4, -2e-5, 3e-5, 4e-5, -1e-5, 2e-5;
        const Eigen::Vector3d field(2e4, -1e4, 5e4);
        const Eigen::Matrix<double, 6, 1> stress = c.cE * strain - c.e.transpose() * field;
        const Eigen::Vector3d displacement = c.e * strain + c.epsS * field;
        const Eigen::Matrix<double, 6, 6> sE = c.cE.inverse();
        const Eigen::Matrix<double, 6, 1> strainBack = sE * stress + c.d().transpose() * field;
        const Eigen::Vector3d displacementBack = c.d() * stress + c.epsT() * field;
        EXPECT_NEAR((strainBack - strain).norm(), 0.0, 1e-12 * strain.norm()) << c.name;
        EXPECT_NEAR((displacementBack - displacement).norm(), 0.0, 1e-9 * displacement.norm()) << c.name;
    }
}

// A bending layer is in uniaxial stress. Solving the strain-charge relations for T2 = T3 = 0 by
// hand gives Y = 1 / s11^E, e31* = d31 / s11^E, eps33* = eps33^T - d31^2 / s11^E; the same numbers
// follow from the stress-charge tensor by condensing the two stress-free strains, done here.
TEST(PiezoelectricMaterials, ABendingLayerUsesTheUniaxialReductionNotTheClampedTensor)
{
    for (const auto& c : piezoelectricCatalog()) {
        auto beam = beamReduction(c);
        ASSERT_TRUE(beam.ok());
        const auto& b = beam.value();
        // Condense S2 and S3 from T2 = T3 = 0 with E3 = 1, S1 = 1 in turn (shears uncoupled).
        Eigen::Matrix2d cc;
        cc << c.cE(1, 1), c.cE(1, 2), c.cE(2, 1), c.cE(2, 2);
        const Eigen::Vector2d c1(c.cE(1, 0), c.cE(2, 0)), e3(c.e(2, 1), c.e(2, 2));
        // T_i = c_i1 S1 + cc S_free - e_3i E3 = 0  ->  S_free = cc^-1 (e3 E3 - c1 S1).
        const Eigen::Vector2d freeStrain = -cc.inverse() * c1;   // per unit S1
        const Eigen::Vector2d freeField = cc.inverse() * e3;     // per unit E3
        const double youngs = c.cE(0, 0) + Eigen::Vector2d(c.cE(0, 1), c.cE(0, 2)).dot(freeStrain);
        const double e31 = c.e(2, 0) + e3.dot(freeStrain);
        const double eps33 = c.epsS(2, 2) + e3.dot(freeField);
        EXPECT_NEAR(b.youngsModulus, youngs, 1e-9 * youngs) << c.name;
        EXPECT_NEAR(b.e31Beam, e31, 1e-9 * std::abs(e31)) << c.name;
        EXPECT_NEAR(b.eps33Beam * kEps0, eps33, 1e-9 * eps33) << c.name;
        // The clamped tensor constants are a different thing: c11^E is 1.7 to 2.1 times Y.
        EXPECT_GT(c.cE(0, 0), 1.6 * b.youngsModulus);
        EXPECT_NEAR(b.k31Squared, b.d31 * b.d31 * b.youngsModulus / (b.eps33T * kEps0), 1e-12);
        EXPECT_NEAR(b.eps33Beam, b.eps33T * (1 - b.k31Squared), 1e-9 * b.eps33T);
        EXPECT_GT(b.poissonRatio, 0.25);
        EXPECT_LT(b.poissonRatio, 0.4);
    }
    // A material that is not transversely isotropic needs its cut stated: refused.
    PiezoelectricConstants skew = PiezoelectricConstants::pzt5a();
    skew.cE(1, 1) *= 1.2;
    auto refused = beamReduction(skew);
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("transversely isotropic"), std::string::npos);
}

// Choosing the transducer's material sets the layer and the coupling together; the three
// ceramics give three different devices.
TEST(PiezoelectricMaterials, TheTransducerTakesItsConstantsFromTheChosenMaterial)
{
    const ElectricBellSystem ref = ElectricBellSystem::reference();
    double previous = 0.0;
    for (const char* name : {"PZT-4", "PZT-5A", "PZT-5H"}) {
        auto s = withTransducerMaterial(ref, 0, name);
        ASSERT_TRUE(s.ok()) << s.message();
        const BeamPiezoReduction b = beamReduction(piezoelectricMaterial(name).value()).value();
        EXPECT_EQ(s.value().transducers[0].material, name);
        EXPECT_EQ(s.value().resonator.layers[1].material, name);
        EXPECT_NEAR(s.value().transducers[0].d31, b.d31, 1e-18);
        EXPECT_NEAR(s.value().transducers[0].eps33T, b.eps33T, 1e-9);
        EXPECT_NEAR(s.value().resonator.layers[1].youngsModulus, b.youngsModulus, 1e-3);
        EXPECT_NEAR(s.value().resonator.layers[1].density, b.density, 1e-9);
        const double k2 = describeBell(s.value()).value().model.couplingSquared;
        EXPECT_GT(k2, previous) << name;  // PZT-4 < PZT-5A < PZT-5H in device coupling
        previous = k2;
    }
    // The reference's hand-entered PZT-5A constants agree with the catalog's to 2 %.
    auto same = withTransducerMaterial(ref, 0, "PZT-5A");
    EXPECT_NEAR(describeBell(same.value()).value().model.shortCircuitHz, describeBell(ref).value().model.shortCircuitHz, 0.01 * 224.0);
    EXPECT_NEAR(describeBell(same.value()).value().model.couplingSquared, describeBell(ref).value().model.couplingSquared, 0.03 * 0.046);
    EXPECT_FALSE(withTransducerMaterial(ref, 0, "quartz").ok());
    EXPECT_FALSE(withTransducerMaterial(ref, 3, "PZT-4").ok());
}

// The direct and the converse effect are one coefficient (reciprocity): the charge a tip force
// puts on shorted electrodes, per newton, equals the tip deflection a voltage produces, per volt.
// Open and short circuit differ: an open transducer is stiffer by 1 + k^2 and shows the voltage
// theta x / C; a shorted one shows the charge theta x and no voltage.
TEST(PiezoelectricMaterials, DirectAndConverseEffectsAreReciprocalAndTheElectricalBoundaryMatters)
{
    const BellDescription d = describeBell(ElectricBellSystem::reference()).value();
    const HarvesterModel& m = d.model;
    const double force = 1e-3;
    // Direct, short circuit (static): x = F / k, Q = theta x.
    const double chargePerForce = m.theta * (force / m.stiffness) / force;
    // Converse (static limit of the dynamic model at a very low frequency): x = -theta V / k.
    const double deflectionPerVolt = std::abs(actuatorDisplacement(m, 1e-3, 1.0));
    EXPECT_NEAR(std::abs(chargePerForce), deflectionPerVolt, 1e-9 * deflectionPerVolt);
    // Open circuit (static): the charge cannot leave, V = theta x / C acts back: k_oc = k + theta^2 / C.
    const double openStiffness = m.stiffness + m.theta * m.theta / m.capacitance;
    EXPECT_NEAR(openStiffness / m.stiffness, 1.0 + m.couplingSquared, 1e-12);
    const double openDeflection = force / openStiffness;
    const double openVoltage = m.theta * openDeflection / m.capacitance;
    EXPECT_LT(openDeflection, force / m.stiffness);
    EXPECT_GT(std::abs(openVoltage), 0.0);
    // The energy check of the two states: the work of the force F x / 2 equals the elastic energy
    // plus, when open, the electrical energy C V^2 / 2.
    EXPECT_NEAR(0.5 * force * openDeflection, 0.5 * m.stiffness * openDeflection * openDeflection + 0.5 * m.capacitance * openVoltage * openVoltage,
                1e-12 * force * openDeflection);
    // The device coupling is below the material's k31^2 (the brass carries strain energy without converting it).
    const double k31 = beamReduction(piezoelectricMaterial("PZT-5A").value()).value().k31Squared;
    EXPECT_LT(m.couplingSquared, k31);
    EXPECT_GT(m.couplingSquared, 0.2 * k31);
}

// Electrodes and poling. In a bimorph the two layers strain oppositely. The model wires each
// layer with its upper electrode towards the positive terminal, so the layers' voltages add when
// their polings are opposite and cancel when they are alike - in series and in parallel. (A
// "parallel bimorph" poled alike with a centre tap reverses one layer's wiring instead: that is
// the opposite sign here.)
TEST(PiezoelectricMaterials, PolingAndConnectionDecideWhetherTwoLayersAddOrCancel)
{
    auto series = describeBell(bimorph("series", -1)), parallel = describeBell(bimorph("parallel", -1));
    ASSERT_TRUE(series.ok()) << series.message();
    ASSERT_TRUE(parallel.ok()) << parallel.message();
    // The symmetric bimorph: the same device coupling either way; in parallel four times the
    // capacitance and twice the force per volt.
    EXPECT_NEAR(parallel.value().model.capacitance, 4.0 * series.value().model.capacitance, 1e-9 * parallel.value().model.capacitance);
    EXPECT_NEAR(std::abs(parallel.value().model.theta), 2.0 * std::abs(series.value().model.theta), 1e-9 * std::abs(parallel.value().model.theta));
    EXPECT_NEAR(parallel.value().model.couplingSquared, series.value().model.couplingSquared, 1e-9);
    EXPECT_GT(series.value().model.couplingSquared, describeBell(ElectricBellSystem::reference()).value().model.couplingSquared);
    // Poled alike, the two layers cancel exactly: no coupling at all.
    auto seriesWrong = describeBell(bimorph("series", +1)), parallelWrong = describeBell(bimorph("parallel", +1));
    ASSERT_TRUE(seriesWrong.ok() && parallelWrong.ok());
    EXPECT_NEAR(seriesWrong.value().model.theta, 0.0, 1e-12 * std::abs(series.value().model.theta));
    EXPECT_NEAR(parallelWrong.value().model.theta, 0.0, 1e-12 * std::abs(parallel.value().model.theta));
    // A single layer: the poling's sign is the voltage's sign.
    ElectricBellSystem flipped = ElectricBellSystem::reference();
    flipped.transducers[0].poling = -1;
    EXPECT_NEAR(describeBell(flipped).value().model.theta, -describeBell(ElectricBellSystem::reference()).value().model.theta, 1e-18);
    // Electrode area: the capacitance is eps33* b L_e / h, computed here from the reduction.
    const BeamPiezoReduction b = beamReduction(piezoelectricMaterial("PZT-5A").value()).value();
    auto catalog = withTransducerMaterial(ElectricBellSystem::reference(), 0, "PZT-5A");
    EXPECT_NEAR(describeBell(catalog.value()).value().model.capacitance, b.eps33Beam * kEps0 * 0.01 * 0.03 / 0.2e-3,
                1e-3 * describeBell(catalog.value()).value().model.capacitance);
}
