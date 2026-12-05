#include "simulation/Job.h"
#include "simulation/Simulation.h"

#include <gtest/gtest.h>

#include <atomic>
#include <optional>
#include <stdexcept>
#include <thread>

using namespace resonant;
using namespace std::chrono_literals;

namespace {

// Records every state a job passes through, in order.
struct StateRecorder {
    explicit StateRecorder(JobManager& manager)
    {
        manager.addListener([this](const JobInfo& info) {
            std::lock_guard lock(mutex);
            auto& states = history[info.id.str()];
            if (states.empty() || states.back() != info.state)
                states.push_back(info.state);
            if (info.progress > maxProgress[info.id.str()])
                maxProgress[info.id.str()] = info.progress;
        });
    }
    std::vector<JobState> statesOf(const Id& id)
    {
        std::lock_guard lock(mutex);
        return history[id.str()];
    }
    std::mutex mutex;
    std::map<std::string, std::vector<JobState>> history;
    std::map<std::string, double> maxProgress;
};

class ThrowingJob final : public Job {
public:
    std::string name() const override { return "throwing"; }
    JobEnd run(JobContext&) override { throw std::runtime_error("boom"); }
};

// Runs until cancelled; signals when it has started.
class BlockingJob final : public Job {
public:
    explicit BlockingJob(std::atomic<bool>& started) : started_(started) {}
    std::string name() const override { return "blocking"; }
    JobEnd run(JobContext& context) override
    {
        started_.store(true);
        while (!context.cancelRequested())
            std::this_thread::sleep_for(1ms);
        return JobEnd::cancelled();
    }

private:
    std::atomic<bool>& started_;
};

// Runs for a fixed time under a given name; optionally signals when it has started.
class TimedJob final : public Job {
public:
    TimedJob(std::string name, std::chrono::milliseconds duration, std::atomic<bool>* started = nullptr)
        : name_(std::move(name)), duration_(duration), started_(started)
    {
    }
    std::string name() const override { return name_; }
    JobEnd run(JobContext&) override
    {
        if (started_)
            started_->store(true);
        std::this_thread::sleep_for(duration_);
        return JobEnd::completed("timed job finished; no calculation was performed");
    }

private:
    std::string name_;
    std::chrono::milliseconds duration_;
    std::atomic<bool>* started_;
};

}  // namespace

TEST(Jobs, CompletedJobPassesThroughQueuedRunningCompleted)
{
    JobManager manager;
    StateRecorder recorder(manager);
    const Id id = manager.submit(std::make_shared<DemonstratorJob>(5, 1ms));
    const auto info = manager.wait(id, 5s);
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->state, JobState::Completed);
    EXPECT_DOUBLE_EQ(info->progress, 1.0);
    EXPECT_GT(info->elapsedSeconds, 0.0);
    EXPECT_NE(info->message.find("no calculation"), std::string::npos);
    EXPECT_EQ(recorder.statesOf(id), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Completed}));
    EXPECT_FALSE(manager.hasUnfinishedJobs());
}

TEST(Jobs, FailureAndExceptionsEndInFailedWithAMessage)
{
    JobManager manager;
    const Id failing = manager.submit(std::make_shared<DemonstratorJob>(2, 1ms, true));
    const Id throwing = manager.submit(std::make_shared<ThrowingJob>());

    const auto failed = manager.wait(failing, 5s);
    ASSERT_TRUE(failed.has_value());
    EXPECT_EQ(failed->state, JobState::Failed);
    EXPECT_FALSE(failed->message.empty());

    const auto thrown = manager.wait(throwing, 5s);
    ASSERT_TRUE(thrown.has_value());
    EXPECT_EQ(thrown->state, JobState::Failed);
    EXPECT_NE(thrown->message.find("boom"), std::string::npos);
}

