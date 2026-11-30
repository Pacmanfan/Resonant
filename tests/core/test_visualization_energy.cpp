// Energy-flow visualization (REQ-CHAT-20261128-024, RES-VIS-061..064, ADR-000267) against plane
// waves: S = E0^2 / (2 eta) along the propagation, I = |p|^2 / (2 rho c) and w = |p|^2 / (2 rho c^2)
// (to the central difference's sin(k h) / (k h)), the velocity sign under e^{+j omega t}, and
// refusals of what is not defined.
#include "accounting/Conservation.h"
#include "coupling/ElectricBell.h"
#include "coupling/ElectricBellResponse.h"
#include "visualization/EnergyFlow.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <stdexcept>

using namespace resonant;
using namespace resonant::visualization;

namespace {

constexpr double kTwoPi = 6.28318530717958647692;

FieldDataset grid(int n, double size, double f, const std::string& id, const std::string& unit, int rank,
                  const std::function<std::array<std::complex<double>, 3>(const Vec3&)>& value)
{
    StructuredGrid g;
    g.axisU = Vec3(size, 0, 0);
    g.axisV = Vec3(0, size, 0);
    g.nu = g.nv = n;
    FieldDataset d;
    d.name = id;
    d.metadata.sourceSolver = "test.closed-form";
    d.metadata.sourceResult = "test";
    d.metadata.quantity = {id, id, unit};
    d.metadata.time = {TimeKind::Harmonic, f, "e^{+j omega t}", "peak", "", ""};
    d.metadata.spacing = size / (n - 1);
    d.metadata.computedPrecision = "double";
    d.metadata.provenance = Provenance::Synthetic;
    d.metadata.declareUnknown("uncertainty", "constructed");
    d.geometry = std::make_shared<const Geometry>(Geometry::ofGrid(g));
    d.complex = true;
    d.layout = rank == 0 ? ComponentLayout::scalar() : ComponentLayout::vector();
    std::array<std::vector<std::complex<double>>, 3> c;
    for (std::size_t i = 0; i < g.pointCount(); ++i) {
        const auto v = value(d.geometry->position(i));
        for (int k = 0; k < 3; ++k)
            c[static_cast<std::size_t>(k)].push_back(v[static_cast<std::size_t>(k)]);
    }
    FieldFrame frame;
    for (int k = 0; k < (rank == 0 ? 1 : 3); ++k)
        frame.components.push_back(ValueView::own(c[static_cast<std::size_t>(k)]));
    d.frames.push_back(frame);
    return d;
}

}  // namespace

TEST(VisualizationEnergy, ThePoyntingVectorOfAPlaneWave)
{
    const double eta = 376.730313668, f = 1e9, k = kTwoPi * f / 299792458.0, e0 = 3.0;
    const auto phase = [&](const Vec3& x) { return std::polar(1.0, -k * x.x()); };
    const FieldDataset e = grid(11, 0.5, f, "electric_field", "V/m", 1, [&](const Vec3& x) {
        return std::array<std::complex<double>, 3>{0.0, e0 * phase(x), 0.0};
    });
    const FieldDataset h = grid(11, 0.5, f, "magnetic_field", "A/m", 1, [&](const Vec3& x) {
        return std::array<std::complex<double>, 3>{0.0, 0.0, e0 / eta * phase(x)};
    });
    auto s = poyntingVector(e, h);
    ASSERT_TRUE(s) << s.message();
    EXPECT_EQ(s.value().metadata.quantity.unit, "W/m^2");
    for (std::size_t t = 0; t < s.value().tupleCount(); t += 13) {
        const Vec3 v = s.value().vector(0, t).real();
        EXPECT_NEAR(v.x(), e0 * e0 / (2.0 * eta), 1e-12);
        EXPECT_NEAR(v.y(), 0.0, 1e-15);
    }
    EXPECT_FALSE(poyntingVector(e, e));  // H must be a magnetic field
}

TEST(VisualizationEnergy, TheAcousticIntensityAndEnergyDensityOfAPlaneWave)
{
    const double rho = 1.2, c = 343.0, f = 500.0, k = kTwoPi * f / c, h = 1.0 / 40, p0 = 2.0;
    const FieldDataset p = grid(41, 1.0, f, "acoustic_pressure", "Pa", 0, [&](const Vec3& x) {
        return std::array<std::complex<double>, 3>{p0 * std::polar(1.0, -k * x.x()), 0.0, 0.0};
    });
    auto i = acousticIntensity(p, rho);
    ASSERT_TRUE(i) << i.message();
    const std::size_t centre = 20 + 41 * 20;
    const double discrete = std::sin(k * h) / (k * h);  // the central difference of e^{-jkx}
    EXPECT_NEAR(i.value().vector(0, centre).real().x(), p0 * p0 / (2.0 * rho * c) * discrete, 1e-12);
    EXPECT_GT(i.value().vector(0, centre).real().x(), 0.0);  // along the propagation (+x) under e^{+j omega t}
    EXPECT_NEAR(i.value().vector(0, centre).real().y(), 0.0, 1e-12);
    auto w = acousticEnergyDensity(p, rho, c);
    ASSERT_TRUE(w) << w.message();
    EXPECT_NEAR(w.value().real(0, centre), 0.25 * p0 * p0 / (rho * c * c) * (1.0 + discrete * discrete), 1e-15);
    EXPECT_NE(i.value().metadata.derivation.back().find("an assumption"), std::string::npos);
    EXPECT_FALSE(acousticIntensity(p, 0.0));
}

