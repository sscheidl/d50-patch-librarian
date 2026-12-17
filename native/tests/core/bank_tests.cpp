#include "support/test_data.hpp"
#include "support/test_harness.hpp"

#include <d50/bank.hpp>
#include <d50/frames.hpp>

#include <algorithm>
#include <string>

using namespace d50;
using namespace d50::testing;

namespace {

void check_expected_bank(const Bank& bank) {
    const auto rows = read_tsv(fixture_path("documented_bank.expected.tsv"));
    REQUIRE(rows.size() == patch_count + reverb_count);
    for (std::size_t slot = 0; slot < patch_count; ++slot) {
        const auto& patch = bank.patches()[slot];
        const auto& row = rows[slot];
        CHECK_EQUAL(std::to_string(slot), row[0]);
        CHECK_EQUAL(patch.name(), row[1]);
        CHECK_EQUAL(patch.upper_tone_name(), row[2]);
        CHECK_EQUAL(patch.lower_tone_name(), row[3]);
        CHECK_EQUAL(std::to_string(patch.reverb_type()), row[4]);
        CHECK_EQUAL(patch.sha256(), row[5]);
    }
    for (std::size_t index = 0; index < reverb_count; ++index) {
        const auto& reverb = bank.reverbs()[index];
        CHECK_EQUAL(std::to_string(reverb.number()), rows[patch_count + index][1]);
        CHECK_EQUAL(reverb.sha256(), rows[patch_count + index][5]);
    }
}

// A temporary-area dump whose bytes are not validated first, unlike single_patch_frames().
Inspection inspect_with_byte(const Patch& patch, const std::size_t offset, const std::uint8_t value) {
    auto raw = patch.raw();
    raw[offset] = value;
    return inspect_sysex(join({
        build_data_message(Command::data_set_1, device(0), temporary_start, std::span(raw).first(256)),
        build_data_message(Command::data_set_1, device(0), temporary_start.advanced_by(256),
                           std::span(raw).subspan(256)),
    }));
}

}  // namespace

TEST("documented bank decodes exactly like the Python releases") {
    const auto file = read_file(fixture_path("documented_bank.syx"));
    const auto inspection = inspect_sysex(file);
    REQUIRE(inspection.bank.has_value());
    CHECK(inspection.type == DumpType::full_bank);
    CHECK_EQUAL(inspection.frame_count, canonical_bank_frame_count);
    CHECK_EQUAL(inspection.data_byte_count, bank_payload_size);
    CHECK(inspection.issues.empty());
    CHECK(inspection.within_documented_ranges());
    check_expected_bank(*inspection.bank);
    CHECK(serialize_bank(*inspection.bank, device(0)) == file);
}

TEST("legacy golden bank round-trips byte for byte") {
    const auto file = read_file(legacy_fixture_path("valid_full_bank.syx"));
    const auto inspection = inspect_sysex(file);
    REQUIRE(inspection.bank.has_value());
    CHECK_EQUAL(file.size(), canonical_bank_file_size);
    CHECK_EQUAL(static_cast<int>(inspection.device_id.value().value()), 0x10);
    CHECK_EQUAL(inspection.bank->patches()[0].name(), "Golden Patch 01");
    CHECK_EQUAL(inspection.bank->patches()[22].reverb_type(), 23);
    CHECK(serialize_bank(*inspection.bank, *inspection.device_id) == file);
    // The old golden data is synthetic filler beyond the documented ranges.
    CHECK(!inspection.within_documented_ranges());
}

TEST("legacy single patches round-trip byte for byte") {
    for (const auto* name : {"valid_generated_single.syx", "d50_patch_reverb_23.syx"}) {
        const auto file = read_file(legacy_fixture_path(name));
        const auto single = parse_single_patch(file);
        REQUIRE(single.has_value());
        CHECK(!single.value().source_slot.has_value());
        CHECK(serialize_single_patch(single.value().patch, single.value().device_id) == file);
        CHECK_EQUAL(file.size(), canonical_single_file_size);
    }
}

