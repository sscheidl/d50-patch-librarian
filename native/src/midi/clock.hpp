#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>

namespace d50::midi {

using TimePoint = std::chrono::steady_clock::time_point;

// Every deadline of a MIDI job goes through this interface, so tests need no real time.
class Clock {
public:
    virtual ~Clock() = default;
    [[nodiscard]] virtual TimePoint now() const = 0;
    // Returns when ready() holds or `until` is reached. ready() is called with the lock held.
    virtual void wait_until(std::unique_lock<std::mutex>& lock, std::condition_variable& changed, TimePoint until,
                            const std::function<bool()>& ready) = 0;
};

class SystemClock final : public Clock {
public:
    [[nodiscard]] TimePoint now() const override { return std::chrono::steady_clock::now(); }
    void wait_until(std::unique_lock<std::mutex>& lock, std::condition_variable& changed, const TimePoint until,
                    const std::function<bool()>& ready) override {
        changed.wait_until(lock, until, ready);
    }
};

}  // namespace d50::midi
