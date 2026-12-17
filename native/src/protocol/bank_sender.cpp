#include "protocol/bank_sender.hpp"

#include <algorithm>

namespace d50::protocol {

BankSender::BankSender(const Bank& bank, const DeviceId device, const Limits limits) : Session(device, limits) {
    messages_.push_back(build_range_message(Command::want_to_send, device, bank_start,
                                            Address::from_linear(static_cast<std::uint32_t>(bank_payload_size))));
    for (auto& frame : bank_frames(bank, device, Command::data_set)) messages_.push_back(std::move(frame));
    messages_.push_back(build_control_message(Command::end_of_data, device));
}

void BankSender::start(const TimePoint now) {
    limit_total(now);
    send_current();
}

void BankSender::send_current() {
    const bool bank_data = current_ > 0 && current_ + 1 < messages_.size();
    // Set before the transport sees the block: a failed send may still have reached the device.
    if (bank_data) memory_ = DeviceMemory::possibly_changed;
    send(messages_[current_]);
}

void BankSender::handle_sent(const TimePoint now) {
    awaiting_answer_ = true;
    expect_answer(now, limits_.response_timeout);
}

void BankSender::handle(const D50Message& message, const TimePoint now) {
    switch (message.command) {
    case Command::acknowledge: return acknowledge(now);
    case Command::communication_error:
        if (!awaiting_answer_) {
            return fail({ErrorCode::device_error, "Der D-50 meldet nach der letzten Bestätigung einen Fehler (ERR)"},
                        true);
        }
        return retry();
    case Command::rejection:
        // RJC ends the communication at once and is never answered.
        return fail({ErrorCode::rejected, "Der D-50 hat die Übertragung zurückgewiesen (RJC)"}, false);
    default: return ignore("kein Teil der Antwort auf den Bankversand");
    }
}

void BankSender::acknowledge(const TimePoint now) {
    // ACK carries no number. A surplus one would confirm a block the D-50 never saw.
    if (!awaiting_answer_) {
        return fail({ErrorCode::protocol_violation, "Der D-50 hat eine Nachricht mehr bestätigt als gesendet wurde"},
                    true);
    }
    awaiting_answer_ = false;
    retried_ = false;
    const bool was_data = current_ > 0 && current_ + 1 < messages_.size();
    if (was_data) {
        ++statistics_.data_messages;
        progress_.bytes_done = std::min(bank_payload_size, current_ * max_frame_data);
    }
    if (++current_ < messages_.size()) {
        progress_.stage = current_ + 1 < messages_.size() ? Stage::transferring : Stage::confirming;
        return send_current();
    }
    log("Alle Blöcke und das Ende der Übertragung wurden bestätigt");
    settling_ = true;
    expect_answer(now, limits_.settle);
}

void BankSender::retry() {
    if (retried_ || statistics_.error_retries >= limits_.max_error_retries) {
        return fail({ErrorCode::device_error, "Der D-50 meldet wiederholt einen Übertragungsfehler (ERR)"}, true);
    }
    retried_ = true;
    awaiting_answer_ = false;
    ++statistics_.error_retries;
    log("ERR empfangen, Nachricht " + std::to_string(current_ + 1) + " wird einmal wiederholt");
    send_current();
}

void BankSender::handle_damaged(std::optional<Command>, TimePoint) {
    // A damaged answer is no answer; the response timeout decides.
}

void BankSender::handle_timeout(TimePoint) {
    if (settling_) {
        memory_ = DeviceMemory::acknowledged;
        return succeed();
    }
    const auto phase = current_ == 0 ? std::string(" auf die Anfrage (WSD). Ist B.Load aktiv?")
                                     : " auf Nachricht " + std::to_string(current_ + 1);
    fail({ErrorCode::timeout, "Keine Antwort vom D-50" + phase}, true);
}

}  // namespace d50::protocol
