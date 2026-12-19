#include "protocol/preview.hpp"

#include <d50/frames.hpp>
#include <d50/parameter_spec.hpp>

namespace d50::protocol {

Result<std::vector<ByteVector>> preview_messages(const Patch& patch, const DeviceId device) {
    if (const auto issues = check_parameters(patch); !issues.empty()) {
        return Error{ErrorCode::parameter_out_of_range, issues.front().describe()};
    }
    auto frames = single_patch_frames(patch, device);
    if (frames.size() != patch_block_count) {
        return Error{ErrorCode::protocol_violation, "Das Vorhören braucht genau sieben Nachrichten"};
    }
    for (std::size_t block = 0; block < frames.size(); ++block) {
        const auto message = parse_d50_message(frames[block]);
        if (!message) return message.error();
        const auto expected = temporary_start.advanced_by(static_cast<std::uint32_t>(block * patch_block_size));
        if (message.value().command != Command::data_set_1 || message.value().address != expected ||
            message.value().data.size() != patch_block_size) {
            return Error{ErrorCode::protocol_violation, "Eine Nachricht liegt außerhalb der Temporary Area",
                         block + 1, std::nullopt, message.value().address};
        }
    }
    return frames;
}

}  // namespace d50::protocol
