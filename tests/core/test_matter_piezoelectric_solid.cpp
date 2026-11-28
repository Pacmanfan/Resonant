// The three-dimensional piezoelectric harvester of a stack (REQ-CHAT-20261128-007, RES-FAM-024):
// a steel / PZT-5A bimorph-like cantilever built from an architecture, with the PZT constants as
// the region's tensor material fields. The energy balance closes, the coupling is positive and
// below the lumped model's (whose static-shape factor overestimates it, ADR-000233), the default
// load is near the optimum, and the analysis refuses a piezoelectric region without its fields.
#include "MatterFixture.h"

#include "coupling/MatterAdapter.h"
#include "coupling/MatterAnalyses.h"
#include "mechanics/PiezoelectricSolid.h"
#include "optimization/Engine.h"
#include "optimization/Persistence.h"

#include <gtest/gtest.h>

using namespace matter_test;
using namespace resonant;

namespace {

std::vector<double> upper(const Eigen::MatrixXd& m)
{
    std::vector<double> v;
    for (Eigen::Index i = 0; i < m.rows(); ++i)
        for (Eigen::Index j = i; j < m.cols(); ++j)
            v.push_back(m(i, j));
    return v;
}

// Substrate and PZT of the bonded energy converter, joined perfectly, with PZT-5A as fields.
matter::Architecture beam(const Project& p, bool withFields = true)
{
    matter::Architecture a = architecture(p, "arch-bonded");
    matter::Stack& s = *a.stack("st-beam");
    std::vector<matter::Layer> two;
    for (const auto& l : s.layers)
        if (l.region == "substrate" || l.region == "pzt")
            two.push_back(l);
    s.layers = two;
    matter::Interface in;
    in.id = "i-substrate-pzt";
    in.name = "substrate / PZT";
    in.regions = {"substrate", "pzt"};
    in.models = {{"perfect", {}}};
    a.interfaces = {in};
    if (withFields) {
        const auto k = mechanics::PiezoelectricConstants::pzt5a();
        materials::MaterialField c, e, eps;
        c.id = "pzt-cE";
        c.region = "pzt";
        c.property = "mechanical.stiffness";
        c.rank = materials::FieldRank::Stiffness6;
        c.profile = "constant";
        c.value0 = upper(k.cE);
        e.id = "pzt-e";
        e.region = "pzt";
        e.property = "piezoelectric.e";
        e.rank = materials::FieldRank::Coupling36;
        e.profile = "constant";
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 6; ++j)
                e.value0.push_back(k.e(i, j));
        eps.id = "pzt-epsS";
        eps.region = "pzt";
        eps.property = "electromagnetic.permittivity";
        eps.rank = materials::FieldRank::Symmetric3;
        eps.profile = "constant";
        eps.value0 = {k.epsS(0, 0), k.epsS(1, 1), k.epsS(2, 2), k.epsS(0, 1), k.epsS(1, 2), k.epsS(0, 2)};
        for (auto* f : {&c, &e, &eps}) {
            f->source = "analytic";
            f->provenance = k.provenance;
        }
        a.materialFields = {c, e, eps};
    }
    return a;
}

const json kOptions{{"mesh", {{"elementsU", 12}, {"elementsV", 2}, {"elementsThrough", 2}}}, {"lossFactor", 0.02}};

}  // namespace

