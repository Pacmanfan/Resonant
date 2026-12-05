#include "simulation/Job.h"

#include "foundation/Log.h"

#include <algorithm>
#include <exception>

namespace resonant {

std::string_view toString(JobState state)
{
    switch (state) {
    case JobState::Queued: return "queued";
    case JobState::Running: return "running";
    case JobState::Completed: return "completed";
    case JobState::Failed: return "failed";
    case JobState::Cancelled: return "cancelled";
    }
    return "queued";
}

bool isFinished(JobState state)
{
    return state == JobState::Completed || state == JobState::Failed || state == JobState::Cancelled;
}

struct JobManager::Entry {
    Id id;
    std::shared_ptr<Job> job;
    std::string name;
    JobState state = JobState::Queued;
    double progress = 0.0;
    std::string message;
    std::atomic<bool> cancelRequested{false};
    std::chrono::steady_clock::time_point started{};
    double elapsedSeconds = 0.0;
    // Set once the listeners have been told the job finished; wait() returns only then.
    bool finishDelivered = false;
};

class JobManager::Context final : public JobContext {
public:
    Context(JobManager& manager, std::shared_ptr<Entry> entry) : manager_(manager), entry_(std::move(entry)) {}

    bool cancelRequested() const override { return entry_->cancelRequested.load(); }

    void reportProgress(double fraction, std::string_view message) override
    {
        {
            std::lock_guard lock(manager_.mutex_);
            entry_->progress = std::clamp(fraction, 0.0, 1.0);
            if (!message.empty())
                entry_->message = std::string(message);
            manager_.notifyLocked(entry_);
        }
        manager_.deliver();
    }

private:
    JobManager& manager_;
    std::shared_ptr<Entry> entry_;
};

JobManager::JobManager(unsigned workerCount)
{
    workerCount = std::max(1u, workerCount);
    workers_.reserve(workerCount);
    for (unsigned i = 0; i < workerCount; ++i)
        workers_.emplace_back([this] { workerLoop(); });
}

JobManager::~JobManager()
{
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
        for (const auto& entry : entries_)
            entry->cancelRequested.store(true);
    }
    wake_.notify_all();
    for (std::thread& worker : workers_)
        worker.join();
}

JobInfo JobManager::snapshot(const Entry& entry)
{
    JobInfo info;
    info.id = entry.id;
    info.name = entry.name;
    info.state = entry.state;
    info.progress = entry.progress;
    info.message = entry.message;
    info.elapsedSeconds = entry.state == JobState::Running
                              ? std::chrono::duration<double>(std::chrono::steady_clock::now() - entry.started).count()
                              : entry.elapsedSeconds;
    return info;
}

Id JobManager::submit(std::shared_ptr<Job> job)
{
    auto entry = std::make_shared<Entry>();
    entry->id = Id::generate();
    entry->name = job->name();
    entry->job = std::move(job);
    {
        // The queued notification is recorded before any worker can see the job, so
        // listeners always hear "queued" before "running".
        std::lock_guard lock(mutex_);
        entries_.push_back(entry);
        queue_.push_back(entry);
        notifyLocked(entry);
    }
    logInfo("simulation", "job queued: " + entry->name);
    wake_.notify_one();
    deliver();
    return entry->id;
}

bool JobManager::cancel(const Id& id)
{
    std::string name;
    bool cancelledWhileQueued = false;
    {
        std::lock_guard lock(mutex_);
        const auto it = std::find_if(entries_.begin(), entries_.end(),
                                     [&](const std::shared_ptr<Entry>& entry) { return entry->id == id; });
        if (it == entries_.end() || isFinished((*it)->state))
            return false;
        (*it)->cancelRequested.store(true);
        if ((*it)->state == JobState::Queued) {
            std::erase(queue_, *it);
            (*it)->state = JobState::Cancelled;
            (*it)->message = "cancelled before it started";
            notifyLocked(*it);
            cancelledWhileQueued = true;
        }
        name = (*it)->name;
    }
    logInfo("simulation", "cancellation requested: " + name);
    if (cancelledWhileQueued)
        deliver();
    return true;
}

std::optional<JobInfo> JobManager::info(const Id& id) const
{
    std::lock_guard lock(mutex_);
    const auto it = std::find_if(entries_.begin(), entries_.end(),
                                 [&](const std::shared_ptr<Entry>& entry) { return entry->id == id; });
    if (it == entries_.end())
        return std::nullopt;
    return snapshot(**it);
}

std::vector<JobInfo> JobManager::jobs() const
{
    std::lock_guard lock(mutex_);
    std::vector<JobInfo> result;
    result.reserve(entries_.size());
    for (const auto& entry : entries_)
        result.push_back(snapshot(*entry));
    return result;
}

bool JobManager::hasUnfinishedJobs() const
{
    std::lock_guard lock(mutex_);
    return std::any_of(entries_.begin(), entries_.end(),
                       [](const std::shared_ptr<Entry>& entry) { return !isFinished(entry->state); });
}

std::optional<JobInfo> JobManager::wait(const Id& id, std::chrono::milliseconds timeout)
{
    std::unique_lock lock(mutex_);
    const auto it = std::find_if(entries_.begin(), entries_.end(),
                                 [&](const std::shared_ptr<Entry>& entry) { return entry->id == id; });
    if (it == entries_.end())
        return std::nullopt;
    const std::shared_ptr<Entry> entry = *it;
    // Finished *and* announced: a caller that returns from wait() can rely on every
    // listener having seen the final state (REQ-CHAT-20261128-003).
    const auto done = [&entry] { return entry->finishDelivered; };
    if (timeout == std::chrono::milliseconds::max())
        finished_.wait(lock, done);
    else
        finished_.wait_for(lock, timeout, done);
    return snapshot(*entry);
}

