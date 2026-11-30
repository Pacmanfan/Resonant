// Manufacturing process descriptions and the process-induced state (REQ-CHAT-20261128-103,
// RES-FAM-047, -048): the processes of the request with the constraints each can state; a
// description read back as stated, not stated or wrong; and what a process leaves in the
// material, each effect marked as simulated, measured, metadata or not known.
#include "MatterFixture.h"

#include "coupling/MatterAnalyses.h"
#include "coupling/MatterManufacturing.h"
#include "matter/Manufacturing.h"

#include <gtest/gtest.h>

#include <cmath>
#include <set>

using namespace matter_test;
using namespace resonant::matter;

namespace {

bool hasCode(const std::vector<Issue>& issues, const std::string& code, const std::string& severity)
{
    for (const auto& i : issues)
        if (i.code == code && i.severity == severity)
            return true;
    return false;
}

}  // namespace

TEST(MatterProcesses, EveryProcessOfTheRequestIsAKindWithTheConstraintsItCanState)
{
    // Additive manufacturing, powder-bed fusion, material extrusion, vat photopolymerization,
    // directed energy deposition, machining, casting, lamination, composite layup, sintering, user-defined.
    for (const char* id : {"metal-additive", "polymer-additive", "powder-bed-fusion", "material-extrusion", "vat-photopolymerization",
                           "directed-energy-deposition", "machining", "casting", "lamination", "composite-layup", "sintering", "user-defined"})
        ASSERT_NE(findProcessKind(id), nullptr) << id;
    // Minimum feature size, wall thickness, strut diameter, overhang, supports, tool access, surface
    // finish, material compatibility, layer orientation, dimensional tolerance: each is a constraint.
    for (const char* key : {"minFeatureSize", "minWallThickness", "minStrutDiameter", "minSelfSupportingAngle", "maxBridgeLength", "supportsAllowed",
                            "minToolDiameter", "maxToolDepthRatio", "roughness", "materialClasses", "layerOrientations", "dimensionalTolerance",
                            "emptiesEnclosedVoids", "featureKinds"}) {
        const ConstraintKey* k = findConstraintKey(key);
        ASSERT_NE(k, nullptr) << key;
        EXPECT_FALSE(k->meaning.empty()) << key;
    }
    // Every constraint a kind lists is in the catalogue, and the kinds do not all take the same ones.
    for (const auto& kind : processKinds())
        for (const auto& key : kind.constraints)
            EXPECT_NE(findConstraintKey(key), nullptr) << kind.id << ": " << key;
    auto takes = [](const char* kind, const char* key) {
        const auto& c = findProcessKind(kind)->constraints;
        return std::find(c.begin(), c.end(), key) != c.end();
    };
    EXPECT_TRUE(takes("powder-bed-fusion", "minSelfSupportingAngle"));
    EXPECT_FALSE(takes("machining", "minSelfSupportingAngle"));  // nothing is built up
    EXPECT_TRUE(takes("machining", "minToolDiameter"));
    EXPECT_FALSE(takes("powder-bed-fusion", "minToolDiameter"));
    EXPECT_TRUE(takes("composite-layup", "layerOrientations"));
    EXPECT_FALSE(takes("casting", "layerOrientations"));
    EXPECT_TRUE(findProcessKind("user-defined")->constraints.empty());  // only what it states
}

TEST(MatterProcesses, ADescriptionIsReadAsStatedNotStatedOrWrong)
{
    Process fusion;
    fusion.id = "p-pbf";
    fusion.name = "Laser powder-bed fusion";
    fusion.kind = "powder-bed-fusion";
    fusion.parameters = {{"buildDirection", {0.0, 0.0, 2.0}}};
    fusion.constraints = {{"minStrutDiameter", 3e-4},
                          {"minWallThickness", 2e-4},
                          {"minSelfSupportingAngle", 0.7854},
                          {"emptiesEnclosedVoids", false},
                          {"materialClasses", {"metal"}},
                          {"dimensionalTolerance", 5e-5},
                          {"source", "the machine's design guide (illustrative)"}};
    const ProcessDescription d = describeProcess(fusion);
    EXPECT_EQ(d.category, "additive");
    EXPECT_EQ(d.stated.size(), 6u);
    EXPECT_EQ(d.source, "the machine's design guide (illustrative)");
    EXPECT_NEAR(d.buildDirection[2].get<double>(), 1.0, 1e-12);  // a unit vector
    // What its kind would have it state and it does not: not assessed, never assumed.
    const std::set<std::string> missing(d.notStated.begin(), d.notStated.end());
    EXPECT_TRUE(missing.count("maxBridgeLength"));
    EXPECT_TRUE(missing.count("supportsAllowed"));
    EXPECT_FALSE(missing.count("minStrutDiameter"));
    EXPECT_FALSE(hasCode(d.issues, "bad-process-constraint", "error"));

    // Wrong: a negative size, a flag that is a number, an angle beyond a right angle, a key that
    // is no constraint (a typing error would otherwise never be checked), a zero build direction.
    Process bad = fusion;
    bad.constraints["minStrutDiameter"] = -1e-4;
    bad.constraints["emptiesEnclosedVoids"] = 1;
    bad.constraints["minSelfSupportingAngle"] = 2.0;
    bad.constraints["minStrutDiametre"] = 3e-4;
    bad.parameters["buildDirection"] = {0.0, 0.0, 0.0};
    const ProcessDescription b = describeProcess(bad);
    int wrong = 0;
    for (const auto& i : b.issues)
        wrong += i.code == "bad-process-constraint";
    EXPECT_EQ(wrong, 3);
    EXPECT_TRUE(hasCode(b.issues, "unknown-process-constraint", "warning"));
    EXPECT_TRUE(hasCode(b.issues, "bad-build-direction", "error"));
    EXPECT_FALSE(buildDirectionOf(bad));
    // A description without a source says so.
    Process bare = fusion;
    bare.constraints.erase("source");
    EXPECT_TRUE(hasCode(describeProcess(bare).issues, "process-without-source", "info"));

    // In an architecture the errors are the validation's, and the examples stay valid.
    auto project = example("c-thermal-barrier.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-tbc");
    EXPECT_FALSE(hasErrors(validate(a, project.get())));
    a.processes.push_back(bad);
    EXPECT_TRUE(hasCode(validate(a, project.get()), "bad-process-constraint", "error"));
    a.processes.back() = fusion;
    EXPECT_FALSE(hasErrors(validate(a, project.get())));
}