TEST("defective legacy fixtures keep their classification") {
    const auto type_of = [](const char* name) { return inspect_sysex(read_file(legacy_fixture_path(name))).type; };
    CHECK(type_of("corrupt_checksum.syx") == DumpType::corrupt);
    CHECK(type_of("corrupt_truncated.syx") == DumpType::corrupt);
    CHECK(type_of("foreign_sysex.syx") == DumpType::foreign_sysex);
    CHECK(type_of("valid_partial_bank.syx") == DumpType::partial_bank);
    CHECK(!inspect_sysex(read_file(legacy_fixture_path("valid_partial_bank.syx"))).importable());
}

TEST("message order, segmentation, repeats and realtime bytes do not change a bank") {
    const auto bank = documented_bank();
    auto frames = bank_frames(bank, device(0), Command::data_set_1);
    std::reverse(frames.begin(), frames.end());
    frames.push_back(frames.front());
    auto bytes = join(frames);
    bytes.insert(bytes.begin() + 20, std::uint8_t{0xFE});
    const auto inspection = inspect_sysex(bytes);
    REQUIRE(inspection.bank.has_value());
    CHECK(*inspection.bank == bank);

    const auto payload = bank.payload();
    for (const std::size_t chunk : {1U, 7U, 64U, 128U, 255U}) {
        std::vector<ByteVector> segments;
        for (std::size_t offset = 0; offset < payload.size(); offset += chunk) {
            segments.push_back(build_data_message(Command::data_set_1, device(0),
                                                  bank_start.advanced_by(static_cast<std::uint32_t>(offset)),
                                                  std::span(payload).subspan(
                                                      offset, std::min(chunk, payload.size() - offset))));
        }
        const auto parsed = parse_bank(join(segments));
        REQUIRE(parsed.has_value());
        CHECK(parsed.value() == bank);
    }
}

TEST("missing, conflicting and mixed messages are rejected with context") {
    const auto frames = bank_frames(documented_bank(), device(0), Command::data_set_1);

    auto missing = frames;
    missing.erase(missing.begin() + 70);
    CHECK(inspect_sysex(join(missing)).type == DumpType::partial_bank);
    CHECK(parse_bank(join(missing)).error().code == ErrorCode::not_full_bank);

    const auto inspect_with = [&frames](const ByteVector& extra) {
        auto changed = frames;
        changed.push_back(extra);
        return inspect_sysex(join(changed));
    };
    auto inspection = inspect_with(build_data_message(Command::data_set_1, device(0), bank_start, ByteVector{0x3E}));
    CHECK(inspection.type == DumpType::corrupt);
    REQUIRE(inspection.issues.size() == 1);
    CHECK(inspection.issues[0].code == ErrorCode::conflicting_overlap);
    CHECK_EQUAL(inspection.issues[0].frame_index.value(), 137U);
    CHECK_EQUAL(inspection.issues[0].byte_offset.value(), canonical_bank_file_size);

    inspection = inspect_with(build_data_message(Command::data_set_1, device(1), bank_start, ByteVector{0}));
    REQUIRE(inspection.issues.size() == 1);
    CHECK(inspection.issues[0].code == ErrorCode::mixed_device_ids);

    inspection = inspect_with(build_data_message(Command::data_set_1, device(0), temporary_start, ByteVector{0}));
    CHECK(!inspection.importable());

    inspection =
        inspect_with(build_data_message(Command::data_set_1, device(0), Address(0x04, 0x0F, 0x00), ByteVector{0}));
    CHECK(inspection.issues.front().code == ErrorCode::address_out_of_range);
}

