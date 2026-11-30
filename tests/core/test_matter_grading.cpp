// Graded and anisotropic material fields (REQ-CHAT-20261128-098, RES-FAM-039..041): the
// further grading functions against their integrals in closed form and through the
// through-thickness analysis; an orientation field through lamination theory against the
// invariants of a helicoidal laminate; consistency checks that state their reason.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "matter/FieldConsistency.h"
#include "matter/PropertyField.h"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using namespace matter_test;
using namespace resonant::matter;

namespace {

const double kPi = std::numbers::pi;

bool hasCode(const std::vector<Issue>& issues, const std::string& code, const std::string& severity = "error")
{
    for (const auto& i : issues)
        if (i.code == code && i.severity == severity)
            return true;
    return false;
}

std::string messageOf(const std::vector<Issue>& issues, const std::string& code)
{
    for (const auto& i : issues)
        if (i.code == code)
            return i.message;
    return {};
}

PropertyField conductivity(const std::string& kind)
{
    PropertyField f;
    f.id = "fld-k";
    f.region = "nickel";
    f.property = "thermal.thermalConductivity";
    f.kind = kind;
    f.unit = "W/(m K)";
    f.provenance = "assumed";
    return f;
}

// The through-thickness resistance of the two-layer example with a field on the nickel layer.
double resistance(const Project& project, Architecture a, const PropertyField& field)
{
    a.fields = {field};
    auto r = coupling::analyzeStack(a, "st-fgm", "thermal", json::object(), project.materials);
    EXPECT_TRUE(r) << r.message();
    return r ? r.value()["metrics"]["resistance"].get<double>() : 0.0;
}

}  // namespace

