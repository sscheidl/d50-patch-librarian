#include "protocol/bank_receiver.hpp"
#include "protocol/bank_sender.hpp"
#include "protocol/preview.hpp"
#include "support/test_data.hpp"
#include "support/test_harness.hpp"

using namespace d50;
using namespace d50::protocol;
using namespace d50::testing;
using namespace std::chrono_literals;

namespace {

// Control messages are written out by hand, independent of the production builders.
ByteVector control(const int command, const int device = 0) {
    return {0xF0, 0x41, static_cast<std::uint8_t>(device), 0x14, static_cast<std::uint8_t>(command), 0xF7};
}
const ByteVector ack = control(0x43);
const ByteVector eod = control(0x45);
const ByteVector err = control(0x4E);
const ByteVector rjc = control(0x4F);
// Address 02 00 00, size 34,688 = 02 0F 00 in seven-bit digits; checksum 0x6D.
const ByteVector wsd{0xF0, 0x41, 0x00, 0x14, 0x40, 0x02, 0x00, 0x00, 0x02, 0x0F, 0x00, 0x6D, 0xF7};

// Runs a session against scripted input on an artificial clock.
struct Bench {
    explicit Bench(Session& tested) : session(tested) { session.start(now); }

    // Delivers everything the session wants to send.
    std::vector<ByteVector> flush() {
        std::vector<ByteVector> sent;
        while (auto frame = session.take_outgoing()) {
            now += 1ms;
            session.on_message_sent(arrivals, now);
            sent.push_back(std::move(*frame));
        }
        return sent;
    }
    std::vector<ByteVector> receive(const ByteVector& frame) {
        now += 1ms;
        session.on_frame(frame, arrivals++, now);
        return flush();
    }
    std::vector<ByteVector> wait(const milliseconds duration) {
        now += duration;
        session.on_deadline(now);
        return flush();
    }

    Session& session;
    TimePoint now{TimePoint{} + 1h};
    std::uint64_t arrivals{};
};

std::vector<ByteVector> dump_blocks(const int device_id = 0) {
    return bank_frames(documented_bank(), device(device_id), Command::data_set);
}

ErrorCode error_of(const Session& session) {
    if (!session.error()) throw std::runtime_error("the session reports no error");
    return session.error()->code;
}

// Acknowledges `count` messages of a sender that has already been flushed once.
void acknowledge(Bench& bench, const int count) {
    for (int index = 0; index < count; ++index) bench.receive(ack);
}

using Frames = std::vector<ByteVector>;

}  // namespace

TEST("a bank is sent as WSD, 136 blocks and EOD with one ACK each") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    auto sent = bench.flush();
    REQUIRE(sent.size() == 1);
    CHECK(sent[0] == wsd);
    CHECK(sender.device_memory() == DeviceMemory::untouched);

    const auto blocks = dump_blocks();
    for (std::size_t block = 0; block < blocks.size(); ++block) {
        sent = bench.receive(ack);
        REQUIRE(sent == Frames{blocks[block]});
        CHECK(sender.device_memory() == DeviceMemory::possibly_changed);
    }
    CHECK(bench.receive(ack) == Frames{eod});
    CHECK_EQUAL(sender.progress().bytes_done, bank_payload_size);
    CHECK(bench.receive(ack).empty());
    CHECK(!sender.finished());
    CHECK(sender.device_memory() == DeviceMemory::possibly_changed);
    bench.wait(150ms);
    CHECK(sender.finished());
    CHECK(!sender.error());
    CHECK(sender.device_memory() == DeviceMemory::acknowledged);
    CHECK_EQUAL(sender.statistics().data_messages, 136);
}

TEST("a surplus ACK after the end is not reported as success") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    bench.flush();
    acknowledge(bench, 138);
    CHECK(bench.receive(ack) == Frames{rjc});
    CHECK(sender.finished());
    CHECK(error_of(sender) == ErrorCode::protocol_violation);
    CHECK(sender.device_memory() == DeviceMemory::possibly_changed);
}

