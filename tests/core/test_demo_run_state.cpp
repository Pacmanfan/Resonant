// The explicit states of a demonstration run, their transitions, the run modes and the operations
// of a step (REQ-CHAT-20261128-035, RES-DEMO-023, ADR-000297).
#include "demo/RunState.h"

#include <gtest/gtest.h>

using namespace resonant::demo;

TEST(DemoRunState, TheStatesHaveStableNamesAndTheTransitionsAreTheOnlyOnesAllowed)
{
    using S = DemoState;
    ASSERT_EQ(demoStates().size(), 10u);
    for (S s : demoStates())
        EXPECT_EQ(demoStateFromString(toString(s)), s) << toString(s);
    EXPECT_FALSE(demoStateFromString("idle").has_value());
    // The path of an attended run, a recording, a pause and the three ends.
    const std::vector<std::pair<S, S>> allowed = {
        {S::NotStarted, S::Initializing}, {S::Initializing, S::Ready},       {S::Ready, S::Running},
        {S::Ready, S::Recording},         {S::Running, S::WaitingForPresenter}, {S::WaitingForPresenter, S::Running},
        {S::Running, S::Paused},          {S::Paused, S::Running},           {S::Recording, S::Paused},
        {S::Paused, S::Recording},        {S::Running, S::Completed},        {S::Recording, S::Completed},
        {S::Running, S::Failed},          {S::Paused, S::Cancelled},         {S::WaitingForPresenter, S::Cancelled},
        {S::Initializing, S::Failed},     {S::Completed, S::Initializing},   {S::Failed, S::Initializing},
        {S::Cancelled, S::Initializing},
    };
    for (const auto& [from, to] : allowed)
        EXPECT_TRUE(canTransition(from, to)) << toString(from) << " -> " << toString(to);
    const std::vector<std::pair<S, S>> refused = {
        {S::NotStarted, S::Running},     {S::NotStarted, S::Completed}, {S::Initializing, S::Running},
        {S::Ready, S::WaitingForPresenter}, {S::Completed, S::Running},  {S::Failed, S::Completed},
        {S::Cancelled, S::Paused},       {S::Running, S::Ready},        {S::Running, S::Recording},
        {S::Recording, S::Running},      {S::Running, S::Running},      {S::WaitingForPresenter, S::Completed},
    };
    for (const auto& [from, to] : refused)
        EXPECT_FALSE(canTransition(from, to)) << toString(from) << " -> " << toString(to);
    for (S s : demoStates())
        EXPECT_EQ(isTerminal(s), s == S::Completed || s == S::Failed || s == S::Cancelled);
}

TEST(DemoRunState, TheRunModeFollowsHowTheRunIsExecuted)
{
    EXPECT_EQ(runModeOf(false, false, false, false), RunMode::Unattended);
    EXPECT_EQ(runModeOf(true, false, false, false), RunMode::Interactive);
    EXPECT_EQ(runModeOf(true, true, false, false), RunMode::Presenter);
    EXPECT_EQ(runModeOf(false, false, true, false), RunMode::Recording);
    EXPECT_EQ(runModeOf(true, true, true, true), RunMode::Replay);
    EXPECT_EQ(toString(RunMode::Replay), "replay");
}

TEST(DemoRunState, EveryStepSaysWhichOperationsItPerforms)
{
    const auto step = [](const std::string& action, nlohmann::json params = nlohmann::json::object()) {
        DemoStep s;
        s.id = action;
        s.action = action;
        s.params = std::move(params);
        return s;
    };
    for (const std::string& a : stepActions()) {
        const std::string kind = primaryKind(step(a));
        EXPECT_NE(std::find(stepKinds().begin(), stepKinds().end(), kind), stepKinds().end()) << a << " -> " << kind;
    }
    EXPECT_EQ(primaryKind(step("run", {{"what", "mechanics.modal"}})), "scientific");
    EXPECT_EQ(primaryKind(step("camera")), "camera");
    EXPECT_EQ(primaryKind(step("visualization")), "visualization");
    EXPECT_EQ(primaryKind(step("select")), "data");
    EXPECT_EQ(primaryKind(step("verify")), "verification");
    EXPECT_EQ(primaryKind(step("capture")), "screenshot");
    EXPECT_EQ(primaryKind(step("marker")), "marker");
    EXPECT_EQ(primaryKind(step("wait")), "wait");
    EXPECT_EQ(primaryKind(step("animate", {{"op", "prepare"}})), "scientific");
    EXPECT_EQ(primaryKind(step("bell", {{"op", "play"}})), "visualization");
    EXPECT_EQ(primaryKind(step("bell", {{"op", "export"}})), "data");
    DemoStep rich = step("run", {{"what", "acoustics.field"}});
    rich.annotations.push_back({0.5, 0.5, "the focus", "viewport"});
    rich.narration.text = "The field is calculated.";
    rich.expect = {{"acousticResults", 1}};
    rich.screenshot = "field.png";
    EXPECT_EQ(stepOperations(rich), (std::vector<std::string>{"scientific", "wait", "annotation", "text", "verification", "screenshot"}));
    EXPECT_EQ(stepOperations(step("camera")), (std::vector<std::string>{"camera"}));
}

TEST(DemoRunState, AScientificStepNeverLetsARunGoOnAfterItFailed)
{
    const auto sequence = [](const std::string& action, nlohmann::json params, nlohmann::json expect = nlohmann::json::object()) {
        DemoSequence s;
        s.id = "x";
        DemoStep step;
        step.id = "s";
        step.action = action;
        step.params = std::move(params);
        step.expect = std::move(expect);
        step.onFailure = FailureBehaviour::Continue;
        s.steps = {step};
        return s;
    };
    // Calculations and checks: refused, with the reason.
    for (const auto& [action, params] : std::vector<std::pair<std::string, nlohmann::json>>{
             {"run", {{"what", "mechanics.modal"}}}, {"workflow", {{"id", "w"}}}, {"python", {{"code", "1"}}}, {"verify", {{"step", "a"}}},
             {"expect", nlohmann::json::object()}, {"animate", {{"op", "prepare"}}}, {"bell", {{"op", "sound"}}}, {"an-action-added-later", {}}}) {
        const resonant::Status st = checkFailureBehaviour(sequence(action, params));
        EXPECT_FALSE(st.ok()) << action;
        EXPECT_NE(st.message().find("onFailure 'continue' is not allowed"), std::string::npos) << st.message();
    }
    EXPECT_FALSE(checkFailureBehaviour(sequence("select", {{"object", "o"}}, {{"object", "o"}})).ok()) << "a step with checks";
    // A view, a camera move, a screenshot, a selection or a marker may continue.
    for (const std::string action : {"camera", "visualization", "show", "capture", "select", "marker", "workspace", "layers"})
        EXPECT_TRUE(checkFailureBehaviour(sequence(action, nlohmann::json::object())).ok()) << action;
    DemoSequence stops = sequence("run", {{"what", "acoustics.field"}});
    stops.steps[0].onFailure = FailureBehaviour::Stop;
    EXPECT_TRUE(checkFailureBehaviour(stops).ok());
}
