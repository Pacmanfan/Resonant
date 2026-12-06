// A forward trace as a background job (REQ-CHAT-20261206-002): cancellable, with progress,
// on the application's job manager like every other long computation.
#pragma once

#include "optics/Tracer.h"
#include "simulation/Job.h"

#include <memory>
#include <mutex>
#include <string>

namespace resonant::optics {

class OpticsTraceJob final : public Job {
public:
    OpticsTraceJob(CompiledScene scene, std::string name);
    std::string name() const override { return name_; }
    JobEnd run(JobContext& context) override;
    // The result once the job has completed (null before, or when it was cancelled).
    std::shared_ptr<const TraceResult> result() const;
    const CompiledScene& scene() const { return scene_; }

private:
    CompiledScene scene_;
    std::string name_;
    mutable std::mutex mutex_;
    std::shared_ptr<const TraceResult> result_;
};

}  // namespace resonant::optics