TEST("input from before the own message never counts as its answer") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    const auto stale = bench.arrivals++;
    sender.on_frame(ack, stale, bench.now);
    bench.flush();
    sender.on_frame(ack, stale, bench.now);
    sender.on_frame(rjc, stale, bench.now);
    CHECK(!sender.take_outgoing());
    CHECK(!sender.finished());
    CHECK_EQUAL(sender.statistics().ignored_frames, 3);
    CHECK_EQUAL(bench.receive(ack).size(), 1U);
}

TEST("a block that was never handed over leaves the device memory untouched") {
    for (const bool expired : {true, false}) {
        BankSender sender(documented_bank(), device(0), {.total_timeout = 5s});
        Bench bench(sender);
        bench.flush();
        sender.on_frame(ack, bench.arrivals++, bench.now);  // queues the first block
        if (expired) sender.check_total_limit(TimePoint{} + 1h + 5s);
        else sender.cancel();
        CHECK(bench.flush() == Frames{rjc});
        CHECK(error_of(sender) == (expired ? ErrorCode::timeout : ErrorCode::cancelled));
        CHECK(sender.device_memory() == DeviceMemory::untouched);
    }
}

TEST("ERR repeats a message once and a second ERR ends the transfer") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    bench.flush();
    const auto first = bench.receive(ack);
    CHECK(bench.receive(err) == first);
    const auto second = bench.receive(ack);
    CHECK(second != first);
    CHECK(bench.receive(err) == second);
    CHECK(bench.receive(err) == Frames{rjc});
    CHECK(error_of(sender) == ErrorCode::device_error);
    CHECK(sender.device_memory() == DeviceMemory::possibly_changed);
}

TEST("the number of repetitions per transfer is limited") {
    BankSender sender(documented_bank(), device(0), {.max_error_retries = 2});
    Bench bench(sender);
    bench.flush();
    for (int message = 0; message < 2; ++message) {
        bench.receive(err);
        bench.receive(ack);
    }
    CHECK(bench.receive(err) == Frames{rjc});
    CHECK(error_of(sender) == ErrorCode::device_error);
}

TEST("RJC ends sending at once and is never answered") {
    for (const int acknowledged : {0, 1, 50, 137, 138}) {
        BankSender sender(documented_bank(), device(0));
        Bench bench(sender);
        bench.flush();
        acknowledge(bench, acknowledged);
        CHECK(bench.receive(rjc).empty());
        CHECK(sender.finished());
        CHECK(error_of(sender) == ErrorCode::rejected);
        CHECK(sender.device_memory() ==
              (acknowledged == 0 ? DeviceMemory::untouched : DeviceMemory::possibly_changed));
    }
}

TEST("a missing ACK times out in every phase and tells the D-50") {
    for (const int acknowledged : {0, 1, 137}) {
        BankSender sender(documented_bank(), device(0));
        Bench bench(sender);
        bench.flush();
        acknowledge(bench, acknowledged);
        CHECK(bench.wait(7'999ms).empty());
        CHECK(!sender.finished());
        CHECK(bench.wait(1ms) == Frames{rjc});
        CHECK(error_of(sender) == ErrorCode::timeout);
    }
}

TEST("a device that answers slowly still hits the total limit") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    bench.flush();
    int answers = 0;
    while (!sender.finished() && answers < 200) {
        bench.wait(7s);
        if (!sender.finished()) bench.receive(ack);
        ++answers;
    }
    CHECK(error_of(sender) == ErrorCode::timeout);
    CHECK(answers <= 27);
}

TEST("cancelling stops in every phase without further data") {
    BankSender untouched(documented_bank(), device(0));
    untouched.start(TimePoint{} + 1h);
    untouched.cancel();
    CHECK(untouched.finished());  // WSD was never sent, so there is nobody to inform
    CHECK(untouched.device_memory() == DeviceMemory::untouched);

    for (const int acknowledged : {0, 1, 70, 137, 138}) {
        BankSender sender(documented_bank(), device(0));
        Bench bench(sender);
        bench.flush();
        acknowledge(bench, acknowledged);
        sender.cancel();
        CHECK(bench.flush() == Frames{rjc});
        CHECK(sender.finished());
        CHECK(error_of(sender) == ErrorCode::cancelled);
        CHECK(bench.receive(ack).empty());
    }
}

TEST("a rejection counts even if it arrived before the latest own message") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    bench.flush();
    const auto early = bench.arrivals++;
    CHECK_EQUAL(bench.receive(ack).size(), 1U);  // the next block is on its way
    sender.on_frame(ack, early, bench.now);      // an old ACK confirms nothing
    CHECK(!sender.finished());
    sender.on_frame(rjc, early, bench.now);
    CHECK(error_of(sender) == ErrorCode::rejected);
    CHECK(bench.flush().empty());
}

