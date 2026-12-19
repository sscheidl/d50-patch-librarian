#pragma once

#include <d50/bank.hpp>

#include <chrono>

namespace d50::protocol {

// Shortest accepted and default pause between the seven messages; taken over from
// Python 0.4.2 and deliberately conservative.
inline constexpr std::chrono::milliseconds minimum_preview_delay{20};
inline constexpr std::chrono::milliseconds default_preview_delay{50};
inline constexpr std::chrono::milliseconds maximum_preview_delay{1'000};

// The seven DT1 messages of the temporary area. Parses its own output again and fails
// if any message would address something else.
[[nodiscard]] Result<std::vector<ByteVector>> preview_messages(const Patch& patch, DeviceId device);

}  // namespace d50::protocol
