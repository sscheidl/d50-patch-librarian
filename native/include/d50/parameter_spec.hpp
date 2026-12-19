#pragma once

#include <d50/constants.hpp>
#include <d50/patch.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Documented parameter ranges (Roland MIDI implementation, tables 3.6-3.9).
// A structurally valid patch may still violate them; such data can be inspected,
// edited and stored byte-exactly but is never offered for hardware transfer.
namespace d50 {

struct ParameterIssue {
    std::string block;      // "Upper Partial 1", "Patch", "Reverb 23", ...
    std::string parameter;  // Roland parameter name
    std::size_t offset{};   // offset inside the block
    std::uint8_t value{};
    std::uint8_t maximum{};

    [[nodiscard]] std::string describe() const;
    bool operator==(const ParameterIssue&) const = default;
};

[[nodiscard]] std::vector<ParameterIssue> check_parameters(const Patch& patch);
[[nodiscard]] std::vector<ParameterIssue> check_parameters(const Reverb& reverb);

}  // namespace d50
