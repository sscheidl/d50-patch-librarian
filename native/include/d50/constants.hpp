#pragma once

#include <d50/address.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// Memory map and message constants. Source of every value: docs/PROTOCOL_EVIDENCE.md.
namespace d50 {

using ByteVector = std::vector<std::uint8_t>;

inline constexpr std::uint8_t sysex_start = 0xF0;
inline constexpr std::uint8_t sysex_end = 0xF7;
inline constexpr std::uint8_t roland_manufacturer_id = 0x41;
inline constexpr std::uint8_t d50_model_id = 0x14;

enum class Command : std::uint8_t {
    request_data_1 = 0x11,  // RQ1
    data_set_1 = 0x12,      // DT1
    want_to_send = 0x40,    // WSD
    request_data = 0x41,    // RQD
    data_set = 0x42,        // DAT
    acknowledge = 0x43,     // ACK
    end_of_data = 0x45,     // EOD
    communication_error = 0x4E,  // ERR
    rejection = 0x4F,       // RJC
};

class DeviceId {
public:
    static constexpr int maximum = 0x1F;

    constexpr DeviceId() = default;
    [[nodiscard]] static constexpr std::optional<DeviceId> from(const int value) noexcept {
        if (value < 0 || value > maximum) return std::nullopt;
        return DeviceId(static_cast<std::uint8_t>(value));
    }
    [[nodiscard]] constexpr std::uint8_t value() const noexcept { return value_; }
    constexpr auto operator<=>(const DeviceId&) const = default;

private:
    constexpr explicit DeviceId(const std::uint8_t value) : value_(value) {}
    std::uint8_t value_{};
};

// Roland caps one data message at 256 payload bytes.
inline constexpr std::size_t max_frame_data = 256;

inline constexpr std::size_t patch_block_size = 64;
inline constexpr std::size_t patch_block_count = 7;
inline constexpr std::size_t patch_size = patch_block_size * patch_block_count;
inline constexpr std::size_t patch_count = 64;
inline constexpr std::size_t reverb_size = 376;
inline constexpr std::size_t reverb_count = 16;
inline constexpr int first_bank_reverb = 17;
inline constexpr int last_bank_reverb = 32;

inline constexpr std::size_t patch_memory_size = patch_count * patch_size;
inline constexpr std::size_t reverb_memory_size = reverb_count * reverb_size;
inline constexpr std::size_t bank_payload_size = patch_memory_size + reverb_memory_size;

inline constexpr Address temporary_start{0x00, 0x00, 0x00};
inline constexpr Address bank_start{0x02, 0x00, 0x00};
inline constexpr Address reverb_memory_start{0x03, 0x60, 0x00};

inline constexpr std::size_t canonical_bank_frame_count = 136;
inline constexpr std::size_t canonical_bank_file_size = 36'048;
inline constexpr std::size_t canonical_single_file_size = 518;

// Offsets inside a 448-byte patch.
inline constexpr std::size_t upper_common_offset = 128;
inline constexpr std::size_t lower_common_offset = 320;
inline constexpr std::size_t patch_common_offset = 384;
inline constexpr std::size_t patch_name_length = 18;
inline constexpr std::size_t tone_name_length = 10;
inline constexpr std::size_t key_mode_offset = patch_common_offset + 0x12;
inline constexpr std::size_t reverb_type_offset = patch_common_offset + 0x1E;
inline constexpr std::size_t reverb_balance_offset = patch_common_offset + 0x1F;

// Resource limits for untrusted input. A canonical bank has 36,048 bytes; the
// worst sensible segmentation (one data byte per frame) stays below 400 KiB.
inline constexpr std::size_t max_sysex_file_size = 1024U * 1024U;
inline constexpr std::size_t max_stream_issues = 32;

using PatchBytes = std::array<std::uint8_t, patch_size>;
using ReverbBytes = std::array<std::uint8_t, reverb_size>;

[[nodiscard]] constexpr Address patch_slot_address(const std::size_t slot) {
    if (slot >= patch_count) throw std::out_of_range("patch slot must be 0..63");
    return bank_start.advanced_by(static_cast<std::uint32_t>(slot * patch_size));
}

[[nodiscard]] constexpr Address reverb_address(const int number) {
    if (number < first_bank_reverb || number > last_bank_reverb) {
        throw std::out_of_range("bank reverb must be 17..32");
    }
    return reverb_memory_start.advanced_by(
        static_cast<std::uint32_t>(static_cast<std::size_t>(number - first_bank_reverb) * reverb_size));
}

}  // namespace d50
