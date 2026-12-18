#include "protocol/session.hpp"

#include <algorithm>
#include <utility>

namespace d50::protocol {
namespace {

// A flood of foreign messages must not grow the log without limit.
constexpr int max_logged_ignored_frames = 20;

std::optional<Command> command_of(const std::span<const std::uint8_t> frame) {
    constexpr std::size_t command_position = 4;
    if (frame.size() <= command_position) return std::nullopt;
    return static_cast<Command>(frame[command_position]);
}

}  // namespace

bool Session::is_for_this_device(const std::span<const std::uint8_t> frame) const noexcept {
    return frame.size() >= 4 && frame[0] == sysex_start && frame[1] == roland_manufacturer_id &&
           frame[2] == device_.value() && frame[3] == d50_model_id;
}

bool Session::counts(const std::optional<Command> command, const std::uint64_t began, const TimePoint arrived) {
    // RJC is no answer: once the conversation has begun it ends it at any time.
    const bool rejection = command == Command::rejection;
    const auto& earliest = rejection ? conversation_ : next_answer_;
    // While an own message still waits to be sent, nothing can be its answer.
    const bool awaiting_own_message = has_outgoing() && !(rejection && conversation_);
    if (awaiting_own_message || (earliest && began < *earliest)) {
        ignore("begann vor der eigenen Nachricht");
        return false;
    }
    // An answer after its deadline is none, even if nobody has looked at the clock since.
    if (!rejection && !settling_ && arrived >= step_deadline_) {
        on_deadline(arrived);
        return false;
    }
    return true;
}

void Session::withdraw_own_rejection(const std::span<const std::uint8_t> frame, const std::uint64_t began) {
    const bool rejected = is_for_this_device(frame) && command_of(frame) == Command::rejection &&
                          parse_d50_message(frame).has_value();
    if (!has_outgoing() || !rejected || !conversation_ || began < *conversation_) return;
    outgoing_.clear();
    error_ = {ErrorCode::rejected, "Der D-50 hat die Übertragung abgebrochen (RJC)"};
    log("Der D-50 hat bereits abgebrochen (RJC), das eigene Abbruchsignal entfällt");
}

void Session::on_frame(const std::span<const std::uint8_t> frame, const std::uint64_t began, const TimePoint arrived) {
    if (finished_) return withdraw_own_rejection(frame, began);
    if (!is_for_this_device(frame)) return ignore("anderes Gerät, Modell oder andere Device ID");
    if (std::equal(frame.begin(), frame.end(), last_sent_.begin(), last_sent_.end()) &&
        command_of(frame) != Command::acknowledge) {
        return ignore("Echo der eigenen Nachricht");
    }
    if (!counts(command_of(frame), began, arrived)) return;
    const auto message = parse_d50_message(frame);
    if (!message) {
        ++statistics_.damaged_frames;
        log("Beschädigte Nachricht: " + message.error().describe());
        return handle_damaged(command_of(frame), arrived);
    }
    handle(message.value(), arrived);
    if (peer_engaged_ && !conversation_) conversation_ = began;
}

void Session::on_damaged_frame(const std::span<const std::uint8_t> fragment, const std::uint64_t began,
                               const TimePoint arrived) {
    if (finished_) return;
    if (!is_for_this_device(fragment)) return ignore("unvollständige fremde Nachricht");
    if (!counts(command_of(fragment), began, arrived)) return;
    ++statistics_.damaged_frames;
    log("Unvollständige Nachricht mit " + std::to_string(fragment.size()) + " Byte");
    handle_damaged(command_of(fragment), arrived);
}

void Session::on_message_sent(const std::uint64_t next_arrival, const TimePoint now) {
    next_answer_ = next_arrival;
    if (!conversation_) conversation_ = next_arrival;
    peer_engaged_ = true;
    if (!finished_) handle_sent(now);
}

void Session::on_send_failed(Error error) { fail(std::move(error), true); }

void Session::on_data_loss(const std::string& detail) {
    if (finished_) return;
    fail({ErrorCode::data_loss, "Der MIDI-Treiber hat Daten verloren: " + detail}, true);
}

void Session::on_deadline(const TimePoint now) {
    check_total_limit(now);
    if (finished_ || now < deadline()) return;
    handle_timeout(now);
}

void Session::check_total_limit(const TimePoint now) {
    if (finished_ || now < total_deadline_) return;
    fail({ErrorCode::timeout, "Das Gesamtzeitlimit der Übertragung ist abgelaufen"}, true);
}

void Session::cancel() {
    if (finished_) return;
    fail({ErrorCode::cancelled, "Die Übertragung wurde abgebrochen"}, true);
}

std::optional<ByteVector> Session::take_outgoing() {
    if (outgoing_.empty()) return std::nullopt;
    if (!finished_) handle_sending();
    last_sent_ = std::move(outgoing_.front());
    outgoing_.pop_front();
    return last_sent_;
}

std::vector<std::string> Session::take_log() { return std::exchange(log_, {}); }

void Session::send_control(const Command command) { send(build_control_message(command, device_)); }

void Session::ignore(const std::string& reason) {
    ++statistics_.ignored_frames;
    if (statistics_.ignored_frames <= max_logged_ignored_frames) log("Nachricht ignoriert: " + reason);
}

void Session::log(std::string line) { log_.push_back(std::move(line)); }

void Session::succeed() {
    progress_.stage = Stage::finished;
    finished_ = true;
}

void Session::fail(Error error, const bool reject) {
    if (finished_) return;
    log("Abbruch: " + error.describe());
    // Anything still unsent is void. Nothing is sent to a peer that takes no part yet.
    outgoing_.clear();
    if (reject && peer_engaged_) send_control(Command::rejection);
    error_ = std::move(error);
    progress_.stage = Stage::finished;
    finished_ = true;
}

}  // namespace d50::protocol
