#pragma once

#include <d50/error.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace d50 {

// D-50 names use a compact 6-bit code, not ASCII.
inline constexpr std::string_view name_characters =
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";
static_assert(name_characters.size() == 64);

// Number of code points, so a limit message is right for non-ASCII input too.
[[nodiscard]] std::size_t utf8_length(std::string_view text) noexcept;

[[nodiscard]] Status validate_name(std::string_view name, std::size_t max_length, std::string_view field);

// Writes the encoded name padded with spaces (code 0). `target` is untouched on error.
[[nodiscard]] Status encode_name(std::string_view name, std::span<std::uint8_t> target,
                                 std::string_view field);

// Trailing spaces are padding and not part of the returned name.
[[nodiscard]] Result<std::string> decode_name(std::span<const std::uint8_t> data, std::string_view field);

}  // namespace d50
