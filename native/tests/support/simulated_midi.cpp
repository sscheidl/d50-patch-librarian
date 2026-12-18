#include "support/simulated_midi.hpp"

#include <taureon/core/sysex/SysEx7.hpp>

#include <algorithm>
#include <stdexcept>

namespace d50::testing {
namespace {

namespace engine = taureon::midi;

constexpr std::uint8_t wms_group = 5;
constexpr std::size_t block_size = 256;

void append_checksum(ByteVector& frame) {
    unsigned sum = 0;
    for (std::size_t index = 5; index < frame.size(); ++index) sum += frame[index];
    frame.push_back(static_cast<std::uint8_t>((128U - sum % 128U) % 128U));
    frame.push_back(0xF7);
}

std::size_t bank_offset(const ByteVector& frame) {
    const auto linear = frame[5] * 128U * 128U + frame[6] * 128U + frame[7];
    return linear - 2U * 128U * 128U;
}

class SimulatedTransport final : public engine::IMidiTransport {
public:
    SimulatedTransport(std::shared_ptr<Wire> wire, const midi::Backend backend)
        : wire_(std::move(wire)), backend_(backend) {
        ++wire_->created;
        ++wire_->alive;
    }
    ~SimulatedTransport() override { --wire_->alive; }

    [[nodiscard]] midi::Backend backend() const noexcept override { return backend_; }
    [[nodiscard]] engine::MidiTransportCapabilities capabilities() const noexcept override {
        return {true, true, false, backend_ == midi::Backend::winmm, backend_ != midi::Backend::winmm};
    }
    [[nodiscard]] engine::MidiTransportDiagnostics diagnostics() const noexcept override { return {}; }
    [[nodiscard]] engine::TransportState state() const noexcept override { return state_; }

    [[nodiscard]] engine::Result<std::vector<midi::Endpoint>> enumerate() override {
        if (wire_->enumerate_error) {
            return engine::Result<std::vector<midi::Endpoint>>::failure(*wire_->enumerate_error);
        }
        return engine::Result<std::vector<midi::Endpoint>>::success(wire_->endpoints);
    }
    [[nodiscard]] engine::Result<void> open(const engine::MidiConnectionRequest& request) override {
        if (wire_->open_error) {
            state_ = engine::TransportState::failed;
            return engine::Result<void>::failure(*wire_->open_error);
        }
        ++wire_->opened;
        wire_->request = request;
        state_ = engine::TransportState::open;
        if (wire_->on_open) wire_->on_open();
        return engine::Result<void>::success();
    }
    [[nodiscard]] engine::Result<void> close() override {
        if (state_ != engine::TransportState::open) return engine::Result<void>::success();
        ++wire_->closed;
        state_ = engine::TransportState::closed;
        if (wire_->close_error) return engine::Result<void>::failure(*wire_->close_error);
        return engine::Result<void>::success();
    }
    [[nodiscard]] engine::Result<void> send(const engine::NativeMidiMessage& message) override {
        if (state_ != engine::TransportState::open || message.backend != backend_) {
            return engine::Result<void>::failure({engine::MidiErrorCode::invalid_state, "simulated", {}, {}});
        }
        const int number = ++wire_->sent;
        wire_->send_times.push_back(std::chrono::steady_clock::now());
        if (wire_->failing_send != 0 && number >= wire_->failing_send) {
            return engine::Result<void>::failure({engine::MidiErrorCode::transport_disconnected, "unplugged", {}, {}});
        }
        const auto answers = wire_->device.receive(bytes_of(message));
        if (wire_->on_receive) wire_->on_receive(static_cast<int>(wire_->device.received.size()));
        for (const auto& answer : answers) {
            if (wire_->answers_during_send) {
                wire_->deliver(answer);
                continue;
            }
            wire_->clock->schedule(wire_->answer_delay, [wire = wire_, answer] { wire->deliver(answer); });
        }
        return engine::Result<void>::success();
    }
    void set_message_handler(engine::MidiMessageHandler) override {}
    void set_stream_event_handler(engine::MidiStreamEventHandler handler) override {
        wire_->handler = std::move(handler);
    }
    void set_endpoint_change_handler(engine::EndpointChangeHandler) override {}

private:
    static ByteVector bytes_of(const engine::NativeMidiMessage& message) {
        if (const auto* midi1 = std::get_if<engine::Midi1NativeMessage>(&message.data)) return midi1->bytes;
        const auto& words = std::get<engine::UmpNativeMessage>(message.data).words;
        ByteVector bytes{0xF0};
        for (std::size_t index = 0; index + 1 < words.size(); index += 2) {
            const auto packet = taureon::sysex::decode_sysex7_packet({words[index], words[index + 1]});
            if (!packet || packet.value().group != wms_group) throw std::runtime_error("invalid UMP SysEx packet");
            bytes.insert(bytes.end(), packet.value().payload.begin(), packet.value().payload.end());
        }
        bytes.push_back(0xF7);
        return bytes;
    }

