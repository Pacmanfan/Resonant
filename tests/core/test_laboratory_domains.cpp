// The other measurement domains (REQ-CHAT-20261128-009, RES-LAB-019, -020, ADR-000238):
// acoustic, electrical, thermal-gradient, magnetic and optical quantities; sweeps over any
// swept quantity; the new models are the existing solvers (or a closed form checked against
// them); a model that states its quantity refuses a dataset of another; and the cross-domain
// energy report.
#include "accounting/Conservation.h"
#include "conversion/Photovoltaic.h"
#include "coupling/LaboratoryModels.h"
#include "experiments/ExperimentTypes.h"
#include "laboratory/ExperimentalEnergy.h"
#include "laboratory/LabImport.h"
#include "manipulators/Helmholtz.h"
#include "mechanics/Magnetostrictive.h"
#include "project/Project.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace resonant;
using nlohmann::json;
namespace ex = resonant::experiments;

namespace {

const Project kEmpty;

coupling::Prediction predict(const std::string& model, const json& cfg, const std::vector<double>& axis, const std::map<std::string, double>& p = {})
{
    auto r = coupling::predictLaboratoryModel(model, cfg, p, axis, kEmpty, nullptr);
    EXPECT_TRUE(r) << model << ": " << r.message();
    return r ? r.value() : coupling::Prediction{};
}

laboratory::ImportResult csv(const std::string& text)
{
    laboratory::ImportOptions o;
    o.fileName = "data.csv";
    return laboratory::importData(text, o);
}

bool hasIssue(const laboratory::ImportReport& r, const std::string& code)
{
    for (const auto& i : r.issues)
        if (i.code == code)
            return true;
    return false;
}

}  // namespace

TEST(LaboratoryDomains, EveryMeasurementDomainHasItsQuantitiesAndModels)
{
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::Pressure), "acoustic");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::Acceleration), "mechanical");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::Current), "electrical");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::Temperature), "thermal");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::TemperatureGradient), "thermal");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::MagneticFluxDensity), "magnetic");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::Irradiance), "optical");
    EXPECT_EQ(ex::measurementDomain(ex::Quantity::Frequency), "general");
    for (const char* name : {"current", "charge", "energy", "magnetic-flux-density", "temperature-gradient", "heat-flux", "irradiance"}) {
        auto q = ex::quantityFromString(name);
        ASSERT_TRUE(q) << name;
        EXPECT_EQ(ex::toString(q.value()), name);
    }
    EXPECT_EQ(ex::siUnit(ex::Quantity::MagneticFluxDensity), "T");
    EXPECT_EQ(ex::siUnit(ex::Quantity::TemperatureGradient), "K/m");
    // A model for every domain.
    std::set<std::string> domains;
    for (const auto& m : coupling::laboratoryModels())
        domains.insert(m.domain);
    for (const char* d : {"acoustic", "mechanical", "electrical", "thermal", "magnetic", "optical", "electromagnetic"})
        EXPECT_TRUE(domains.count(d)) << d;
}

