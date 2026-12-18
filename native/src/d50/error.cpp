#include <d50/error.hpp>

namespace d50 {

std::string Address::to_string() const {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string text;
    for (const auto byte : bytes_) {
        if (!text.empty()) text.push_back(' ');
        text.push_back(digits[byte >> 4U]);
        text.push_back(digits[byte & 0x0FU]);
    }
    return text;
}

const char* to_string(const ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::not_sysex: return "not_sysex";
    case ErrorCode::unsupported_container: return "unsupported_container";
    case ErrorCode::outside_sysex: return "outside_sysex";
    case ErrorCode::orphan_end_byte: return "orphan_end_byte";
    case ErrorCode::truncated_frame: return "truncated_frame";
    case ErrorCode::non_7bit_data: return "non_7bit_data";
    case ErrorCode::too_many_issues: return "too_many_issues";
    case ErrorCode::input_too_large: return "input_too_large";
    case ErrorCode::short_frame: return "short_frame";
    case ErrorCode::invalid_frame: return "invalid_frame";
    case ErrorCode::foreign_manufacturer: return "foreign_manufacturer";
    case ErrorCode::other_roland_model: return "other_roland_model";
    case ErrorCode::invalid_device_id: return "invalid_device_id";
    case ErrorCode::unsupported_command: return "unsupported_command";
    case ErrorCode::empty_data: return "empty_data";
    case ErrorCode::data_too_large: return "data_too_large";
    case ErrorCode::invalid_checksum: return "invalid_checksum";
    case ErrorCode::mixed_device_ids: return "mixed_device_ids";
    case ErrorCode::address_out_of_range: return "address_out_of_range";
    case ErrorCode::conflicting_overlap: return "conflicting_overlap";
    case ErrorCode::missing_data: return "missing_data";
    case ErrorCode::not_full_bank: return "not_full_bank";
    case ErrorCode::not_single_patch: return "not_single_patch";
    case ErrorCode::name_too_long: return "name_too_long";
    case ErrorCode::invalid_character: return "invalid_character";
    case ErrorCode::invalid_name_byte: return "invalid_name_byte";
    case ErrorCode::invalid_reverb_type: return "invalid_reverb_type";
    case ErrorCode::invalid_slot: return "invalid_slot";
    case ErrorCode::empty_slot: return "empty_slot";
    case ErrorCode::insufficient_capacity: return "insufficient_capacity";
    case ErrorCode::missing_reverbs: return "missing_reverbs";
    case ErrorCode::empty_slots_unfilled: return "empty_slots_unfilled";
    case ErrorCode::invalid_rating: return "invalid_rating";
    case ErrorCode::unresolved_reverbs: return "unresolved_reverbs";
    case ErrorCode::parameter_out_of_range: return "parameter_out_of_range";
    case ErrorCode::invalid_project: return "invalid_project";
    case ErrorCode::unsupported_schema: return "unsupported_schema";
    case ErrorCode::io_error: return "io_error";
    case ErrorCode::target_exists: return "target_exists";
    case ErrorCode::busy: return "busy";
    case ErrorCode::invalid_route: return "invalid_route";
    case ErrorCode::transport_error: return "transport_error";
    case ErrorCode::rejected: return "rejected";
    case ErrorCode::device_error: return "device_error";
    case ErrorCode::timeout: return "timeout";
    case ErrorCode::cancelled: return "cancelled";
    case ErrorCode::data_loss: return "data_loss";
    case ErrorCode::protocol_violation: return "protocol_violation";
    }
    return "unknown";
}

std::string Error::describe() const {
    std::string context;
    const auto append = [&context](const std::string& part) {
        context += context.empty() ? " (" : ", ";
        context += part;
    };
    if (frame_index) append("Nachricht " + std::to_string(*frame_index));
    if (byte_offset) append("Byte " + std::to_string(*byte_offset));
    if (address) append("Adresse " + address->to_string());
    if (!context.empty()) context += ')';
    return message + context;
}

}  // namespace d50