TEST("single patch from patch memory keeps its source slot") {
    const auto bank = documented_bank();
    for (const std::size_t slot : {std::size_t{0}, std::size_t{17}, std::size_t{63}}) {
        const std::span<const std::uint8_t> raw(bank.patches()[slot].raw());
        const auto start = patch_slot_address(slot);
        const auto inspection = inspect_sysex(
            join({build_data_message(Command::data_set_1, device(0), start, raw.first(256)),
                  build_data_message(Command::data_set_1, device(0), start.advanced_by(256), raw.subspan(256))}));
        CHECK(inspection.type == DumpType::single_patch_memory);
        REQUIRE(inspection.single.has_value());
        CHECK_EQUAL(inspection.single->source_slot.value(), slot);
        CHECK(inspection.single->patch == bank.patches()[slot]);
    }
    // 448 bytes that straddle two patches are no patch.
    const auto straddling = join(
        {build_data_message(Command::data_set_1, device(0), bank_start.advanced_by(64), ByteVector(256, 1)),
         build_data_message(Command::data_set_1, device(0), bank_start.advanced_by(320), ByteVector(192, 1))});
    CHECK(inspect_sysex(straddling).type == DumpType::partial_bank);
}

TEST("a file is importable only if its content decodes") {
    // Python 0.4.2 reported both files as supported and failed later.
    auto inspection = inspect_with_byte(Patch::init_saw(), reverb_type_offset, 127);
    CHECK(inspection.type == DumpType::single_patch_temporary);
    CHECK(!inspection.importable());
    REQUIRE(inspection.issues.size() == 1);
    CHECK(inspection.issues[0].code == ErrorCode::invalid_reverb_type);

    inspection = inspect_with_byte(Patch::init_saw(), patch_common_offset, 64);
    CHECK(!inspection.importable());
    REQUIRE(!inspection.issues.empty());
    CHECK(inspection.issues.front().code == ErrorCode::invalid_name_byte);
}

TEST("out-of-range parameters are importable but flagged") {
    const auto inspection = inspect_with_byte(Patch::init_saw(), key_mode_offset, 127);
    REQUIRE(inspection.importable());
    CHECK(!inspection.within_documented_ranges());
    REQUIRE(inspection.parameter_issues.size() == 1);
    const ParameterIssue expected{"Patch", "Key Mode", 0x12, 127, 8};
    CHECK(inspection.parameter_issues.front() == expected);
    CHECK_EQUAL(static_cast<int>(inspection.single->patch.raw()[key_mode_offset]), 127);
}

TEST("every parameter maximum agrees with the independent fixture table") {
    // Slot 2 holds every documented maximum, transcribed separately in Python.
    const auto bank = documented_bank();
    const auto& maxima = bank.patches()[1];
    CHECK(check_parameters(maxima).empty());
    for (std::size_t offset = 0; offset < patch_size; ++offset) {
        if (maxima.raw()[offset] == 0x7F) continue;
        auto raw = maxima.raw();
        ++raw[offset];
        const auto patch = Patch::decode(raw);
        if (!patch) {
            // Names and the reverb type are part of the structure and fail earlier.
            CHECK(patch.error().code == ErrorCode::invalid_name_byte ||
                  patch.error().code == ErrorCode::invalid_reverb_type);
            continue;
        }
        const auto issues = check_parameters(patch.value());
        REQUIRE(issues.size() == 1);
        CHECK_EQUAL(issues.front().offset, offset % patch_block_size);
    }
    CHECK(check_parameters(bank.patches()[0]).empty());

    auto reverb = bank.reverbs().front().raw();
    reverb[375] = 0x10;
    const auto issues = check_parameters(Reverb::create(17, reverb).value());
    REQUIRE(issues.size() == 1);
    CHECK_EQUAL(issues.front().block, "Reverb 17");
    CHECK_EQUAL(issues.front().parameter, "Reverb Data 188");
}

