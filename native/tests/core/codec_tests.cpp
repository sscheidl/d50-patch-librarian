#include "support/test_data.hpp"
#include "support/test_harness.hpp"

#include <d50/charset.hpp>
#include <d50/frames.hpp>
#include <d50/memory_image.hpp>
#include <d50/sha256.hpp>

#include <algorithm>
#include <string>

using namespace d50;
using namespace d50::testing;

TEST("address arithmetic carries at seven bits") {
    CHECK_EQUAL(Address(0x02, 0x00, 0x7F).advanced_by(1).to_string(), "02 01 00");
    CHECK_EQUAL(Address(0x02, 0x7F, 0x7F).advanced_by(1).to_string(), "03 00 00");
    CHECK_EQUAL(Address(0x02, 0x00, 0x00).linear(), 32'768U);
    CHECK_EQUAL(Address::from_linear(Address::space_size - 1).to_string(), "7F 7F 7F");
    for (std::uint32_t value = 0; value < Address::space_size; value += 4'093) {
        CHECK_EQUAL(Address::from_linear(value).linear(), value);
    }
}

TEST("address rejects overflow and eight-bit values") {
    CHECK_THROWS(Address(0x80, 0, 0), std::out_of_range);
    CHECK_THROWS(Address(0, 0, 0xFF), std::out_of_range);
    CHECK_THROWS(Address::from_linear(Address::space_size), std::out_of_range);
    CHECK_THROWS(Address(0x7F, 0x7F, 0x7F).advanced_by(1), std::out_of_range);
    CHECK_THROWS(Address(0, 0, 1).advanced_by(0xFFFF'FFFFU), std::out_of_range);
}

TEST("memory map matches the documented addresses") {
    CHECK_EQUAL(patch_slot_address(0).to_string(), "02 00 00");
    CHECK_EQUAL(patch_slot_address(1).to_string(), "02 03 40");
    CHECK_EQUAL(patch_slot_address(63).to_string(), "03 5C 40");
    CHECK_EQUAL(patch_slot_address(63).advanced_by(patch_size - 1).to_string(), "03 5F 7F");
    CHECK_EQUAL(reverb_address(17).to_string(), "03 60 00");
    CHECK_EQUAL(reverb_address(18).to_string(), "03 62 78");
    CHECK_EQUAL(reverb_address(32).advanced_by(reverb_size - 1).to_string(), "04 0E 7F");
    CHECK_EQUAL(bank_payload_size, 34'688U);
    CHECK_THROWS(patch_slot_address(64), std::out_of_range);
    CHECK_THROWS(reverb_address(16), std::out_of_range);
    CHECK_THROWS(reverb_address(33), std::out_of_range);
}

TEST("checksum follows the Roland definition") {
    CHECK_EQUAL(static_cast<int>(roland_checksum(ByteVector{0x00, 0x00, 0x00})), 0);
    CHECK_EQUAL(static_cast<int>(roland_checksum(ByteVector{0x00, 0x00, 0x01})), 0x7F);
    CHECK_EQUAL(static_cast<int>(roland_checksum(ByteVector{0x40, 0x40})), 0);
    CHECK_EQUAL(static_cast<int>(roland_checksum({})), 0);
}

TEST("sha256 matches the FIPS 180-4 examples at every padding boundary") {
    const auto digest = [](const std::string& text) { return sha256_hex(ByteVector(text.begin(), text.end())); };
    CHECK_EQUAL(digest(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK_EQUAL(digest("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK_EQUAL(digest("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
                "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK_EQUAL(digest(std::string(1'000'000, 'a')),
                "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST("names use the 64-character D-50 code") {
    std::array<std::uint8_t, 10> data{};
    REQUIRE(encode_name("Az09 -", data, "Name").has_value());
    const std::array<std::uint8_t, 10> expected{1, 52, 62, 61, 0, 63, 0, 0, 0, 0};
    CHECK(data == expected);
    CHECK_EQUAL(decode_name(data, "Name").value(), "Az09 -");

    std::array<std::uint8_t, 64> alphabet{};
    for (std::size_t index = 0; index < alphabet.size(); ++index) alphabet[index] = static_cast<std::uint8_t>(index);
    CHECK_EQUAL(decode_name(alphabet, "Name").value(), std::string(name_characters));
}

TEST("name limits count characters and leave the target untouched on error") {
    std::array<std::uint8_t, 4> data{9, 9, 9, 9};
    CHECK(encode_name("ABCDE", data, "Name").error().code == ErrorCode::name_too_long);
    CHECK(encode_name("A_B", data, "Name").error().code == ErrorCode::invalid_character);
    const auto umlaut = encode_name("äöü", data, "Name");  // three characters, six bytes
    CHECK(umlaut.error().code == ErrorCode::invalid_character);
    CHECK(umlaut.error().message.find("„ä“") != std::string::npos);
    CHECK(std::all_of(data.begin(), data.end(), [](const std::uint8_t byte) { return byte == 9; }));
    data[2] = 64;
    CHECK(decode_name(data, "Name").error().code == ErrorCode::invalid_name_byte);
}

TEST("stream splitting keeps offsets and reports foreign bytes as ranges") {
    const ByteVector stream{0x00, 0x01, 0xF0, 0x41, 0xF8, 0x10, 0xF7, 0xF7, 0x7F, 0xF0, 0x02, 0xF7};
    const auto result = split_sysex_stream(stream);
    REQUIRE(result.frames.size() == 2);
    CHECK_EQUAL(result.frames[0].offset, 2U);
    CHECK((result.frames[0].bytes == ByteVector{0xF0, 0x41, 0x10, 0xF7}));
    CHECK_EQUAL(result.frames[1].offset, 9U);
    CHECK_EQUAL(result.realtime_byte_count, 1U);
    REQUIRE(result.issues.size() == 3);
    CHECK(result.issues[0].code == ErrorCode::outside_sysex);
    CHECK_EQUAL(result.issues[0].byte_offset.value(), 0U);
    CHECK(result.issues[1].code == ErrorCode::orphan_end_byte);
    CHECK_EQUAL(result.issues[1].byte_offset.value(), 7U);
    CHECK(result.issues[2].code == ErrorCode::outside_sysex);
    CHECK_EQUAL(result.issues[2].byte_offset.value(), 8U);
}

TEST("stream splitting reports interrupted, invalid and unterminated frames") {
    auto result = split_sysex_stream(ByteVector{0xF0, 0x41, 0xF0, 0x41, 0xF7});
    REQUIRE(result.frames.size() == 2);
    CHECK(!result.frames[0].complete);
    CHECK(result.frames[1].complete);
    CHECK_EQUAL(result.frames[1].offset, 2U);
    REQUIRE(result.issues.size() == 1);
    CHECK(result.issues[0].code == ErrorCode::truncated_frame);

    result = split_sysex_stream(ByteVector{0xF0, 0x41, 0x90, 0x01, 0xF7});
    REQUIRE(!result.issues.empty());
    CHECK(result.issues[0].code == ErrorCode::non_7bit_data);
    CHECK_EQUAL(result.issues[0].byte_offset.value(), 2U);

    result = split_sysex_stream(ByteVector{0xF0, 0x41, 0x10});
    REQUIRE(result.frames.size() == 1);
    CHECK(!result.frames[0].complete);
    REQUIRE(result.issues.size() == 1);
    CHECK(result.issues[0].code == ErrorCode::truncated_frame);
}

TEST("stream diagnostics stay bounded for hostile input") {
    const auto result = split_sysex_stream(ByteVector(200'000, 0xF7));
    CHECK_EQUAL(result.issues.size(), max_stream_issues + 1);
    CHECK(result.issues.back().code == ErrorCode::too_many_issues);
    const auto starts = split_sysex_stream(ByteVector(200'000, 0xF0));
    CHECK(starts.frames.size() <= max_stream_issues + 1);
}

TEST("message builder and parser agree for every command") {
    const ByteVector payload{0x01, 0x02, 0x7F};
    const auto address = Address(0x02, 0x03, 0x40);
    for (const auto command : {Command::data_set_1, Command::data_set}) {
        const auto parsed = parse_d50_message(build_data_message(command, device(0x1F), address, payload));
        REQUIRE(parsed.has_value());
        CHECK(parsed.value().command == command);
        CHECK(parsed.value().device_id == device(0x1F));
        CHECK(parsed.value().address == address);
        CHECK(parsed.value().data == payload);
    }
    const auto size = Address::from_linear(static_cast<std::uint32_t>(bank_payload_size));
    for (const auto command : {Command::request_data_1, Command::want_to_send, Command::request_data}) {
        const auto parsed = parse_d50_message(build_range_message(command, device(0), bank_start, size));
        REQUIRE(parsed.has_value());
        CHECK_EQUAL(parsed.value().size.to_string(), "02 0F 00");
        CHECK(parsed.value().address == bank_start);
    }
    for (const auto command : {Command::acknowledge, Command::end_of_data, Command::communication_error,
                               Command::rejection}) {
        const auto frame = build_control_message(command, device(3));
        CHECK_EQUAL(frame.size(), 6U);
        CHECK(parse_d50_message(frame).value().command == command);
    }
}

TEST("want-to-send for a full bank has the documented bytes") {
    const auto frame = build_range_message(Command::want_to_send, device(0), bank_start, Address(0x02, 0x0F, 0x00));
    const ByteVector expected{0xF0, 0x41, 0x00, 0x14, 0x40, 0x02, 0x00, 0x00, 0x02, 0x0F, 0x00, 0x6D, 0xF7};
    CHECK(frame == expected);
}

TEST("message parser reports each defect with its own code") {
    const auto valid = build_data_message(Command::data_set_1, device(0), temporary_start, ByteVector{1, 2, 3});
    const auto code_after = [&valid](const std::size_t offset, const std::uint8_t value) {
        auto frame = valid;
        frame[offset] = value;
        return parse_d50_message(frame).error().code;
    };
    CHECK(code_after(0, 0x00) == ErrorCode::invalid_frame);
    CHECK(code_after(1, 0x43) == ErrorCode::foreign_manufacturer);
    CHECK(code_after(2, 0x20) == ErrorCode::invalid_device_id);
    CHECK(code_after(3, 0x16) == ErrorCode::other_roland_model);
    CHECK(code_after(4, 0x13) == ErrorCode::unsupported_command);
    CHECK(code_after(4, 0x43) == ErrorCode::invalid_frame);
    CHECK(code_after(8, 0x05) == ErrorCode::invalid_checksum);
    CHECK(code_after(8, 0x85) == ErrorCode::non_7bit_data);
    CHECK(parse_d50_message(ByteVector{0xF0, 0xF7}).error().code == ErrorCode::short_frame);

    const ByteVector no_data{0xF0, 0x41, 0x00, 0x14, 0x12, 0x00, 0x00, 0x00, 0x00, 0xF7};
    CHECK(parse_d50_message(no_data).error().code == ErrorCode::empty_data);
    const ByteVector short_range{0xF0, 0x41, 0x00, 0x14, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF7};
    CHECK(parse_d50_message(short_range).error().code == ErrorCode::invalid_frame);

    ByteVector oversized{0xF0, 0x41, 0x00, 0x14, 0x12, 0x00, 0x00, 0x00};
    oversized.insert(oversized.end(), max_frame_data + 1, 0x00);
    oversized.insert(oversized.end(), {0x00, 0xF7});
    CHECK(parse_d50_message(oversized).error().code == ErrorCode::data_too_large);
}

TEST("message builders reject programming errors") {
    CHECK_THROWS(build_data_message(Command::data_set_1, device(0), temporary_start, {}), std::invalid_argument);
    CHECK_THROWS(build_data_message(Command::data_set_1, device(0), temporary_start, ByteVector(257)),
                 std::invalid_argument);
    CHECK_THROWS(build_data_message(Command::data_set_1, device(0), temporary_start, ByteVector{0x80}),
                 std::invalid_argument);
    CHECK_THROWS(build_data_message(Command::acknowledge, device(0), temporary_start, ByteVector{1}),
                 std::invalid_argument);
    CHECK_THROWS(build_control_message(Command::data_set, device(0)), std::invalid_argument);
    CHECK_THROWS(build_range_message(Command::data_set, device(0), bank_start, bank_start), std::invalid_argument);
}

TEST("memory image accepts identical repeats and rejects conflicts atomically") {
    MemoryImage memory;
    REQUIRE(memory.write(bank_start, ByteVector{1, 2, 3, 4}, 1).has_value());
    const auto repeated = memory.write(bank_start.advanced_by(2), ByteVector{3, 4, 5}, 2);
    REQUIRE(repeated.has_value());
    CHECK_EQUAL(repeated.value().repeated_bytes, 2U);
    CHECK_EQUAL(repeated.value().new_bytes, 1U);

    const auto conflict = memory.write(bank_start.advanced_by(3), ByteVector{4, 9, 7, 7}, 3);
    REQUIRE(!conflict.has_value());
    CHECK(conflict.error().code == ErrorCode::conflicting_overlap);
    CHECK_EQUAL(conflict.error().address.value().to_string(), "02 00 04");
    CHECK_EQUAL(memory.byte_count(), 5U);
}

TEST("memory image rejects data crossing a region boundary") {
    MemoryImage memory;
    const auto last_temporary = temporary_start.advanced_by(patch_size - 1);
    CHECK(memory.write(last_temporary, ByteVector{1, 2}, 1).error().code == ErrorCode::address_out_of_range);
    const auto last_bank = bank_start.advanced_by(bank_payload_size - 1);
    CHECK(memory.write(last_bank, ByteVector{1, 2}, 1).error().code == ErrorCode::address_out_of_range);
    CHECK(memory.write(last_bank, ByteVector{1}, 1).has_value());
    CHECK(memory.write(Address(0x7F, 0x7F, 0x7F), ByteVector{1}, 1).error().code == ErrorCode::address_out_of_range);
    CHECK(memory.write(bank_start, {}, 1).error().code == ErrorCode::address_out_of_range);
    CHECK(memory.read(bank_start, 1).error().code == ErrorCode::missing_data);
}
