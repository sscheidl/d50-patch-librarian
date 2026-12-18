#include <d50/charset.hpp>

#include <algorithm>
#include <cstdio>

namespace d50 {
namespace {

bool is_continuation(const char ch) noexcept { return (static_cast<unsigned char>(ch) & 0xC0U) == 0x80U; }

}  // namespace

std::size_t utf8_length(const std::string_view text) noexcept {
    return static_cast<std::size_t>(
        std::count_if(text.begin(), text.end(), [](const char ch) { return !is_continuation(ch); }));
}

Status validate_name(const std::string_view name, const std::size_t max_length,
                     const std::string_view field) {
    if (utf8_length(name) > max_length) {
        return Error{ErrorCode::name_too_long,
                     std::string(field) + " ist länger als " + std::to_string(max_length) + " Zeichen"};
    }
    const auto invalid = name.find_first_not_of(name_characters);
    if (invalid != std::string_view::npos) {
        // Show the whole UTF-8 sequence, not just its first byte.
        auto end = invalid + 1;
        while (end < name.size() && is_continuation(name[end])) ++end;
        return Error{ErrorCode::invalid_character,
                     std::string(field) + " enthält das unzulässige Zeichen „" +
                         std::string(name.substr(invalid, end - invalid)) +
                         "“; erlaubt sind Leerzeichen, A–Z, a–z, 0–9 und -"};
    }
    return ok();
}

Status encode_name(const std::string_view name, const std::span<std::uint8_t> target,
                   const std::string_view field) {
    if (auto valid = validate_name(name, target.size(), field); !valid) return valid;
    std::fill(target.begin(), target.end(), std::uint8_t{0});
    for (std::size_t index = 0; index < name.size(); ++index) {
        target[index] = static_cast<std::uint8_t>(name_characters.find(name[index]));
    }
    return ok();
}

Result<std::string> decode_name(const std::span<const std::uint8_t> data, const std::string_view field) {
    std::string text;
    text.reserve(data.size());
    for (std::size_t index = 0; index < data.size(); ++index) {
        if (data[index] >= name_characters.size()) {
            char code[8];
            std::snprintf(code, sizeof code, "%02Xh", static_cast<unsigned>(data[index]));
            return Error{ErrorCode::invalid_name_byte, std::string(field) + " enthält den ungültigen Zeichencode " +
                                                           code + " an Position " + std::to_string(index + 1)};
        }
        text.push_back(name_characters[data[index]]);
    }
    text.erase(text.find_last_not_of(' ') + 1);
    return text;
}

}  // namespace d50
