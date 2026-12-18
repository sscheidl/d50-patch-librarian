#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>
#include <d50/memory_image.hpp>
#include <d50/parameter_spec.hpp>
#include <d50/patch.hpp>

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace d50 {

// A complete bank: exactly 64 patches and the reverbs 17..32 in order.
class Bank {
public:
    [[nodiscard]] static Result<Bank> create(std::vector<Patch> patches, std::vector<Reverb> reverbs,
                                             DeviceId device);
    [[nodiscard]] static Result<Bank> from_memory(const MemoryImage& memory, DeviceId device);

    [[nodiscard]] const std::vector<Patch>& patches() const noexcept { return patches_; }
    [[nodiscard]] const std::vector<Reverb>& reverbs() const noexcept { return reverbs_; }
    [[nodiscard]] DeviceId device_id() const noexcept { return device_; }
    [[nodiscard]] ByteVector payload() const;  // 34,688 bytes from 02 00 00
    [[nodiscard]] std::vector<ParameterIssue> parameter_issues() const;

    bool operator==(const Bank&) const = default;

private:
    Bank() = default;

    std::vector<Patch> patches_;
    std::vector<Reverb> reverbs_;
    DeviceId device_;
};

enum class DumpType {
    full_bank,
    partial_bank,
    single_patch_temporary,
    single_patch_memory,
    valid_other,
    corrupt,
    roland_other_model,
    foreign_sysex,
    not_sysex,
};

[[nodiscard]] const char* to_string(DumpType type) noexcept;  // stable identifiers of the old tool

struct SinglePatch {
    Patch patch;
    DeviceId device_id;
    std::optional<std::size_t> source_slot;  // only for patch-memory dumps
};

// Result of inspecting one untrusted file. `importable()` is true only if the
// content has actually been decoded, never from the address range alone.
struct Inspection {
    DumpType type{DumpType::not_sysex};
    std::size_t frame_count{};
    std::size_t data_byte_count{};
    std::optional<DeviceId> device_id;
    std::vector<Error> issues;
    std::optional<Bank> bank;
    std::optional<SinglePatch> single;
    std::vector<ParameterIssue> parameter_issues;

    [[nodiscard]] bool importable() const noexcept { return bank.has_value() || single.has_value(); }
    // Structurally decoded and inside every documented parameter range.
    [[nodiscard]] bool within_documented_ranges() const noexcept {
        return importable() && parameter_issues.empty();
    }
};

[[nodiscard]] Inspection inspect_sysex(std::span<const std::uint8_t> data);

[[nodiscard]] Result<Bank> parse_bank(std::span<const std::uint8_t> data);
[[nodiscard]] Result<SinglePatch> parse_single_patch(std::span<const std::uint8_t> data);

// Canonical segmentation: 135 x 256 + 1 x 128 payload bytes.
[[nodiscard]] std::vector<ByteVector> bank_frames(const Bank& bank, DeviceId device, Command command);
[[nodiscard]] ByteVector serialize_bank(const Bank& bank, DeviceId device);

// Seven temporary-area DT1 messages, patch common block last.
[[nodiscard]] std::vector<ByteVector> single_patch_frames(const Patch& patch, DeviceId device);
[[nodiscard]] ByteVector serialize_single_patch(const Patch& patch, DeviceId device);

}  // namespace d50