TEST(LaboratoryDomains, HelmholtzAndMagnetostrictivePredictionsAreTheSolvers)
{
    // Acoustic: the lumped Helmholtz gain itself, peaking at the resonance.
    const json h{{"cavityRadius", 0.05}, {"cavityLength", 0.1}, {"neckRadius", 0.01}, {"neckLength", 0.03}};
    manipulators::HelmholtzSpec spec;
    spec.cavityRadius = 0.05, spec.cavityLength = 0.1, spec.neckRadius = 0.01, spec.neckLength = 0.03;
    const double f0 = manipulators::analyzeHelmholtz(spec).value().frequencyHz;
    const auto g = predict("acoustic.helmholtz-gain", h, {0.8 * f0, f0, 1.2 * f0});
    ASSERT_EQ(g.values.size(), 3u);
    for (size_t k = 0; k < 3; ++k)
        EXPECT_DOUBLE_EQ(g.values[k].real(), manipulators::helmholtzPressureGain(spec, g.axis[k]));
    EXPECT_GT(g.values[1].real(), g.values[0].real());
    EXPECT_GT(g.values[1].real(), g.values[2].real());
    EXPECT_EQ(g.axisQuantity, "frequency");
    EXPECT_TRUE(g.statesQuantity);
    // A parameter moves the resonance: a longer neck lowers it.
    const auto longer = predict("acoustic.helmholtz-gain", h, {f0}, {{"neckLength", 0.06}});
    EXPECT_LT(longer.values[0].real(), g.values[1].real());

    // Magnetic and electrical: the harvester's outputs are one solution seen four ways.
    const json rod{{"length", 0.05}, {"area", 1e-4}, {"turns", 500}, {"coilResistance", 2.0}, {"tipMass", 0.2}, {"dampingRatio", 0.02}, {"load", 100.0},
                   {"acceleration", 1.0}};
    mechanics::MagnetostrictiveRod r;
    r.material = mechanics::PiezomagneticConstants::terfenolD();
    r.length = 0.05, r.area = 1e-4, r.turns = 500, r.coilResistance = 2.0, r.tipMass = 0.2, r.dampingRatio = 0.02;
    const auto model = mechanics::magnetostrictiveModel(r).value();
    const double f = model.openCoilHz;
    const auto direct = mechanics::magnetostrictiveHarvester(r, model, f, 100.0, 1.0);
    const auto pick = [&](const char* output) {
        json c = rod;
        c["output"] = output;
        return predict("magnetic.magnetostrictive-harvester", c, {f}).values[0].real();
    };
    const double v = pick("voltage"), i = pick("current"), p = pick("power"), field = pick("field");
    EXPECT_DOUBLE_EQ(i, std::abs(direct.current));
    EXPECT_DOUBLE_EQ(v, i * 100.0);
    EXPECT_NEAR(p, 0.5 * v * v / 100.0, 1e-12 * p);  // the time-averaged power of the peak amplitude
    EXPECT_DOUBLE_EQ(field, i * 500 / 0.05);
    json bad = rod;
    bad["output"] = "flux";
    EXPECT_FALSE(coupling::predictLaboratoryModel("magnetic.magnetostrictive-harvester", bad, {}, {f}, kEmpty, nullptr));
}

TEST(LaboratoryDomains, ThermoelectricOutputFollowsTheClosedForm)
{
    // Constant properties: V = Voc R / (R + R_int), Voc = N (a_p - a_n) dT, R_int = N (rho_p + rho_n) L / A.
    const json cfg{{"p", {{"seebeck", 2.1e-4}, {"resistivity", 1.2e-5}}}, {"n", {{"seebeck", -2.0e-4}, {"resistivity", 1.0e-5}}}, {"couples", 50},
                   {"hotTemperature", 400.0}, {"coldTemperature", 300.0}, {"axis", "load"}, {"output", "voltage"}};
    const double voc = 50 * 4.1e-4 * 100.0, rint = 50 * 2.2e-5 * 2e-3 / 4e-6;
    const std::vector<double> loads{0.1, 0.55, 2.0, 5.0};
    const auto v = predict("electrical.thermoelectric-generator", cfg, loads);
    for (size_t k = 0; k < loads.size(); ++k)
        EXPECT_NEAR(v.values[k].real(), voc * loads[k] / (loads[k] + rint), 1e-9 * voc) << loads[k];
    EXPECT_EQ(v.axisQuantity, "impedance");
    json pc = cfg;
    pc["output"] = "power";
    const auto power = predict("electrical.thermoelectric-generator", pc, loads);
    for (size_t k = 0; k < loads.size(); ++k)
        EXPECT_NEAR(power.values[k].real(), std::pow(v.values[k].real(), 2) / loads[k], 1e-9);
    EXPECT_GT(power.values[1].real(), power.values[0].real());  // the matched load gives the most
    EXPECT_GT(power.values[1].real(), power.values[3].real());
    json ec = cfg;
    ec["output"] = "efficiency";
    const double eta = predict("electrical.thermoelectric-generator", ec, {0.55}).values[0].real();
    EXPECT_GT(eta, 0.0);
    EXPECT_LT(eta, 1.0 - 300.0 / 400.0);  // below Carnot
    // Over the temperature difference at a fixed load: linear in dT.
    json dc = cfg;
    dc["axis"] = "temperatureDifference";
    dc["load"] = 0.55;
    const auto dt = predict("electrical.thermoelectric-generator", dc, {50.0, 100.0});
    EXPECT_NEAR(dt.values[1].real(), 2.0 * dt.values[0].real(), 1e-9);
    EXPECT_EQ(dt.axisQuantity, "temperature");
}