TEST("while a block waits to be sent only a rejection counts") {
    BankSender sender(documented_bank(), device(0));
    Bench bench(sender);
    bench.flush();
    sender.on_frame(ack, bench.arrivals++, bench.now);  // queues the first block
    REQUIRE(sender.has_outgoing());
    for (const auto& frame : {ack, err}) sender.on_frame(frame, bench.arrivals++, bench.now);
    CHECK(!sender.finished());
    CHECK_EQUAL(sender.statistics().ignored_frames, 2);
    sender.on_frame(rjc, bench.arrivals++, bench.now);
    CHECK(!sender.has_outgoing());
    CHECK(error_of(sender) == ErrorCode::rejected);
    CHECK(sender.device_memory() == DeviceMemory::untouched);
}

TEST("a rejection voids our own one as long as it has not left") {
    for (const bool stale : {true, false}) {
        BankSender sender(documented_bank(), device(0));
        Bench bench(sender);
        const auto early = bench.arrivals++;
        bench.flush();
        sender.on_send_failed({ErrorCode::transport_error, "unplugged"});
        REQUIRE(sender.has_outgoing());
        sender.on_frame(control(0x4F, 1), bench.arrivals++, bench.now);  // other device
        sender.on_frame(ack, bench.arrivals++, bench.now);
        REQUIRE(sender.has_outgoing());
        sender.on_frame(rjc, stale ? early : bench.arrivals++, bench.now);
        CHECK(bench.flush() == (stale ? Frames{rjc} : Frames{}));
        CHECK(sender.finished());
        CHECK(error_of(sender) == (stale ? ErrorCode::transport_error : ErrorCode::rejected));
    }
}

TEST("a rejection counts from the announcement of a dump on") {
    const auto full = Address::from_linear(static_cast<std::uint32_t>(bank_payload_size));
    for (const auto& request : {wsd, build_range_message(Command::want_to_send, device(0), temporary_start, full)}) {
        BankReceiver receiver(device(0));
        Bench bench(receiver);
        receiver.on_frame(rjc, bench.arrivals++, bench.now);  // belongs to nothing
        CHECK(!receiver.finished());
        receiver.on_frame(request, bench.arrivals++, bench.now);
        REQUIRE(receiver.has_outgoing());
        receiver.on_frame(rjc, bench.arrivals++, bench.now);
        CHECK(bench.flush().empty());
        CHECK(receiver.finished());
        CHECK(error_of(receiver) == ErrorCode::rejected);
    }
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    const auto announced = bench.arrivals++;
    const auto rejected = bench.arrivals++;
    receiver.on_frame(wsd, announced, bench.now);
    CHECK(bench.flush() == Frames{ack});
    receiver.on_frame(rjc, rejected, bench.now);  // arrived before the ACK left, read after it
    CHECK(bench.flush().empty());
    CHECK(error_of(receiver) == ErrorCode::rejected);
}

