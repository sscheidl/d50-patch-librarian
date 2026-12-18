#include "midi/job_controller.hpp"
#include "support/simulated_midi.hpp"
#include "support/test_data.hpp"
#include "support/test_harness.hpp"

using namespace d50;
using namespace d50::midi;
using namespace d50::testing;
using namespace std::chrono_literals;
using d50::protocol::DeviceMemory;
using taureon::midi::MidiDirection;
using taureon::midi::MidiError;
using taureon::midi::MidiErrorCode;

namespace {

constexpr auto winmm = Backend::winmm;
constexpr auto wms = Backend::windows_midi_services;

// One simulated device and a job on the calling thread.
struct Bench {
    explicit Bench(const Backend used = winmm)
        : backend(used),
          wire(simulated_wire(used)),
          factory({{used, wire}}, {used}),
          mailbox(std::make_shared<Mailbox>(wire->clock)) {}

    JobResult run(const JobRequest& request) {
        return run_job(request, factory, mailbox,
                       {[this](const protocol::Progress& value) { progress.push_back(value); },
                        [this](std::string line) { log.push_back(std::move(line)); }});
    }
    [[nodiscard]] Route input() const { return simulated_route(backend, MidiDirection::input); }
    [[nodiscard]] Route output() const { return simulated_route(backend, MidiDirection::output); }
    [[nodiscard]] SendBank send_request(const int id = 0) const {
        return {input(), output(), device(id), documented_bank(), {}};
    }
    [[nodiscard]] ReceiveBank receive_request(const int id = 0) const { return {input(), output(), device(id), {}}; }
    void dump_after(const Milliseconds delay) {
        wire->clock->schedule(delay, [this] { wire->deliver(wire->device.start_dump()); });
    }
    [[nodiscard]] bool released() const { return wire->opened == wire->closed && wire->alive == 0; }

    Backend backend;
    std::shared_ptr<Wire> wire;
    SimulatedFactory factory;
    std::shared_ptr<Mailbox> mailbox;
    std::vector<protocol::Progress> progress;
    std::vector<std::string> log;
};

ErrorCode code(const JobResult& result) {
    if (!result.error) throw std::runtime_error("the job reports no error");
    return result.error->code;
}

JobUpdate wait_for_result(JobController& controller) {
    for (int attempt = 0; attempt < 2'000; ++attempt) {
        auto update = controller.poll();
        if (update.result) return update;
        std::this_thread::sleep_for(5ms);
    }
    throw std::runtime_error("the job did not finish");
}

std::shared_ptr<SimulatedFactory> factory_for(const std::shared_ptr<Wire>& wire) {
    return std::make_shared<SimulatedFactory>(std::map<Backend, std::shared_ptr<Wire>>{{winmm, wire}},
                                              std::vector{winmm});
}

}  // namespace

TEST("a bank reaches the simulated D-50 byte by byte on both backends") {
    for (const auto backend : {winmm, wms}) {
        Bench bench(backend);
        bench.wire->device.device_id = 4;
        const auto result = bench.run(bench.send_request(4));
        CHECK(!result.error);
        CHECK(result.warnings.empty());
        const auto& report = std::get<SendReport>(result.report);
        CHECK(report.device_memory == DeviceMemory::acknowledged);
        CHECK_EQUAL(report.statistics.data_messages, 136);
        CHECK(bench.wire->device.memory == documented_bank().payload());
        CHECK_EQUAL(bench.wire->device.received.size(), 138U);
        CHECK_EQUAL(bench.progress.back().bytes_done, bank_payload_size);
        CHECK(bench.released());
    }
}

TEST("a dump is received byte by byte on both backends") {
    for (const auto backend : {winmm, wms}) {
        Bench bench(backend);
        bench.wire->device.memory = documented_bank().payload();
        bench.dump_after(20s);
        const auto result = bench.run(bench.receive_request());
        CHECK(!result.error);
        const auto& report = std::get<ReceiveReport>(result.report);
        REQUIRE(report.bank.has_value());
        CHECK(*report.bank == documented_bank());
        CHECK(bench.released());
    }
}

