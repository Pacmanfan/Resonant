#include "BackgroundTask.h"

#include "compute/ThreadPool.h"
#include "simulation/Job.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

#include <algorithm>
#include <thread>

namespace lumaforge {

namespace {

class FunctionJob : public resonant::Job {
public:
    FunctionJob(std::string name, BackgroundTask::Work work, resonant::compute::ThreadPool* pool)
        : name_(std::move(name)), work_(std::move(work)), pool_(pool)
    {
    }
    std::string name() const override { return name_; }
    resonant::JobEnd run(resonant::JobContext& context) override
    {
        context.reportProgress(0.05, name_);
        const std::string error = work_(pool_);
        if (!error.empty())
            return resonant::JobEnd::failed(error);
        context.reportProgress(1.0);
        return resonant::JobEnd::completed();
    }

private:
    std::string name_;
    BackgroundTask::Work work_;
    resonant::compute::ThreadPool* pool_;
};

}  // namespace

BackgroundTask::BackgroundTask(QObject* parent) : QObject(parent)
{
    const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    pool_ = std::make_unique<resonant::compute::ThreadPool>(static_cast<int>(cores > 2 ? cores - 1 : cores));
    jobs_ = std::make_unique<resonant::JobManager>(1);
    listener_ = jobs_->addListener([this](const resonant::JobInfo& info) {
        // Called on the job's thread: forwarded to this object's thread.
        QMetaObject::invokeMethod(this, [this, info] { onJob(info); }, Qt::QueuedConnection);
    });
}

BackgroundTask::~BackgroundTask()
{
    jobs_->removeListener(listener_);
    jobs_.reset();  // waits for a running calculation
}

bool BackgroundTask::start(const QString& name, Work work)
{
    if (running_)
        return false;
    running_ = true;
    lastError_.clear();
    jobs_->submit(std::make_shared<FunctionJob>(name.toStdString(), std::move(work), pool_.get()));
    return true;
}

bool BackgroundTask::wait(int milliseconds)
{
    QElapsedTimer timer;
    timer.start();
    while (running_ && timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        if (running_)
            QThread::msleep(5);
    }
    QCoreApplication::processEvents();
    return !running_;
}

void BackgroundTask::onJob(const resonant::JobInfo& info)
{
    if (!running_ || !resonant::isFinished(info.state))
        return;
    running_ = false;
    const bool ok = info.state == resonant::JobState::Completed;
    lastError_ = ok ? QString() : QString::fromStdString(info.message.empty() ? std::string("the calculation failed") : info.message);
    emit finished(ok, lastError_);
}

}  // namespace lumaforge
