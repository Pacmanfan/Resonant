// The calls in progress of a registry's listeners (REQ-AUTO-20261202-001, ADR-000333).
//
// A registry that calls copies of its listeners with no lock held - so that a listener may publish,
// log or remove listeners - must not let a removal return while another thread is still inside that
// listener: its owner may be destroyed as soon as removal returns. Several threads may be calling
// at once (the event bus, the logger). The registry keeps one ListenerCalls beside its listeners
// and uses it under its own mutex:
//
//   for each copied (handle, listener):
//       { lock; if the handle is no longer registered, skip it; call.emplace(calls, mutex, handle); }
//       listener(...);                       // the Call's destructor ends it, under the lock
//   removal: { unique_lock; erase the entry; calls.waitUntilIdle(lock, handle); }
//
// waitUntilIdle returns at once on a thread that is itself calling one of the registry's listeners,
// so a listener may remove itself or another from inside its call (two threads inside one listener
// would otherwise wait for each other).
#pragma once

#include <algorithm>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace resonant {

class ListenerCalls {
public:
    // A call in progress: begun on construction (the registry's mutex held by the caller), ended
    // on destruction (taking the mutex), also when the listener throws.
    class Call {
    public:
        Call(ListenerCalls& calls, std::mutex& mutex, int handle) : calls_(calls), mutex_(mutex), handle_(handle)
        {
            calls_.active_.emplace_back(handle_, std::this_thread::get_id());
        }
        ~Call()
        {
            std::lock_guard lock(mutex_);
            const auto self = std::make_pair(handle_, std::this_thread::get_id());
            const auto it = std::find(calls_.active_.begin(), calls_.active_.end(), self);
            if (it != calls_.active_.end())
                calls_.active_.erase(it);
            calls_.idle_.notify_all();
        }
        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;

    private:
        ListenerCalls& calls_;
        std::mutex& mutex_;
        int handle_;
    };

    // With the registry's mutex held by `lock`, after the handle's entry was erased: waits until no
    // call of `handle` is in progress, unless this thread is calling one of the registry's listeners.
    void waitUntilIdle(std::unique_lock<std::mutex>& lock, int handle)
    {
        const auto self = std::this_thread::get_id();
        if (std::any_of(active_.begin(), active_.end(), [&](const auto& call) { return call.second == self; }))
            return;
        idle_.wait(lock, [&] { return std::none_of(active_.begin(), active_.end(), [&](const auto& call) { return call.first == handle; }); });
    }

private:
    std::vector<std::pair<int, std::thread::id>> active_;  // (handle, calling thread), one per call
    std::condition_variable idle_;
};

}  // namespace resonant
