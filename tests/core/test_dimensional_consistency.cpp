// Dimensional consistency and conservation across the catalogs (REQ-CHAT-20261128-011,
// RES-VAL-002, ADR-000240): every unit the application declares - quantities, the coupled
// engine's quantity registry, laboratory model parameters and observables, architected-matter
// metrics and functional-analysis metrics - parses into SI dimensions, a model that states its
// quantity predicts in that quantity's dimension, and every energy converter closes its own
// balance.
#include "conversion/Photovoltaic.h"
#include "coupling/FunctionalAnalyses.h"
#include "coupling/LaboratoryModels.h"
#include "coupling/MatterAnalyses.h"
#include "experiments/ExperimentTypes.h"
#include "foundation/Dimensions.h"
#include "functional/Analysis.h"
#include "mechanics/Magnetostrictive.h"
#include "multiphysics/Quantity.h"
#include "project/Project.h"
#include "thermal/Thermoelectric.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string>
#include <vector>

using namespace resonant;
using nlohmann::json;

namespace {

// Labels that are not SI units but are meaningful as stated: logarithmic ratios (decibels,
// nepers per cell) and counts. Everything else must parse.
bool acceptedLabel(const std::string& unit)
{
    return unit.empty() || unit == "-" || unit == "dB" || unit == "Np" || unit == "count";
}

void expectParses(const std::string& unit, const std::string& where, std::vector<std::string>& bad)
{
    if (acceptedLabel(unit))
        return;
    if (!parseUnit(unit))
        bad.push_back(where + ": '" + unit + "'");
}

}  // namespace

TEST(DimensionalConsistency, EveryDeclaredUnitParsesIntoSiDimensions)
{
    std::vector<std::string> bad;
    int checked = 0;
    for (const char* name : {"voltage", "full-scale", "pressure", "acceleration", "velocity", "displacement", "force", "strain", "stress", "power",
                             "electric-field", "magnetic-field", "s-parameter", "impedance", "temperature", "angle", "time", "frequency", "dimensionless",
                             "current", "charge", "energy", "magnetic-flux-density", "temperature-gradient", "heat-flux", "irradiance"}) {
        auto q = experiments::quantityFromString(name);
        ASSERT_TRUE(q) << name;
        const std::string unit(experiments::siUnit(q.value()));
        if (unit != "FS")  // a reading relative to an instrument's full scale: uncalibrated by definition
            expectParses(unit, std::string("measured quantity ") + name, bad);
        ++checked;
    }
    for (const auto& q : multiphysics::quantityRegistry()) {
        expectParses(q.unit, "engine quantity " + q.id, bad);
        ++checked;
    }
    for (const auto& m : coupling::laboratoryModels())
        for (const auto& p : m.parameters) {
            expectParses(p.unit, "laboratory model " + m.id + " parameter " + p.id, bad);
            ++checked;
        }
    for (const auto& c : coupling::matterCapabilities())
        for (const auto& metric : coupling::matterMetrics(c.id)) {
            expectParses(metric.unit, "matter analysis " + c.id + " metric " + metric.key, bad);
            ++checked;
        }
    auto& analyses = functional::AnalysisRegistry::instance();
    coupling::registerFunctionalAnalyses(analyses);
    for (const auto& k : analyses.kinds())
        for (const auto& metric : k.metrics) {
            expectParses(metric.unit, "functional analysis " + k.id + " metric " + metric.key, bad);
            ++checked;
        }
    EXPECT_GT(checked, 300);
    for (const std::string& b : bad)
        ADD_FAILURE() << "not a unit: " << b;
}

