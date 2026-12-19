#include <d50/bank.hpp>

#include <d50/frames.hpp>

#include <algorithm>
#include <string_view>

namespace d50 {
namespace {

std::string slot_text(const std::size_t slot) {
    return std::to_string(slot / 8 + 1) + '-' + std::to_string(slot % 8 + 1);
}

bool starts_with(const std::span<const std::uint8_t> data, const std::string_view magic) {
    return data.size() >= magic.size() &&
           std::equal(magic.begin(), magic.end(), data.begin(), [](const char expected, const std::uint8_t actual) {
               return static_cast<std::uint8_t>(expected) == actual;
           });
}

std::optional<Error> recognise_container(const std::span<const std::uint8_t> data) {
    struct Container {
        std::string_view magic;
        const char* name;
    };
    constexpr std::array<Container, 4> containers{{
        {"MThd", "Standard-MIDI-Dateien (.mid)"},
        {"PK\x03\x04", "ZIP-Archive"},
        {"Rar!", "RAR-Archive"},
        {"7z\xBC\xAF", "7z-Archive"},
    }};
    for (const auto& container : containers) {
        if (!starts_with(data, container.magic)) continue;
        return Error{ErrorCode::unsupported_container,
                     std::string(container.name) +
                         " werden nicht unterstützt; bitte eine rohe .syx-Datei verwenden"};
    }
    return std::nullopt;
}

struct HeaderSummary {
    bool any_roland{};
    bool any_foreign{};
    bool any_d50{};
    bool any_other_model{};
};

// Fragments are judged only as far as they are long enough to carry the field.
HeaderSummary summarise_headers(const std::vector<StreamFrame>& frames) {
    HeaderSummary summary;
    for (const auto& frame : frames) {
        if (frame.bytes.size() < 2) continue;
        if (frame.bytes[1] != roland_manufacturer_id) {
            summary.any_foreign = true;
            continue;
        }
        summary.any_roland = true;
        if (frame.bytes.size() < 4) continue;
        (frame.bytes[3] == d50_model_id ? summary.any_d50 : summary.any_other_model) = true;
    }
    return summary;
}

struct Reconstruction {
    MemoryImage memory;
    DeviceId device;
};

Result<Reconstruction> reconstruct(const std::vector<StreamFrame>& frames) {
    Reconstruction result;
    for (std::size_t index = 0; index < frames.size(); ++index) {
        auto message = parse_d50_message(frames[index].bytes);
        if (!message) {
            auto error = message.error();
            error.frame_index = index + 1;
            error.byte_offset = frames[index].offset;
            return error;
        }
        const auto& content = message.value();
        if (content.command != Command::data_set_1) {
            return Error{ErrorCode::unsupported_command,
                         "Datei enthält D-50-Handshake- oder Anforderungsnachrichten statt reiner DT1-Daten",
                         index + 1, frames[index].offset};
        }
        if (index == 0) {
            result.device = content.device_id;
        } else if (content.device_id != result.device) {
            return Error{ErrorCode::mixed_device_ids, "Datei mischt unterschiedliche Device IDs", index + 1,
                         frames[index].offset};
        }
        if (auto written = result.memory.write(content.address, content.data, index + 1); !written) {
            auto error = written.error();
            error.byte_offset = frames[index].offset;
            return error;
        }
    }
    return result;
}

Result<SinglePatch> decode_single(const Reconstruction& content) {
    const auto slot = content.memory.sole_patch_slot();
    auto raw = content.memory.read(slot ? patch_slot_address(*slot) : temporary_start, patch_size);
    if (!raw) return raw.error();
    auto patch = Patch::decode(raw.value());
    if (!patch) return patch.error();
    return SinglePatch{std::move(patch).value(), content.device, slot};
}

std::string reason(const Inspection& inspection) {
    return inspection.issues.empty() ? std::string(to_string(inspection.type))
                                     : inspection.issues.front().describe();
}

ByteVector concatenate(const std::vector<ByteVector>& frames) {
    ByteVector bytes;
    for (const auto& frame : frames) bytes.insert(bytes.end(), frame.begin(), frame.end());
    return bytes;
}

void decode_content(const Reconstruction& content, Inspection& result) {
    const auto& memory = content.memory;
    if (memory.bank_complete() && memory.temporary_byte_count() == 0) {
        result.type = DumpType::full_bank;
        if (auto bank = Bank::from_memory(memory, content.device)) {
            result.parameter_issues = bank.value().parameter_issues();
            result.bank = std::move(bank).value();
        } else {
            result.issues.push_back(bank.error());
        }
        return;
    }
    const bool in_patch_memory = memory.sole_patch_slot().has_value();
    if (in_patch_memory || (memory.temporary_complete() && memory.bank_byte_count() == 0)) {
        result.type = in_patch_memory ? DumpType::single_patch_memory : DumpType::single_patch_temporary;
        if (auto single = decode_single(content)) {
            result.parameter_issues = check_parameters(single.value().patch);
            result.single = std::move(single).value();
        } else {
            result.issues.push_back(single.error());
        }
        return;
    }
    if (memory.bank_byte_count() > 0) {
        result.type = DumpType::partial_bank;
        result.issues.push_back(
            {ErrorCode::not_full_bank,
             memory.bank_complete()
                 ? std::string("Datei mischt Bank- und Temporary-Daten und ist nicht eindeutig")
                 : "Datei enthält nur " + std::to_string(memory.bank_byte_count()) + " von " +
                       std::to_string(bank_payload_size) + " Byte einer Bank; Teilbanken werden nicht importiert"});
        return;
    }
    result.type = DumpType::valid_other;
    result.issues.push_back({ErrorCode::not_single_patch,
                             "Unvollständiger Einzelpatch: " + std::to_string(memory.temporary_byte_count()) +
                                 " von " + std::to_string(patch_size) + " Byte der Temporary Area"});
}

}  // namespace

Result<Bank> Bank::create(std::vector<Patch> patches, std::vector<Reverb> reverbs, const DeviceId device) {
    if (patches.size() != patch_count) {
        return Error{ErrorCode::not_full_bank, "Eine vollständige D-50-Bank benötigt 64 Patches, erhalten: " +
                                                   std::to_string(patches.size())};
    }
    if (reverbs.size() != reverb_count) {
        return Error{ErrorCode::missing_reverbs, "Eine vollständige D-50-Bank benötigt 16 Reverbs, erhalten: " +
                                                     std::to_string(reverbs.size())};
    }
    for (std::size_t index = 0; index < reverbs.size(); ++index) {
        if (reverbs[index].number() != first_bank_reverb + static_cast<int>(index)) {
            return Error{ErrorCode::missing_reverbs,
                         "Reverbs müssen lückenlos in der Reihenfolge 17 bis 32 vorliegen"};
        }
    }
    Bank bank;
    bank.patches_ = std::move(patches);
    bank.reverbs_ = std::move(reverbs);
    bank.device_ = device;
    return bank;
}

Result<Bank> Bank::from_memory(const MemoryImage& memory, const DeviceId device) {
    std::vector<Patch> patches;
    patches.reserve(patch_count);
    for (std::size_t slot = 0; slot < patch_count; ++slot) {
        auto raw = memory.read(patch_slot_address(slot), patch_size);
        if (!raw) return raw.error();
        auto patch = Patch::decode(raw.value());
        if (!patch) {
            auto error = patch.error();
            error.message = "Patch " + slot_text(slot) + ": " + error.message;
            error.address = patch_slot_address(slot);
            return error;
        }
        patches.push_back(std::move(patch).value());
    }
    std::vector<Reverb> reverbs;
    reverbs.reserve(reverb_count);
    for (int number = first_bank_reverb; number <= last_bank_reverb; ++number) {
        auto raw = memory.read(reverb_address(number), reverb_size);
        if (!raw) return raw.error();
        auto reverb = Reverb::create(number, raw.value());
        if (!reverb) return reverb.error();
        reverbs.push_back(std::move(reverb).value());
    }
    return create(std::move(patches), std::move(reverbs), device);
}

ByteVector Bank::payload() const {
    ByteVector payload;
    payload.reserve(bank_payload_size);
    for (const auto& patch : patches_) payload.insert(payload.end(), patch.raw().begin(), patch.raw().end());
    for (const auto& reverb : reverbs_) payload.insert(payload.end(), reverb.raw().begin(), reverb.raw().end());
    return payload;
}

std::vector<ParameterIssue> Bank::parameter_issues() const {
    std::vector<ParameterIssue> issues;
    for (std::size_t slot = 0; slot < patches_.size(); ++slot) {
        for (auto& issue : check_parameters(patches_[slot])) {
            issue.block = "Patch " + slot_text(slot) + ", " + issue.block;
            issues.push_back(std::move(issue));
        }
    }
    for (const auto& reverb : reverbs_) {
        for (auto& issue : check_parameters(reverb)) issues.push_back(std::move(issue));
    }
    return issues;
}

const char* to_string(const DumpType type) noexcept {
    switch (type) {
    case DumpType::full_bank: return "D50_FULL_BANK";
    case DumpType::partial_bank: return "D50_PARTIAL_BANK";
    case DumpType::single_patch_temporary: return "D50_SINGLE_PATCH_TEMP";
    case DumpType::single_patch_memory: return "D50_SINGLE_PATCH_MEMORY";
    case DumpType::valid_other: return "D50_VALID_OTHER";
    case DumpType::corrupt: return "D50_CORRUPT";
    case DumpType::roland_other_model: return "ROLAND_OTHER_MODEL";
    case DumpType::foreign_sysex: return "FOREIGN_SYSEX";
    case DumpType::not_sysex: return "NOT_SYSEX";
    }
    return "UNKNOWN";
}

Inspection inspect_sysex(const std::span<const std::uint8_t> data) {
    Inspection result;
    if (data.size() > max_sysex_file_size) {
        result.issues.push_back({ErrorCode::input_too_large,
                                 "Datei ist größer als das Limit von " + std::to_string(max_sysex_file_size) +
                                     " Byte"});
        return result;
    }
    if (auto container = recognise_container(data)) {
        result.issues.push_back(std::move(*container));
        return result;
    }

    auto stream = split_sysex_stream(data);
    result.frame_count = stream.frames.size();
    result.issues = std::move(stream.issues);
    if (stream.frames.empty()) {
        if (result.issues.empty()) result.issues.push_back({ErrorCode::not_sysex, "Keine SysEx-Datei"});
        return result;
    }

    const auto headers = summarise_headers(stream.frames);
    if (headers.any_foreign || !headers.any_roland) {
        result.type = DumpType::foreign_sysex;
        result.issues.insert(result.issues.begin(), {ErrorCode::foreign_manufacturer,
                                                     "SysEx stammt nicht ausschließlich von Roland"});
        return result;
    }
    if (headers.any_other_model || !headers.any_d50) {
        result.type = DumpType::roland_other_model;
        result.issues.insert(result.issues.begin(),
                             {ErrorCode::other_roland_model, "Roland-SysEx erkannt, aber nicht D-50"});
        return result;
    }
    if (!result.issues.empty()) {
        result.type = DumpType::corrupt;
        return result;
    }

    const auto content = reconstruct(stream.frames);
    if (!content) {
        result.type = content.error().code == ErrorCode::unsupported_command ? DumpType::valid_other
                                                                             : DumpType::corrupt;
        result.issues.push_back(content.error());
        return result;
    }
    result.device_id = content.value().device;
    result.data_byte_count = content.value().memory.byte_count();
    decode_content(content.value(), result);
    return result;
}

Result<Bank> parse_bank(const std::span<const std::uint8_t> data) {
    auto inspection = inspect_sysex(data);
    if (inspection.bank) return std::move(*inspection.bank);
    return Error{ErrorCode::not_full_bank, "Keine importierbare vollständige D-50-Bank: " + reason(inspection)};
}

Result<SinglePatch> parse_single_patch(const std::span<const std::uint8_t> data) {
    auto inspection = inspect_sysex(data);
    if (inspection.single) return std::move(*inspection.single);
    return Error{ErrorCode::not_single_patch,
                 "Kein importierbarer vollständiger D-50-Einzelpatch: " + reason(inspection)};
}

std::vector<ByteVector> bank_frames(const Bank& bank, const DeviceId device, const Command command) {
    const auto payload = bank.payload();
    std::vector<ByteVector> frames;
    frames.reserve(canonical_bank_frame_count);
    for (std::size_t offset = 0; offset < payload.size(); offset += max_frame_data) {
        const auto length = std::min(max_frame_data, payload.size() - offset);
        frames.push_back(build_data_message(command, device,
                                            bank_start.advanced_by(static_cast<std::uint32_t>(offset)),
                                            std::span(payload).subspan(offset, length)));
    }
    return frames;
}

ByteVector serialize_bank(const Bank& bank, const DeviceId device) {
    return concatenate(bank_frames(bank, device, Command::data_set_1));
}

std::vector<ByteVector> single_patch_frames(const Patch& patch, const DeviceId device) {
    std::vector<ByteVector> frames;
    frames.reserve(patch_block_count);
    for (std::size_t block = 0; block < patch_block_count; ++block) {
        const auto offset = block * patch_block_size;
        frames.push_back(build_data_message(Command::data_set_1, device,
                                            temporary_start.advanced_by(static_cast<std::uint32_t>(offset)),
                                            std::span(patch.raw()).subspan(offset, patch_block_size)));
    }
    return frames;
}

ByteVector serialize_single_patch(const Patch& patch, const DeviceId device) {
    return concatenate(single_patch_frames(patch, device));
}

}  // namespace d50