TEST(Jobs, RunningJobIsCancelledPromptly)
{
    JobManager manager;
    StateRecorder recorder(manager);
    std::atomic<bool> started{false};
    const Id id = manager.submit(std::make_shared<BlockingJob>(started));
    while (!started.load())
        std::this_thread::sleep_for(1ms);
    EXPECT_EQ(manager.info(id)->state, JobState::Running);

    EXPECT_TRUE(manager.cancel(id));
    const auto info = manager.wait(id, 5s);
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->state, JobState::Cancelled);
    EXPECT_EQ(recorder.statesOf(id), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Cancelled}));
    EXPECT_FALSE(manager.cancel(id));  // already finished
}

// --- Notification order and wait() (REQ-CHAT-20261128-003) ------------------
//
// RunningJobIsCancelledPromptly was flaky because wait() returned as soon as the
// job's state changed, before the listeners were told: under load the test read
// the recorder in between. These tests hold a listener on purpose, so they fail
// every time against that defect rather than now and then.

TEST(Jobs, WaitReturnsOnlyAfterTheListenersWereToldTheJobFinished)
{
    JobManager manager;
    std::atomic<bool> listenerEntered{false};
    std::atomic<bool> listenerDone{false};
    manager.addListener([&](const JobInfo& info) {
        if (!isFinished(info.state))
            return;
        listenerEntered.store(true);
        std::this_thread::sleep_for(200ms);  // a slow listener, still being told
        listenerDone.store(true);
    });
    const Id id = manager.submit(std::make_shared<DemonstratorJob>(1, 1ms));
    while (!listenerEntered.load())
        std::this_thread::sleep_for(1ms);
    EXPECT_EQ(manager.info(id)->state, JobState::Completed);  // the state itself is visible at once

    const auto info = manager.wait(id, 5s);
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->state, JobState::Completed);
    EXPECT_TRUE(listenerDone.load()) << "wait() returned while a listener was still being told";
}

TEST(Jobs, ListenersHearEachJobsStatesInTheOrderTheyHappened)
{
    JobManager manager(1);
    // Registered before the recorder, so the recorder hears "queued" only after the delay.
    manager.addListener([](const JobInfo& info) {
        if (info.name == "second" && info.state == JobState::Queued)
            std::this_thread::sleep_for(200ms);
    });
    StateRecorder recorder(manager);

    std::atomic<bool> firstStarted{false};
    const Id first = manager.submit(std::make_shared<TimedJob>("first", 50ms, &firstStarted));
    while (!firstStarted.load())
        std::this_thread::sleep_for(1ms);
    // While "second"'s queued notification is held, the worker finishes "first" and
    // takes "second" without being woken: before the fix it announced "running" first.
    const Id second = manager.submit(std::make_shared<TimedJob>("second", 1ms));

    ASSERT_TRUE(manager.wait(second, 5s).has_value());
    ASSERT_TRUE(manager.wait(first, 5s).has_value());
    EXPECT_EQ(recorder.statesOf(second), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Completed}));
    EXPECT_EQ(recorder.statesOf(first), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Completed}));
}

TEST(Jobs, CancellationIsAnnouncedBeforeWaitReturnsEveryTime)
{
    // The flaky scenario, repeated: each round must see the full history.
    JobManager manager;
    StateRecorder recorder(manager);
    for (int round = 0; round < 50; ++round) {
        std::atomic<bool> started{false};
        const Id id = manager.submit(std::make_shared<BlockingJob>(started));
        while (!started.load())
            std::this_thread::sleep_for(1ms);
        ASSERT_TRUE(manager.cancel(id));
        const auto info = manager.wait(id, 5s);
        ASSERT_TRUE(info.has_value());
        ASSERT_EQ(info->state, JobState::Cancelled);
        ASSERT_EQ(recorder.statesOf(id), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Cancelled}))
            << "round " << round;
    }
}