TEST("renaming changes exactly the eighteen name bytes") {
    const auto bank = documented_bank();
    const auto& patch = bank.patches()[10];
    const auto renamed = patch.renamed("New-Name 1");
    REQUIRE(renamed.has_value());
    CHECK_EQUAL(renamed.value().name(), "New-Name 1");
    for (std::size_t offset = 0; offset < patch_size; ++offset) {
        const bool name_byte = offset >= patch_common_offset && offset < patch_common_offset + patch_name_length;
        CHECK(name_byte || renamed.value().raw()[offset] == patch.raw()[offset]);
    }
    CHECK(patch.renamed("1234567890123456789").error().code == ErrorCode::name_too_long);
    CHECK(patch.renamed("Flöte").error().code == ErrorCode::invalid_character);
    CHECK_EQUAL(patch.renamed("").value().name(), "");
}

TEST("INIT SAW is audible, neutral and inside every documented range") {
    const auto patch = Patch::init_saw();
    CHECK_EQUAL(patch.name(), "INIT SAW");
    CHECK_EQUAL(patch.upper_tone_name(), "INIT SAW");
    CHECK_EQUAL(patch.lower_tone_name(), "INIT OFF");
    CHECK_EQUAL(patch.reverb_type(), 1);
    CHECK_EQUAL(static_cast<int>(patch.reverb_balance()), 0);
    CHECK_EQUAL(static_cast<int>(patch.key_mode()), 0);
    CHECK_EQUAL(static_cast<int>(patch.raw()[upper_common_offset + 0x2E]), 1);
    CHECK_EQUAL(static_cast<int>(patch.raw()[lower_common_offset + 0x2E]), 0);
    // Regression: the Python 0.4.2 template stored 50 in the PW LFO select.
    CHECK_EQUAL(static_cast<int>(patch.raw()[0x0A]), 0);
    CHECK(inspect_sysex(serialize_single_patch(patch, device(0))).within_documented_ranges());
}

TEST("inspection names unsupported containers and empty input") {
    const auto first_code = [](const ByteVector& data) {
        const auto inspection = inspect_sysex(data);
        CHECK(inspection.type == DumpType::not_sysex);
        REQUIRE(!inspection.issues.empty());
        return inspection.issues.front().code;
    };
    CHECK(first_code({'M', 'T', 'h', 'd', 0, 0, 0, 6}) == ErrorCode::unsupported_container);
    CHECK(first_code({'P', 'K', 3, 4, 0}) == ErrorCode::unsupported_container);
    CHECK(first_code({}) == ErrorCode::not_sysex);
    CHECK(first_code(ByteVector(max_sysex_file_size + 1, 0)) == ErrorCode::input_too_large);
}

TEST("handshake recordings are not silently treated as files") {
    const auto inspection = inspect_sysex(join(bank_frames(documented_bank(), device(0), Command::data_set)));
    CHECK(inspection.type == DumpType::valid_other);
    CHECK(!inspection.importable());
}

TEST("bank construction enforces counts and reverb order") {
    const auto bank = documented_bank();
    auto patches = bank.patches();
    patches.pop_back();
    CHECK(Bank::create(patches, bank.reverbs(), device(0)).error().code == ErrorCode::not_full_bank);
    auto reverbs = bank.reverbs();
    std::swap(reverbs[0], reverbs[1]);
    CHECK(Bank::create(bank.patches(), reverbs, device(0)).error().code == ErrorCode::missing_reverbs);
    CHECK(Reverb::create(16, bank.reverbs()[0].raw()).error().code == ErrorCode::invalid_reverb_type);
}

TEST("frame layout of the canonical bank") {
    const auto frames = bank_frames(documented_bank(), device(0), Command::data_set);
    REQUIRE(frames.size() == 136);
    for (std::size_t index = 0; index < 135; ++index) CHECK_EQUAL(frames[index].size(), 266U);
    CHECK_EQUAL(frames.back().size(), 138U);
}

TEST("error descriptions carry the available context") {
    const Error error{ErrorCode::conflicting_overlap, "Konflikt", 3, 17, Address(0x02, 0x03, 0x40)};
    CHECK_EQUAL(error.describe(), "Konflikt (Nachricht 3, Byte 17, Adresse 02 03 40)");
    CHECK_EQUAL(Error({ErrorCode::not_sysex, "Leer"}).describe(), "Leer");
}