int JobManager::addListener(Listener listener)
{
    std::lock_guard lock(listenerMutex_);
    const int handle = nextListener_++;
    listeners_.emplace_back(handle, std::move(listener));
    return handle;
}

void JobManager::removeListener(int handle)
{
    std::unique_lock lock(listenerMutex_);
    std::erase_if(listeners_, [handle](const auto& entry) { return entry.first == handle; });
    // A call to it in progress on another thread ends first, so the caller may then destroy
    // what the listener uses (REQ-CRASH-20261130-001). One thread delivers at a time, so
    // there is at most one such call; from inside that call this returns at once.
    listenerReturned_.wait(lock, [&] { return calling_ != handle || callingThread_ == std::this_thread::get_id(); });
}

void JobManager::notifyLocked(const std::shared_ptr<Entry>& entry)
{
    outbox_.push_back({snapshot(*entry), entry});
}

void JobManager::deliver()
{
    {
        std::lock_guard lock(mutex_);
        // Another thread (or this one, further up the stack in a listener) is
        // delivering: it delivers this notification too, after the earlier ones.
        if (delivering_ || outbox_.empty())
            return;
        delivering_ = true;
    }
    for (;;) {
        Notification next;
        {
            std::lock_guard lock(mutex_);
            if (outbox_.empty()) {
                delivering_ = false;
                return;
            }
            next = std::move(outbox_.front());
            outbox_.pop_front();
        }
        std::vector<std::pair<int, Listener>> listeners;
        {
            std::lock_guard lock(listenerMutex_);
            listeners = listeners_;
        }
        for (const auto& [handle, listener] : listeners) {
            {
                // One removed since the copy was taken is not called any more; the one being
                // called is marked, so removeListener() on another thread waits for it.
                std::lock_guard lock(listenerMutex_);
                const int h = handle;
                if (std::none_of(listeners_.begin(), listeners_.end(), [h](const auto& entry) { return entry.first == h; }))
                    continue;
                calling_ = h;
                callingThread_ = std::this_thread::get_id();
            }
            // A failing listener must not stop the others, nor leave waiters blocked.
            try {
                listener(next.info);
            } catch (const std::exception& error) {
                logError("simulation", std::string("a job listener failed: ") + error.what());
            } catch (...) {
                logError("simulation", "a job listener failed with an error of unknown type");
            }
            {
                std::lock_guard lock(listenerMutex_);
                calling_ = 0;
                callingThread_ = std::thread::id();
            }
            listenerReturned_.notify_all();
        }
        if (isFinished(next.info.state)) {
            {
                std::lock_guard lock(mutex_);
                next.entry->finishDelivered = true;
            }
            finished_.notify_all();
        }
    }
}

void JobManager::workerLoop()
{
    for (;;) {
        std::shared_ptr<Entry> entry;
        JobInfo info;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
            if (stopping_)
                return;
            entry = queue_.front();
            queue_.pop_front();
            entry->state = JobState::Running;
            entry->started = std::chrono::steady_clock::now();
            notifyLocked(entry);
        }
        logInfo("simulation", "job started: " + entry->name);
        deliver();

        JobEnd end;
        try {
            Context context(*this, entry);
            end = entry->job->run(context);
        } catch (const std::exception& error) {
            end = JobEnd::failed(std::string("unexpected error: ") + error.what());
        } catch (...) {
            end = JobEnd::failed("unexpected error of unknown type");
        }

        {
            std::lock_guard lock(mutex_);
            entry->elapsedSeconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - entry->started).count();
            switch (end.kind) {
            case JobEnd::Kind::Completed:
                entry->state = JobState::Completed;
                entry->progress = 1.0;
                break;
            case JobEnd::Kind::Failed: entry->state = JobState::Failed; break;
            case JobEnd::Kind::Cancelled: entry->state = JobState::Cancelled; break;
            }
            if (!end.message.empty())
                entry->message = end.message;
            info = snapshot(*entry);
            notifyLocked(entry);
        }
        const std::string summary = "job " + std::string(toString(info.state)) + ": " + info.name
                                    + (info.message.empty() ? "" : " (" + info.message + ")");
        if (info.state == JobState::Failed)
            logError("simulation", summary);
        else
            logInfo("simulation", summary);
        deliver();  // wakes the waiters once the listeners have been told
    }
}

DemonstratorJob::DemonstratorJob(int steps, std::chrono::milliseconds stepDuration, bool failAtEnd)
    : steps_(std::max(1, steps)), stepDuration_(stepDuration), failAtEnd_(failAtEnd)
{
}

JobEnd DemonstratorJob::run(JobContext& context)
{
    for (int step = 0; step < steps_; ++step) {
        if (context.cancelRequested())
            return JobEnd::cancelled();
        std::this_thread::sleep_for(stepDuration_);
        context.reportProgress(static_cast<double>(step + 1) / steps_,
                               "step " + std::to_string(step + 1) + " of " + std::to_string(steps_));
    }
    if (failAtEnd_)
        return JobEnd::failed("demonstrator was asked to fail");
    return JobEnd::completed("demonstrator finished; no calculation was performed");
}

}  // namespace resonant
