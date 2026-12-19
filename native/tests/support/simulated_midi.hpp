#pragma once

#include "midi/clock.hpp"
#include "midi/transport_factory.hpp"

#include <d50/bank.hpp>

#include <atomic>
#include <map>

// A D-50, its cable and its clock, entirely in memory.
namespace d50::testing {

using Milliseconds = std::chrono::milliseconds;

// Time jumps to the next scheduled event instead of passing.
class SimulatedClock final : public midi::Clock {
public:
    [[nodiscard]] midi::TimePoint now() const override;
    void wait_until(std::unique_lock<std::mutex>& lock, std::condition_variable& changed, midi::TimePoint until,
                    const std::function<bool()>& ready) override;
    void schedule(Milliseconds delay, std::function<void()> action);
    void advance(Milliseconds duration);  // a call that blocks

private:
    mutable std::mutex mutex_;
    midi::TimePoint now_{midi::TimePoint{} + std::chrono::hours(1)};
    std::multimap<midi::TimePoint, std::function<void()>> events_;
};

// Behaves like the documented device: B.Load answers WSD/DAT/EOD, B.Dump starts by itself.
// Its messages are assembled by hand, not with the production builders.
class SimulatedD50 {
public:
    std::uint8_t device_id{};
    ByteVector memory;  // bank area, 34,688 bytes
    bool answers{true};
    // Replaces the normal answer to the n-th received message (counted from 1).
    std::map<int, std::vector<ByteVector>> scripted;

    std::vector<ByteVector> received;

    [[nodiscard]] ByteVector control(std::uint8_t command) const;
    [[nodiscard]] ByteVector start_dump();  // WSD
    [[nodiscard]] std::vector<ByteVector> receive(const ByteVector& frame);

private:
    [[nodiscard]] ByteVector block(std::size_t offset) const;

    bool dumping_{};
    std::size_t next_offset_{};
};

// Shared by the test and all transports of one factory.
struct Wire {
    std::shared_ptr<SimulatedClock> clock = std::make_shared<SimulatedClock>();
    SimulatedD50 device;
    std::vector<midi::Endpoint> endpoints;
    Milliseconds answer_delay{2};
    bool answers_during_send{};     // a synchronous driver: answers arrive before send() returns
    std::function<void(int)> on_receive;  // runs when the device gets its n-th message
    std::function<void()> on_open;  // runs while the ports are being opened

    std::optional<taureon::midi::MidiError> enumerate_error;
    std::optional<taureon::midi::MidiError> open_error;
    std::optional<taureon::midi::MidiError> close_error;
    int failing_send{};  // n-th message and all later ones fail; 0 = never

    std::atomic<int> created{};
    std::atomic<int> alive{};
    std::atomic<int> opened{};
    std::atomic<int> closed{};
    std::atomic<int> sent{};
    std::vector<std::chrono::steady_clock::time_point> send_times;
    taureon::midi::MidiStreamEventHandler handler;  // stays callable after close()
    std::optional<taureon::midi::MidiConnectionRequest> request;

    void deliver(const ByteVector& frame);  // from the device to the computer
    void deliver_raw(const taureon::midi::MidiStreamEvent& event);
    void deliver_loss();
};

class SimulatedFactory final : public midi::TransportFactory {
public:
    explicit SimulatedFactory(std::map<midi::Backend, std::shared_ptr<Wire>> wires,
                              std::vector<midi::Backend> order)
        : wires_(std::move(wires)), order_(std::move(order)) {}

    [[nodiscard]] std::vector<midi::Backend> backends() const override { return order_; }
    [[nodiscard]] std::unique_ptr<taureon::midi::IMidiTransport> create(midi::Backend backend) const override;

private:
    std::map<midi::Backend, std::shared_ptr<Wire>> wires_;
    std::vector<midi::Backend> order_;
};

[[nodiscard]] midi::Route simulated_route(midi::Backend backend, taureon::midi::MidiDirection direction);
[[nodiscard]] std::shared_ptr<Wire> simulated_wire(midi::Backend backend);

}  // namespace d50::testing
