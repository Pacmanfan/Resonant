// Background jobs. A Job is a long calculation run on a worker thread of a
// JobManager, so the user interface stays responsive. A job moves through
//
//     Queued -> Running -> Completed | Failed | Cancelled
//     Queued -> Cancelled                       (cancelled before it started)
//
// reports progress, and is asked to stop through its JobContext.
#pragma once

#include "foundation/Id.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace resonant {

enum class JobState { Queued, Running, Completed, Failed, Cancelled };

std::string_view toString(JobState state);
bool isFinished(JobState state);

class JobContext {
public:
    virtual ~JobContext() = default;
    // True once cancellation was requested. A job checks this regularly and
    // returns JobEnd::Cancelled promptly.
    virtual bool cancelRequested() const = 0;
    // fraction in [0, 1]; message is optional status text.
    virtual void reportProgress(double fraction, std::string_view message = {}) = 0;
};

struct JobEnd {
    enum class Kind { Completed, Failed, Cancelled };
    Kind kind = Kind::Completed;
    std::string message;

    static JobEnd completed(std::string message = {}) { return {Kind::Completed, std::move(message)}; }
    static JobEnd failed(std::string message) { return {Kind::Failed, std::move(message)}; }
    static JobEnd cancelled() { return {Kind::Cancelled, "cancelled"}; }
};

class Job {
public:
    virtual ~Job() = default;
    virtual std::string name() const = 0;
    // Runs on a worker thread. An exception that escapes is recorded as a
    // failure with its message.
    virtual JobEnd run(JobContext& context) = 0;
};

struct JobInfo {
    Id id;
    std::string name;
    JobState state = JobState::Queued;
    double progress = 0.0;
    std::string message;
    double elapsedSeconds = 0.0;  // running time so far, or total once finished
};

class JobManager {
public:
    // Called whenever a job's state, progress or message changes, one call at
    // a time and in the order the changes happened: every job's "queued"
    // before its "running" before its final state. It runs on the thread
    // that caused the change (usually a worker thread), or, when another
    // thread is delivering notifications at that moment, on that thread
    // after the earlier ones; a user interface must forward it to its own
    // thread. A listener may submit and cancel jobs; it must not wait() for
    // one, since the job's final notification is delivered after it returns.
    using Listener = std::function<void(const JobInfo&)>;

    explicit JobManager(unsigned workerCount = 1);
    ~JobManager();  // cancels everything and joins the workers
    JobManager(const JobManager&) = delete;
    JobManager& operator=(const JobManager&) = delete;

    Id submit(std::shared_ptr<Job> job);

    // Requests cancellation. A queued job is cancelled at once; a running
    // job when it next checks. Returns false for an unknown or finished job.
    bool cancel(const Id& id);

    std::optional<JobInfo> info(const Id& id) const;
    std::vector<JobInfo> jobs() const;  // in submission order
    bool hasUnfinishedJobs() const;

    // Blocks until the job is finished and every listener has been told so
    // (or the timeout passes). Returns the job's information, or nullopt for
    // an unknown job.
    std::optional<JobInfo> wait(const Id& id, std::chrono::milliseconds timeout = std::chrono::milliseconds::max());

    int addListener(Listener listener);
    // After it returns the listener is never called again, so whatever it uses may
    // be destroyed: a call in progress on another thread is waited for
    // (REQ-CRASH-20261130-001). A listener may remove itself, or another one, from
    // inside its call; that returns at once. Do not remove a listener while
    // holding a lock that the listener takes.
    void removeListener(int handle);

private:
    struct Entry;
    class Context;

    // A change for the listeners, recorded under mutex_ in the order changes happen.
    struct Notification {
        JobInfo info;
        std::shared_ptr<Entry> entry;
    };

    void workerLoop();
    void notifyLocked(const std::shared_ptr<Entry>& entry);  // mutex_ held
    void deliver();  // delivers recorded notifications in order; mutex_ not held
    static JobInfo snapshot(const Entry& entry);

    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::condition_variable finished_;
    std::vector<std::shared_ptr<Entry>> entries_;
    std::deque<std::shared_ptr<Entry>> queue_;
    std::vector<std::thread> workers_;
    bool stopping_ = false;
    std::deque<Notification> outbox_;  // guarded by mutex_
    bool delivering_ = false;          // guarded by mutex_: one thread delivers at a time

    std::mutex listenerMutex_;
    std::condition_variable listenerReturned_;
    std::vector<std::pair<int, Listener>> listeners_;
    int nextListener_ = 1;
    int calling_ = 0;                // guarded by listenerMutex_: the listener being called (0: none)
    std::thread::id callingThread_;  // guarded by listenerMutex_: the thread calling it
};

// A job that exercises the job system and nothing else: it waits through a
// number of steps, reporting progress and honouring cancellation. It
// performs no calculation and produces no result; it is not a simulation.
class DemonstratorJob final : public Job {
public:
    DemonstratorJob(int steps, std::chrono::milliseconds stepDuration, bool failAtEnd = false);

    std::string name() const override { return "Job-system demonstrator (no physics)"; }
    JobEnd run(JobContext& context) override;

private:
    int steps_;
    std::chrono::milliseconds stepDuration_;
    bool failAtEnd_;
};

}  // namespace resonant