TEST(MatterGrading, PolynomialLayeredExpressionAndCombinedGradingsAgainstTheirIntegrals)
{
    const double k0 = 50.0;
    // k = k0 (1 + s^2): mean 4/3 k0; in series 1 / int ds / (1 + s^2) = 4 k0 / pi.
    PropertyField poly = conductivity("polynomial");
    poly.coefficients = {k0, 0.0, k0};
    ASSERT_TRUE(poly.validate()) << poly.validate().message();
    EXPECT_NEAR(poly.at(0.5), 1.25 * k0, 1e-12);
    EXPECT_NEAR(poly.mean(), 4.0 / 3.0 * k0, 1e-9);
    EXPECT_NEAR(poly.harmonicMean(), 4.0 * k0 / kPi, 1e-9);

    // Layered grading: k0 on the first half, 2 k0 on the second. Mean 1.5 k0; in series 4/3 k0.
    PropertyField steps = conductivity("steps");
    steps.table = {{0.0, k0}, {0.5, 2.0 * k0}};
    ASSERT_TRUE(steps.validate()) << steps.validate().message();
    EXPECT_EQ(steps.at(0.49), k0);
    EXPECT_EQ(steps.at(0.5), 2.0 * k0);
    EXPECT_NEAR(steps.mean(), 1.5 * k0, 1e-9);
    EXPECT_NEAR(steps.harmonicMean(), 4.0 / 3.0 * k0, 1e-9);
    ASSERT_EQ(steps.discontinuities().size(), 1u);
    EXPECT_EQ(steps.discontinuities()[0], 0.5);

    // A user-defined function: k0 exp(s). Mean k0 (e - 1); in series k0 / (1 - 1/e).
    PropertyField user = conductivity("expression");
    user.expression = "50 * exp(s)";
    ASSERT_TRUE(user.validate()) << user.validate().message();
    EXPECT_NEAR(user.mean(), k0 * (std::exp(1.0) - 1.0), 1e-8);
    EXPECT_NEAR(user.harmonicMean(), k0 / (1.0 - std::exp(-1.0)), 1e-8);

    // A combination: the sum of a constant and a quadratic term is the polynomial above;
    // the product of a linear profile (1 to 2) and a constant is the linear profile k0 to 2 k0.
    PropertyField sum = conductivity("combined");
    sum.combination = "sum";
    PropertyField constant = conductivity("constant");
    constant.from = constant.to = k0;
    PropertyField square = conductivity("polynomial");
    square.coefficients = {0.0, 0.0, k0};
    sum.terms = {constant, square};
    ASSERT_TRUE(sum.validate()) << sum.validate().message();
    for (double s : {0.0, 0.3, 0.77, 1.0})
        EXPECT_NEAR(sum.at(s), poly.at(s), 1e-12);
    EXPECT_NEAR(sum.harmonicMean(), 4.0 * k0 / kPi, 1e-8);
    PropertyField product = conductivity("combined");
    product.combination = "product";
    PropertyField ramp = conductivity("linear");
    ramp.from = 1.0;
    ramp.to = 2.0;
    product.terms = {ramp, constant};
    ASSERT_TRUE(product.validate()) << product.validate().message();
    EXPECT_NEAR(product.harmonicMean(), k0 / std::log(2.0), 1e-8);  // the logarithmic mean of k0 and 2 k0

    // Geometry-driven: the same ramp measured from the nearest surface. k0 at both surfaces,
    // 2 k0 in the middle, and the same series combination as the plain ramp (two mirrored halves).
    PropertyField skin = conductivity("linear");
    skin.from = k0;
    skin.to = 2.0 * k0;
    skin.measure = "distance";
    ASSERT_TRUE(skin.validate()) << skin.validate().message();
    EXPECT_NEAR(skin.at(0.0), k0, 1e-12);
    EXPECT_NEAR(skin.at(1.0), k0, 1e-12);
    EXPECT_NEAR(skin.at(0.5), 2.0 * k0, 1e-12);
    EXPECT_NEAR(skin.at(0.25), 1.5 * k0, 1e-12);
    EXPECT_NEAR(skin.harmonicMean(), k0 / std::log(2.0), 1e-8);
    EXPECT_NEAR(skin.maximum(), 2.0 * k0, 1e-9);

    // The extremes of a profile that is not monotonic: (1 - 2 s)^2 + 1 lies in [1, 2].
    PropertyField dip = conductivity("polynomial");
    dip.coefficients = {2.0, -4.0, 4.0};
    EXPECT_NEAR(dip.minimum(), 1.0, 1e-9);
    EXPECT_NEAR(dip.maximum(), 2.0, 1e-9);

    // They survive the round trip, and the fields of before are written as before.
    for (const PropertyField* f : {&poly, &steps, &user, &sum, &product, &skin}) {
        auto back = PropertyField::fromJson(f->toJson());
        ASSERT_TRUE(back) << back.message();
        auto again = PropertyField::fromJson(back.value().toJson());
        ASSERT_TRUE(again) << again.message();
        EXPECT_EQ(again.value().toJson(), back.value().toJson());
        EXPECT_NEAR(back.value().at(0.37), f->at(0.37), 1e-12);
    }
    const json plain = ramp.toJson();
    for (const char* key : {"coefficients", "expression", "combination", "terms", "measure", "continuous"})
        EXPECT_FALSE(plain.contains(key)) << key;
}

TEST(MatterGrading, TheGradingsReachTheThroughThicknessAnalysis)
{
    auto project = example("d-graded-metal-ceramic.resonant");
    ASSERT_TRUE(project);
    const Architecture a = architecture(*project, "arch-step");
    const double h = a.stack("st-fgm")->layers[0].thickness, k0 = 50.0;
    PropertyField constant = conductivity("constant");
    constant.from = constant.to = k0;
    const double base = resistance(*project, a, constant);
    ASSERT_GT(base, 0.0);

    // The nickel layer's own resistance changes by h (1 / k_series - 1 / k0), in closed form.
    PropertyField poly = conductivity("polynomial");
    poly.coefficients = {k0, 0.0, k0};
    EXPECT_NEAR(resistance(*project, a, poly) - base, h * (kPi / 4.0 - 1.0) / k0, 1e-9 * base);
    PropertyField steps = conductivity("steps");
    steps.table = {{0.0, k0}, {0.5, 2.0 * k0}};
    EXPECT_NEAR(resistance(*project, a, steps) - base, -h / (4.0 * k0), 1e-9 * base);
    PropertyField user = conductivity("expression");
    user.expression = "50 * exp(s)";
    EXPECT_NEAR(resistance(*project, a, user) - base, -h * std::exp(-1.0) / k0, 1e-9 * base);
    PropertyField skin = conductivity("linear");
    skin.from = k0;
    skin.to = 2.0 * k0;
    skin.measure = "distance";
    EXPECT_NEAR(resistance(*project, a, skin) - base, h * (std::log(2.0) - 1.0) / k0, 1e-9 * base);
}

