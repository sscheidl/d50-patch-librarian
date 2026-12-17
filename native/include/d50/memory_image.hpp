#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace d50 {

// Addressed D-50 memory rebuilt from messages in any order and segmentation.
// Only the temporary area and the bank area exist, so memory use is bounded.
class MemoryImage {
public:
    MemoryImage();

    struct WriteOutcome {
        std::size_t new_bytes{};
        std::size_t repeated_bytes{};
    };

    // All-or-nothing: an out-of-range or conflicting message changes no cell.
    [[nodiscard]] Result<WriteOutcome> write(Address start, std::span<const std::uint8_t> data,
                                             std::size_t frame_index);

    [[nodiscard]] std::size_t temporary_byte_count() const noexcept { return temporary_.filled; }
    [[nodiscard]] std::size_t bank_byte_count() const noexcept { return bank_.filled; }
    [[nodiscard]] std::size_t byte_count() const noexcept { return temporary_.filled + bank_.filled; }
    [[nodiscard]] bool temporary_complete() const noexcept { return temporary_.complete(); }
    [[nodiscard]] bool bank_complete() const noexcept { return bank_.complete(); }

    // Slot of the only complete, aligned patch in patch memory, provided that
    // nothing else is present in the image.
    [[nodiscard]] std::optional<std::size_t> sole_patch_slot() const;

    [[nodiscard]] Result<ByteVector> read(Address start, std::size_t length) const;

private:
    struct Region {
        Region(Address region_start, std::size_t size);
        [[nodiscard]] bool contains(std::uint32_t start, std::size_t length) const noexcept;
        [[nodiscard]] bool complete() const noexcept { return filled == values.size(); }

        std::uint32_t base;
        ByteVector values;
        std::vector<std::size_t> source_frame;  // 0 = never written
        std::size_t filled{};
    };

    [[nodiscard]] const Region* region_for(std::uint32_t start, std::size_t length) const noexcept;

    Region temporary_;
    Region bank_;
};

}  // namespace d50
