#include <d50/frames.hpp>

#include <taureon/core/sysex/SysExStreamParser.hpp>

#include <algorithm>
#include <numeric>
#include <stdexcept>

namespace d50 {
namespace {

constexpr std::size_t header_size = 5;   // F0 41 DEV 14 CMD
constexpr std::size_t control_size = 6;  // header + F7
constexpr std::size_t range_size = 13;   // header + address + size + checksum + F7
constexpr std::size_t data_overhead = 10;

bool is_data_command(const Command command) {
    return command == Command::data_set_1 || command == Command::data_set;
}

bool is_range_command(const Command command) {
    return command == Command::request_data_1 || command == Command::want_to_send ||
           command == Command::request_data;
}

bool is_control_command(const Command command) {
    return command == Command::acknowledge || command == Command::end_of_data ||
           command == Command::communication_error || command == Command::rejection;
}

bool exceeds_seven_bits(const std::uint8_t byte) { return byte > 0x7F; }

std::string hex(const std::uint8_t value) {
    constexpr char digits[] = "0123456789ABCDEF";
    return {digits[value >> 4U], digits[value & 0x0FU], 'h'};
}

ByteVector message_header(const Command command, const DeviceId device) {
    return {sysex_start, roland_manufacturer_id, device.value(), d50_model_id,
            static_cast<std::uint8_t>(command)};
}

void append(ByteVector& frame, const std::span<const std::uint8_t> bytes) {
    frame.insert(frame.end(), bytes.begin(), bytes.end());
}

void append_checksum_and_end(ByteVector& frame) {
    frame.push_back(roland_checksum(std::span(frame).subspan(header_size)));
    frame.push_back(sysex_end);
}

}  // namespace

std::uint8_t roland_checksum(const std::span<const std::uint8_t> seven_bit_data) noexcept {
    const auto sum = std::accumulate(seven_bit_data.begin(), seven_bit_data.end(), 0U);
    return static_cast<std::uint8_t>((128U - sum % 128U) % 128U);
}

SysExStream split_sysex_stream(const std::span<const std::uint8_t> data) {
    SysExStream stream;
    taureon::sysex::SysExStreamParser parser;
    std::size_t frame_start = 0;
    std::optional<std::size_t> outside_start;

    const auto flush_outside = [&](const std::size_t end) {
        if (!outside_start) return;
        stream.issues.push_back({ErrorCode::outside_sysex,
                                 "Fremdbytes außerhalb von SysEx bis Byte " + std::to_string(end - 1),
                                 std::nullopt, *outside_start});
        outside_start.reset();
    };

    // Feeding single bytes is the only way to obtain exact offsets from the shared
    // parser; callers bound the input with max_sysex_file_size.
    for (std::size_t offset = 0; offset < data.size(); ++offset) {
        if (stream.issues.size() >= max_stream_issues) {
            stream.issues.push_back({ErrorCode::too_many_issues,
                                     "Prüfung nach " + std::to_string(max_stream_issues) +
                                         " Strukturfehlern beendet",
                                     std::nullopt, offset});
            return stream;
        }
        const auto byte = data[offset];
        const bool was_inside = parser.inside_frame();
        auto batch = parser.consume(data.subspan(offset, 1));
        if (!batch.realtime.empty()) {
            stream.realtime_byte_count += batch.realtime.size();
            continue;
        }

        if (!was_inside) {
            if (byte == sysex_start) {
                flush_outside(offset);
                frame_start = offset;
            } else if (byte == sysex_end) {
                flush_outside(offset);
                stream.issues.push_back(
                    {ErrorCode::orphan_end_byte, "SysEx-Endbyte F7 ohne Startbyte", std::nullopt, offset});
            } else if (!outside_start) {
                outside_start = offset;
            }
            continue;
        }

        for (auto& frame : batch.frames) {
            const bool complete = frame.status == taureon::sysex::SysExFrameStatus::complete;
            stream.frames.push_back({frame_start, std::move(frame.bytes), complete});
            if (complete) continue;
            if (byte == sysex_start) {
                stream.issues.push_back({ErrorCode::truncated_frame,
                                         "Neue SysEx-Nachricht beginnt, bevor die vorherige beendet wurde",
                                         stream.frames.size(), frame_start});
            } else {
                stream.issues.push_back({ErrorCode::non_7bit_data,
                                         "Ungültiges Datenbyte " + hex(byte) + " innerhalb einer SysEx-Nachricht",
                                         stream.frames.size(), offset});
            }
        }
        if (byte == sysex_start) frame_start = offset;
    }

    for (auto& frame : parser.finish()) {
        stream.frames.push_back({frame_start, std::move(frame.bytes), false});
        stream.issues.push_back({ErrorCode::truncated_frame, "SysEx-Nachricht endet ohne F7",
                                 stream.frames.size(), frame_start});
    }
    flush_outside(data.size());
    return stream;
}

Result<D50Message> parse_d50_message(const std::span<const std::uint8_t> frame) {
    if (frame.size() < control_size) return Error{ErrorCode::short_frame, "D-50-Nachricht ist zu kurz"};
    if (frame.front() != sysex_start || frame.back() != sysex_end) {
        return Error{ErrorCode::invalid_frame, "SysEx-Nachricht benötigt F0 am Anfang und F7 am Ende"};
    }
    const auto inner = frame.subspan(1, frame.size() - 2);
    if (std::any_of(inner.begin(), inner.end(), exceeds_seven_bits)) {
        return Error{ErrorCode::non_7bit_data, "SysEx enthält ein Datenbyte außerhalb des 7-Bit-Bereichs"};
    }
    if (frame[1] != roland_manufacturer_id) {
        return Error{ErrorCode::foreign_manufacturer, "SysEx stammt nicht von Roland"};
    }
    if (frame[3] != d50_model_id) {
        return Error{ErrorCode::other_roland_model, "Roland-SysEx erkannt, aber nicht D-50"};
    }
    const auto device = DeviceId::from(frame[2]);
    if (!device) return Error{ErrorCode::invalid_device_id, "Ungültige D-50 Device ID " + hex(frame[2])};

    D50Message message;
    message.command = static_cast<Command>(frame[4]);
    message.device_id = *device;
    if (is_control_command(message.command)) {
        if (frame.size() != control_size) {
            return Error{ErrorCode::invalid_frame, "Handshake-Steuernachricht besitzt eine ungültige Länge"};
        }
        return message;
    }
    const bool is_data = is_data_command(message.command);
    if (!is_data && !is_range_command(message.command)) {
        return Error{ErrorCode::unsupported_command, "Nicht unterstützte D-50 Command ID " + hex(frame[4])};
    }
    if (frame.size() < data_overhead) return Error{ErrorCode::short_frame, "D-50-Nachricht ist zu kurz"};

    const auto body = frame.subspan(header_size, frame.size() - header_size - 2);
    const auto payload = body.subspan(3);
    message.address = Address(body[0], body[1], body[2]);
    if (is_data) {
        if (payload.empty()) return Error{ErrorCode::empty_data, "D-50-Datennachricht enthält keine Nutzdaten"};
        if (payload.size() > max_frame_data) {
            return Error{ErrorCode::data_too_large,
                         "D-50-Nutzdaten überschreiten " + std::to_string(max_frame_data) + " Byte"};
        }
    } else {
        if (frame.size() != range_size) {
            return Error{ErrorCode::invalid_frame, "Anforderungsnachricht besitzt eine ungültige Länge"};
        }
        message.size = Address(payload[0], payload[1], payload[2]);
    }
    if (roland_checksum(body) != frame[frame.size() - 2]) {
        return Error{ErrorCode::invalid_checksum, "Ungültige D-50-Prüfsumme", std::nullopt, std::nullopt,
                     message.address};
    }
    if (is_data) message.data.assign(payload.begin(), payload.end());
    return message;
}

ByteVector build_data_message(const Command command, const DeviceId device, const Address address,
                              const std::span<const std::uint8_t> data) {
    if (!is_data_command(command)) throw std::invalid_argument("data message requires DT1 or DAT");
    if (data.empty() || data.size() > max_frame_data) {
        throw std::invalid_argument("data message requires 1..256 payload bytes");
    }
    if (std::any_of(data.begin(), data.end(), exceeds_seven_bits)) {
        throw std::invalid_argument("data message requires seven-bit payload");
    }
    auto frame = message_header(command, device);
    frame.reserve(data.size() + data_overhead);
    append(frame, address.bytes());
    append(frame, data);
    append_checksum_and_end(frame);
    return frame;
}

ByteVector build_range_message(const Command command, const DeviceId device, const Address address,
                               const Address size) {
    if (!is_range_command(command)) throw std::invalid_argument("range message requires RQ1, WSD or RQD");
    auto frame = message_header(command, device);
    append(frame, address.bytes());
    append(frame, size.bytes());
    append_checksum_and_end(frame);
    return frame;
}

ByteVector build_control_message(const Command command, const DeviceId device) {
    if (!is_control_command(command)) {
        throw std::invalid_argument("control message requires ACK, EOD, ERR or RJC");
    }
    auto frame = message_header(command, device);
    frame.push_back(sysex_end);
    return frame;
}

}  // namespace d50
