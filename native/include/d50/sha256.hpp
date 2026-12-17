#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace d50 {

// Lower-case hexadecimal SHA-256, the identity used by the .d50proj format.
[[nodiscard]] std::string sha256_hex(std::span<const std::uint8_t> data);

}  // namespace d50
