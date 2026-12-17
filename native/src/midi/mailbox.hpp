#pragma once

#include "midi/clock.hpp"

#include <taureon/core/midi/MidiTypes.hpp>

#include <memory>
#include <vector>

namespace d50::midi {

// Bounded hand-over from transport callbacks and the user interface to one job. The
// callback shares ownership, so a late callback always finds a living object.
class Mailbox {
public:
    // One 256-byte block is 1 WinMM event or 45 UMP packets; the handshake keeps only
    // one block in flight, so this is far more than a working connection needs.
    static constexpr std::size_t capacity = 4'096;

    struct Received {
        taureon::midi::MidiStreamEvent event;
        TimePoint at;
    };

    explicit Mailbox(std::shared_ptr<Clock> clock) : clock_(std::move(clock)) {}

    void post(const taureon::midi::MidiStreamEvent& event);
    void request_cancel();
    [[nodiscard]] bool cancelled() const;
    // True once events had to be dropped because the job did not keep up.
    [[nodiscard]] bool overflowed() const;

    // Waits for input or cancellation, at most until `until`, and takes all input.
    [[nodiscard]] std::vector<Received> wait(TimePoint until);
    [[nodiscard]] TimePoint now() const { return clock_->now(); }

    // Runs `action` as soon as cancellation is requested, for as long as the guard lives.
    class CancelGuard {
    public:
        CancelGuard(Mailbox& mailbox, std::function<void()> action);
        ~CancelGuard();
        CancelGuard(const CancelGuard&) = delete;
        CancelGuard& operator=(const CancelGuard&) = delete;

    private:
        Mailbox& mailbox_;
    };

private:
    std::shared_ptr<Clock> clock_;
    mutable std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<Received> received_;
    std::function<void()> on_cancel_;
    bool cancelled_{};
    bool overflowed_{};
};

}  // namespace d50::midi
