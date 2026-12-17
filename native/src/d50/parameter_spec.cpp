#include <d50/parameter_spec.hpp>

#include <array>
#include <span>
#include <string_view>

namespace d50 {
namespace {

struct Range {
    std::string_view name;
    std::uint8_t maximum;
};

// Index = offset inside the block. Every documented minimum is 0. Offsets after
// the last entry are "Extension" bytes with the full range 0..127.
constexpr std::array<Range, 0x36> partial_ranges{{
    {"WG Pitch Coarse", 72}, {"WG Pitch Fine", 100}, {"WG Pitch Keyfollow", 16},
    {"WG Modulation LFO Mode", 3}, {"WG Modulation P-ENV Mode", 2}, {"WG Modulation Bender Mode", 2},
    {"WG Waveform", 1}, {"PCM Wave No.", 99}, {"WG Pulse Width", 100},
    {"WG PW Velocity Range", 14}, {"WG PW LFO Select", 5}, {"WG PW LFO Depth", 100},
    {"WG PW Aftertouch Range", 14}, {"TVF Cutoff Frequency", 100}, {"TVF Resonance", 30},
    {"TVF Keyfollow", 14}, {"TVF Bias Point/Direction", 127}, {"TVF Bias Level", 14},
    {"TVF ENV Depth", 100}, {"TVF ENV Velocity Range", 100}, {"TVF ENV Depth Keyfollow", 4},
    {"TVF ENV Time Keyfollow", 4}, {"TVF ENV Time 1", 100}, {"TVF ENV Time 2", 100},
    {"TVF ENV Time 3", 100}, {"TVF ENV Time 4", 100}, {"TVF ENV Time 5", 100},
    {"TVF ENV Level 1", 100}, {"TVF ENV Level 2", 100}, {"TVF ENV Level 3", 100},
    {"TVF ENV Sustain Level", 100}, {"TVF ENV End Level", 1}, {"TVF Mod LFO Select", 5},
    {"TVF Mod LFO Depth", 100}, {"TVF Mod Aftertouch Range", 14}, {"TVA Level", 100},
    {"TVA Velocity Range", 100}, {"TVA Bias Point/Direction", 127}, {"TVA Bias Level", 12},
    {"TVA ENV Time 1", 100}, {"TVA ENV Time 2", 100}, {"TVA ENV Time 3", 100},
    {"TVA ENV Time 4", 100}, {"TVA ENV Time 5", 100}, {"TVA ENV Level 1", 100},
    {"TVA ENV Level 2", 100}, {"TVA ENV Level 3", 100}, {"TVA ENV Sustain Level", 100},
    {"TVA ENV End Level", 1}, {"TVA ENV Velocity Follow", 4}, {"TVA ENV Time Keyfollow", 4},
    {"TVA Mod LFO Select", 5}, {"TVA Mod LFO Depth", 100}, {"TVA Mod Aftertouch Range", 14},
}};

constexpr std::array<Range, 0x30> common_ranges{{
    {"Tone Name 1", 63}, {"Tone Name 2", 63}, {"Tone Name 3", 63}, {"Tone Name 4", 63},
    {"Tone Name 5", 63}, {"Tone Name 6", 63}, {"Tone Name 7", 63}, {"Tone Name 8", 63},
    {"Tone Name 9", 63}, {"Tone Name 10", 63}, {"Structure No.", 6}, {"P-ENV Velocity Range", 2},
    {"P-ENV Time Keyfollow", 4}, {"P-ENV Time 1", 50}, {"P-ENV Time 2", 50}, {"P-ENV Time 3", 50},
    {"P-ENV Time 4", 50}, {"P-ENV Level 0", 100}, {"P-ENV Level 1", 100}, {"P-ENV Level 2", 100},
    {"P-ENV Sustain Level", 100}, {"P-ENV End Level", 100}, {"Pitch Mod LFO Depth", 100},
    {"Pitch Mod Lever", 100}, {"Pitch Mod Aftertouch", 100}, {"LFO-1 Waveform", 3},
    {"LFO-1 Rate", 100}, {"LFO-1 Delay Time", 100}, {"LFO-1 Sync", 2}, {"LFO-2 Waveform", 3},
    {"LFO-2 Rate", 100}, {"LFO-2 Delay Time", 100}, {"LFO-2 Sync", 1}, {"LFO-3 Waveform", 3},
    {"LFO-3 Rate", 100}, {"LFO-3 Delay Time", 100}, {"LFO-3 Sync", 1}, {"EQ Low Frequency", 15},
    {"EQ Low Gain", 24}, {"EQ High Frequency", 21}, {"EQ High Q", 8}, {"EQ High Gain", 24},
    {"Chorus Type", 7}, {"Chorus Rate", 100}, {"Chorus Depth", 100}, {"Chorus Balance", 100},
    {"Partial Mute", 3}, {"Partial Balance", 100},
}};

// Offsets 0x00-0x11 hold the patch name and are validated during decoding.
constexpr std::size_t patch_range_start = 0x12;
constexpr std::array<Range, 0x16> patch_ranges{{
    {"Key Mode", 8}, {"Split Point", 60}, {"Portamento Mode", 2}, {"Hold Mode", 2},
    {"U-Tone Key Shift", 48}, {"L-Tone Key Shift", 48}, {"U-Tone Fine Tune", 100},
    {"L-Tone Fine Tune", 100}, {"Bender Range", 12}, {"Aftertouch Bend", 24},
    {"Portamento Time", 100}, {"Output Mode", 3}, {"Reverb Type", 31}, {"Reverb Balance", 100},
    {"Total Volume", 100}, {"Tone Balance", 100}, {"Chase Mode", 2}, {"Chase Level", 100},
    {"Chase Time", 100}, {"MIDI Transmit CH", 16}, {"MIDI Separate Receive CH", 16},
    {"MIDI Transmit Program Change", 100},
}};

// Reverb bytes are transferred as nibbles ("0000 aaaa" / "0000 bbbb").
constexpr std::uint8_t reverb_nibble_maximum = 0x0F;

struct BlockSpec {
    std::string_view name;
    std::span<const Range> ranges;
    std::size_t first_offset;
};

constexpr std::array<BlockSpec, patch_block_count> patch_blocks{{
    {"Upper Partial 1", partial_ranges, 0},
    {"Upper Partial 2", partial_ranges, 0},
    {"Upper Common", common_ranges, 0},
    {"Lower Partial 1", partial_ranges, 0},
    {"Lower Partial 2", partial_ranges, 0},
    {"Lower Common", common_ranges, 0},
    {"Patch", patch_ranges, patch_range_start},
}};

}  // namespace

std::string ParameterIssue::describe() const {
    return block + ", " + parameter + ": Wert " + std::to_string(value) + " liegt außerhalb von 0 bis " +
           std::to_string(maximum);
}

std::vector<ParameterIssue> check_parameters(const Patch& patch) {
    std::vector<ParameterIssue> issues;
    for (std::size_t block = 0; block < patch_blocks.size(); ++block) {
        const auto& spec = patch_blocks[block];
        for (std::size_t index = 0; index < spec.ranges.size(); ++index) {
            const auto offset = spec.first_offset + index;
            const auto value = patch.raw()[block * patch_block_size + offset];
            if (value <= spec.ranges[index].maximum) continue;
            issues.push_back({std::string(spec.name), std::string(spec.ranges[index].name), offset, value,
                              spec.ranges[index].maximum});
        }
    }
    return issues;
}

std::vector<ParameterIssue> check_parameters(const Reverb& reverb) {
    std::vector<ParameterIssue> issues;
    for (std::size_t offset = 0; offset < reverb.raw().size(); ++offset) {
        const auto value = reverb.raw()[offset];
        if (value <= reverb_nibble_maximum) continue;
        issues.push_back({"Reverb " + std::to_string(reverb.number()),
                          "Reverb Data " + std::to_string(offset / 2 + 1), offset, value, reverb_nibble_maximum});
    }
    return issues;
}

}  // namespace d50
