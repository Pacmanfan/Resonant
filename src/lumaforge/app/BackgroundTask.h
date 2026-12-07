// One calculation at a time off the window's thread (REQ-CHAT-20261206-023): the diffractive
// workspace and the Optical Playground run the model's calculations (DiffractiveDesign.h,
// Playground.h) on a resonant::JobManager worker with a shared thread pool, and are told on their
// own thread when it ends. The work writes its result into state the window owns (a shared_ptr it
// captured) and returns an empty string, or the reason it failed.
#pragma once

#include <QObject>
#include <QString>

#include <functional>
#include <memory>
#include <string>

namespace resonant {
class JobManager;
struct JobInfo;
namespace compute {
class ThreadPool;
}
}  // namespace resonant

namespace lumaforge {

class BackgroundTask : public QObject {
    Q_OBJECT
public:
    using Work = std::function<std::string(resonant::compute::ThreadPool* pool)>;

    explicit BackgroundTask(QObject* parent = nullptr);
    ~BackgroundTask() override;  // waits for a running calculation

    // Starts `work` (false when one is already running).
    bool start(const QString& name, Work work);
    bool running() const { return running_; }
    // Processes events until the calculation ends (false on timeout).
    bool wait(int milliseconds);
    QString lastError() const { return lastError_; }

signals:
    void finished(bool ok, const QString& message);

private:
    void onJob(const resonant::JobInfo& info);

    std::unique_ptr<resonant::compute::ThreadPool> pool_;
    std::unique_ptr<resonant::JobManager> jobs_;
    int listener_ = -1;
    bool running_ = false;
    QString lastError_;
};

}  // namespace lumaforge
