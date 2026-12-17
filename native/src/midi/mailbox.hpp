#pragma once

#include "midi/clock.hpp"

#include <taureon/core/midi/MidiTypes.hpp>

#include <cstdint>
#include <memory>
#include <optional>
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
        std::uint64_t arrival;  // counted from 0 over everything that was posted
        TimePoint time;         // when it was posted, not when the job reads it
    };

    explicit Mailbox(std::shared_ptr<Clock> clock) : clock_(std::move(clock)) {}

    void post(const taureon::midi::MidiStreamEvent& event);
    void request_cancel();
    [[nodiscard]] bool cancelled() const;
    // Set for good once SysEx input was lost, in the driver or because the job did not
    // keep up. Known here as soon as it is posted, before the job has read that far.
    [[nodiscard]] std::optional<taureon::midi::MidiDataLossReason> loss() const;
    // The number the next event will get. Everything below it has already arrived.
    [[nodiscard]] std::uint64_t next_arrival() const;

    // Waits for input, loss or cancellation, at most until `until`.
    void wait(TimePoint until);
    // All input so far, without waiting.
    [[nodiscard]] std::vector<Received> take();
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
    std::uint64_t next_arrival_{};
    std::optional<taureon::midi::MidiDataLossReason> loss_;
};

}  // namespace d50::midi
