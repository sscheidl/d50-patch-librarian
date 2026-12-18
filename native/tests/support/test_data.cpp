#include "support/test_data.hpp"

#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace d50::testing {

std::filesystem::path fixture_path(const std::string_view name) {
    return std::filesystem::path(D50_FIXTURE_DIR) / name;
}

std::filesystem::path legacy_fixture_path(const std::string_view name) {
    return std::filesystem::path(D50_LEGACY_FIXTURE_DIR) / name;
}

ByteVector read_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("cannot open " + path.string());
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    return {text.begin(), text.end()};
}

std::vector<std::vector<std::string>> read_tsv(const std::filesystem::path& path) {
    std::ifstream stream(path);
    if (!stream) throw std::runtime_error("cannot open " + path.string());
    std::vector<std::vector<std::string>> rows;
    for (std::string line; std::getline(stream, line);) {
        if (line.empty() || line.front() == '#') continue;
        std::vector<std::string> cells;
        std::size_t start = 0;
        for (auto end = line.find('\t'); end != std::string::npos; end = line.find('\t', start)) {
            cells.push_back(line.substr(start, end - start));
            start = end + 1;
        }
        cells.push_back(line.substr(start));
        rows.push_back(std::move(cells));
    }
    return rows;
}

Bank documented_bank() { return parse_bank(read_file(fixture_path("documented_bank.syx"))).value(); }

Bank legacy_golden_bank() { return parse_bank(read_file(legacy_fixture_path("valid_full_bank.syx"))).value(); }

DeviceId device(const int value) {
    const auto id = DeviceId::from(value);
    if (!id) throw std::out_of_range("test device id");
    return *id;
}

ByteVector join(const std::vector<ByteVector>& frames) {
    ByteVector bytes;
    for (const auto& frame : frames) bytes.insert(bytes.end(), frame.begin(), frame.end());
    return bytes;
}

}  // namespace d50::testing
