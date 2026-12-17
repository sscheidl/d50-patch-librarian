#pragma once

#include "protocol/session.hpp"

#include <d50/bank.hpp>
#include <d50/memory_image.hpp>

namespace d50::protocol {

// Answers a B.Dump started at the device. The last ACK is sent only after the complete
// bank has been assembled and decoded.
class BankReceiver final : public Session {
public:
    explicit BankReceiver(DeviceId device, Limits limits = {});

    void start(TimePoint now) override;
    // The received bank, or nothing while the transfer is running or after any error.
    [[nodiscard]] std::optional<Bank> take_bank();

private:
    void handle(const D50Message& message, TimePoint arrived) override;
    void handle_damaged(std::optional<Command> command, TimePoint arrived) override;
    void handle_sent(TimePoint now) override;
    void handle_timeout(TimePoint now) override;

    void handle_request(const D50Message& message, TimePoint arrived);
    void handle_data(const D50Message& message);
    void handle_end();
    [[nodiscard]] bool count_duplicate(const std::string& what);

    enum class Phase { waiting, receiving, settling };

    MemoryImage memory_;
    std::optional<Bank> bank_;
    Phase phase_{Phase::waiting};
    bool error_reported_{};  // ERR was sent and the repetition is pending
};

}  // namespace d50::protocol