TEST(Jobs, AListenerMaySubmitAJobAndAFailingListenerStopsNothing)
{
    JobManager manager;
    std::mutex mutex;
    std::optional<Id> followUp;
    manager.addListener([](const JobInfo&) { throw std::runtime_error("listener failure"); });
    manager.addListener([&](const JobInfo& info) {
        if (info.name == "first" && info.state == JobState::Completed) {
            const Id id = manager.submit(std::make_shared<TimedJob>("follow-up", 1ms));  // re-entrant
            std::lock_guard lock(mutex);
            followUp = id;
        }
    });
    StateRecorder recorder(manager);

    const Id first = manager.submit(std::make_shared<TimedJob>("first", 1ms));
    ASSERT_TRUE(manager.wait(first, 5s).has_value());
    std::optional<Id> next;
    {
        std::lock_guard lock(mutex);
        next = followUp;
    }
    ASSERT_TRUE(next.has_value()) << "the follow-up is submitted before wait(first) returns";
    const auto info = manager.wait(*next, 5s);
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->state, JobState::Completed);
    EXPECT_EQ(recorder.statesOf(*next), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Completed}));
}

// --- Removing a listener (REQ-CRASH-20261130-001) ----------------------------
//
// The core tests aborted now and then under load with a corrupted heap: a
// Session removed its listener and was destroyed while a worker thread was
// still inside that listener for the job's final notification (the finished
// state is visible, and hasUnfinishedJobs() false, before the listeners are
// told). removeListener() returned at once, so the worker wrote into freed
// memory. The first two tests hold a listener inside its call on purpose, so
// they fail every time against that defect rather than now and then; the third
// checks that the fix does not make a listener wait for itself.

TEST(Jobs, RemovingAListenerWaitsForACallInProgressOnAnotherThread)
{
    JobManager manager;
    std::atomic<bool> entered{false};
    std::atomic<bool> inside{false};
    const int handle = manager.addListener([&](const JobInfo& info) {
        if (!isFinished(info.state))
            return;
        inside.store(true);
        entered.store(true);
        std::this_thread::sleep_for(200ms);  // a worker still telling its listener, as under load
        inside.store(false);
    });
    const Id id = manager.submit(std::make_shared<DemonstratorJob>(1, 1ms));
    while (!entered.load())
        std::this_thread::sleep_for(1ms);
    EXPECT_FALSE(manager.hasUnfinishedJobs());  // what a host polls before it tears its listener down

    manager.removeListener(handle);
    EXPECT_FALSE(inside.load()) << "removeListener() returned while the listener was still being called";
    ASSERT_TRUE(manager.wait(id, 5s).has_value());
}

TEST(Jobs, AListenerRemovedDuringADeliveryIsNotCalledAgain)
{
    JobManager manager;
    std::atomic<bool> entered{false};
    std::atomic<bool> removed{false};
    manager.addListener([&](const JobInfo& info) {
        if (!isFinished(info.state))
            return;
        entered.store(true);
        // Held until the second listener is removed, so the order does not depend on the load.
        const auto until = std::chrono::steady_clock::now() + 5s;
        while (!removed.load() && std::chrono::steady_clock::now() < until)
            std::this_thread::sleep_for(1ms);
    });
    std::atomic<int> finishedCalls{0};
    const int later = manager.addListener([&](const JobInfo& info) {
        if (isFinished(info.state))
            ++finishedCalls;
    });
    const Id id = manager.submit(std::make_shared<DemonstratorJob>(1, 1ms));
    while (!entered.load())
        std::this_thread::sleep_for(1ms);
    // The first listener is being told the job finished; the second has not been called yet.
    manager.removeListener(later);
    removed.store(true);
    ASSERT_TRUE(manager.wait(id, 5s).has_value());
    EXPECT_EQ(finishedCalls.load(), 0) << "a listener was called after removeListener() returned";
}

