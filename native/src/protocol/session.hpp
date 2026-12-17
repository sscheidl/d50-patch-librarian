#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>
#include <d50/frames.hpp>

#include <algorithm>
#include <chrono>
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
// 1. start() once, then send every take_outgoing() frame before anything else and
//    report it with on_message_sent() or on_send_failed().
// 2. Pass received frames in order, with the time they arrived.
// 3. Call on_deadline() when deadline() has passed.
// 4. Stop when finished().
class Session {
public:
    virtual ~Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    virtual void start(TimePoint now) = 0;
    void on_frame(std::span<const std::uint8_t> frame, TimePoint received_at, TimePoint now);
    // An interrupted or malformed exclusive message, as reported by the stream parser.
    void on_damaged_frame(std::span<const std::uint8_t> fragment, TimePoint received_at, TimePoint now);
    void on_message_sent(TimePoint started_at, TimePoint now);
    void on_send_failed(Error error);
    void on_data_loss(const std::string& detail);
    void on_deadline(TimePoint now);
    void cancel();

    [[nodiscard]] std::optional<ByteVector> take_outgoing();
    [[nodiscard]] bool finished() const noexcept { return finished_ && outgoing_.empty(); }
    [[nodiscard]] TimePoint deadline() const noexcept { return std::min(step_deadline_, total_deadline_); }

    [[nodiscard]] const std::optional<Error>& error() const noexcept { return error_; }
    [[nodiscard]] const Progress& progress() const noexcept { return progress_; }
    [[nodiscard]] const Statistics& statistics() const noexcept { return statistics_; }
    [[nodiscard]] std::vector<std::string> take_log();

protected:
    Session(DeviceId device, Limits limits) : limits_(limits), device_(device) {}

    virtual void handle(const D50Message& message, TimePoint now) = 0;
    virtual void handle_damaged(std::optional<Command> command, TimePoint now) = 0;
    virtual void handle_sent(TimePoint now) = 0;
    virtual void handle_timeout(TimePoint now) = 0;

    void send(ByteVector frame) { outgoing_.push_back(std::move(frame)); }
    void send_control(Command command);
    void ignore(const std::string& reason);
    void log(std::string line);
    void expect_answer(TimePoint now, milliseconds timeout) { step_deadline_ = now + timeout; }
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
    [[nodiscard]] bool arrived_too_early(std::optional<Command> command, TimePoint received_at);

    std::deque<ByteVector> outgoing_;
    ByteVector last_sent_;
    std::optional<TimePoint> first_send_started_;
    std::optional<TimePoint> last_send_started_;
    TimePoint step_deadline_{TimePoint::max()};
    TimePoint total_deadline_{TimePoint::max()};
    std::optional<Error> error_;
    std::vector<std::string> log_;
    bool peer_engaged_{};
    bool finished_{};
};

}  // namespace d50::protocol
