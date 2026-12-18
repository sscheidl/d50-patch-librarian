#pragma once

#include <d50/bank.hpp>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace d50::testing {

// Fixtures written by tests/tools/generate_fixtures.py (fully synthetic).
[[nodiscard]] std::filesystem::path fixture_path(std::string_view name);
// Original golden files of the Python project in <repository>/tests/fixtures.
[[nodiscard]] std::filesystem::path legacy_fixture_path(std::string_view name);

[[nodiscard]] ByteVector read_file(const std::filesystem::path& path);
[[nodiscard]] std::vector<std::vector<std::string>> read_tsv(const std::filesystem::path& path);

[[nodiscard]] Bank documented_bank();  // every parameter inside its documented range
[[nodiscard]] Bank legacy_golden_bank();  // structurally valid, parameters partly out of range

[[nodiscard]] DeviceId device(int value);
[[nodiscard]] ByteVector join(const std::vector<ByteVector>& frames);

}  // namespace d50::testing