TEST(VisualizationEnergy, ThePathwayOfAnAccountingReport)
{
    // A source drives a motor (100 J); the motor passes 80 J to a shaft and dissipates 20 J; the
    // shaft stores 30 J and delivers 50 J to its surroundings (an output; a sink would be a loss).
    accounting::Ledger l;
    l.t1 = 1.0;
    const auto entity = [](const char* id, const char* name, accounting::EntityKind kind, const char* domain = "") {
        accounting::Entity e;
        e.id = id;
        e.name = name;
        e.kind = kind;
        e.domain = domain;
        return e;
    };
    l.entities = {entity("grid", "Grid", accounting::EntityKind::Source), entity("motor", "Motor", accounting::EntityKind::Body, "electrical"),
                  entity("shaft", "Shaft", accounting::EntityKind::Body, "mechanical"), entity("heat", "Heat", accounting::EntityKind::Sink),
                  entity("load", "Load", accounting::EntityKind::Environment)};
    const auto exchange = [](const char* id, const char* from, const char* to, const char* category, double amount) {
        accounting::Exchange x;
        x.id = id;
        x.from = from;
        x.to = to;
        x.category = category;
        x.mechanism = id;
        x.amount = amount;
        return x;
    };
    l.exchanges = {exchange("drive", "grid", "motor", "work", 100.0), exchange("coupling", "motor", "shaft", "work", 80.0),
                   exchange("loss", "motor", "heat", "dissipation", 20.0), exchange("delivery", "shaft", "load", "work", 50.0)};
    accounting::Holding h;
    h.id = "kinetic";
    h.entity = "shaft";
    h.final = 30.0;
    l.holdings = {h};
    const accounting::Report report = accounting::evaluate(l, accounting::wholeSystem(l), {});
    auto p = energyPathway(report.toJson());
    ASSERT_TRUE(p) << p.message();
    const EnergyPathway& w = p.value();
    EXPECT_EQ(w.unit, "J");
    EXPECT_DOUBLE_EQ(w.input, 100.0);
    EXPECT_DOUBLE_EQ(w.output, 50.0);
    EXPECT_DOUBLE_EQ(w.dissipated, 20.0);
    EXPECT_DOUBLE_EQ(w.stored, 30.0);
    EXPECT_NEAR(w.residual, 0.0, 1e-12);
    EXPECT_EQ(w.status, "verified");
    const auto stage = [&](const std::string& id) -> const FlowStage& {
        for (const FlowStage& s : w.stages)
            if (s.id == id)
                return s;
        throw std::runtime_error("no stage " + id);
    };
    EXPECT_EQ(stage("grid").column, 0);
    EXPECT_EQ(stage("motor").column, 1);
    EXPECT_EQ(stage("shaft").column, 2);
    EXPECT_EQ(stage("load").column, 3);
    EXPECT_EQ(stage("motor").domain, "electrical");
    EXPECT_FALSE(stage("grid").member);
    EXPECT_DOUBLE_EQ(stage("motor").received, 100.0);
    EXPECT_DOUBLE_EQ(stage("motor").passed, 80.0);
    EXPECT_DOUBLE_EQ(stage("motor").dissipated, 20.0);
    EXPECT_DOUBLE_EQ(stage("shaft").stored, 30.0);
    ASSERT_EQ(w.bands.size(), 4u);
    for (const FlowBand& b : w.bands)
        EXPECT_DOUBLE_EQ(b.width, b.amount / 100.0);
    // An unbalanced report keeps its residual and its status.
    l.holdings[0].final = 25.0;
    auto off = energyPathway(accounting::evaluate(l, accounting::wholeSystem(l), {}).toJson());
    ASSERT_TRUE(off);
    EXPECT_NEAR(off.value().residual, -5.0, 1e-12);  // the report's residual as it computed it (5 J not found in the store)
    EXPECT_NE(off.value().status, "verified");
    EXPECT_FALSE(energyPathway(nlohmann::json::object()));
    EXPECT_FALSE(energyPathway(report.toJson(), "charge"));
}

TEST(VisualizationEnergy, TheBellsConversionChainIsOnePathway)
{
    auto solved = coupling::solveBellHarmonic(coupling::ElectricBellSystem::reference());
    ASSERT_TRUE(solved.ok()) << solved.message();
    const auto& r = solved.value();
    const accounting::Ledger& l = r.report.ledger;
    auto p = energyPathway(accounting::evaluate(l, accounting::wholeSystem(l), {}).toJson());
    ASSERT_TRUE(p) << p.message();
    const EnergyPathway& w = p.value();
    EXPECT_EQ(w.unit, "W");  // the chain balances powers
    EXPECT_NEAR(w.input, r.inputPower, 1e-9 * r.inputPower);
    // The four conversion stages are members of one pathway, in the chain's order, each with its domain.
    std::vector<const FlowStage*> members;
    for (const FlowStage& s : w.stages)
        if (s.member)
            members.push_back(&s);
    ASSERT_EQ(members.size(), r.chain.stages.size());
    std::sort(members.begin(), members.end(), [](const FlowStage* a, const FlowStage* b) { return a->column < b->column; });
    for (std::size_t i = 0; i < members.size(); ++i) {
        EXPECT_EQ(members[i]->id, r.chain.stages[i].id);
        EXPECT_EQ(members[i]->column, static_cast<int>(i) + 1);
        EXPECT_FALSE(members[i]->domain.empty());
    }
    EXPECT_NEAR(w.output + w.dissipated + w.stored + w.residual, w.input, 1e-9 * w.input);
}