TEST(LaboratoryDomains, PhotovoltaicCurrentIsTheCellModels)
{
    const json cell{{"area", 0.01}, {"bandGap", 1.12}, {"thickness", 180e-6}, {"reflectance", 0.05}, {"collection", 0.95}, {"saturationCurrent", 1e-10},
                    {"idealityFactor", 1.0}, {"seriesResistance", 0.005}, {"shuntResistance", 50.0}};
    const json cfg{{"cell", cell}, {"irradiance", 1000.0}, {"temperature", 298.15}};
    const std::vector<double> volts{0.0, 0.3, 0.5, 0.6};
    const auto i = predict("optical.photovoltaic-iv", cfg, volts);
    conversion::PhotovoltaicCell c;
    c.area = 0.01, c.bandGap = 1.12, c.thickness = 180e-6, c.absorptionAboveGap = 1e5, c.reflectance = 0.05, c.collection = 0.95;
    c.saturationCurrent = 1e-10, c.idealityFactor = 1.0, c.seriesResistance = 0.005, c.shuntResistance = 50.0;
    const auto st = conversion::cellState(c, conversion::blackBodySpectrum(5778.0, 1000.0), 298.15);
    for (size_t k = 0; k < volts.size(); ++k)
        EXPECT_DOUBLE_EQ(i.values[k].real(), conversion::cellCurrent(c, st, volts[k])) << volts[k];
    EXPECT_NEAR(i.values[0].real(), st.photocurrent, 0.01 * st.photocurrent);  // short circuit: nearly the photocurrent
    EXPECT_DOUBLE_EQ(i.details["photocurrent"].get<double>(), st.photocurrent);
    json pc = cfg;
    pc["output"] = "power";
    const auto p = predict("optical.photovoltaic-iv", pc, volts);
    for (size_t k = 0; k < volts.size(); ++k)
        EXPECT_DOUBLE_EQ(p.values[k].real(), i.values[k].real() * volts[k]);
    // The collection fraction scales the photocurrent.
    const auto half = predict("optical.photovoltaic-iv", cfg, {0.0}, {{"collection", 0.475}});
    EXPECT_NEAR(half.values[0].real(), 0.5 * i.values[0].real(), 0.01 * i.values[0].real());
}

TEST(LaboratoryDomains, LayeredConductionTemperaturesAndGradients)
{
    const json layers = json::array({{{"id", "a"}, {"thickness", 0.002}, {"conductivity", 20.0}, {"contactResistance", 1e-4}},
                                     {{"id", "b"}, {"thickness", 0.001}, {"conductivity", 200.0}}});
    const json cfg{{"layers", layers}, {"hotTemperature", 350.0}, {"heatFlux", 1e4}};
    const auto t = predict("thermal.layered-conduction", cfg, {0.0, 0.001, 0.002, 0.003});
    EXPECT_DOUBLE_EQ(t.values[0].real(), 350.0);
    EXPECT_NEAR(t.values[1].real(), 350.0 - 1e4 * 0.001 / 20.0, 1e-12);
    // At the interface: the layer below, after the contact's jump q R_c.
    EXPECT_NEAR(t.values[2].real(), 350.0 - 1e4 * (0.002 / 20.0 + 1e-4), 1e-12);
    EXPECT_NEAR(t.values[3].real(), 350.0 - 1e4 * (0.002 / 20.0 + 1e-4 + 0.001 / 200.0), 1e-12);
    json gc = cfg;
    gc["output"] = "gradient";
    const auto g = predict("thermal.layered-conduction", gc, {0.0005, 0.0025});
    EXPECT_DOUBLE_EQ(g.values[0].real(), -1e4 / 20.0);
    EXPECT_DOUBLE_EQ(g.values[1].real(), -1e4 / 200.0);
    EXPECT_EQ(g.quantity.quantity, ex::Quantity::TemperatureGradient);
    // Both faces imposed: the flux follows from the series resistance.
    json cc{{"layers", layers}, {"hotTemperature", 350.0}, {"coldTemperature", 340.0}};
    const auto both = predict("thermal.layered-conduction", cc, {0.003});
    EXPECT_NEAR(both.values[0].real(), 340.0, 1e-9);
    EXPECT_NEAR(both.details["heatFlux"].get<double>(), 10.0 / (0.002 / 20.0 + 1e-4 + 0.001 / 200.0), 1e-6);
    // Calibratable: the conductivities and the contact.
    auto params = coupling::laboratoryModelParameters("thermal.layered-conduction", cfg, kEmpty);
    ASSERT_TRUE(params);
    ASSERT_EQ(params.value().size(), 3u);
    EXPECT_EQ(params.value()[1].id, "contact/a");
    EXPECT_FALSE(coupling::predictLaboratoryModel("thermal.layered-conduction", cfg, {}, {0.004}, kEmpty, nullptr));  // outside the layers
    EXPECT_FALSE(coupling::predictLaboratoryModel("thermal.layered-conduction", {{"layers", layers}, {"hotTemperature", 350.0}}, {}, {0.001}, kEmpty, nullptr));
}