    std::shared_ptr<Wire> wire_;
    midi::Backend backend_;
    engine::TransportState state_{engine::TransportState::closed};
};

}  // namespace

midi::TimePoint SimulatedClock::now() const {
    const std::scoped_lock lock(mutex_);
    return now_;
}

void SimulatedClock::schedule(const Milliseconds delay, std::function<void()> action) {
    const std::scoped_lock lock(mutex_);
    events_.emplace(now_ + delay, std::move(action));
}

void SimulatedClock::advance(const Milliseconds duration) {
    const std::scoped_lock lock(mutex_);
    now_ += duration;
}

void SimulatedClock::wait_until(std::unique_lock<std::mutex>& lock, std::condition_variable&,
                                const midi::TimePoint until, const std::function<bool()>& ready) {
    while (!ready()) {
        std::function<void()> action;
        {
            const std::scoped_lock own_lock(mutex_);
            if (now_ >= until) return;
            if (events_.empty() || events_.begin()->first > until) {
                if (until == midi::TimePoint::max()) throw std::logic_error("simulated wait would never end");
                now_ = until;
                return;
            }
            now_ = std::max(now_, events_.begin()->first);
            action = std::move(events_.begin()->second);
            events_.erase(events_.begin());
        }
        lock.unlock();
        action();
        lock.lock();
    }
}

ByteVector SimulatedD50::control(const std::uint8_t command) const {
    return {0xF0, 0x41, device_id, 0x14, command, 0xF7};
}

ByteVector SimulatedD50::block(const std::size_t offset) const {
    const auto linear = static_cast<unsigned>(offset) + 2U * 128U * 128U;
    ByteVector frame{0xF0, 0x41, device_id, 0x14, 0x42, static_cast<std::uint8_t>(linear / 16384U),
                     static_cast<std::uint8_t>(linear / 128U % 128U), static_cast<std::uint8_t>(linear % 128U)};
    const auto end = std::min(memory.size(), offset + block_size);
    frame.insert(frame.end(), memory.begin() + static_cast<std::ptrdiff_t>(offset),
                 memory.begin() + static_cast<std::ptrdiff_t>(end));
    append_checksum(frame);
    return frame;
}

ByteVector SimulatedD50::start_dump() {
    dumping_ = true;
    next_offset_ = 0;
    ByteVector frame{0xF0, 0x41, device_id, 0x14, 0x40, 2, 0, 0, 2, 0x0F, 0};
    append_checksum(frame);
    return frame;
}

std::vector<ByteVector> SimulatedD50::receive(const ByteVector& frame) {
    received.push_back(frame);
    if (const auto found = scripted.find(static_cast<int>(received.size())); found != scripted.end()) {
        return found->second;
    }
    if (!answers) return {};
    const auto command = frame.at(4);
    if (frame.at(2) != device_id) return {};
    if (dumping_) {
        if (command == 0x4F) dumping_ = false;
        if (command != 0x43 || next_offset_ > memory.size()) return {};
        if (next_offset_ == memory.size()) {
            ++next_offset_;
            return {control(0x45)};
        }
        const auto offset = next_offset_;
        next_offset_ = std::min(memory.size(), offset + block_size);
        return {block(offset)};
    }
    if (command == 0x42) {
        const auto offset = bank_offset(frame);
        std::copy(frame.begin() + 8, frame.end() - 2, memory.begin() + static_cast<std::ptrdiff_t>(offset));
    }
    if (command == 0x40 || command == 0x42 || command == 0x45) return {control(0x43)};
    return {};
}

void Wire::deliver_raw(const engine::MidiStreamEvent& event) {
    if (handler) handler(event);
}

void Wire::deliver(const ByteVector& frame) {
    if (!request || !request->receive_route) return;
    const auto backend = request->receive_route->backend;
    engine::NativeMidiMessage message;
    message.backend = backend;
    if (backend == midi::Backend::winmm) {
        message.data = engine::Midi1NativeMessage{frame};
        return deliver_raw({0, message});
    }
    const auto packets = taureon::sysex::encode_sysex7(
        {taureon::sysex::SysExFrameStatus::complete, frame, {}, std::nullopt, false}, wms_group);
    for (const auto& packet : packets.value()) {
        message.data = engine::UmpNativeMessage{{packet.word0, packet.word1}};
        deliver_raw({0, message});
    }
}

void Wire::deliver_loss() {
    engine::MidiDataLossEvent loss;
    loss.affects_sysex = true;
    loss.reason = engine::MidiDataLossReason::queue_overflow;
    deliver_raw({0, loss});
}

std::unique_ptr<engine::IMidiTransport> SimulatedFactory::create(const midi::Backend backend) const {
    return std::make_unique<SimulatedTransport>(wires_.at(backend), backend);
}

midi::Route simulated_route(const midi::Backend backend, const engine::MidiDirection direction) {
    if (backend == midi::Backend::winmm) {
        return {backend, direction, engine::WinmmRouteIdentity{"Simulated D-50", 1, 2, 3}};
    }
    return {backend, direction, engine::WmsRouteIdentity{"simulated-d50", wms_group}};
}

std::shared_ptr<Wire> simulated_wire(const midi::Backend backend) {
    auto wire = std::make_shared<Wire>();
    wire->device.memory.assign(bank_payload_size, 0);
    for (const auto direction : {engine::MidiDirection::input, engine::MidiDirection::output}) {
        midi::Endpoint endpoint;
        endpoint.identity = simulated_route(backend, direction);
        endpoint.display_name = "Simulated D-50";
        endpoint.capabilities.can_receive = direction == engine::MidiDirection::input;
        endpoint.capabilities.can_send = direction == engine::MidiDirection::output;
        wire->endpoints.push_back(std::move(endpoint));
    }
    return wire;
}

}  // namespace d50::testing
