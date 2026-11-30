// The first field-responsive mechanisms (Prompt 36, REQ-CHAT-20261128-154, RES-FPCM-007..009): the
// converse piezoelectric strain and prestress, and the shunted layer's effective stiffness and
// damping, against their closed forms and limits; the catalogue's "implemented" mechanisms are
// exactly those with an evaluator, and an interface is refused with what it misses.
#include "coupling/FpcmMechanisms.h"
#include "fpcm/Mechanisms.h"
#include "mechanics/PiezoelectricMaterials.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <set>

using namespace resonant;
using namespace resonant::coupling;

namespace {

constexpr double kEps0 = 8.8541878128e-12;

fpcm::FieldResponsiveMaterial layer(const char* mechanism)
{
    fpcm::FieldResponsiveMaterial m;
    m.id = "pzt5a-layer";
    m.material = {"piezoelectric-catalog", "PZT-5A", ""};
    m.mechanism = mechanism;
    m.state = {{"electricField", "Electric field", "V/m", materialstate::VariableClass::Reversible, ""}};
    if (std::string(mechanism) == "piezoelectric.induced-strain")
        m.controls = {{"voltage", "electric-potential", "V", "top electrode against the bottom one"}};
    else
        m.controls = {{"shunt", "shunt-impedance", "-", "the circuit across the electrodes"}};
    fpcm::Limit v;
    v.quantity = "electric-potential";
    v.unit = "V";
    v.validatedMin = -100.0;
    v.validatedMax = 200.0;
    v.documentedMin = -200.0;
    v.documentedMax = 400.0;
    v.hardMin = -250.0;
    v.hardMax = 600.0;
    v.source = "illustrative: a 0.5 mm layer, the coercive field about 1 MV/m";
    m.envelope.limits = {v};
    return m;
}

}  // namespace

TEST(FpcmMechanisms, TheConversePiezoelectricStrainAndPrestressAreTheClosedForms)
{
    auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    const fpcm::FieldResponsiveMaterial m = layer("piezoelectric.induced-strain");
    FpcmCellInput in;
    in.controls["voltage"] = 100.0;
    in.thickness = 0.5e-3;
    auto r = evaluateMechanism(m, in);
    ASSERT_TRUE(r.ok()) << r.message();
    const double E = 100.0 / 0.5e-3;
    EXPECT_DOUBLE_EQ(r.value().electricField, E);
    const FpcmPropertyValue* S = r.value().property("mechanical.strain");
    const FpcmPropertyValue* T = r.value().property("mechanical.prestress");
    ASSERT_TRUE(S && T);
    EXPECT_EQ(S->kind, "geometric");
    EXPECT_EQ(T->kind, "effective");  // the material's c^E does not change
    EXPECT_NEAR(S->values[0], red.d31 * E, 1e-15);
    EXPECT_NEAR(S->values[2], red.d33 * E, 1e-15);
    const double s11 = 1.0 / red.youngsModulus, s12 = -red.poissonRatio * s11;
    EXPECT_NEAR(T->values[0], -red.d31 * E / (s11 + s12), 1e-6 * std::abs(T->values[0]));
    EXPECT_NEAR(T->values[1], -red.d31 * E * red.youngsModulus, 1e-6 * std::abs(T->values[1]));
    EXPECT_GT(T->values[0], 0.0);  // d31 < 0: a positive field along the poling contracts the free layer; restrained, it pulls
    // Linear in the field; the sign follows it.
    in.controls["voltage"] = -50.0;
    auto half = evaluateMechanism(m, in);
    ASSERT_TRUE(half.ok());
    EXPECT_NEAR(half.value().property("mechanical.prestress")->values[0], -0.5 * T->values[0], 1e-9 * std::abs(T->values[0]));
    // The envelope classifies the control; beyond the hard limit the result says it is unsupported.
    EXPECT_EQ(r.value().envelope.at("voltage"), "within the validated operating range");
    in.controls["voltage"] = 700.0;
    auto beyond = evaluateMechanism(m, in);
    ASSERT_TRUE(beyond.ok());
    EXPECT_EQ(beyond.value().envelope.at("voltage"), "physically unsupported");
    EXPECT_FALSE(beyond.value().warnings.empty());
    // The material's own parameter replaces the tabulated one, and says so.
    fpcm::FieldResponsiveMaterial calibrated = m;
    calibrated.parameters["d31"] = {-1.9e-10, "C/N", "measured", "a calibration (illustrative)", std::nullopt, {}};
    in.controls["voltage"] = 100.0;
    auto own = evaluateMechanism(calibrated, in);
    ASSERT_TRUE(own.ok());
    EXPECT_NEAR(own.value().property("mechanical.strain")->values[0], -1.9e-10 * E, 1e-15);
    EXPECT_NE(own.value().materialRevision, r.value().materialRevision);
    // Without the potential or the thickness nothing is computed.
    in.controls.clear();
    EXPECT_FALSE(evaluateMechanism(m, in).ok());
}