TEST(MatterGrading, AnOrientationFieldTurnsThePliesAndAHelicoidalLayerIsQuasiIsotropic)
{
    auto project = example("a-homogeneous-plate.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-plate");
    ASSERT_EQ(a.stacks.size(), 1u);
    ASSERT_EQ(a.stacks[0].layers.size(), 1u);
    FunctionalRegion* region = a.region(a.stacks[0].layers[0].region);
    ASSERT_NE(region, nullptr);
    const double E1 = 140e9, E2 = 10e9, G12 = 5e9, nu12 = 0.3;
    auto put = [&](const char* key, double v, const char* unit) {
        SourcedValue s;
        s.value = v;
        s.unit = unit;
        s.provenance = "illustrative";
        region->anisotropic["elastic"].values[key] = s;
    };
    put("E1", E1, "Pa");
    put("E2", E2, "Pa");
    put("G12", G12, "Pa");
    put("nu12", nu12, "1");
    const std::string stack = a.stacks[0].id;

    // Without a field: the ply's own constants along its axes.
    auto straight = coupling::analyzeStack(a, stack, "laminate", json::object(), project->materials);
    ASSERT_TRUE(straight) << straight.message();
    EXPECT_NEAR(straight.value()["metrics"]["Ex"].get<double>(), E1, 1e-6 * E1);
    EXPECT_NEAR(straight.value()["metrics"]["Ey"].get<double>(), E2, 1e-6 * E2);

    // The material axes turn by half a turn through the thickness (a helicoidal, Bouligand
    // layer). The in-plane stiffness is then the average over all directions, given by the
    // invariants of the ply (Tsai and Pagano):
    //   U1 = (3 Q11 + 3 Q22 + 2 Q12 + 4 Q66) / 8,  U4 = (Q11 + Q22 + 6 Q12 - 4 Q66) / 8,  U5 = (Q11 + Q22 - 2 Q12 + 4 Q66) / 8
    //   Ex = Ey = (U1^2 - U4^2) / U1,  Gxy = U5,  nu_xy = U4 / U1.
    PropertyField twist;
    twist.id = "fld-twist";
    twist.region = region->id;
    twist.property = kOrientationAngle;
    twist.kind = "linear";
    twist.from = 0.0;
    twist.to = kPi;
    twist.unit = "rad";
    twist.provenance = "assumed";
    a.fields.push_back(twist);
    EXPECT_FALSE(hasErrors(validate(a, project.get())));
    auto turned = coupling::analyzeStack(a, stack, "laminate", {{"sublayers", 36}}, project->materials);
    ASSERT_TRUE(turned) << turned.message();
    const double nu21 = nu12 * E2 / E1, d = 1.0 - nu12 * nu21;
    const double Q11 = E1 / d, Q22 = E2 / d, Q12 = nu12 * E2 / d, Q66 = G12;
    const double U1 = (3 * Q11 + 3 * Q22 + 2 * Q12 + 4 * Q66) / 8, U4 = (Q11 + Q22 + 6 * Q12 - 4 * Q66) / 8, U5 = (Q11 + Q22 - 2 * Q12 + 4 * Q66) / 8;
    const json m = turned.value()["metrics"];
    EXPECT_NEAR(m["Ex"].get<double>(), (U1 * U1 - U4 * U4) / U1, 1e-9 * U1);
    EXPECT_NEAR(m["Ey"].get<double>(), (U1 * U1 - U4 * U4) / U1, 1e-9 * U1);
    EXPECT_NEAR(m["Gxy"].get<double>(), U5, 1e-9 * U1);
    EXPECT_NEAR(m["nuxy"].get<double>(), U4 / U1, 1e-9);
    EXPECT_NEAR(orientationAngleAt(a, region->id, 0.25), kPi / 4.0, 1e-12);

    // An orientation field along another axis than the thickness is refused.
    a.fields.back().axis = "x";
    EXPECT_TRUE(hasCode(validate(a, project.get()), "orientation-field-axis"));
}

