#include "protocol/bank_receiver.hpp"

namespace d50::protocol {

BankReceiver::BankReceiver(const DeviceId device, const Limits limits) : Session(device, limits) {}

void BankReceiver::start(const TimePoint now) { expect_answer(now, limits_.opening_timeout); }

std::optional<Bank> BankReceiver::take_bank() {
    if (!finished() || error()) return std::nullopt;
    return std::exchange(bank_, std::nullopt);
}

void BankReceiver::handle_sent(const TimePoint now) {
    if (phase_ == Phase::settling) return settle(now);
    expect_answer(now, limits_.response_timeout);
}

void BankReceiver::handle(const D50Message& message, const TimePoint arrived) {
    switch (message.command) {
    case Command::want_to_send: return handle_request(message, arrived);
    case Command::data_set: return handle_data(message);
    case Command::end_of_data: return handle_end();
    case Command::rejection:
        if (phase_ == Phase::waiting) return ignore("RJC ohne laufende Übertragung");
        return fail({ErrorCode::rejected, "Der D-50 hat den Bankdump abgebrochen (RJC)"}, false);
    default: return ignore("kein Teil eines Bankdumps");
    }
}

void BankReceiver::handle_request(const D50Message& message, const TimePoint arrived) {
    mark_peer_engaged();
    const auto full_size = Address::from_linear(static_cast<std::uint32_t>(bank_payload_size));
    if (message.address != bank_start || message.size != full_size) {
        return fail({ErrorCode::not_full_bank,
                     "Der D-50 kündigt keine vollständige Bank an: Adresse " + message.address.to_string() +
                         ", Größe " + message.size.to_string()},
                    true);
    }
    if (phase_ != Phase::waiting) {
        if (memory_.byte_count() != 0) {
            return fail({ErrorCode::protocol_violation, "Der D-50 beginnt mitten im Bankdump von vorn"}, true);
        }
        if (!count_duplicate("WSD")) return;
    } else {
        limit_total(arrived);
        phase_ = Phase::receiving;
        progress_.stage = Stage::transferring;
        log("Vollständige Bank angekündigt");
    }
    send_control(Command::acknowledge);
}

void BankReceiver::handle_data(const D50Message& message) {
    if (phase_ == Phase::waiting) return ignore("DAT ohne vorherige Anfrage");
    const auto first = message.address.linear();
    const auto bank_first = bank_start.linear();
    if (first < bank_first || first + message.data.size() > bank_first + bank_payload_size) {
        return fail({ErrorCode::address_out_of_range, "DAT liegt außerhalb der Bank", std::nullopt, std::nullopt,
                     message.address},
                    true);
    }
    const auto written = memory_.write(message.address, message.data,
                                       static_cast<std::size_t>(statistics_.data_messages) + 1);
    if (!written) return fail(written.error(), true);
    if (written.value().new_bytes == 0 && !count_duplicate("DAT " + message.address.to_string())) return;
    if (written.value().new_bytes != 0) ++statistics_.data_messages;
    error_reported_ = false;
    progress_.bytes_done = memory_.byte_count();
    send_control(Command::acknowledge);
}

void BankReceiver::handle_end() {
    if (phase_ == Phase::waiting) return ignore("EOD ohne vorherige Anfrage");
    if (phase_ == Phase::settling) {
        // Our ACK was lost; confirm again without changing anything.
        if (count_duplicate("EOD")) send_control(Command::acknowledge);
        return;
    }
    if (!memory_.bank_complete()) {
        return fail({ErrorCode::missing_data, "Der D-50 beendet den Dump unvollständig: " +
                                                  std::to_string(memory_.byte_count()) + " von " +
                                                  std::to_string(bank_payload_size) + " Byte"},
                    true);
    }
    auto bank = Bank::from_memory(memory_, device_);
    if (!bank) return fail(bank.error(), true);
    bank_ = std::move(bank).value();
    phase_ = Phase::settling;
    progress_.stage = Stage::confirming;
    log("Bank vollständig und dekodiert");
    send_control(Command::acknowledge);
}

bool BankReceiver::count_duplicate(const std::string& what) {
    ++statistics_.duplicates;
    log("Wiederholung: " + what);
    if (statistics_.duplicates <= limits_.max_duplicates) return true;
    fail({ErrorCode::protocol_violation, "Zu viele identische Wiederholungen, möglicherweise eine MIDI-Schleife"},
         true);
    return false;
}

void BankReceiver::handle_damaged(const std::optional<Command> command, TimePoint) {
    // ERR asks for one repetition of the last message. Damaged messages of other types
    // are followed by the sender's own timeout.
    if (phase_ != Phase::receiving || (command && *command != Command::data_set)) return;
    if (error_reported_ || statistics_.error_retries >= limits_.max_error_retries) {
        return fail({ErrorCode::invalid_checksum, "Ein Datenblock kam auch bei der Wiederholung beschädigt an"}, true);
    }
    error_reported_ = true;
    ++statistics_.error_retries;
    log("ERR gesendet, der Block wird einmal neu angefordert");
    send_control(Command::communication_error);
}

void BankReceiver::handle_timeout(TimePoint) {
    if (phase_ == Phase::settling) return succeed();
    if (phase_ == Phase::waiting) {
        return fail({ErrorCode::timeout, "Der D-50 hat keinen Bankdump gestartet"}, false);
    }
    fail({ErrorCode::timeout, "Der D-50 sendet keine weiteren Daten"}, true);
}

}  // namespace d50::protocol
