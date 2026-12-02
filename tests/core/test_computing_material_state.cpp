// The material stage and material-state encoding (Prompt 37, REQ-CHAT-20261128-164,
// RES-PHC-057..059): a cell's control -> state -> constitutive response from the configuration's
// setting, information carried by a shunt capacitance or a channel's voltage within the declared
// range and step, read back from the constitutive property, with its accuracy, its uncertainty
// and its resolution; a state read before its drive has settled decodes wrong, and says so.
#include "computing/ComputingCatalog.h"
#include "computing/ComputingDesign.h"
#include "coupling/ComputingMaterialState.h"
#include "coupling/FpcmMechanisms.h"

#include "ProgrammableComputingFixture.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace resonant;
using namespace resonant::coupling;
using nlohmann::json;
using namespace programmable_computing_test;

namespace {

constexpr double kStep = 1e-10;  // F: the capacitor bank's step (illustrative)

// The programmable design with a stiffness value and a symbol carried by the strips' shunt, and a
// value carried by the actuator's voltage (its element binds m1's stiffness: the material-level
// encoding only reads the actuator's strain).
json encodedDesign(const fpcm::Workspace& w, const std::string& mapping = "property")
{
    json d = programmableDesign(w);
    d["task"]["representations"].push_back({{"id", "unit-value"}, {"kind", "real-scalar"}, {"minimum", 0.0}, {"maximum", 1.0}});
    d["task"]["representations"].push_back({{"id", "four-symbols"}, {"kind", "symbols"}, {"alphabet", 4}});
    json& dev = d["devices"].back();
    dev["programmableElements"].push_back({{"id", "m1-actuator"},
                                           {"target", "m1"},
                                           {"parameter", "stiffness"},
                                           {"region", "actuator"},
                                           {"geometry", "axial-strip"},
                                           {"materialRevision", revisionOf(w, "pzt-driven")}});
    dev["network"]["nodes"][0]["parameters"].erase("stiffness");
    dev["encodings"].push_back({{"kind", "material-state"},
                                {"channels", {"k12-strips"}},
                                {"limits",
                                 {{"control", "shunt-capacitance"},
                                  {"minimum", 0.0},
                                  {"maximum", 5e-8},
                                  {"resolution", kStep},
                                  {"levels", {0.0, 2e-9, 8e-9, 5e-8}}}}});
    dev["encodings"].push_back(
        {{"kind", "material-state"},
         {"channels", {"m1-actuator"}},
         {"limits", {{"control", "electric-potential"}, {"channel", "v-drive"}, {"minimum", 0.0}, {"maximum", 80.0}, {"resolution", 80.0 / 4096}}}});
    for (size_t i = d["configurations"].size() - 2; i < d["configurations"].size(); ++i)
        d["configurations"][i]["materialStates"].push_back(
            {{"region", "actuator"}, {"controls", {{"v-drive", 0.0}}}, {"materialRevision", revisionOf(w, "pzt-driven")}});
    d["encodings"].push_back({{"id", "k12-value"},
                              {"kind", "material-state"},
                              {"representation", "unit-value"},
                              {"device", "mech-programmable"},
                              {"channels", {"k12-strips"}},
                              {"parameters", {{"base", "prog-open"}, {"mapping", mapping}, {"readoutUncertainty", 1e-4}}}});
    d["encodings"].push_back({{"id", "k12-symbol"},
                              {"kind", "material-state"},
                              {"representation", "four-symbols"},
                              {"device", "mech-programmable"},
                              {"channels", {"k12-strips"}},
                              {"parameters", {{"base", "prog-open"}, {"readoutUncertainty", 1e-3}}}});
    d["encodings"].push_back({{"id", "actuator-value"},
                              {"kind", "material-state"},
                              {"representation", "unit-value"},
                              {"device", "mech-programmable"},
                              {"channels", {"m1-actuator"}},
                              {"parameters",
                               {{"base", "prog-short"},
                                {"mapping", "control"},
                                {"property", "mechanical.strain"},
                                {"component", 0},
                                {"settlingTime", 2e-5}}}});
    return d;
}

computing::PhysicalComputingDesign read(const json& j)
{
    auto d = computing::designFromJson(j);
    EXPECT_TRUE(d) << d.message();
    const auto issues = computing::validateDesign(d.value());
    for (const auto& i : issues)
        ADD_FAILURE() << i.path << ": " << i.message;
    return d.take();
}

}  // namespace