TEST(MatterGrading, InconsistentFieldsAndSetsAreRefusedWithTheNumericalAndThePhysicalReason)
{
    auto project = example("d-graded-metal-ceramic.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-step");

    // A conductivity that turns negative inside the layer.
    PropertyField negative = conductivity("linear");
    negative.from = 50.0;
    negative.to = -10.0;
    a.fields = {negative};
    auto issues = validate(a, project.get());
    ASSERT_TRUE(hasCode(issues, "invalid-field"));
    EXPECT_NE(messageOf(issues, "invalid-field").find("second law"), std::string::npos);
    EXPECT_NE(messageOf(issues, "invalid-field").find("-10"), std::string::npos);
    EXPECT_FALSE(PropertyField::fromJson(negative.toJson()));

    // A porosity that reaches one; a Poisson's ratio beyond 0.5.
    PropertyField pores = conductivity("linear");
    pores.property = kPorosity;
    pores.unit = "1";
    pores.from = 0.1;
    pores.to = 1.0;
    EXPECT_FALSE(pores.validate());
    pores.to = 0.6;
    EXPECT_TRUE(pores.validate()) << pores.validate().message();
    PropertyField poisson = conductivity("linear");
    poisson.property = "mechanical.poissonsRatio";
    poisson.unit = "1";
    poisson.from = 0.3;
    poisson.to = 0.55;
    ASSERT_FALSE(poisson.validate());
    EXPECT_NE(poisson.validate().message().find("-1 and 0.5"), std::string::npos);

    // Units: another dimension, and the right dimension in a unit that is not the SI one.
    PropertyField wrong = conductivity("constant");
    wrong.from = wrong.to = 50.0;
    wrong.unit = "Pa";
    a.fields = {wrong};
    issues = validate(a, project.get());
    ASSERT_TRUE(hasCode(issues, "unit-mismatch"));
    EXPECT_NE(messageOf(issues, "unit-mismatch").find("W/(m K)"), std::string::npos);
    wrong.unit = "mW/(m K)";
    a.fields = {wrong};
    EXPECT_TRUE(hasCode(validate(a, project.get()), "unit-not-si"));
    wrong.unit = "W/(m K)";
    a.fields = {wrong};
    EXPECT_FALSE(hasErrors(validate(a, project.get())));

    // Continuity where it is required: a layered grading jumps, and the jump is located.
    PropertyField steps = conductivity("steps");
    steps.table = {{0.0, 50.0}, {0.4, 80.0}};
    steps.continuous = true;
    const Status jump = steps.validate();
    ASSERT_FALSE(jump);
    EXPECT_NE(jump.message().find("0.4"), std::string::npos);
    steps.continuous = false;
    EXPECT_TRUE(steps.validate());

    // Malformed gradings.
    PropertyField bad = conductivity("expression");
    bad.expression = "50 * (1 + ";
    EXPECT_FALSE(bad.validate());
    bad.expression = "50 * x";
    ASSERT_FALSE(bad.validate());
    EXPECT_NE(bad.validate().message().find("depends on s only"), std::string::npos);
    bad.expression = "50 / (s - 0.5)";
    EXPECT_FALSE(bad.validate());
    PropertyField lone = conductivity("combined");
    lone.combination = "sum";
    EXPECT_FALSE(lone.validate());
    PropertyField late = conductivity("steps");
    late.table = {{0.2, 50.0}};
    EXPECT_FALSE(late.validate());

    // An in-plane elastic set that is not a stable material: nu12 above sqrt(E1 / E2).
    a.fields.clear();
    auto put = [&](const char* key, double v) {
        SourcedValue s;
        s.value = v;
        s.provenance = "assumed";
        a.region("nickel")->anisotropic["elastic"].values[key] = s;
    };
    put("E1", 10e9);
    put("E2", 40e9);
    put("G12", 4e9);
    put("nu12", 0.6);
    issues = validate(a, project.get());
    ASSERT_TRUE(hasCode(issues, "unstable-elastic-set"));
    EXPECT_NE(messageOf(issues, "unstable-elastic-set").find("positive definite"), std::string::npos);
    put("nu12", 0.2);
    EXPECT_FALSE(hasCode(validate(a, project.get()), "unstable-elastic-set"));
    // A negative principal conductivity.
    SourcedValue k;
    k.value = -2.0;
    k.provenance = "assumed";
    a.region("nickel")->anisotropic["thermal"].values["k1"] = k;
    EXPECT_TRUE(hasCode(validate(a, project.get()), "unstable-conductivity"));
}