TEST(Jobs, AListenerMayRemoveItselfWhileItIsBeingCalled)
{
    JobManager manager;
    std::atomic<int> handle{0};
    std::atomic<int> calls{0};
    handle.store(manager.addListener([&](const JobInfo& info) {
        ++calls;
        if (isFinished(info.state))
            manager.removeListener(handle.load());  // on the delivering thread: must not wait for itself
    }));
    StateRecorder recorder(manager);
    const Id first = manager.submit(std::make_shared<TimedJob>("first", 1ms));
    const auto info = manager.wait(first, 5s);
    ASSERT_TRUE(info.has_value());
    EXPECT_EQ(info->state, JobState::Completed);
    const int afterFirst = calls.load();
    EXPECT_EQ(afterFirst, 3);  // queued, running, completed

    const Id second = manager.submit(std::make_shared<TimedJob>("second", 1ms));
    ASSERT_TRUE(manager.wait(second, 5s).has_value());
    EXPECT_EQ(calls.load(), afterFirst);
    EXPECT_EQ(recorder.statesOf(second), (std::vector<JobState>{JobState::Queued, JobState::Running, JobState::Completed}));
}

TEST(Jobs, QueuedJobIsCancelledWithoutRunning)
{
    JobManager manager(1);
    StateRecorder recorder(manager);
    std::atomic<bool> started{false};
    const Id blocker = manager.submit(std::make_shared<BlockingJob>(started));
    while (!started.load())
        std::this_thread::sleep_for(1ms);

    std::atomic<bool> secondStarted{false};
    const Id queued = manager.submit(std::make_shared<BlockingJob>(secondStarted));
    EXPECT_EQ(manager.info(queued)->state, JobState::Queued);
    EXPECT_TRUE(manager.cancel(queued));
    EXPECT_EQ(manager.info(queued)->state, JobState::Cancelled);
    EXPECT_FALSE(secondStarted.load());
    EXPECT_EQ(recorder.statesOf(queued), (std::vector<JobState>{JobState::Queued, JobState::Cancelled}));

    EXPECT_TRUE(manager.cancel(blocker));
    EXPECT_EQ(manager.wait(blocker, 5s)->state, JobState::Cancelled);
}

TEST(Jobs, ProgressIsReportedAndJobsRunInSubmissionOrder)
{
    JobManager manager(1);
    StateRecorder recorder(manager);
    const Id first = manager.submit(std::make_shared<DemonstratorJob>(4, 1ms));
    const Id second = manager.submit(std::make_shared<DemonstratorJob>(4, 1ms));
    ASSERT_EQ(manager.wait(second, 5s)->state, JobState::Completed);
    EXPECT_EQ(manager.info(first)->state, JobState::Completed);
    EXPECT_DOUBLE_EQ(recorder.maxProgress[first.str()], 1.0);

    const auto jobs = manager.jobs();
    ASSERT_EQ(jobs.size(), 2u);
    EXPECT_EQ(jobs[0].id, first);
    EXPECT_EQ(jobs[1].id, second);
}

TEST(Jobs, DestroyingTheManagerStopsRunningJobs)
{
    std::atomic<bool> started{false};
    {
        JobManager manager;
        manager.submit(std::make_shared<BlockingJob>(started));
        while (!started.load())
            std::this_thread::sleep_for(1ms);
    }  // must not hang
    SUCCEED();
}

TEST(Jobs, UnknownJobIsReported)
{
    JobManager manager;
    EXPECT_FALSE(manager.info(Id("nope")).has_value());
    EXPECT_FALSE(manager.cancel(Id("nope")));
    EXPECT_FALSE(manager.wait(Id("nope"), 10ms).has_value());
}

TEST(Simulation, ConfigurationAndMetadataSerialize)
{
    SimulationConfig config;
    config.id = Id("sim-1");
    config.name = "Config";
    config.domain = PhysicsDomain::Acoustic;
    config.solverId = "demo";
    config.parameters = {{"n", 3}};
    const auto json = toJson(config);
    EXPECT_EQ(json["id"], "sim-1");
    EXPECT_EQ(json["domain"], "acoustic");
    EXPECT_EQ(json["parameters"]["n"], 3);

    ResultMetadata metadata;
    metadata.simulationId = config.id;
    metadata.solverId = "demo";
    metadata.assumptions = {"free field"};
    EXPECT_EQ(toJson(metadata)["assumptions"][0], "free field");
}