TEST(ComputingMaterialState, ACellsStateAndResponseComeFromItsConfigurationStageByStage)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(encodedDesign(w));
    auto constants = fpcmPiezoConstants(*w.material("pzt-shunted"));
    ASSERT_TRUE(constants) << constants.message();
    const double Y = constants.value().youngsModulus, k2 = constants.value().k31Squared;
    for (const char* id : {"prog-open", "prog-short"}) {
        auto cell = materialCell(w, *d.configuration(id), "strips", 1);
        ASSERT_TRUE(cell) << cell.message();
        EXPECT_NEAR(cell.value().length, 0.015, 1e-15);  // 30 mm over two cells
        EXPECT_NEAR(cell.value().width, 0.01, 1e-15);
        EXPECT_NEAR(cell.value().thickness, 0.5e-3, 1e-18);
        EXPECT_EQ(cell.value().materialRevision, revisionOf(w, "pzt-shunted"));
        auto r = cellResponse(w, cell.value(), 0.0);
        ASSERT_TRUE(r) << r.message();
        auto modulus = propertyValue(r.value(), "mechanical.stiffness");
        ASSERT_TRUE(modulus);
        // Short circuit: Y^E; open circuit: Y^E / (1 - k31^2).
        EXPECT_NEAR(modulus.value(), std::string(id) == "prog-short" ? Y : Y / (1.0 - k2), 1e-9 * Y) << id;
    }
    // A channel's value reaches the material's control input through the channel.
    auto actuator = materialCell(w, *d.configuration("prog-open"), "actuator", 0);
    ASSERT_TRUE(actuator) << actuator.message();
    EXPECT_EQ(actuator.value().controls.at("voltage"), 0.0);
    EXPECT_FALSE(materialCell(w, *d.configuration("prog-open"), "strips", 2));  // no such cell
    EXPECT_FALSE(propertyValue(cellResponse(w, actuator.value(), 0.0).value(), "mechanical.stiffness"));  // induced strain does not change it
}

TEST(ComputingMaterialState, AShuntCapacitanceCarriesAValueWithinItsStepAndItsUncertainty)
{
    const fpcm::Workspace w = programmableMaterials();
    for (const std::string mapping : {"property", "control"}) {
        const auto d = read(encodedDesign(w, mapping));
        const std::vector<double> values = {0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0};
        auto trip = materialStateRoundTrip(d, w, "k12-value", values, {200, 7, 2.0});
        ASSERT_TRUE(trip) << trip.message();
        const json& t = trip.value();
        ASSERT_EQ(t["values"].size(), values.size());
        for (const json& row : t["values"]) {
            const double v = row["value"], q = row["quantized"];
            (void)v;
            // The control is on the declared step and in the declared range.
            EXPECT_NEAR(std::round(q / kStep) * kStep, q, 1e-6 * kStep);
            EXPECT_GE(q, 0.0);
            EXPECT_LE(q, 5e-8);
            // The error is the step's: at most half a step of the control, in the value (the property
            // mapping's steepest step, at the open circuit, is below 0.03 of the range).
            const double stepInValue = mapping == "control" ? kStep / 5e-8 : 0.015;
            EXPECT_LE(std::abs(row["error"].get<double>()), stepInValue) << mapping << " v=" << v;
            // The uncertainty: the stated readout and the material's spread (d31 states one).
            EXPECT_GT(row["readoutUncertainty"]["combined"].get<double>(), 0.0);
            EXPECT_GE(row["uncertainty"].get<double>(), 0.0);
        }
        // The property mapping spaces the values evenly in the property the network sees.
        const json& rows = t["values"];
        if (mapping == "property") {
            const double p0 = rows[0]["property"], p1 = rows[values.size() - 1]["property"], pm = rows[3]["property"];
            EXPECT_NEAR(pm, 0.5 * (p0 + p1), 0.02 * std::abs(p1 - p0));
            EXPECT_GT(p0, p1);  // more shunt capacitance, closer to the short circuit: softer
        }
        const json& res = t["resolution"];
        EXPECT_GE(res["levels"].get<int>(), 2);
        EXPECT_LE(res["levels"].get<int>(), res["controlSteps"].get<int>());
        EXPECT_EQ(t["record"]["computation"], "reduced-order");
        EXPECT_FALSE(t["record"]["omittedEffects"].empty());
        EXPECT_EQ(t["decoder"]["version"], 1);
    }
}