TEST("an answer counts by the time it arrived") {
    for (const bool in_time : {true, false}) {
        BankSender sender(documented_bank(), device(0));
        Bench bench(sender);
        bench.flush();
        const auto limit = sender.deadline();
        sender.on_frame(ack, bench.arrivals++, in_time ? limit - 1ms : limit);
        sender.on_deadline(limit + 1s);  // the driver is late
        const auto sent = bench.flush();
        REQUIRE(sent.size() == 1);
        CHECK((sent[0] == rjc) != in_time);
        CHECK(sender.finished() != in_time);
        CHECK((sender.device_memory() == DeviceMemory::untouched) != in_time);
        if (!in_time) CHECK(error_of(sender) == ErrorCode::timeout);
    }

    BankReceiver receiver(device(0));
    Bench bench(receiver);
    bench.receive(wsd);
    receiver.on_frame(dump_blocks()[0], bench.arrivals++, receiver.deadline());
    CHECK(bench.flush() == Frames{rjc});
    CHECK(error_of(receiver) == ErrorCode::timeout);

    BankSender rejected(documented_bank(), device(0));
    Bench late(rejected);
    late.flush();
    rejected.on_frame(rjc, late.arrivals++, rejected.deadline() + 1ms);
    CHECK(late.flush().empty());  // RJC is never answered, not even a late one
    CHECK(error_of(rejected) == ErrorCode::rejected);
}

TEST("foreign, echoed and damaged input never confirms a block") {
    BankSender sender(documented_bank(), device(3));
    Bench bench(sender);
    const auto request = bench.flush().at(0);
    CHECK(bench.receive(control(0x43, 4)).empty());                       // other device ID
    CHECK(bench.receive({0xF0, 0x41, 0x03, 0x16, 0x43, 0xF7}).empty());   // other model
    CHECK(bench.receive({0xF0, 0x42, 0x03, 0x14, 0x43, 0xF7}).empty());   // other manufacturer
    CHECK(bench.receive({0xF0, 0x41, 0x03, 0x14, 0x43, 0x00, 0xF7}).empty());
    CHECK(bench.receive(request).empty());                                // MIDI thru
    sender.on_damaged_frame(ByteVector{0xF0, 0x41, 0x03, 0x14, 0x43}, bench.arrivals++, bench.now);
    CHECK(bench.flush().empty());
    CHECK(!sender.finished());
    CHECK_EQUAL(sender.statistics().ignored_frames, 4);
    CHECK_EQUAL(sender.statistics().damaged_frames, 2);
    CHECK_EQUAL(bench.receive(control(0x43, 3)).size(), 1U);
}

TEST("lost input and failed output end the transfer") {
    BankSender losing(documented_bank(), device(0));
    Bench bench(losing);
    bench.flush();
    bench.receive(ack);
    losing.on_data_loss("test");
    CHECK(bench.flush() == Frames{rjc});
    CHECK(error_of(losing) == ErrorCode::data_loss);

    BankSender failing(documented_bank(), device(0));
    failing.start(TimePoint{} + 1h);
    CHECK(failing.take_outgoing().has_value());
    failing.on_send_failed({ErrorCode::transport_error, "unplugged"});
    CHECK(failing.finished());
    CHECK(error_of(failing) == ErrorCode::transport_error);
    CHECK(failing.device_memory() == DeviceMemory::untouched);
}

TEST("a dump is acknowledged block by block and decoded before the last ACK") {
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    CHECK(bench.flush().empty());
    CHECK(bench.receive(wsd) == Frames{ack});
    for (const auto& block : dump_blocks()) REQUIRE(bench.receive(block) == Frames{ack});
    CHECK(!receiver.take_bank());
    CHECK(bench.receive(eod) == Frames{ack});
    CHECK(!receiver.take_bank());  // not before the settle time
    bench.wait(150ms);
    CHECK(receiver.finished());
    const auto bank = receiver.take_bank();
    REQUIRE(bank.has_value());
    CHECK(*bank == documented_bank());
}

TEST("blocks may arrive in any order and size") {
    const auto payload = documented_bank().payload();
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    bench.receive(wsd);
    constexpr std::size_t step = 200;
    const std::size_t pieces = (payload.size() + step - 1) / step;
    for (std::size_t piece = pieces; piece-- > 0;) {
        const auto offset = piece * step;
        const std::span data(payload.data() + offset, std::min(step, payload.size() - offset));
        REQUIRE(bench.receive(build_data_message(Command::data_set, device(0),
                                                 bank_start.advanced_by(static_cast<std::uint32_t>(offset)), data)) ==
                Frames{ack});
    }
    bench.receive(eod);
    bench.wait(150ms);
    const auto bank = receiver.take_bank();
    REQUIRE(bank.has_value());
    CHECK(bank->payload() == payload);
}

