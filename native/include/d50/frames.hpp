#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace d50 {

[[nodiscard]] std::uint8_t roland_checksum(std::span<const std::uint8_t> seven_bit_data) noexcept;

struct StreamFrame {
    std::size_t offset{};
    ByteVector bytes;
    bool complete{};  // false: started with F0 but was truncated or interrupted
};

struct SysExStream {
    std::vector<StreamFrame> frames;
    std::vector<Error> issues;
    std::size_t realtime_byte_count{};
};

// Splits a file with the shared TAUREON stream parser and adds the byte offsets
// and bounded diagnostics the librarian needs. Never repairs anything.
[[nodiscard]] SysExStream split_sysex_stream(std::span<const std::uint8_t> data);

// One decoded D-50 exclusive message of either transfer method.
struct D50Message {
    Command command{};
    DeviceId device_id;
    Address address;       // RQ1/DT1/WSD/RQD/DAT
    Address size;          // RQ1/WSD/RQD
    ByteVector data;       // DT1/DAT
};

// Strict parser for a complete F0..F7 frame: manufacturer, device, model, command,
// exact length, seven-bit data and checksum.
[[nodiscard]] Result<D50Message> parse_d50_message(std::span<const std::uint8_t> frame);

// Builders throw std::invalid_argument on precondition violations because their
// arguments never come from untrusted input without prior validation.
[[nodiscard]] ByteVector build_data_message(Command command, DeviceId device, Address address,
                                            std::span<const std::uint8_t> data);
[[nodiscard]] ByteVector build_range_message(Command command, DeviceId device, Address address,
                                             Address size);
[[nodiscard]] ByteVector build_control_message(Command command, DeviceId device);

}  // namespace d50
