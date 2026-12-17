#include <d50/memory_image.hpp>

#include <algorithm>

namespace d50 {

MemoryImage::Region::Region(const Address region_start, const std::size_t size)
    : base(region_start.linear()), values(size), source_frame(size) {}

bool MemoryImage::Region::contains(const std::uint32_t start, const std::size_t length) const noexcept {
    return start >= base && length <= values.size() && start - base <= values.size() - length;
}

MemoryImage::MemoryImage() : temporary_(temporary_start, patch_size), bank_(bank_start, bank_payload_size) {}

const MemoryImage::Region* MemoryImage::region_for(const std::uint32_t start,
                                                   const std::size_t length) const noexcept {
    if (temporary_.contains(start, length)) return &temporary_;
    if (bank_.contains(start, length)) return &bank_;
    return nullptr;
}

Result<MemoryImage::WriteOutcome> MemoryImage::write(const Address start,
                                                     const std::span<const std::uint8_t> data,
                                                     const std::size_t frame_index) {
    Region* region = temporary_.contains(start.linear(), data.size()) ? &temporary_
                     : bank_.contains(start.linear(), data.size())    ? &bank_
                                                                      : nullptr;
    if (data.empty() || region == nullptr) {
        return Error{ErrorCode::address_out_of_range,
                     "Daten liegen außerhalb der D-50 Temporary- und Bankbereiche", frame_index,
                     std::nullopt, start};
    }
    const std::size_t first = start.linear() - region->base;
    for (std::size_t index = 0; index < data.size(); ++index) {
        const auto source = region->source_frame[first + index];
        if (source != 0 && region->values[first + index] != data[index]) {
            return Error{ErrorCode::conflicting_overlap,
                         "Widersprüchliche Daten für dieselbe Adresse; zuerst in Nachricht " +
                             std::to_string(source),
                         frame_index, std::nullopt, start.advanced_by(static_cast<std::uint32_t>(index))};
        }
    }
    WriteOutcome outcome;
    for (std::size_t index = 0; index < data.size(); ++index) {
        auto& source = region->source_frame[first + index];
        if (source != 0) {
            ++outcome.repeated_bytes;
            continue;
        }
        source = std::max<std::size_t>(frame_index, 1);
        region->values[first + index] = data[index];
        ++outcome.new_bytes;
    }
    region->filled += outcome.new_bytes;
    return outcome;
}

std::optional<std::size_t> MemoryImage::sole_patch_slot() const {
    if (temporary_.filled != 0 || bank_.filled != patch_size) return std::nullopt;
    const auto& sources = bank_.source_frame;
    const auto first = std::find_if(sources.begin(), sources.end(),
                                    [](const std::size_t source) { return source != 0; });
    const auto offset = static_cast<std::size_t>(first - sources.begin());
    if (offset % patch_size != 0 || offset >= patch_memory_size) return std::nullopt;
    const auto end = first + static_cast<std::ptrdiff_t>(patch_size);
    if (std::find(first, end, std::size_t{0}) != end) return std::nullopt;
    return offset / patch_size;
}

Result<ByteVector> MemoryImage::read(const Address start, const std::size_t length) const {
    const auto* region = region_for(start.linear(), length);
    if (region == nullptr) {
        return Error{ErrorCode::address_out_of_range, "Adressbereich liegt außerhalb des D-50-Speichers",
                     std::nullopt, std::nullopt, start};
    }
    const std::size_t first = start.linear() - region->base;
    for (std::size_t index = 0; index < length; ++index) {
        if (region->source_frame[first + index] == 0) {
            return Error{ErrorCode::missing_data, "Adressierter Speicher ist unvollständig", std::nullopt,
                         std::nullopt, start.advanced_by(static_cast<std::uint32_t>(index))};
        }
    }
    const auto begin = region->values.begin() + static_cast<std::ptrdiff_t>(first);
    return ByteVector(begin, begin + static_cast<std::ptrdiff_t>(length));
}

}  // namespace d50