TEST(MatterPiezoelectricSolid, TheEnergyBalanceClosesAndTheFirstModeMatchesTheBeam)
{
    auto p = example("b-energy-converter.resonant");
    const auto a = beam(*p);
    auto r = coupling::analyzeStack(a, "st-beam", "piezoelectric-solid", kOptions, p->materials);
    ASSERT_TRUE(r) << r.message();
    const json m = r.value()["metrics"];
    // The input power is what the damping and the load take.
    EXPECT_LT(m["energyResidual"].get<double>(), 1e-5);
    EXPECT_NEAR(m["inputPower"].get<double>(), m["dampingPower"].get<double>() + m["power"].get<double>(), 1e-5 * m["inputPower"].get<double>());
    EXPECT_GT(m["efficiency"].get<double>(), 0.0);
    EXPECT_LT(m["efficiency"].get<double>(), 1.0);
    EXPECT_GT(m["openCircuitHz"].get<double>(), m["shortCircuitHz"].get<double>());
    // The same beam in the lumped model (the piezoelectric set, no fields): the first frequency
    // agrees within 2 %; the coupling has the same order. The 3D model takes the full tensors of
    // a plate whose width is not stress-free, the lumped one a uniaxial beam with d31 and eps33T.
    auto lumped = coupling::analyzeStack(beam(*p, false), "st-beam", "harvester", json::object(), p->materials);
    ASSERT_TRUE(lumped) << lumped.message();
    const json l = lumped.value()["metrics"];
    EXPECT_NEAR(m["shortCircuitHz"].get<double>(), l["shortCircuitHz"].get<double>(), 0.02 * l["shortCircuitHz"].get<double>());
    const double ratio = m["couplingSquared"].get<double>() / l["couplingSquared"].get<double>();
    EXPECT_GT(ratio, 0.5);
    EXPECT_LT(ratio, 2.0);
    // Refining the mesh changes the first frequency by under 1 %.
    json fine = kOptions;
    fine["mesh"] = {{"elementsU", 20}, {"elementsV", 2}, {"elementsThrough", 2}};
    auto f = coupling::analyzeStack(a, "st-beam", "piezoelectric-solid", fine, p->materials);
    ASSERT_TRUE(f) << f.message();
    EXPECT_NEAR(f.value()["metrics"]["shortCircuitHz"].get<double>(), m["shortCircuitHz"].get<double>(), 0.01 * m["shortCircuitHz"].get<double>());
}

TEST(MatterPiezoelectricSolid, TheDefaultLoadIsNearTheOptimum)
{
    auto p = example("b-energy-converter.resonant");
    const auto a = beam(*p);
    auto at = [&](std::optional<double> load) {
        json o = kOptions;
        if (load)
            o["load"] = *load;
        auto r = coupling::analyzeStack(a, "st-beam", "piezoelectric-solid", o, p->materials);
        EXPECT_TRUE(r) << r.message();
        return r ? r.value()["metrics"] : json::object();
    };
    const json best = at(std::nullopt);
    const double load = best["load"].get<double>();
    EXPECT_NEAR(load, 1.0 / (2.0 * 3.14159265358979 * best["shortCircuitHz"].get<double>() * best["capacitance"].get<double>()), 1e-9 * load);
    EXPECT_GT(best["power"].get<double>(), at(0.1 * load)["power"].get<double>());
    EXPECT_GT(best["power"].get<double>(), at(10.0 * load)["power"].get<double>());
}

TEST(MatterPiezoelectricSolid, APiezoelectricRegionWithoutItsTensorFieldsIsRefused)
{
    auto p = example("b-energy-converter.resonant");
    auto r = coupling::analyzeStack(beam(*p, false), "st-beam", "piezoelectric-solid", kOptions, p->materials);
    ASSERT_FALSE(r);
    EXPECT_NE(r.message().find("has no material field for piezoelectric.e"), std::string::npos) << r.message();
    EXPECT_NE(r.message().find("nothing is filled in"), std::string::npos) << r.message();
}

TEST(MatterPiezoelectricSolid, TheOptimizerSeesTheConversionEfficiency)
{
    auto p = example("b-energy-converter.resonant");
    put(*p, beam(*p));
    auto ev = coupling::bindMatterAdapter(optimization::designSnapshot(*p), {{"architecture", "arch-bonded"},
                                                              {"stack", "st-beam"},
                                                              {"analyses", json::array({{{"analysis", "piezoelectric-solid"}, {"options", kOptions}}})}});
    ASSERT_TRUE(ev) << ev.message();
    ASSERT_NE(ev.value()->capabilities().quantity("piezoelectric-solid.efficiency"), nullptr);
    const std::string t = "matter/layer/st-beam/1/thickness";  // the PZT
    ASSERT_NE(ev.value()->capabilities().variable(t), nullptr);
    const auto thin = ev.value()->evaluate({{t, 1e-4}}, "matter.analyses");
    const auto thick = ev.value()->evaluate({{t, 4e-4}}, "matter.analyses");
    ASSERT_TRUE(thin.ok() && thick.ok()) << thin.message << thick.message;
    EXPECT_NE(thin.quantities.at("piezoelectric-solid.efficiency"), thick.quantities.at("piezoelectric-solid.efficiency"));
    EXPECT_GT(thick.quantities.at("piezoelectric-solid.shortCircuitHz"), thin.quantities.at("piezoelectric-solid.shortCircuitHz"));
}