TEST(DimensionalConsistency, ModelsThatStateTheirQuantityPredictInItsDimension)
{
    const Project empty;
    const std::vector<std::pair<std::string, json>> runs = {
        {"acoustic.helmholtz-gain", json::object()},
        {"magnetic.magnetostrictive-harvester", {{"output", "voltage"}}},
        {"magnetic.magnetostrictive-harvester", {{"output", "field"}}},
        {"electrical.thermoelectric-generator", {{"output", "power"}}},
        {"electrical.thermoelectric-generator", {{"output", "efficiency"}}},
        {"optical.photovoltaic-iv", {{"output", "current"}}},
        {"thermal.layered-conduction",
         {{"layers", json::array({{{"id", "a"}, {"thickness", 0.001}, {"conductivity", 1.0}}})}, {"hotTemperature", 300.0}, {"heatFlux", 10.0}, {"output", "gradient"}}},
    };
    for (const auto& [id, cfg] : runs) {
        auto r = coupling::predictLaboratoryModel(id, cfg, {}, {0.0005}, empty, nullptr);
        ASSERT_TRUE(r) << id << ": " << r.message();
        const auto& p = r.value();
        EXPECT_TRUE(p.statesQuantity) << id;
        const auto declared = parseUnit(p.unit), quantity = parseUnit(p.quantity.unit());
        ASSERT_TRUE(declared && quantity) << id << ": " << p.unit << " / " << p.quantity.unit();
        EXPECT_EQ(declared.value().dimension, quantity.value().dimension) << id << ": the prediction is in " << p.unit << ", its quantity in " << p.quantity.unit();
        if (!p.axisUnit.empty()) {
            auto axisQuantity = experiments::quantityFromString(p.axisQuantity);
            ASSERT_TRUE(axisQuantity) << id << ": " << p.axisQuantity;
            EXPECT_EQ(parseUnit(p.axisUnit).value().dimension, parseUnit(experiments::siUnit(axisQuantity.value())).value().dimension) << id;
        }
    }
}

TEST(Conservation, EveryEnergyConverterClosesItsOwnBalance)
{
    // Thermoelectric: the heats against the electrical power (with temperature-dependent legs and Thomson heat).
    thermal::ThermoelectricCouple couple;
    for (auto* leg : {&couple.p, &couple.n}) {
        const double sign = leg == &couple.p ? 1.0 : -1.0;
        leg->length = 2e-3;
        leg->area = 4e-6;
        leg->seebeck = {{sign * 1.4e-4, sign * 2e-7}};
        leg->resistivity = {{0.4e-5, 2e-8}};
        leg->conductivity = {{0.9, 0.002}};
    }
    thermal::ThermoelectricOperation op;
    op.hotTemperature = 450.0;
    op.coldTemperature = 300.0;
    op.loadResistance = 0.02;
    auto te = thermal::solveThermoelectric(couple, thermal::ThermoelectricMode::Generator, op);
    ASSERT_TRUE(te) << te.message();
    EXPECT_LT(std::abs(te.value().energyResidual), 1e-6 * te.value().heatHot) << "heat in " << te.value().heatHot;
    EXPECT_GE(te.value().entropyGeneration, 0.0);

    // Magnetostrictive: base work = load + coil + damping, at resonance and away from it.
    mechanics::MagnetostrictiveRod rod;
    rod.material = mechanics::PiezomagneticConstants::terfenolD();
    rod.length = 0.05, rod.area = 1e-4, rod.turns = 500, rod.coilResistance = 2.0, rod.tipMass = 0.2, rod.dampingRatio = 0.02;
    const auto model = mechanics::magnetostrictiveModel(rod).value();
    for (double f : {0.5 * model.openCoilHz, model.openCoilHz, 2.0 * model.openCoilHz}) {
        const auto h = mechanics::magnetostrictiveHarvester(rod, model, f, 50.0, 1.0);
        EXPECT_LT(std::abs(h.residual()), 1e-12 * h.inputPower) << f;
    }

    // Photovoltaic: the incident light term by term, and the circuit's own check.
    conversion::PhotovoltaicCell cell;
    cell.area = 0.01, cell.bandGap = 1.12, cell.thickness = 180e-6, cell.reflectance = 0.05, cell.collection = 0.95;
    cell.saturationCurrent = 1e-10, cell.seriesResistance = 0.005, cell.shuntResistance = 50.0;
    auto pv = conversion::solvePhotovoltaic(cell, conversion::blackBodySpectrum(5778.0, 1000.0), 298.15);
    ASSERT_TRUE(pv) << pv.message();
    const auto& v = pv.value();
    EXPECT_LT(std::abs(v.circuitResidual), 1e-9 * v.incident);
    EXPECT_NEAR(v.incident, v.reflected + v.transmitted + v.absorbed, 1e-9 * v.incident);
}
