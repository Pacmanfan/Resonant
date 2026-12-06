// The guided workflow's six stages and their state, derived from the project
// (REQ-CHAT-20261206-013, RES-LUMA-005, RES-LUMA-006).
//
//   1 Create your target        2 Choose your light          3 Choose the projection
//   4 Choose the optical design 5 Calculate and preview      6 Prepare your physical object
//
// A stage is complete when it holds what it needs and the user has confirmed it (defaults
// count once confirmed). Stage 5 is complete when the project holds a design validated by a
// forward simulation, stage 6 when physical geometry has been exported. The current stage is
// the first one that is not complete; a stage is available when every stage before it is
// complete, so the GUI and automation agree on where a design stands.
#pragma once

#include "LumaProject.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace lumaforge {

struct StageInfo {
    int number = 0;
    std::string id;        // target, light, projection, design, calculate, fabricate
    std::string title;     // "Create your target"
    std::string question;  // "What do you want to create?"
    std::string help;      // one plain sentence
};
const std::vector<StageInfo>& workflowStages();
const StageInfo* findStage(const std::string& id);

// A short explanation of a decision LumaForge made, with optional technical detail and the
// facts it rests on (RES-LUMA-006).
struct Explanation {
    std::string summary;
    std::string detail;
    std::vector<std::string> basis;
    nlohmann::json toJson() const;
};

struct StageStatus {
    int number = 0;
    std::string state;    // complete | current | open (available, not the next to do) | locked
    bool complete = false;
    bool available = false;
    std::string summary;  // what is chosen, in plain words
    std::string missing;  // what the stage still needs (empty when complete)
};

struct WorkflowStatus {
    std::vector<StageStatus> stages;
    int current = 1;       // the first stage that is not complete (7 when all are)
    std::string nextStep;  // a plain sentence: what to do now
    nlohmann::json toJson() const;
};

WorkflowStatus evaluateWorkflow(const LumaProject& project);

// The optical architecture LumaForge recommends for the project, and why (stage 4).
struct Recommendation {
    std::string architecture;
    Explanation why;
};
Recommendation recommendArchitecture(const LumaProject& project);

// Observations about the current configuration that the user should know before a design is
// calculated (a wide source, an extended source over a long distance, a grayscale target), each
// with its explanation. Plain statements of physics, never a substitute for a calculation.
std::vector<Explanation> configurationNotes(const LumaProject& project);

}  // namespace lumaforge