TEST("listing routes opens nothing and falls back only to enumeration") {
    const auto broken = simulated_wire(wms);
    broken->enumerate_error = MidiError{MidiErrorCode::backend_unavailable, "no service", {}, std::nullopt};
    const auto working = simulated_wire(winmm);
    const SimulatedFactory factory({{wms, broken}, {winmm, working}}, {wms, winmm});
    const auto list = [&](const std::optional<Backend> backend) {
        return run_job(ListRoutes{backend}, factory, std::make_shared<Mailbox>(working->clock),
                       {[](const protocol::Progress&) {}, [](const std::string&) {}});
    };
    const auto automatic = list(std::nullopt);
    CHECK(!automatic.error);
    CHECK(std::get<RouteList>(automatic.report).backend == winmm);
    CHECK_EQUAL(std::get<RouteList>(automatic.report).endpoints.size(), 2U);
    CHECK_EQUAL(automatic.warnings.size(), 1U);

    CHECK(code(list(wms)) == ErrorCode::transport_error);  // an explicit choice is never replaced
    broken->enumerate_error.reset();
    broken->endpoints.clear();
    const auto without_ports = list(std::nullopt);
    CHECK(std::get<RouteList>(without_ports.report).backend == winmm);
    CHECK_EQUAL(broken->opened + working->opened, 0);
    CHECK_EQUAL(broken->alive + working->alive, 0);
}

TEST("invalid routes are refused before any transport exists") {
    Bench bench;
    const auto foreign = simulated_route(wms, MidiDirection::output);
    const std::vector<JobRequest> requests{
        SendBank{bench.output(), bench.output(), device(0), documented_bank(), {}},
        SendBank{bench.input(), bench.input(), device(0), documented_bank(), {}},
        ReceiveBank{bench.input(), foreign, device(0), {}},
        TestPorts{Route{}, bench.output()},
        PreviewPatch{bench.input(), device(0), Patch::init_saw()},
    };
    for (const auto& request : requests) CHECK(code(bench.run(request)) == ErrorCode::invalid_route);
    CHECK_EQUAL(bench.wire->created.load(), 0);
}

TEST("failures while opening, sending and closing release both ports") {
    Bench opening;
    opening.wire->open_error = MidiError{MidiErrorCode::endpoint_ambiguous, "two", {}, std::nullopt};
    CHECK(code(opening.run(opening.send_request())) == ErrorCode::invalid_route);
    CHECK(opening.released());

    for (const int message : {1, 2, 80, 138}) {
        Bench sending;
        sending.wire->failing_send = message;
        const auto result = sending.run(sending.send_request());
        CHECK(code(result) == ErrorCode::transport_error);
        CHECK(std::get<SendReport>(result.report).device_memory ==
              (message == 1 ? DeviceMemory::untouched : DeviceMemory::possibly_changed));
        CHECK(sending.released());
    }

    Bench closing;
    closing.wire->close_error = MidiError{MidiErrorCode::close_failure, "busy", {}, std::nullopt};
    closing.wire->device.memory = documented_bank().payload();
    closing.dump_after(1s);
    const auto result = closing.run(closing.receive_request());
    CHECK(!result.error);  // the validated bank is not thrown away
    CHECK(std::get<ReceiveReport>(result.report).bank.has_value());
    CHECK_EQUAL(result.warnings.size(), 1U);
    CHECK(closing.released());
}

TEST("opening ports for a test sends nothing") {
    Bench bench;
    const auto result = bench.run(TestPorts{bench.input(), bench.output()});
    CHECK(!result.error);
    CHECK(std::holds_alternative<PortsTested>(result.report));
    CHECK_EQUAL(bench.wire->sent.load(), 0);
    CHECK(bench.released());
}

TEST("a port test fails if a port cannot be closed") {
    Bench bench;
    bench.wire->close_error = MidiError{MidiErrorCode::close_failure, "busy", {}, std::nullopt};
    const auto result = bench.run(TestPorts{bench.input(), bench.output()});
    CHECK(code(result) == ErrorCode::transport_error);
    CHECK(!std::holds_alternative<PortsTested>(result.report));
}

TEST("input buffered before the job is discarded") {
    Bench bench;
    for (const int delay : {1, 20, 60}) {
        bench.wire->clock->schedule(Milliseconds(delay),
                                    [&bench] { bench.wire->deliver(bench.wire->device.control(0x43)); });
    }
    const auto result = bench.run(bench.send_request());
    CHECK(!result.error);
    CHECK_EQUAL(std::get<SendReport>(result.report).statistics.ignored_frames, 0);
    CHECK(bench.wire->device.memory == documented_bank().payload());
}

