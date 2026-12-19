#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>
#include <d50/frames.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

// Roland handshake as pure state machines: no thread, no transport, no system clock.
// The rules and their sources are in docs/PROTOCOL_EVIDENCE.md.
namespace d50::protocol {

using TimePoint = std::chrono::steady_clock::time_point;
using std::chrono::milliseconds;

// Roland documents no response times. These are the librarian's own safety limits.
struct Limits {
    milliseconds opening_timeout{90'000};  // receive: until the user starts B.Dump
    milliseconds response_timeout{8'000};
    milliseconds total_timeout{180'000};  // from the first handshake message
    milliseconds settle{150};             // after the final ACK
    int max_error_retries{8};             // per transfer; never more than one per message
    int max_duplicates{32};
};

enum class Stage { waiting_for_device, transferring, confirming, finished };

struct Progress {
    Stage stage{Stage::waiting_for_device};
    std::size_t bytes_done{};
    std::size_t bytes_total{bank_payload_size};

    bool operator==(const Progress&) const = default;
};

struct Statistics {
    int data_messages{};  // acknowledged DAT messages
    int duplicates{};
    int error_retries{};
    int damaged_frames{};
    int ignored_frames{};

    bool operator==(const Statistics&) const = default;
};

// Driver contract:
// 1. start() once. While has_outgoing(), do not wait: send one take_outgoing() frame and
//    report it with on_message_sent() or on_send_failed().
// 2. Directly before each take_outgoing() pass on all input that is already there, then
//    cancellation and data loss, and call check_total_limit(). Any of them may forbid
//    the next message.
// 3. Number all input from 0 in the order of arrival and pass received frames in that
//    order. A clock cannot tell input from before and after a message apart.
// 4. Call on_deadline() when deadline() has passed and all earlier input was passed on.
// 5. Stop when finished().
class Session {
public:
    virtual ~Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    virtual void start(TimePoint now) = 0;
    // `began` is the number of the input that held the first byte of the frame, `arrived`
    // the time at which its last byte came in, however late it is passed on.
    void on_frame(std::span<const std::uint8_t> frame, std::uint64_t began, TimePoint arrived);
    // An interrupted or malformed exclusive message, as reported by the stream parser.
    void on_damaged_frame(std::span<const std::uint8_t> fragment, std::uint64_t began, TimePoint arrived);
    // `next_arrival` is the number of the next input at the moment sending began.
    void on_message_sent(std::uint64_t next_arrival, TimePoint now);
    void on_send_failed(Error error);
    void on_data_loss(const std::string& detail);
    void on_deadline(TimePoint now);
    void check_total_limit(TimePoint now);
    void cancel();

    [[nodiscard]] bool has_outgoing() const noexcept { return !outgoing_.empty(); }
    [[nodiscard]] std::optional<ByteVector> take_outgoing();
    [[nodiscard]] bool finished() const noexcept { return finished_ && outgoing_.empty(); }
    [[nodiscard]] TimePoint deadline() const noexcept { return std::min(step_deadline_, total_deadline_); }

    [[nodiscard]] const std::optional<Error>& error() const noexcept { return error_; }
    [[nodiscard]] const Progress& progress() const noexcept { return progress_; }
    [[nodiscard]] const Statistics& statistics() const noexcept { return statistics_; }
    [[nodiscard]] std::vector<std::string> take_log();

protected:
    Session(DeviceId device, Limits limits) : limits_(limits), device_(device) {}

    virtual void handle(const D50Message& message, TimePoint arrived) = 0;
    virtual void handle_damaged(std::optional<Command> command, TimePoint arrived) = 0;
    virtual void handle_sent(TimePoint now) = 0;
    // The driver is about to send the next message of a running transfer.
    virtual void handle_sending() {}
    virtual void handle_timeout(TimePoint now) = 0;

    // The time for the answer starts when the message has left, see handle_sent().
    void send(ByteVector frame) {
        outgoing_.push_back(std::move(frame));
        step_deadline_ = TimePoint::max();
    }
    void send_control(Command command);
    void ignore(const std::string& reason);
    void log(std::string line);
    void expect_answer(TimePoint now, milliseconds timeout) { step_deadline_ = now + timeout; }
    // Nothing more is expected; surplus input still counts until the session has ended.
    void settle(TimePoint now) {
        settling_ = true;
        step_deadline_ = now + limits_.settle;
    }
    [[nodiscard]] bool settling() const noexcept { return settling_; }
    void limit_total(TimePoint now) { total_deadline_ = now + limits_.total_timeout; }
    // The peer is now part of a conversation and must be told when it ends early.
    void mark_peer_engaged() noexcept { peer_engaged_ = true; }
    void succeed();
    // Ends the transfer; with `reject` the peer is told to stop by RJC.
    void fail(Error error, bool reject);

    Limits limits_;
    DeviceId device_;
    Progress progress_;
    Statistics statistics_;

private:
    [[nodiscard]] bool is_for_this_device(std::span<const std::uint8_t> frame) const noexcept;
    // For input after a failure: a valid RJC of the peer makes our own unsent one pointless.
    void withdraw_own_rejection(std::span<const std::uint8_t> frame, std::uint64_t began);
    // Whether the input belongs to the current step; if not, it is dealt with here.
    [[nodiscard]] bool counts(std::optional<Command> command, std::uint64_t began, TimePoint arrived);

    std::deque<ByteVector> outgoing_;
    ByteVector last_sent_;
    // Lowest arrival number that belongs to the conversation: from the first own message or
    // the peer's announcement on. RJC counts from here.
    std::optional<std::uint64_t> conversation_;
    std::optional<std::uint64_t> next_answer_;  // lowest one after the latest own message
    TimePoint step_deadline_{TimePoint::max()};
    TimePoint total_deadline_{TimePoint::max()};
    std::optional<Error> error_;
    std::vector<std::string> log_;
    bool peer_engaged_{};
    bool settling_{};
    bool finished_{};
};

}  // namespace d50::protocol
