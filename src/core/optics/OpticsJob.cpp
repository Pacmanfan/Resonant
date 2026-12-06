#include "optics/OpticsJob.h"

#include <sstream>

namespace resonant::optics {

OpticsTraceJob::OpticsTraceJob(CompiledScene scene, std::string name) : scene_(std::move(scene)), name_(std::move(name)) {}

JobEnd OpticsTraceJob::run(JobContext& context)
{
    TraceControl control;
    control.cancelled = [&context] { return context.cancelRequested(); };
    control.progress = [&context](double f) { context.reportProgress(f, "tracing rays"); };
    auto result = std::make_shared<TraceResult>(trace(scene_, control));
    if (result->cancelled)
        return JobEnd::cancelled();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result_ = result;
    }
    std::ostringstream o;
    o << result->rays << " rays, " << result->events << " interface events in " << result->seconds << " s; ledger closes to "
      << result->ledger.closure() << " W";
    return JobEnd::completed(o.str());
}

std::shared_ptr<const TraceResult> OpticsTraceJob::result() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return result_;
}

}  // namespace resonant::optics
