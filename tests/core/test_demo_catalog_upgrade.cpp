// Demonstrations A-H upgraded to the new presentation system (REQ-CHAT-20261128-047, RES-DEMO-009):
// each gives its whole definition with numerical checks against independent references; its
// camera moves are eased shots (a pose kept only where it repeats the initial view); Demo B
// compares its two fields with the visualization choreography; Demo G calibrates on one dataset
// and validates on another, never on the calibration's own.
#include "demo/Demo.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <set>

using namespace resonant::demo;
using json = nlohmann::json;

namespace {

const std::filesystem::path kSource = RESONANT_SOURCE_DIR;
const std::vector<std::string> kFirstEight = {"demo-a-overview",    "demo-b-acoustic-focusing", "demo-c-passive-focusing",         "demo-d-mechanical-resonance",
                                              "demo-e-rf-antennas", "demo-f-inverse-design",    "demo-g-experimental-correlation", "demo-h-python-automation"};

bool isShot(const json& p)
{
    for (const char* key : {"op", "seconds", "keys", "path", "through", "targets", "bookmark", "object", "region", "feature"})
        if (p.contains(key))
            return true;
    return false;
}

}  // namespace

TEST(DemoCatalogUpgrade, TheFirstEightGiveTheirWholeDefinitionWithChecksAgainstIndependentReferences)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    ASSERT_TRUE(library.errors.empty()) << library.errors.front();
    for (const std::string& id : kFirstEight) {
        SCOPED_TRACE(id);
        const LoadedDemo* d = library.find(id);
        ASSERT_NE(d, nullptr);
        const DemoProfile& p = d->profile;
        EXPECT_GE(std::stoi(p.profileVersion), 2);  // upgraded: the demonstration's own revision went up (G again for REQ-CHAT-20261204-007)
        EXPECT_FALSE(p.objective.empty());
        EXPECT_GE(p.learningObjectives.size(), 3u);
        EXPECT_FALSE(p.capabilities.empty());  // and every calculation of the sequence is declared (checkDefinition on load)
        EXPECT_FALSE(p.simulation.empty());
        EXPECT_FALSE(p.geometry.empty());
        EXPECT_FALSE(p.materials.empty());
        EXPECT_GT(p.budgetSeconds, 0.0);
        EXPECT_FALSE(p.exportConfig.empty());
        // Every demonstration checks a number it computes, against a reference stated in words.
        ASSERT_FALSE(p.verification.empty());
        for (const VerificationCriterion& c : p.verification) {
            EXPECT_NE(c.description.find("against"), std::string::npos) << c.id << ": " << c.description;
            EXPECT_FALSE(c.unit.empty()) << c.id;
        }
        // Camera moves are eased shots; a pose is kept only where it repeats the profile's initial view.
        for (const DemoStep& s : d->sequence.steps)
            if (s.action == "camera" && !isShot(s.params)) {
                json pose = s.params;
                EXPECT_EQ(pose, p.camera) << s.id << ": an instant cut";
            }
    }
}

TEST(DemoCatalogUpgrade, DemonstrationBComparesItsTwoFieldsWithTheVisualizationChoreography)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    const LoadedDemo* b = library.find("demo-b-acoustic-focusing");
    ASSERT_NE(b, nullptr);
    std::set<std::string> kept, states;
    bool compared = false;
    for (const DemoStep& s : b->sequence.steps) {
        if (s.action != "layers")
            continue;
        const std::string op = s.params.value("op", std::string());
        if (op == "import")
            kept.insert(s.params.value("as", std::string()));
        if (op == "save-state")
            states.insert(s.params.value("name", std::string()));
        if (op == "compare") {
            compared = true;
            EXPECT_TRUE(states.count(s.params.value("from", std::string())));
            EXPECT_TRUE(states.count(s.params.value("to", std::string())));
        }
    }
    EXPECT_EQ(kept, (std::set<std::string>{"in-phase", "focused"}));  // each run kept under its own name
    EXPECT_TRUE(compared);
    // The steps the reproducibility test reads are still there.
    for (const char* id : {"uniform", "focused"})
        EXPECT_TRUE(std::any_of(b->sequence.steps.begin(), b->sequence.steps.end(), [&](const DemoStep& s) { return s.id == id; })) << id;
}

TEST(DemoCatalogUpgrade, DemonstrationGValidatesOnADatasetTheCalibrationDidNotUse)
{
    const DemoLibrary library = loadDemoLibrary(kSource);
    const LoadedDemo* g = library.find("demo-g-experimental-correlation");
    ASSERT_NE(g, nullptr);
    std::set<std::string> calibration, validation;
    int calibrate = -1, validate = -1, index = 0;
    for (const DemoStep& s : g->sequence.steps) {
        const std::string what = s.params.value("what", std::string());
        if (what == "laboratory.import")
            (s.params.value("role", std::string()) == "calibration" ? calibration : validation).insert(s.params.value("file", std::string()));
        if (what == "laboratory.calibrate")
            calibrate = index;
        if (what == "laboratory.validate")
            validate = index;
        ++index;
    }
    ASSERT_EQ(calibration.size(), 1u);
    ASSERT_EQ(validation.size(), 1u);
    EXPECT_NE(*calibration.begin(), *validation.begin());  // never the calibration's own data
    ASSERT_GE(calibrate, 0);
    EXPECT_GT(validate, calibrate);
    // The data say what they are: synthetic, in the profile and in every caption of the laboratory's steps.
    for (const DatasetReference& d : g->profile.datasets)
        EXPECT_EQ(d.origin, "synthetic") << d.file;
    for (const DemoStep& s : g->sequence.steps)
        if (s.params.value("what", std::string()).rfind("laboratory.", 0) == 0) {
            EXPECT_EQ(s.provenance, "synthetic") << s.id;
            EXPECT_NE(s.caption.find("not a measurement"), std::string::npos) << s.id;
        }
    // Still partial, and it says why: the dipole's own file is compared, not calibrated.
    EXPECT_EQ(g->profile.status, "partial");
    EXPECT_FALSE(g->profile.remaining.empty());
}