TEST(LaboratoryDomains, SweepsImportOverAnySweptQuantity)
{
    // Current over voltage, in mA: an I-V curve.
    const auto iv = csv("# provenance: synthetic\nvoltage [V], current [mA]\n0.0, 30.0\n0.3, 29.5\n0.5, 25.0\n0.6, 5.0\n");
    ASSERT_TRUE(iv.report.accepted) << iv.report.toJson().dump();
    EXPECT_EQ(iv.report.kind, "sweep");
    ASSERT_EQ(iv.datasets.size(), 1u);
    const auto& d = iv.datasets[0];
    EXPECT_EQ(d.record.kind, ex::MeasurementKind::Sweep);
    EXPECT_EQ(d.record.quantity.quantity, ex::Quantity::Current);
    EXPECT_NEAR(d.data.real[0], 0.030, 1e-15);
    EXPECT_EQ(d.record.acquisition["axis"]["quantity"], "voltage");
    EXPECT_DOUBLE_EQ(d.data.axis[2], 0.5);
    EXPECT_TRUE(d.record.simulatedDevice);
    // A temperature profile in mm and degC: SI on both axes.
    const auto profile = csv("# provenance: synthetic\n# axis quantity: displacement\ndepth [mm], temperature [degC]\n1, 100.0\n2, 99.0\n");
    ASSERT_TRUE(profile.report.accepted) << profile.report.toJson().dump();
    EXPECT_DOUBLE_EQ(profile.datasets[0].data.axis[1], 0.002);
    EXPECT_NEAR(profile.datasets[0].data.real[0], 373.15, 1e-12);
    EXPECT_EQ(profile.datasets[0].record.acquisition["axis"]["unit"], "m");
    // Real amplitudes over frequency, without real / imag / magnitude columns: a sweep over frequency.
    const auto amp = csv("# provenance: synthetic\nfrequency [Hz], voltage [V]\n100, 0.1\n110, 0.3\n120, 0.1\n");
    ASSERT_TRUE(amp.report.accepted) << amp.report.toJson().dump();
    EXPECT_EQ(amp.datasets[0].record.kind, ex::MeasurementKind::Sweep);
    EXPECT_EQ(amp.datasets[0].record.acquisition["axis"]["quantity"], "frequency");
    // A heat flux and an irradiance share W/m^2: the unit alone gives a heat flux, the name an irradiance.
    const auto light = csv("# provenance: synthetic\ntime [s], irradiance [W/m^2], flux [W/m^2]\n0, 800, 50\n1, 810, 51\n");
    ASSERT_EQ(light.datasets.size(), 2u);
    EXPECT_EQ(light.datasets[0].record.quantity.quantity, ex::Quantity::Irradiance);
    EXPECT_EQ(light.datasets[1].record.quantity.quantity, ex::Quantity::HeatFlux);
    // A swept axis that does not increase is refused, not sorted silently.
    const auto down = csv("# provenance: synthetic\nvoltage [V], current [A]\n0.6, 0.005\n0.3, 0.029\n");
    EXPECT_FALSE(down.report.accepted);
    EXPECT_TRUE(hasIssue(down.report, "non-monotonic-axis"));
}

