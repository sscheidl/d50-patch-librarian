#include <d50/patch.hpp>

#include <d50/charset.hpp>
#include <d50/sha256.hpp>

#include <algorithm>
#include <stdexcept>

namespace d50 {
namespace {

using Block = std::array<std::uint8_t, patch_block_size>;

bool exceeds_seven_bits(const std::uint8_t byte) { return byte > 0x7F; }

void encode_builtin_name(const std::string_view name, const std::span<std::uint8_t> target) {
    if (!encode_name(name, target, "Name")) throw std::logic_error("built-in name is invalid");
}

// Offsets and neutral values refer to docs/PROTOCOL_EVIDENCE.md, tables 3.6-3.8.
Block init_saw_partial() {
    Block data{};
    data[0x00] = 24;   // WG pitch coarse
    data[0x01] = 50;   // WG pitch fine 0
    data[0x02] = 11;   // WG keyfollow 1
    data[0x06] = 1;    // waveform sawtooth
    data[0x09] = 7;    // PW velocity range 0
    // 0x0A is the PW LFO select (0..5). The Python 0.4.2 template stored 50 there,
    // which is outside the documented range; "+1" (0) is the neutral value.
    data[0x0C] = 7;    // PW aftertouch range 0
    data[0x0D] = 100;  // TVF cutoff
    data[0x0F] = 11;   // TVF keyfollow 1
    data[0x10] = 27;   // TVF bias point
    data[0x11] = 7;    // TVF bias level 0
    data[0x22] = 7;    // TVF aftertouch range 0
    data[0x23] = 100;  // TVA level
    data[0x24] = 50;   // TVA velocity range 0
    data[0x25] = 27;   // TVA bias point
    data[0x26] = 12;   // TVA bias level 0
    data[0x28] = 50;   // TVA envelope times 2..5
    data[0x29] = 50;
    data[0x2A] = 50;
    data[0x2B] = 20;
    data[0x2C] = 100;  // TVA envelope levels 1..3 and sustain
    data[0x2D] = 100;
    data[0x2E] = 100;
    data[0x2F] = 100;
    data[0x35] = 7;    // TVA aftertouch range 0
    return data;
}

Block init_tone_common(const std::string_view name, const std::uint8_t partial_mute) {
    Block data{};
    encode_builtin_name(name, std::span(data).first(tone_name_length));
    std::fill_n(data.begin() + 0x11, 5, std::uint8_t{50});  // pitch envelope levels 0
    data[0x26] = 12;  // low EQ gain 0
    data[0x29] = 12;  // high EQ gain 0
    data[0x2E] = partial_mute;
    data[0x2F] = 50;  // partial balance centre
    return data;
}

Block init_patch_common() {
    Block data{};
    encode_builtin_name("INIT SAW", std::span(data).first(patch_name_length));
    data[0x13] = 24;   // split point, unused in Whole mode (key mode 0)
    data[0x16] = 24;   // key shift 0
    data[0x17] = 24;
    data[0x18] = 50;   // fine tune 0
    data[0x19] = 50;
    data[0x1B] = 12;   // aftertouch bend 0
    data[0x20] = 100;  // total volume
    data[0x21] = 50;   // tone balance centre
    return data;
}

}  // namespace

Result<Patch> Patch::decode(const std::span<const std::uint8_t> raw) {
    if (raw.size() != patch_size) {
        return Error{ErrorCode::missing_data, "Ein D-50-Patch muss " + std::to_string(patch_size) +
                                                  " Byte enthalten, erhalten: " + std::to_string(raw.size())};
    }
    if (std::any_of(raw.begin(), raw.end(), exceeds_seven_bits)) {
        return Error{ErrorCode::non_7bit_data, "Patchdaten enthalten ein Byte außerhalb des 7-Bit-Bereichs"};
    }
    auto name = decode_name(raw.subspan(patch_common_offset, patch_name_length), "Patchname");
    if (!name) return name.error();
    auto upper = decode_name(raw.subspan(upper_common_offset, tone_name_length), "Upper Tone-Name");
    if (!upper) return upper.error();
    auto lower = decode_name(raw.subspan(lower_common_offset, tone_name_length), "Lower Tone-Name");
    if (!lower) return lower.error();
    if (raw[reverb_type_offset] >= last_bank_reverb) {
        return Error{ErrorCode::invalid_reverb_type,
                     "Ungültiger gespeicherter Reverb Type " + std::to_string(raw[reverb_type_offset]) +
                         "; zulässig sind 0 bis 31"};
    }

    Patch patch;
    std::copy(raw.begin(), raw.end(), patch.raw_.begin());
    patch.name_ = std::move(name).value();
    patch.upper_tone_name_ = std::move(upper).value();
    patch.lower_tone_name_ = std::move(lower).value();
    return patch;
}

Patch Patch::init_saw() {
    // All partials hold valid neutral data; the tone mute switches leave only
    // Upper Partial 1 audible.
    const auto partial = init_saw_partial();
    const std::array<Block, patch_block_count> blocks{
        partial, partial, init_tone_common("INIT SAW", 1),
        partial, partial, init_tone_common("INIT OFF", 0),
        init_patch_common()};
    PatchBytes raw{};
    auto position = raw.begin();
    for (const auto& block : blocks) position = std::copy(block.begin(), block.end(), position);
    return decode(raw).value();
}

std::string Patch::sha256() const { return sha256_hex(raw_); }

Result<Patch> Patch::renamed(const std::string_view new_name) const {
    auto raw = raw_;
    if (auto encoded = encode_name(new_name, std::span(raw).subspan(patch_common_offset, patch_name_length),
                                   "Patchname");
        !encoded) {
        return encoded.error();
    }
    return decode(raw);
}

Result<Reverb> Reverb::create(const int number, const std::span<const std::uint8_t> raw) {
    if (number < first_bank_reverb || number > last_bank_reverb) {
        return Error{ErrorCode::invalid_reverb_type, "Reverbnummer muss zwischen 17 und 32 liegen"};
    }
    if (raw.size() != reverb_size) {
        return Error{ErrorCode::missing_data, "Reverb " + std::to_string(number) + " muss " +
                                                  std::to_string(reverb_size) + " Byte enthalten, erhalten: " +
                                                  std::to_string(raw.size())};
    }
    if (std::any_of(raw.begin(), raw.end(), exceeds_seven_bits)) {
        return Error{ErrorCode::non_7bit_data, "Reverbdaten enthalten ein Byte außerhalb des 7-Bit-Bereichs"};
    }
    Reverb reverb;
    reverb.number_ = number;
    std::copy(raw.begin(), raw.end(), reverb.raw_.begin());
    reverb.sha256_ = sha256_hex(raw);
    return reverb;
}

}  // namespace d50
