// Test-only batch tool for tests/tools/differential.py: prints one line per .syx file.
#include <d50/bank.hpp>
#include <d50/sha256.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

void print(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    const auto result = d50::inspect_sysex(d50::ByteVector(text.begin(), text.end()));
    std::string content = "-";
    std::string canonical = "-";
    if (result.bank) {
        content = d50::sha256_hex(result.bank->payload());
        canonical = d50::sha256_hex(d50::serialize_bank(*result.bank, result.bank->device_id()));
    } else if (result.single) {
        content = result.single->patch.sha256();
        canonical = d50::sha256_hex(d50::serialize_single_patch(result.single->patch, result.single->device_id));
    }
    std::cout << path.filename().string() << '\t' << d50::to_string(result.type) << '\t' << result.frame_count << '\t'
              << result.data_byte_count << '\t' << (result.device_id ? std::to_string(result.device_id->value()) : "-")
              << '\t' << content << '\t' << canonical << '\t'
              << (result.issues.empty() ? "-" : d50::to_string(result.issues.front().code)) << '\n';
}

}  // namespace

int main(const int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: d50_inspect <directory>\n";
        return 2;
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(argv[1])) files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const auto& file : files) print(file);
    return 0;
}