TEST("only an announcement of exactly one full bank is accepted") {
    const auto full = Address::from_linear(static_cast<std::uint32_t>(bank_payload_size));
    const auto smaller = Address::from_linear(static_cast<std::uint32_t>(bank_payload_size) - 1);
    for (const auto& request :
         {build_range_message(Command::want_to_send, device(0), temporary_start, full),
          build_range_message(Command::want_to_send, device(0), bank_start, smaller)}) {
        BankReceiver receiver(device(0));
        Bench bench(receiver);
        CHECK(bench.receive(request) == Frames{rjc});
        CHECK(error_of(receiver) == ErrorCode::not_full_bank);
    }
}

TEST("waiting ignores unrelated input and ends quietly") {
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    for (const auto& frame : {ack, eod, rjc, dump_blocks()[0], control(0x40, 5)}) CHECK(bench.receive(frame).empty());
    CHECK(!receiver.finished());
    CHECK(bench.wait(90s).empty());  // nothing was started, so no RJC
    CHECK(error_of(receiver) == ErrorCode::timeout);

    BankReceiver cancelled(device(0));
    Bench second(cancelled);
    cancelled.cancel();
    CHECK(second.flush().empty());
    CHECK(cancelled.finished());
}

TEST("a damaged block is requested again exactly once") {
    const auto blocks = dump_blocks();
    auto damaged = blocks[0];
    damaged[20] ^= 1U;
    const ByteVector truncated(blocks[0].begin(), blocks[0].begin() + 100);

    BankReceiver receiver(device(0));
    Bench bench(receiver);
    bench.receive(wsd);
    CHECK(bench.receive(damaged) == Frames{err});
    CHECK(bench.receive(blocks[0]) == Frames{ack});
    receiver.on_damaged_frame(truncated, bench.arrivals++, bench.now);
    CHECK(bench.flush() == Frames{err});
    CHECK(bench.receive(damaged) == Frames{rjc});
    CHECK(error_of(receiver) == ErrorCode::invalid_checksum);
    CHECK(!receiver.take_bank());
}

TEST("repeated data is harmless, contradicting data is not") {
    const auto blocks = dump_blocks();
    BankReceiver receiver(device(0), {.max_duplicates = 3});
    Bench bench(receiver);
    CHECK(bench.receive(wsd) == Frames{ack});
    CHECK(bench.receive(wsd) == Frames{ack});
    CHECK(bench.receive(blocks[0]) == Frames{ack});
    CHECK(bench.receive(blocks[0]) == Frames{ack});
    CHECK(bench.receive(blocks[0]) == Frames{ack});
    CHECK(bench.receive(blocks[0]) == Frames{rjc});
    CHECK(error_of(receiver) == ErrorCode::protocol_violation);

    BankReceiver contradicting(device(0));
    Bench second(contradicting);
    second.receive(wsd);
    second.receive(blocks[0]);
    auto changed = parse_d50_message(blocks[0]).value().data;
    changed[0] ^= 1U;
    CHECK(second.receive(build_data_message(Command::data_set, device(0), bank_start, changed)) == Frames{rjc});
    CHECK(error_of(contradicting) == ErrorCode::conflicting_overlap);
}

TEST("data outside the bank is refused") {
    const ByteVector data(16, 0);
    for (const auto address : {temporary_start, bank_start.advanced_by(bank_payload_size - 8)}) {
        BankReceiver receiver(device(0));
        Bench bench(receiver);
        bench.receive(wsd);
        CHECK(bench.receive(build_data_message(Command::data_set, device(0), address, data)) == Frames{rjc});
        CHECK(error_of(receiver) == ErrorCode::address_out_of_range);
    }
}