TEST("device faults during a transfer end it and are told apart") {
    struct Case {
        std::vector<ByteVector> answer;
        ErrorCode expected;
    };
    const SimulatedD50 reference;
    const std::vector<Case> cases{{{reference.control(0x4F)}, ErrorCode::rejected}, {{}, ErrorCode::timeout}};
    for (const auto& [answer, expected] : cases) {
        for (const int message : {2, 70, 138}) {
            Bench bench;
            bench.wire->device.scripted[message] = answer;
            const auto result = bench.run(bench.send_request());
            CHECK(code(result) == expected);
            CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::possibly_changed);
            CHECK(bench.released());
            // RJC is sent after a timeout but never as an answer to RJC.
            CHECK_EQUAL(static_cast<int>(bench.wire->device.received.size()),
                        message + (expected == ErrorCode::timeout ? 1 : 0));
        }
    }
    Bench repeated;
    repeated.wire->device.scripted[5] = {reference.control(0x4E)};
    const auto result = repeated.run(repeated.send_request());
    CHECK(!result.error);
    CHECK_EQUAL(std::get<SendReport>(result.report).statistics.error_retries, 1);
    CHECK(repeated.wire->device.memory == documented_bank().payload());
}

TEST("a device with another ID is never written to") {
    Bench bench;
    bench.wire->device.device_id = 1;
    const auto result = bench.run(bench.send_request(0));
    CHECK(code(result) == ErrorCode::timeout);
    CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
    CHECK(bench.wire->device.memory == ByteVector(bank_payload_size, 0));
}

