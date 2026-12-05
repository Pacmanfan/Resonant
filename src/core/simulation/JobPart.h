// A part of a job's calculation (REQ-CHAT-20261204-009). A long calculation made of
// several parts (a modal solve, a time stepping, a synthesis) takes the job's context and
// hands each part a JobPart: the job's cancellation request is passed through unchanged,
// so the part stops at its next check, and the part's own progress [0, 1] is reported as
// [from, to] of the job's, its message prefixed with the part's name.
//
// A calculation run outside a job passes a null context; JobPart::of(nullptr, ...) then
// gives a part that never asks to stop and reports nothing, so the same code serves both.
#pragma once

#include "simulation/Job.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace resonant {

class JobPart final : public JobContext {
public:
    JobPart(JobContext* job, double from, double to, std::string name = {})
        : job_(job), from_(from), to_(to), name_(std::move(name)) {}

    bool cancelRequested() const override { return job_ && job_->cancelRequested(); }

    void reportProgress(double fraction, std::string_view message = {}) override
    {
        if (!job_)
            return;
        std::string text = name_;
        if (!message.empty())
            text = text.empty() ? std::string(message) : text + ": " + std::string(message);
        job_->reportProgress(from_ + (to_ - from_) * std::clamp(fraction, 0.0, 1.0), text);
    }

    // The context to hand on: this part, or null when there is no job.
    JobContext* context() { return job_ ? this : nullptr; }

private:
    JobContext* job_;
    double from_, to_;
    std::string name_;
};

// True when a job runs the calculation and has asked it to stop.
inline bool isCancelled(const JobContext* context) { return context && context->cancelRequested(); }

}  // namespace resonant