TEST(MatterProcesses, ProcessMetadataIsKeptApartFromSimulatedOutcomes)
{
    // The sol-gel film of the energy-converter example is made at 923 K on a metal substrate.
    auto converter = example("b-energy-converter.resonant");
    ASSERT_TRUE(converter);
    const Architecture film = architecture(*converter, "arch-film");
    const json state = coupling::processInducedState(film, converter->materials);
    json stress, distortion;
    for (const json& e : state["effects"]) {
        if (e["effect"] == "residual-stress" && e["basis"] == "simulated" && (stress.is_null() || std::abs(e["value"].get<double>()) > std::abs(stress["value"].get<double>())))
            stress = e;
        if (e["effect"] == "thermal-distortion" && e["basis"] == "simulated")
            distortion = e;
    }
    // The mismatch stress and the curvature are simulated, and name their model.
    ASSERT_FALSE(stress.is_null());
    EXPECT_GT(std::abs(stress["value"].get<double>()), 1e7);
    EXPECT_NE(stress["model"].get<std::string>().find("lamination theory"), std::string::npos);
    ASSERT_FALSE(distortion.is_null());
    EXPECT_NE(distortion["value"].get<double>(), 0.0);
    EXPECT_NEAR(distortion["processTemperature"].get<double>(), 923.0, 1e-9);
    // The simulated stress is the one the manufacturing check uses: one source, not two.
    bool same = false;
    for (const json& rs : coupling::processResidualStresses(film, converter->materials))
        same = same || (rs.contains("stress") && rs["stress"] == stress["value"]);
    EXPECT_TRUE(same);
    EXPECT_GE(state["counts"]["simulated"].get<int>(), 2);
    EXPECT_NE(state["note"].get<std::string>().find("no process simulation"), std::string::npos);
    EXPECT_EQ(state["processes"].size(), film.processes.size());
    // The repeatability a process states is metadata about what it makes.
    bool variation = false;
    for (const json& e : state["effects"])
        if (e["effect"] == "property-variation") {
            variation = true;
            EXPECT_EQ(e["basis"], "metadata");
        }
    EXPECT_TRUE(variation);

    // The thermal barrier's spray processes state no temperature: its distortion is not known,
    // and that is what the report says. A porosity is never simulated.
    auto project = example("c-thermal-barrier.resonant");
    ASSERT_TRUE(project);
    Architecture a = architecture(*project, "arch-tbc");
    const json barrier = coupling::processInducedState(a, project->materials);
    bool unknownDistortion = false;
    for (const json& e : barrier["effects"]) {
        if (e["effect"] == "thermal-distortion") {
            unknownDistortion = e["basis"] == "not known";
        }
        if (e["effect"] == "porosity") {
            EXPECT_NE(e["basis"], "simulated");
        }
    }
    EXPECT_TRUE(unknownDistortion);
    EXPECT_GE(barrier["counts"]["notKnown"].get<int>(), 2);  // the distortion, and the porosity the sprays leave

    // A stated porosity of the top coat is metadata with its provenance; a measured one is measured.
    Microstructure sprayed;
    SourcedValue porosity;
    porosity.value = 0.12;
    porosity.provenance = "manufacturer";
    porosity.source = "the powder supplier's data sheet (illustrative)";
    sprayed.porosity = porosity;
    a.region("topcoat")->microstructure = sprayed;
    auto basisOf = [&](const Architecture& arch) {
        const json report = coupling::processInducedState(arch, project->materials);  // bound first: its effects are read below
        for (const json& e : report["effects"])
            if (e["effect"] == "porosity" && e["element"] == "topcoat")
                return e["basis"].get<std::string>();
        return std::string();
    };
    EXPECT_EQ(basisOf(a), "metadata");
    a.region("topcoat")->microstructure->porosity->provenance = "measured";
    EXPECT_EQ(basisOf(a), "measured");
}