TEST("reported loss and an overflowing queue fail the transfer") {
    Bench loss;
    loss.wire->device.memory = documented_bank().payload();
    loss.dump_after(1s);
    loss.wire->clock->schedule(1'030ms, [&loss] { loss.wire->deliver_loss(); });
    auto result = loss.run(loss.receive_request());
    CHECK(code(result) == ErrorCode::data_loss);
    CHECK(!std::get<ReceiveReport>(result.report).bank);

    Bench flood;
    flood.wire->clock->schedule(1s, [&flood] {
        for (std::size_t count = 0; count <= Mailbox::capacity; ++count) {
            flood.wire->deliver(flood.wire->device.control(0x43));
        }
    });
    result = flood.run(flood.receive_request());
    CHECK(code(result) == ErrorCode::data_loss);
    CHECK(flood.released());
}

TEST("cancellation during a transfer informs the D-50 and closes the ports") {
    for (const bool receiving : {true, false}) {
        Bench bench;
        bench.wire->device.memory = documented_bank().payload();
        bench.wire->answer_delay = 30ms;
        if (receiving) bench.dump_after(1s);
        bench.wire->clock->schedule(1'100ms, [&bench] { bench.mailbox->request_cancel(); });
        const auto result = receiving ? bench.run(bench.receive_request()) : bench.run(bench.send_request());
        CHECK(code(result) == ErrorCode::cancelled);
        CHECK(bench.wire->device.received.back() == bench.wire->device.control(0x4F));
        CHECK(bench.released());
    }
    Bench early;
    early.mailbox->request_cancel();
    CHECK(code(early.run(early.send_request())) == ErrorCode::cancelled);
    CHECK_EQUAL(early.wire->created.load(), 0);
}

TEST("an ACK that was already waiting never confirms the next block") {
    for (const auto backend : {winmm, wms}) {
        Bench bench(backend);
        // The device stays silent for WSD and the first block, and never stores that block.
        bench.wire->device.scripted[1] = {};
        bench.wire->device.scripted[2] = {};
        bench.wire->clock->schedule(52ms, [&bench] {
            bench.wire->deliver(bench.wire->device.control(0x43));
            bench.wire->deliver(bench.wire->device.control(0x43));
        });
        const auto result = bench.run(bench.send_request());
        CHECK(code(result) == ErrorCode::timeout);
        const auto& report = std::get<SendReport>(result.report);
        CHECK(report.device_memory == DeviceMemory::possibly_changed);
        CHECK_EQUAL(report.statistics.data_messages, 0);
        CHECK_EQUAL(report.statistics.ignored_frames, 1);
        CHECK(bench.released());
    }
}

// An ACK cut in two, as a driver may deliver it. UMP: packets with status start and end.
std::vector<taureon::midi::MidiStreamEvent> split_ack(const Backend backend) {
    const auto event = [backend](auto data) {
        taureon::midi::NativeMidiMessage message;
        message.backend = backend;
        message.data = std::move(data);
        return taureon::midi::MidiStreamEvent{0, message};
    };
    using taureon::midi::Midi1NativeMessage;
    using taureon::midi::UmpNativeMessage;
    if (backend == winmm) {
        return {event(Midi1NativeMessage{{0xF0, 0x41, 0x00, 0x14, 0x43}}), event(Midi1NativeMessage{{0xF7}})};
    }
    return {event(UmpNativeMessage{{0x35124100, 0}}), event(UmpNativeMessage{{0x35321443, 0}})};
}

TEST("an ACK that began before a block was sent never confirms it") {
    for (const auto backend : {winmm, wms}) {
        for (const auto rest_after : {1ms, 100ms}) {
            Bench bench(backend);
            auto& wire = *bench.wire;
            wire.device.scripted[1] = {};
            wire.device.scripted[2] = {};  // the first block is neither stored nor answered
            const auto parts = split_ack(backend);
            wire.clock->schedule(52ms, [&wire, &parts] {
                wire.deliver(wire.device.control(0x43));
                wire.deliver_raw(parts[0]);
            });
            wire.clock->schedule(52ms + rest_after, [&wire, &parts] { wire.deliver_raw(parts[1]); });
            const auto result = bench.run(bench.send_request());
            CHECK(code(result) == ErrorCode::timeout);
            const auto& report = std::get<SendReport>(result.report);
            CHECK(report.device_memory == DeviceMemory::possibly_changed);
            CHECK_EQUAL(report.statistics.data_messages, 0);
            CHECK_EQUAL(report.statistics.ignored_frames, 1);
            CHECK_EQUAL(wire.sent.load(), 3);  // WSD, one block and RJC
        }
    }
}

TEST("an ACK and the start of the next one in a single driver buffer are told apart") {
    Bench bench;
    auto& wire = *bench.wire;
    wire.device.scripted[1] = {};
    wire.device.scripted[2] = {};
    wire.clock->schedule(52ms, [&wire] {
        auto bytes = wire.device.control(0x43);
        const auto ack = bytes;
        bytes.insert(bytes.end(), ack.begin(), ack.end() - 1);
        wire.deliver(bytes);
    });
    wire.clock->schedule(53ms, [&wire] { wire.deliver(ByteVector{0xF7}); });
    const auto result = bench.run(bench.send_request());
    CHECK(code(result) == ErrorCode::timeout);
    CHECK_EQUAL(std::get<SendReport>(result.report).statistics.data_messages, 0);
}

TEST("an answer in pieces counts if it began after the message was sent") {
    for (const auto backend : {winmm, wms}) {
        for (const bool during_send : {true, false}) {
            Bench bench(backend);
            auto& wire = *bench.wire;
            const auto parts = split_ack(backend);
            for (const int message : {1, 2, 3, 138}) wire.device.scripted[message] = {};
            wire.on_receive = [&](const int number) {
                if (number > 3 && number != 138) return;
                if (number == 2 || number == 3) {  // a scripted device does not store the block
                    const auto& frame = wire.device.received.back();
                    std::copy(frame.begin() + 8, frame.end() - 2, wire.device.memory.begin() + (number - 2) * 256);
                }
                if (during_send) wire.deliver_raw(parts[0]);
                else wire.clock->schedule(1ms, [&] { wire.deliver_raw(parts[0]); });
                wire.clock->schedule(3ms, [&] { wire.deliver_raw(parts[1]); });
            };
            const auto result = bench.run(bench.send_request());
            CHECK(!result.error);
            CHECK_EQUAL(std::get<SendReport>(result.report).statistics.ignored_frames, 0);
            CHECK(wire.device.memory == documented_bank().payload());
        }
    }
}

TEST("a rejection that is already waiting stops the next block") {
    for (const auto backend : {winmm, wms}) {
        for (const bool one_buffer : {true, false}) {
            if (one_buffer && backend == wms) continue;  // one UMP event holds one message here
            Bench bench(backend);
            auto& wire = *bench.wire;
            wire.device.scripted[1] = {};
            wire.clock->schedule(52ms, [&wire, one_buffer] {
                auto bytes = wire.device.control(0x43);
                const auto rejection = wire.device.control(0x4F);
                if (one_buffer) {
                    bytes.insert(bytes.end(), rejection.begin(), rejection.end());
                    return wire.deliver(bytes);
                }
                wire.deliver(bytes);
                wire.deliver(rejection);
            });
            const auto result = bench.run(bench.send_request());
            CHECK(code(result) == ErrorCode::rejected);
            CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
            CHECK_EQUAL(wire.sent.load(), 1);  // WSD only: RJC is never answered
            CHECK(wire.device.memory == ByteVector(bank_payload_size, 0));
            CHECK(bench.released());
        }
    }
}

TEST("a waiting rejection also replaces an abort of our own") {
    for (const auto backend : {winmm, wms}) {
        for (const bool late : {true, false}) {  // a late ACK, or ERR without a repetition left
            Bench bench(backend);
            auto& wire = *bench.wire;
            wire.device.scripted[1] = {};
            auto request = bench.send_request();
            if (late) request.limits.response_timeout = 2ms;
            else request.limits.max_error_retries = 0;
            wire.clock->schedule(52ms, [&wire, late] {
                if (late) wire.clock->advance(3ms);
                wire.deliver(wire.device.control(late ? 0x43 : 0x4E));
                wire.deliver(wire.device.control(0x4F));
            });
            const auto result = bench.run(request);
            CHECK(code(result) == ErrorCode::rejected);
            CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
            CHECK_EQUAL(wire.sent.load(), 1);  // WSD only
            CHECK(bench.released());
        }
    }
}

TEST("a foreign or invalid rejection does not replace our own abort") {
    for (const auto& rejection : {ByteVector{0xF0, 0x41, 0x01, 0x14, 0x4F, 0xF7},
                                  ByteVector{0xF0, 0x41, 0x00, 0x14, 0x4F, 0x00, 0xF7}}) {
        Bench bench;
        auto& wire = *bench.wire;
        wire.device.scripted[1] = {};
        auto request = bench.send_request();
        request.limits.response_timeout = 2ms;
        wire.clock->schedule(52ms, [&wire, rejection] {
            wire.clock->advance(3ms);
            wire.deliver(wire.device.control(0x43));
            wire.deliver(rejection);
        });
        CHECK(code(bench.run(request)) == ErrorCode::timeout);
        CHECK_EQUAL(wire.sent.load(), 2);
        CHECK(wire.device.received.back() == wire.device.control(0x4F));
    }
}

TEST("a dump that is announced and rejected at once is not answered") {
    for (const auto backend : {winmm, wms}) {
        Bench bench(backend);
        auto& wire = *bench.wire;
        wire.clock->schedule(1s, [&wire] {
            wire.deliver(wire.device.start_dump());
            wire.deliver(wire.device.control(0x4F));
        });
        const auto result = bench.run(bench.receive_request());
        CHECK(code(result) == ErrorCode::rejected);
        CHECK(!std::get<ReceiveReport>(result.report).bank);
        CHECK_EQUAL(wire.sent.load(), 0);
        CHECK(bench.released());
    }
}

TEST("a foreign or invalid rejection behind an ACK does not stop the transfer") {
    for (const auto& rejection : {ByteVector{0xF0, 0x41, 0x01, 0x14, 0x4F, 0xF7},           // other device ID
                                  ByteVector{0xF0, 0x41, 0x00, 0x14, 0x4F, 0x00, 0xF7}}) {  // not a valid RJC
        Bench bench;
        auto& wire = *bench.wire;
        wire.device.scripted[1] = {};
        wire.clock->schedule(52ms, [&wire, rejection] {
            wire.deliver(wire.device.control(0x43));
            wire.deliver(rejection);
        });
        const auto result = bench.run(bench.send_request());
        CHECK(!result.error);
        CHECK(wire.device.memory == documented_bank().payload());
    }
}

TEST("a rejection from before the first message belongs to no transfer of ours") {
    Bench bench;
    auto& wire = *bench.wire;
    wire.device.scripted[1] = {};
    wire.clock->schedule(10ms, [&wire] { wire.deliver(wire.device.control(0x4F)); });
    wire.clock->schedule(62ms, [&wire] { wire.deliver(wire.device.control(0x43)); });
    CHECK(!bench.run(bench.send_request()).error);
}

// What counts is when the answer arrived, not when the job got round to reading it.
TEST("the answer timeout holds even if the job is late") {
    struct Case {
        Milliseconds before;  // the job is held up before the ACK arrives, or after it
        Milliseconds after;
        bool in_time;
    };
    for (const auto& [before, after, in_time] : {Case{0ms, 0ms, true}, Case{0ms, 20ms, true}, Case{4ms, 0ms, false},
                                                 Case{3ms, 0ms, false}}) {
        Bench bench;
        auto& wire = *bench.wire;
        wire.device.scripted[1] = {};
        auto request = bench.send_request();
        request.limits.response_timeout = 5ms;  // WSD leaves at 50 ms
        wire.clock->schedule(52ms, [&wire, before, after] {
            wire.clock->advance(before);
            wire.deliver(wire.device.control(0x43));
            wire.clock->advance(after);
        });
        const auto result = bench.run(request);
        const auto& report = std::get<SendReport>(result.report);
        if (in_time) {
            CHECK(!result.error);
            CHECK(wire.device.memory == documented_bank().payload());
        } else {
            CHECK(code(result) == ErrorCode::timeout);
            CHECK(report.device_memory == DeviceMemory::untouched);
            CHECK_EQUAL(wire.sent.load(), 2);  // WSD and RJC
            CHECK(wire.device.memory == ByteVector(bank_payload_size, 0));
        }
    }
}

TEST("a surplus ACK or a rejection at the end counts even if the job reads it late") {
    for (const int command : {0x43, 0x4F}) {
        Bench bench;
        auto& wire = *bench.wire;
        wire.on_receive = [&wire, command](const int number) {
            if (number != 138) return;
            wire.clock->schedule(10ms, [&wire, command] {
                wire.clock->advance(1s);  // far beyond the settle time
                wire.deliver(wire.device.control(static_cast<std::uint8_t>(command)));
            });
        };
        const auto result = bench.run(bench.send_request());
        CHECK(code(result) == (command == 0x43 ? ErrorCode::protocol_violation : ErrorCode::rejected));
    }
}

TEST("answers that arrive while the message is still being sent count") {
    Bench bench;
    bench.wire->answers_during_send = true;  // the clock does not advance at all
    const auto result = bench.run(bench.send_request());
    CHECK(!result.error);
    CHECK_EQUAL(std::get<SendReport>(result.report).statistics.ignored_frames, 0);
    CHECK(bench.wire->device.memory == documented_bank().payload());
}

// ACK carries no number, so a duplicate that arrives after the next block has left looks
// like its answer. The surplus shows at the end at the latest and is never a success.
TEST("a late duplicate ACK is never reported as success") {
    for (const int message : {1, 2, 70, 137, 138}) {
        for (const auto lateness : {0ms, 1ms, 3ms}) {
            Bench bench;
            auto& wire = *bench.wire;
            wire.on_receive = [&wire, message, lateness](const int number) {
                if (number != message) return;
                wire.clock->schedule(wire.answer_delay + lateness, [&wire] { wire.deliver(wire.device.control(0x43)); });
            };
            const auto result = bench.run(bench.send_request());
            CHECK(code(result) == ErrorCode::protocol_violation);
            CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::possibly_changed);
        }
    }
}

TEST("no bank data leaves once the total time is up") {
    // The ACK for WSD arrives exactly at, and after, the limit.
    for (const auto delay : {2ms, 5ms}) {
        Bench bench;
        bench.wire->answer_delay = delay;
        auto request = bench.send_request();
        request.limits.total_timeout = 2ms;
        const auto result = bench.run(request);
        CHECK(code(result) == ErrorCode::timeout);
        CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
        CHECK(bench.wire->device.received.back() == bench.wire->device.control(0x4F));
        CHECK_EQUAL(bench.wire->sent.load(), 2);  // WSD and RJC
        CHECK(bench.wire->device.memory == ByteVector(bank_payload_size, 0));
    }
}

TEST("the total limit also holds when the driver blocks while sending") {
    Bench bench;
    auto& wire = *bench.wire;
    wire.answers_during_send = true;
    wire.on_receive = [&wire](const int number) {
        if (number == 1) wire.clock->advance(5s);
    };
    auto request = bench.send_request();
    request.limits.total_timeout = 4s;
    const auto result = bench.run(request);
    CHECK(code(result) == ErrorCode::timeout);
    CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
    CHECK_EQUAL(wire.sent.load(), 2);
}

TEST("cancelling before the first message sends nothing at all") {
    for (const bool while_opening : {true, false}) {
        for (const bool receiving : {true, false}) {
            Bench bench;
            const auto cancel = [&bench] { bench.mailbox->request_cancel(); };
            if (while_opening) bench.wire->on_open = cancel;
            else bench.wire->clock->schedule(10ms, cancel);
            const auto result = receiving ? bench.run(bench.receive_request()) : bench.run(bench.send_request());
            CHECK(code(result) == ErrorCode::cancelled);
            CHECK_EQUAL(bench.wire->sent.load(), 0);
            CHECK(bench.released());
            if (!receiving) CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
        }
    }
    Bench preview;
    preview.wire->on_open = [&preview] { preview.mailbox->request_cancel(); };
    CHECK(code(preview.run(PreviewPatch{preview.output(), device(0), Patch::init_saw()})) == ErrorCode::cancelled);
    CHECK_EQUAL(preview.wire->sent.load(), 0);
    CHECK(preview.released());
}

TEST("cancellation and loss right behind an ACK stop the next block") {
    for (const bool loss : {true, false}) {
        Bench bench;
        bench.wire->device.scripted[1] = {};
        bench.wire->clock->schedule(60ms, [&bench, loss] {
            bench.wire->deliver(bench.wire->device.control(0x43));
            if (loss) bench.wire->deliver_loss();
            else bench.mailbox->request_cancel();
        });
        const auto result = bench.run(bench.send_request());
        CHECK(code(result) == (loss ? ErrorCode::data_loss : ErrorCode::cancelled));
        CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
        CHECK_EQUAL(bench.wire->sent.load(), 2);  // WSD and RJC
    }
}

TEST("lost input before the first message sends nothing") {
    for (const bool overflow : {true, false}) {
        Bench bench;
        bench.wire->clock->schedule(10ms, [&bench, overflow] {
            if (!overflow) return bench.wire->deliver_loss();
            for (std::size_t count = 0; count <= Mailbox::capacity; ++count) {
                bench.wire->deliver(bench.wire->device.control(0x43));
            }
        });
        const auto result = bench.run(bench.send_request());
        CHECK(code(result) == ErrorCode::data_loss);
        CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
        CHECK_EQUAL(bench.wire->sent.load(), 0);
        CHECK(bench.released());
    }
}

TEST("a bank with undocumented values is refused before any transport exists") {
    Bench bench;
    auto request = bench.send_request();
    request.bank = legacy_golden_bank();
    const auto result = bench.run(request);
    CHECK(code(result) == ErrorCode::parameter_out_of_range);
    CHECK(std::get<SendReport>(result.report).device_memory == DeviceMemory::untouched);
    CHECK_EQUAL(bench.wire->created + bench.wire->opened + bench.wire->sent, 0);
}

TEST("a callback after the job has ended is harmless") {
    Bench bench;
    CHECK(!bench.run(bench.send_request()).error);
    bench.mailbox.reset();
    bench.wire->deliver(bench.wire->device.control(0x43));
    CHECK(bench.released());
}

TEST("the preview sends seven paced messages and opens no input") {
    for (const auto backend : {winmm, wms}) {
        Bench bench(backend);
        const auto bank = documented_bank();
        const auto result = bench.run(PreviewPatch{bench.output(), device(0), bank.patches()[0], 20ms});
        CHECK(!result.error);
        CHECK_EQUAL(std::get<PreviewReport>(result.report).messages_accepted, 7U);
        CHECK(!bench.wire->request->receive_route);
        CHECK(bench.wire->device.received == single_patch_frames(bank.patches()[0], device(0)));
        for (std::size_t index = 1; index < 7; ++index) {
            CHECK(bench.wire->send_times[index] - bench.wire->send_times[index - 1] >= 19ms);
        }
        CHECK(bench.released());
    }
}

TEST("the preview refuses unsafe settings and stops after a failure") {
    Bench bench;
    const auto undocumented = legacy_golden_bank();
    CHECK(code(bench.run(PreviewPatch{bench.output(), device(0), Patch::init_saw(), 19ms})) ==
          ErrorCode::protocol_violation);
    CHECK(code(bench.run(PreviewPatch{bench.output(), device(0), undocumented.patches()[0], 20ms})) ==
          ErrorCode::parameter_out_of_range);
    CHECK_EQUAL(bench.wire->created.load(), 0);

    bench.wire->failing_send = 3;
    const auto result = bench.run(PreviewPatch{bench.output(), device(0), Patch::init_saw(), 20ms});
    CHECK(code(result) == ErrorCode::transport_error);
    CHECK_EQUAL(std::get<PreviewReport>(result.report).messages_accepted, 2U);
    CHECK_EQUAL(bench.wire->sent.load(), 3);
    CHECK(bench.released());
}

TEST("cancelling a preview sends nothing more") {
    const auto wire = simulated_wire(winmm);
    JobController controller(factory_for(wire));
    REQUIRE(controller
                .start(PreviewPatch{simulated_route(winmm, MidiDirection::output), device(0), Patch::init_saw(), 1'000ms})
                .has_value());
    while (wire->sent == 0) std::this_thread::sleep_for(1ms);
    controller.cancel();
    const auto update = wait_for_result(controller);
    CHECK(update.result->error->code == ErrorCode::cancelled);
    CHECK_EQUAL(wire->sent.load(), 1);
    CHECK_EQUAL(wire->alive.load(), 0);
}

TEST("the controller runs one job at a time and reports its result once") {
    const auto wire = simulated_wire(winmm);
    wire->device.answers = false;
    JobController controller(factory_for(wire));  // real clock: the job really waits for the silent device
    CHECK(!controller.poll().result);

    const SendBank request{simulated_route(winmm, MidiDirection::input), simulated_route(winmm, MidiDirection::output),
                           device(0), documented_bank(), {}};
    const auto first = controller.start(request);
    REQUIRE(first.has_value());
    CHECK(controller.start(ListRoutes{}).error().code == ErrorCode::busy);
    controller.cancel();
    const auto update = wait_for_result(controller);
    CHECK_EQUAL(update.id, first.value());
    CHECK(update.result->error->code == ErrorCode::cancelled);
    CHECK(!controller.busy());
    CHECK(!controller.poll().result);

    const auto second = controller.start(ListRoutes{});
    REQUIRE(second.has_value());
    CHECK(second.value() != first.value());
    const auto listed = wait_for_result(controller);
    CHECK(std::holds_alternative<RouteList>(listed.result->report));
    CHECK(wire->opened == wire->closed);
    CHECK_EQUAL(wire->alive.load(), 0);
}

TEST("destroying the controller ends a running job and its ports") {
    const auto wire = simulated_wire(winmm);
    const auto started = std::chrono::steady_clock::now();
    {
        JobController controller(factory_for(wire));
        REQUIRE(controller
                    .start(ReceiveBank{simulated_route(winmm, MidiDirection::input),
                                       simulated_route(winmm, MidiDirection::output), device(0), {}})
                    .has_value());
        while (wire->opened == 0) std::this_thread::sleep_for(1ms);
    }
    CHECK(std::chrono::steady_clock::now() - started < 5s);
    CHECK_EQUAL(wire->alive.load(), 0);
    CHECK(wire->opened == wire->closed);
}

TEST("an unexpected exception ends as a reported failure") {
    class BrokenFactory final : public TransportFactory {
        std::vector<Backend> backends() const override { return {winmm}; }
        std::unique_ptr<taureon::midi::IMidiTransport> create(Backend) const override {
            throw std::runtime_error("broken");
        }
    };
    JobController controller(std::make_shared<BrokenFactory>());
    REQUIRE(controller.start(ListRoutes{}).has_value());
    const auto update = wait_for_result(controller);
    CHECK(update.result->error->code == ErrorCode::transport_error);
}
