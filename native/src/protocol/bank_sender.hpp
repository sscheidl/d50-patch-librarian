#pragma once

#include "protocol/session.hpp"

#include <d50/bank.hpp>

namespace d50::protocol {

// What the librarian can honestly say about the D-50 memory.
enum class DeviceMemory {
    untouched,     // no bank data left this program
    possibly_changed,
    acknowledged,  // the D-50 acknowledged every block; not a sound check
};

// WSD, 136 x DAT, EOD, each confirmed by exactly one ACK.
class BankSender final : public Session {
public:
    // The bank must have passed the hardware release; it is copied as an immutable snapshot.
    BankSender(const Bank& bank, DeviceId device, Limits limits = {});

    void start(TimePoint now) override;
    [[nodiscard]] DeviceMemory device_memory() const noexcept { return memory_; }

private:
    void handle(const D50Message& message, TimePoint now) override;
    void handle_damaged(std::optional<Command> command, TimePoint now) override;
    void handle_sent(TimePoint now) override;
    void handle_sending() override;
    void handle_timeout(TimePoint now) override;

    [[nodiscard]] bool current_is_bank_data() const noexcept {
        return current_ > 0 && current_ + 1 < messages_.size();
    }
    void send_current() { send(messages_[current_]); }
    void acknowledge(TimePoint now);
    void retry();

    std::vector<ByteVector> messages_;  // the whole conversation in order
    std::size_t current_{};
    bool awaiting_answer_{};
    bool retried_{};  // the current message was already repeated once
    bool settling_{};
    DeviceMemory memory_{DeviceMemory::untouched};
};

}  // namespace d50::protocol
