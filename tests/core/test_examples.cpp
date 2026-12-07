// Every project under examples/ must load in the current version and hold
// something: scene objects, experiments, or Matter Fabricator Studio experiments
// (examples/fabricator/demo-w.resonant has no scene objects: Demo W shows its runs).
#include "project/ProjectSerializer.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

using namespace resonant;

TEST(Examples, EveryExampleProjectLoads)
{
    const std::filesystem::path root = std::filesystem::path(RESONANT_SOURCE_DIR) / "examples";
    ASSERT_TRUE(std::filesystem::exists(root)) << root;
    int count = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (entry.path().extension() != std::string(".") + kProjectFileExtension)
            continue;
        ++count;
        auto loaded = loadProjectFile(entry.path());
        ASSERT_TRUE(loaded.ok()) << entry.path() << ": " << loaded.message();
        EXPECT_TRUE(loaded.value().warnings.empty()) << entry.path();
        // Not empty: scene objects, or experiments (examples/experiments holds experiment definitions;
        // the Matter Fabricator Studio keeps its own in the extension matterFabricator).
        const auto& project = *loaded.value().project;
        auto holdsExperiments = [&](const char* extension) {
            return project.extensions.contains(extension) &&
                   !project.extensions[extension].value("experiments", nlohmann::json::array()).empty();
        };
        const bool hasExperiments = holdsExperiments("experiments") || holdsExperiments("matterFabricator");
        // Or optics scenes: examples/optics/sculpting-light.resonant keeps the eight configurations of the
        // Optical Engineering workspace (REQ-CHAT-20261206-007).
        const bool hasOpticsScenes = project.extensions.contains("optics") &&
                                     !project.extensions["optics"].value("scenes", nlohmann::json::object()).empty();
        EXPECT_TRUE(project.scene.objectCount() > 0u || hasExperiments || hasOpticsScenes) << entry.path();
        // Saving what was loaded reproduces the file's content.
        EXPECT_EQ(serializeProject(*loaded.value().project)["scene"],
                  nlohmann::json::parse(std::ifstream(entry.path()))["scene"])
            << entry.path();
    }
    EXPECT_GT(count, 0);
}
