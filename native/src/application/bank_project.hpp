#pragma once

#include <d50/bank.hpp>
#include <d50/patch.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace d50::application {

inline constexpr int minimum_rating = 0;  // 0 = not rated
inline constexpr int maximum_rating = 6;

// Where a patch came from. Unknown facts stay unset and are never guessed.
struct PatchOrigin {
    std::optional<DeviceId> device_id;
    std::string bank;  // display name only, never a directory
    std::optional<std::size_t> slot;
    // SHA-256 of the bank reverb the patch was made with; unset = unknown.
    std::optional<std::string> reverb_sha256;

    bool operator==(const PatchOrigin&) const = default;
};

struct PatchSlot {
    Patch patch;
    PatchOrigin origin;
    // Set only when the user deliberately keeps the patch with a different reverb.
    std::optional<std::string> accepted_reverb_sha256;
    std::string category;
    int rating{minimum_rating};
    std::string notes;
    std::optional<std::size_t> original_position;
    std::uint64_t sequence{};

    bool operator==(const PatchSlot&) const = default;
};

enum class ReverbStatus {
    fixed,           // reverb 1..16 is built into the device
    matching,        // the project holds exactly the original reverb
    accepted,        // the user chose the project's reverb instead of the original
    source_missing,  // the original or the project's reverb is unknown
    conflict,        // the project holds a different reverb
};

// Immutable slots and reverbs are shared, so a project copy is cheap enough to be
// an undo state and a transfer snapshot.
struct BankProject {
    // Largest sequence and counter a project file may hold.
    static constexpr auto max_sequence = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() - 1);

    std::string label{"Neue Bank"};
    DeviceId device_id;
    std::array<std::shared_ptr<const PatchSlot>, patch_count> slots;  // null = empty slot
    std::map<int, std::shared_ptr<const Reverb>> reverbs;             // any subset of 17..32
    std::string source_name;
    std::uint64_t next_sequence{};

    // The number for a newly added patch: higher than every existing one and never above
    // max_sequence. At the limit all slots are renumbered in their present order.
    [[nodiscard]] std::uint64_t take_sequence();

    [[nodiscard]] static BankProject from_bank(const Bank& bank, std::string source_name);

    [[nodiscard]] std::size_t occupied_count() const;
    [[nodiscard]] std::vector<std::size_t> empty_slots() const;
    [[nodiscard]] std::vector<int> missing_reverbs() const;
    [[nodiscard]] ReverbStatus reverb_status(const PatchSlot& slot) const;

    // Compares content, not shared pointers.
    bool operator==(const BankProject& other) const;
};

// Patch origins of a bank, including the hash of each patch's own bank reverb.
[[nodiscard]] PatchOrigin origin_in_bank(const Bank& bank, std::size_t slot, std::string source_name);
[[nodiscard]] PatchOrigin origin_of_single(const SinglePatch& single, std::string source_name);

[[nodiscard]] std::string slot_label(std::size_t slot);  // "1-1" .. "8-8"

}  // namespace d50::application