TEST("an incomplete dump is never confirmed") {
    const auto blocks = dump_blocks();
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    bench.receive(wsd);
    for (std::size_t block = 0; block + 1 < blocks.size(); ++block) bench.receive(blocks[block]);
    CHECK(bench.receive(eod) == Frames{rjc});
    CHECK(error_of(receiver) == ErrorCode::missing_data);

    BankReceiver silent(device(0));
    Bench second(silent);
    second.receive(wsd);
    for (const auto& block : blocks) second.receive(block);
    CHECK(second.wait(8s) == Frames{rjc});  // EOD never came
    CHECK(error_of(silent) == ErrorCode::timeout);
    CHECK(!silent.take_bank());
}

TEST("an undecodable bank is refused before the last ACK") {
    auto payload = documented_bank().payload();
    payload[reverb_type_offset] = 127;
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    bench.receive(wsd);
    for (std::size_t offset = 0; offset < payload.size(); offset += max_frame_data) {
        const std::span data(payload.data() + offset, std::min(max_frame_data, payload.size() - offset));
        bench.receive(build_data_message(Command::data_set, device(0),
                                         bank_start.advanced_by(static_cast<std::uint32_t>(offset)), data));
    }
    CHECK(bench.receive(eod) == Frames{rjc});
    CHECK(error_of(receiver) == ErrorCode::invalid_reverb_type);
}

TEST("a lost final ACK is repeated, a late RJC discards the bank") {
    const auto blocks = dump_blocks();
    for (const bool rejected : {false, true}) {
        BankReceiver receiver(device(0));
        Bench bench(receiver);
        bench.receive(wsd);
        for (const auto& block : blocks) bench.receive(block);
        bench.receive(eod);
        CHECK(bench.receive(rejected ? rjc : eod) == (rejected ? Frames{} : Frames{ack}));
        bench.wait(150ms);
        CHECK(receiver.finished());
        CHECK(receiver.take_bank().has_value() != rejected);
    }
}

TEST("loss and cancellation discard a partial dump") {
    for (const bool loss : {true, false}) {
        BankReceiver receiver(device(0));
        Bench bench(receiver);
        bench.receive(wsd);
        bench.receive(dump_blocks()[0]);
        if (loss) receiver.on_data_loss("test");
        else receiver.cancel();
        CHECK(bench.flush() == Frames{rjc});
        CHECK(error_of(receiver) == (loss ? ErrorCode::data_loss : ErrorCode::cancelled));
        CHECK(!receiver.take_bank());
    }
}

TEST("an input flood cannot grow the session log without limit") {
    BankReceiver receiver(device(0));
    Bench bench(receiver);
    for (int count = 0; count < 10'000; ++count) bench.receive(control(0x43, 9));
    CHECK_EQUAL(receiver.statistics().ignored_frames, 10'000);
    CHECK(receiver.take_log().size() <= 20U);
}

TEST("the preview addresses exactly the seven temporary blocks") {
    const auto bank = documented_bank();
    const auto& patch = bank.patches()[22];
    const auto messages = preview_messages(patch, device(2));
    REQUIRE(messages.has_value());
    REQUIRE(messages.value().size() == 7);
    constexpr std::uint8_t expected[7][3]{{0, 0, 0},    {0, 0, 0x40}, {0, 1, 0},   {0, 1, 0x40},
                                          {0, 2, 0},    {0, 2, 0x40}, {0, 3, 0}};
    for (std::size_t index = 0; index < 7; ++index) {
        const auto& frame = messages.value()[index];
        CHECK_EQUAL(frame.size(), 74U);
        CHECK(std::equal(std::begin(expected[index]), std::end(expected[index]), frame.begin() + 5));
        CHECK_EQUAL(int{frame[2]}, 2);
        CHECK_EQUAL(int{frame[4]}, 0x12);
    }
    const auto invalid = preview_messages(legacy_golden_bank().patches()[0], device(0));
    CHECK(invalid.error().code == ErrorCode::parameter_out_of_range);
}