TEST(ComputingMaterialState, SymbolsAreDeclaredLevelsAndDecodeToThemselves)
{
    const fpcm::Workspace w = programmableMaterials();
    const auto d = read(encodedDesign(w));
    auto trip = materialStateRoundTrip(d, w, "k12-symbol", {0, 1, 2, 3});
    ASSERT_TRUE(trip) << trip.message();
    for (const json& row : trip.value()["values"]) {
        EXPECT_EQ(row["decoded"].get<double>(), row["value"].get<double>());
        EXPECT_EQ(row["quantized"].get<double>(), std::vector<double>({0.0, 2e-9, 8e-9, 5e-8})[static_cast<size_t>(row["value"].get<double>())]);
    }
    EXPECT_FALSE(encodeMaterialState(d, w, "k12-symbol", 4));    // outside the alphabet
    EXPECT_FALSE(encodeMaterialState(d, w, "k12-value", 1.5));   // outside the representation's range
}

TEST(ComputingMaterialState, AVoltageStateIsReadAfterItsDriveHasSettledOrDecodesWrong)
{
    const fpcm::Workspace w = programmableMaterials();
    json j = encodedDesign(w);
    const double tau = 1e-6;  // the material's first-order time constant
    for (const double settle : {20.0 * tau, 2.0 * tau}) {
        j["encodings"][j["encodings"].size() - 1]["parameters"]["settlingTime"] = settle;
        const auto d = read(j);
        auto x = encodeMaterialState(d, w, "actuator-value", 0.5);
        ASSERT_TRUE(x) << x.message();
        EXPECT_NEAR(x.value().quantized, 40.0, 80.0 / 4096);
        // The actual voltage after the step from 0 V: V (1 - exp(-t / tau)).
        EXPECT_NEAR(x.value().actual, x.value().quantized * (1.0 - std::exp(-settle / tau)), 1e-3 * x.value().quantized);
        EXPECT_TRUE(x.value().chain["state"].contains("transition"));
        if (settle > 10.0 * tau)
            EXPECT_LT(std::abs(x.value().error), 1e-3);
        else
            EXPECT_GT(std::abs(x.value().error), 0.05);  // read too early: the strain is that of a lower voltage
    }
    // Only the validated range carries information.
    j["devices"].back()["encodings"].back()["limits"]["maximum"] = 150.0;
    const auto d = read(j);
    auto refused = encodeMaterialState(d, w, "actuator-value", 0.5);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("validated range only"), std::string::npos) << refused.message();
}

TEST(ComputingMaterialState, AnEncodingIsDeclaredByTheDeviceAndRefusedWhatTheMaterialCannotCarry)
{
    const fpcm::Workspace w = programmableMaterials();
    json j = encodedDesign(w);
    // The device declares the support on an element; the encoding names its base configuration.
    json bad = j;
    bad["devices"].back()["encodings"][1]["channels"] = {"f1"};
    auto issues = computing::validateDesign(computing::designFromJson(bad).value());
    EXPECT_TRUE(std::any_of(issues.begin(), issues.end(), [](const auto& i) { return i.message.find("is not a programmable element") != std::string::npos; }));
    bad = j;
    bad["encodings"][bad["encodings"].size() - 3]["parameters"]["base"] = "coupled";
    issues = computing::validateDesign(computing::designFromJson(bad).value());
    EXPECT_TRUE(std::any_of(issues.begin(), issues.end(), [](const auto& i) { return i.message.find("base configuration 'coupled'") != std::string::npos; }));
    // A shunt capacitance on a material that takes no shunt is refused.
    bad = j;
    bad["devices"].back()["encodings"][2]["limits"] = {{"control", "shunt-capacitance"}, {"minimum", 0.0}, {"maximum", 1e-8}, {"resolution", 1e-10}};
    auto d = computing::designFromJson(bad);
    ASSERT_TRUE(d);
    auto refused = encodeMaterialState(d.value(), w, "actuator-value", 0.5);
    ASSERT_FALSE(refused);
    EXPECT_NE(refused.message().find("takes no shunt"), std::string::npos) << refused.message();
    // The catalog states it as implemented, with its reference.
    const auto* k = computing::findKind(computing::CatalogSection::Encoding, "material-state");
    ASSERT_NE(k, nullptr);
    EXPECT_EQ(k->status, "implemented");
    EXPECT_EQ(k->stage, "REQ-CHAT-20261128-164");
}
