#pragma once

#include <d50/address.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace d50 {

enum class ErrorCode {
    // Byte stream
    not_sysex,
    unsupported_container,
    outside_sysex,
    orphan_end_byte,
    truncated_frame,
    non_7bit_data,
    too_many_issues,
    input_too_large,
    // Roland / D-50 frames
    short_frame,
    invalid_frame,
    foreign_manufacturer,
    other_roland_model,
    invalid_device_id,
    unsupported_command,
    empty_data,
    data_too_large,
    invalid_checksum,
    // Addressed content
    mixed_device_ids,
    address_out_of_range,
    conflicting_overlap,
    missing_data,
    not_full_bank,
    not_single_patch,
    // Patch content
    name_too_long,
    invalid_character,
    invalid_name_byte,
    invalid_reverb_type,
    // Working bank
    invalid_slot,
    empty_slot,
    insufficient_capacity,
    missing_reverbs,
    empty_slots_unfilled,
    invalid_rating,
    unresolved_reverbs,
    parameter_out_of_range,
    // Persistence
    invalid_project,
    unsupported_schema,
    io_error,
    target_exists,
    // MIDI jobs
    busy,
    invalid_route,
    transport_error,
    rejected,
    device_error,
    timeout,
    cancelled,
    data_loss,
    protocol_violation,
};

[[nodiscard]] const char* to_string(ErrorCode code) noexcept;

// Every data error carries the context a user needs to locate it in the input.
struct Error {
    ErrorCode code{};
    std::string message;
    std::optional<std::size_t> frame_index{};  // 1-based
    std::optional<std::size_t> byte_offset{};  // 0-based position in the input
    std::optional<Address> address{};

    [[nodiscard]] std::string describe() const;

    bool operator==(const Error&) const = default;
};

struct Success {
    bool operator==(const Success&) const = default;
};

// Minimal expected-like type. Wrong access throws std::bad_variant_access, which
// is a programming error and never used for control flow.
template <typename T>
class [[nodiscard]] Result {
public:
    Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}  // NOLINT(google-explicit-constructor)
    Result(Error error) : storage_(std::in_place_index<1>, std::move(error)) {}  // NOLINT(google-explicit-constructor)

    [[nodiscard]] bool has_value() const noexcept { return storage_.index() == 0; }
    explicit operator bool() const noexcept { return has_value(); }

    [[nodiscard]] T& value() & { return std::get<0>(storage_); }
    [[nodiscard]] const T& value() const& { return std::get<0>(storage_); }
    [[nodiscard]] T&& value() && { return std::get<0>(std::move(storage_)); }
    [[nodiscard]] const Error& error() const { return std::get<1>(storage_); }

private:
    std::variant<T, Error> storage_;
};

using Status = Result<Success>;

[[nodiscard]] inline Status ok() { return Status(Success{}); }

}  // namespace d50