TEST(LaboratoryDomains, TheCrossDomainReportGroupsTermsByDomain)
{
    laboratory::ExperimentalBalance b;
    b.title = "A vibration harvester on a shaker";
    b.basis = "rate";
    b.members = {"harvester"};
    const auto term = [](std::string id, std::string role, std::string from, std::string to, std::string domain, double v, double u,
                         std::vector<std::string> ds) {
        laboratory::MeasuredTerm t;
        t.id = std::move(id), t.role = std::move(role), t.from = std::move(from), t.to = std::move(to), t.domain = std::move(domain);
        t.value = v, t.standard = u, t.direct = false, t.derivation = "stated for the test", t.datasets = std::move(ds);
        return t;
    };
    b.terms = {term("shaker", "input", "shaker", "harvester", "mechanical", 10.0, 0.2, {"d-shaker"}),
               term("electrical", "output", "harvester", "load", "electrical", 3.0, 0.05, {"d-shaker"}),
               term("heat", "dissipated", "harvester", "air", "thermal", 6.9, 0.3, {"d-thermal"}),
               term("field", "stored", "", "harvester", "magnetic", 0.05, 0.01, {})};
    auto l = laboratory::experimentalLedger(b);
    ASSERT_TRUE(l) << l.message();
    accounting::Tolerances tol;
    const auto rep = accounting::evaluate(l.value(), accounting::wholeSystem(l.value()), tol);
    const auto r = laboratory::crossDomainReport(b, rep.checks.at(0), {"d-shaker"});
    ASSERT_EQ(r.domains.size(), 4u);
    EXPECT_EQ(r.domains[0].domain, "mechanical");
    EXPECT_EQ(r.domains[3].domain, "magnetic");
    EXPECT_DOUBLE_EQ(r.domains[2].dissipated, 6.9);
    ASSERT_EQ(r.conversions.size(), 1u);
    EXPECT_EQ(r.conversions[0].to, "electrical");
    EXPECT_EQ(r.conversions[0].from, std::vector<std::string>{"mechanical"});
    EXPECT_TRUE(r.conversions[0].conversion);
    EXPECT_DOUBLE_EQ(r.conversions[0].fraction, 0.3);
    EXPECT_NEAR(r.conversions[0].standard, std::hypot(0.05 / 10.0, 3.0 * 0.2 / 100.0), 1e-15);
    EXPECT_EQ(r.closure, "verified");  // a 0.05 W residual against U = 2 x 0.36 W
    EXPECT_NEAR(r.residual, 0.05 - (10.0 - 3.0 - 6.9), 1e-12);  // the accounting convention: the change held less the net inflow
    EXPECT_EQ(r.synthetic, (std::vector<std::string>{"shaker", "electrical"}));
    bool shared = false, untraced = false;
    for (const std::string& n : r.notes) {
        shared = shared || n.find("share the dataset 'd-shaker'") != std::string::npos;
        untraced = untraced || n.find("'field' names no dataset") != std::string::npos;
    }
    EXPECT_TRUE(shared);
    EXPECT_TRUE(untraced);
    const std::string md = r.markdown();
    EXPECT_NE(md.find("**Synthetic data.**"), std::string::npos);
    EXPECT_NE(md.find("| mechanical | electrical | 0.3 ± 0.00781 | conversion |"), std::string::npos) << md;
    // Within one domain: a transmission, not a conversion.
    laboratory::ExperimentalBalance cable = b;
    cable.terms = {term("in", "input", "supply", "harvester", "electrical", 5.0, 0.05, {}), term("out", "output", "harvester", "load", "electrical", 4.9, 0.05, {}),
                   term("loss", "dissipated", "harvester", "air", "thermal", 0.1, 0.02, {})};
    auto lc = laboratory::experimentalLedger(cable);
    ASSERT_TRUE(lc);
    const auto rc = laboratory::crossDomainReport(cable, accounting::evaluate(lc.value(), accounting::wholeSystem(lc.value()), tol).checks.at(0), {});
    ASSERT_EQ(rc.conversions.size(), 1u);
    EXPECT_FALSE(rc.conversions[0].conversion);
    EXPECT_TRUE(rc.synthetic.empty());
    // An unknown domain is refused.
    b.terms[0].domain = "nuclear";
    EXPECT_FALSE(laboratory::experimentalLedger(b));
}