TEST(FpcmMechanisms, AShuntSetsTheLayersEffectiveStiffnessAndDamping)
{
    auto red = mechanics::beamReduction(mechanics::piezoelectricMaterial("PZT-5A").value()).value();
    const double k2 = red.k31Squared, Y = red.youngsModulus;
    const fpcm::FieldResponsiveMaterial m = layer("piezoelectric.shunt-stiffness");
    FpcmCellInput in;
    in.thickness = 0.5e-3;
    in.area = 1e-4;
    in.frequency = 1000.0;
    auto at = [&](FpcmShunt s) {
        in.shunt = s;
        auto r = evaluateMechanism(m, in);
        EXPECT_TRUE(r.ok()) << r.message();
        return r.ok() ? r.value().property("mechanical.stiffness")->complexValue : std::complex<double>();
    };
    // Short circuit: Y^E; open circuit: Y^E / (1 - k31^2); a capacitance equal to C^T halfway.
    EXPECT_NEAR(at({"short", 0, 0}).real(), Y, 1e-9 * Y);
    EXPECT_NEAR(at({"open", 0, 0}).real(), Y / (1 - k2), 1e-9 * Y);
    const double CT = red.eps33T * kEps0 * in.area / in.thickness;
    EXPECT_NEAR(at({"capacitance", CT, 0}).real(), Y / (1 - 0.5 * k2), 1e-9 * Y);
    EXPECT_GT(at({"capacitance", 10 * CT, 0}).real(), Y);
    EXPECT_LT(at({"capacitance", 10 * CT, 0}).real(), at({"capacitance", 0.1 * CT, 0}).real());  // more capacitance, closer to the short circuit
    // A resistive shunt: the loss factor k31^2 x / (1 + (1 - k31^2) x^2) peaks at k31^2 / (2 sqrt(1 - k31^2)).
    const double R = 1e3;
    double best = 0.0, bestX = 0.0;
    for (int i = 0; i <= 4000; ++i) {
        const double x = std::pow(10.0, -2.0 + 4.0 * i / 4000.0);
        in.frequency = x / (2.0 * std::numbers::pi * R * CT);
        const std::complex<double> y = at({"resistance", 0, R});
        const double eta = y.imag() / y.real();
        EXPECT_NEAR(eta, k2 * x / (1 + (1 - k2) * x * x), 1e-9);
        if (eta > best)
            best = eta, bestX = x;
    }
    EXPECT_NEAR(best, k2 / (2 * std::sqrt(1 - k2)), 1e-5);
    EXPECT_NEAR(bestX, 1 / std::sqrt(1 - k2), 0.01);
    in.shunt = FpcmShunt{"capacitance", -CT, 0};  // a negative capacitance is an active circuit
    EXPECT_FALSE(evaluateMechanism(m, in).ok());
}

TEST(FpcmMechanisms, OnlyMechanismsWithPhysicsAreImplemented)
{
    std::set<std::string> implemented(implementedMechanisms().begin(), implementedMechanisms().end()), marked;
    for (const auto& m : fpcm::mechanisms())
        if (m.status == "implemented")
            marked.insert(m.id);
    EXPECT_EQ(marked, implemented);  // the catalogue and the physics agree
    // An interface is refused with what it misses.
    fpcm::FieldResponsiveMaterial m = layer("piezoelectric.induced-strain");
    m.mechanism = "ferroelectric.domain-switching";
    m.controls = {{"field", "electric-field", "V/m", ""}};
    FpcmCellInput in;
    in.controls["field"] = 1e6;
    in.thickness = 1e-3;
    auto r = evaluateMechanism(m, in);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.message().find("is an interface"), std::string::npos) << r.message();
    // A mechanism of the piezoelectric catalog does not read a library material it cannot know the tensors of.
    m = layer("piezoelectric.induced-strain");
    m.material = {"library", "mat-steel", ""};
    in.controls = {{"voltage", 10.0}};
    EXPECT_FALSE(evaluateMechanism(m, in).ok());
}
