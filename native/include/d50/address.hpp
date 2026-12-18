#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>

namespace d50 {

// Roland three-byte address: every byte carries seven significant bits, so all
// arithmetic happens on the linear value and never on a 24-bit integer.
class Address {
public:
    static constexpr std::uint32_t space_size = 128U * 128U * 128U;

    constexpr Address() = default;

    // Precondition violations are programming errors; untrusted bytes are checked
    // for seven bits by the frame parser before an Address is created.
    constexpr Address(const std::uint8_t high, const std::uint8_t middle, const std::uint8_t low)
        : bytes_{high, middle, low} {
        if (((high | middle | low) & 0x80U) != 0U) {
            throw std::out_of_range("D-50 address byte exceeds seven bits");
        }
    }

    [[nodiscard]] static constexpr Address from_linear(const std::uint32_t value) {
        if (value >= space_size) throw std::out_of_range("D-50 address outside the 7-bit space");
        return {static_cast<std::uint8_t>(value >> 14U),
                static_cast<std::uint8_t>((value >> 7U) & 0x7FU),
                static_cast<std::uint8_t>(value & 0x7FU)};
    }

    [[nodiscard]] constexpr std::uint32_t linear() const noexcept {
        return (static_cast<std::uint32_t>(bytes_[0]) << 14U) |
               (static_cast<std::uint32_t>(bytes_[1]) << 7U) | bytes_[2];
    }

    [[nodiscard]] constexpr Address advanced_by(const std::uint32_t amount) const {
        if (amount >= space_size) throw std::out_of_range("D-50 address step outside the 7-bit space");
        return from_linear(linear() + amount);
    }

    [[nodiscard]] constexpr std::span<const std::uint8_t, 3> bytes() const noexcept { return bytes_; }
    [[nodiscard]] std::string to_string() const;  // "02 03 40"

    constexpr auto operator<=>(const Address&) const = default;

private:
    std::array<std::uint8_t, 3> bytes_{};
};

}  // namespace d50
