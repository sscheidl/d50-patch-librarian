#include "midi/jobs.hpp"

#include <taureon/core/sysex/SysEx7.hpp>
#include <taureon/core/sysex/SysExCaptureSession.hpp>
#include <taureon/core/transfer/TransferEngine.hpp>

#include <algorithm>
#include <map>
#include <utility>

namespace d50::midi {
namespace {

using namespace std::chrono_literals;
namespace engine = taureon::midi;

constexpr auto flush_quiet_time = 50ms;
constexpr auto flush_limit = 500ms;
constexpr auto final_port_settle = 150ms;  // the driver may still hold the last message

Error to_error(const engine::MidiError& error) {
    switch (error.code) {
    case engine::MidiErrorCode::endpoint_missing:
        return {ErrorCode::invalid_route, "Der gewählte MIDI-Port ist nicht mehr vorhanden. Bitte neu auswählen."};
    case engine::MidiErrorCode::endpoint_ambiguous:
        return {ErrorCode::invalid_route,
                "Mehrere MIDI-Ports haben dieselbe Kennung. Sie lassen sich nicht sicher unterscheiden."};
    case engine::MidiErrorCode::invalid_route:
        return {ErrorCode::invalid_route, "Der gewählte MIDI-Port ist für diese Richtung ungültig."};
    case engine::MidiErrorCode::transfer_cancelled:
        return {ErrorCode::cancelled, "Die Übertragung wurde abgebrochen"};
    case engine::MidiErrorCode::timeout:
        return {ErrorCode::timeout, "Der MIDI-Treiber hat zu lange gebraucht"};
    default: break;
    }
    auto message = "MIDI-Fehler: " + error.message;
    if (error.native_code) message += " (Code " + std::to_string(*error.native_code) + ")";
    return {ErrorCode::transport_error, std::move(message)};
}

const char* describe(const engine::MidiDataLossReason reason) noexcept {
    switch (reason) {
    case engine::MidiDataLossReason::native_short_error: return "fehlerhafte Kurznachricht";
    case engine::MidiDataLossReason::native_long_error: return "fehlerhafte SysEx-Nachricht";
    case engine::MidiDataLossReason::queue_overflow: return "Warteschlange übergelaufen";
    case engine::MidiDataLossReason::input_requeue_failure: return "Eingangspuffer nicht verfügbar";
    case engine::MidiDataLossReason::shutdown_discarded_data: return "Daten beim Schließen verworfen";
    case engine::MidiDataLossReason::backend_reported_loss: return "vom System gemeldet";
    }
    return "unbekannt";
}

Result<engine::NativeMidiMessage> to_native(const ByteVector& frame, const Route& route) {
    engine::NativeMidiMessage message;
    message.backend = route.backend;
    const auto* wms = std::get_if<engine::WmsRouteIdentity>(&route.native);
    if (wms == nullptr) {
        message.data = engine::Midi1NativeMessage{frame};
        return message;
    }
    const auto packets = taureon::sysex::encode_sysex7(
        {taureon::sysex::SysExFrameStatus::complete, frame, {}, std::nullopt, false}, wms->group);
    if (!packets) return to_error(packets.error());
    engine::UmpNativeMessage words;
    for (const auto& packet : packets.value()) {
        words.words.push_back(packet.word0);
        words.words.push_back(packet.word1);
    }
    message.data = std::move(words);
    return message;
}

Error cancelled_error() { return {ErrorCode::cancelled, "Die Übertragung wurde abgebrochen"}; }

// Owns an open connection. The destructor closes it if close() was not called.
class Connection {
public:
    static Result<std::unique_ptr<Connection>> open(const TransportFactory& factory,
                                                    const std::optional<Route>& receive, const Route& transmit,
                                                    std::shared_ptr<Mailbox> mailbox) {
        auto connection = std::unique_ptr<Connection>(new Connection(factory.create(transmit.backend), transmit));
        // The handler owns the mailbox, so a callback after close() stays harmless.
        connection->transport_->set_stream_event_handler(
            [mailbox = std::move(mailbox)](const engine::MidiStreamEvent& event) { mailbox->post(event); });
        if (const auto opened = connection->transport_->open({receive, transmit}); !opened) {
            return to_error(opened.error());
        }
        return connection;
    }
    ~Connection() { static_cast<void>(close()); }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    [[nodiscard]] Status send(const ByteVector& frame) {
        const auto message = to_native(frame, transmit_);
        if (!message) return message.error();
        if (const auto sent = transport_->send(message.value()); !sent) return to_error(sent.error());
        return ok();
    }

    [[nodiscard]] Status close() {
        if (std::exchange(closed_, true)) return ok();
        if (const auto closed = transport_->close(); !closed) return to_error(closed.error());
        return ok();
    }

    [[nodiscard]] engine::IMidiTransport& transport() noexcept { return *transport_; }
    [[nodiscard]] const Route& transmit_route() const noexcept { return transmit_; }

private:
    Connection(std::unique_ptr<engine::IMidiTransport> transport, Route transmit)
        : transport_(std::move(transport)), transmit_(std::move(transmit)) {}

    std::unique_ptr<engine::IMidiTransport> transport_;
    Route transmit_;
    bool closed_{};
};

// The engine assembles the frames but reports only where they end. This adds in which
// input they began, as far as it matters: before or after the latest own message.
class FrameReader {
public:
    struct Frame {
        taureon::sysex::SysExFrame frame;
        std::uint64_t began;  // exact unless the frame was open when an own message left;
                              // then the last input before that message
    };

    void message_sent(const std::uint64_t next_arrival) { boundary_ = next_arrival; }

    [[nodiscard]] std::vector<Frame> read(const Mailbox::Received& received) {
        if (boundary_ && received.arrival >= *boundary_) {
            note_open_frames();
            boundary_.reset();
        }
        std::vector<Frame> frames;
        for (auto& frame : capture_.consume(received.event)) {
            // The first frame that ends after the message is the one that was open.
            const auto open = open_since_.extract(frame.group);
            frames.push_back({std::move(frame), open ? open.mapped() : received.arrival});
        }
        last_read_ = received.arrival;
        return frames;
    }

private:
    void note_open_frames() {
        auto copy = capture_;  // finish() is the engine's only view of unfinished frames
        for (const auto& frame : copy.finish()) open_since_.try_emplace(frame.group, last_read_);
    }

    taureon::sysex::SysExCaptureSession capture_;
    std::optional<std::uint64_t> boundary_;
    std::uint64_t last_read_{};
    std::map<std::optional<std::uint8_t>, std::uint64_t> open_since_;  // by UMP group, none for MIDI 1
};

Status check_route(const Route& route, const engine::MidiDirection direction) {
    if (!engine::is_valid(route) || route.direction != direction) {
        return Error{ErrorCode::invalid_route, direction == engine::MidiDirection::input
                                                   ? "Es ist kein gültiger MIDI-Eingang ausgewählt"
                                                   : "Es ist kein gültiger MIDI-Ausgang ausgewählt"};
    }
    return ok();
}

Status check_routes(const Route& receive, const Route& transmit) {
    if (const auto status = check_route(receive, engine::MidiDirection::input); !status) return status;
    if (const auto status = check_route(transmit, engine::MidiDirection::output); !status) return status;
    if (receive.backend != transmit.backend) {
        return Error{ErrorCode::invalid_route, "Ein- und Ausgang gehören zu verschiedenen MIDI-Systemen"};
    }
    return ok();
}

class Job {
public:
    Job(const TransportFactory& factory, const std::shared_ptr<Mailbox>& mailbox, const JobObserver& observer)
        : factory_(factory), mailbox_(mailbox), observer_(observer) {}

    JobResult operator()(const ListRoutes& request) {
        JobResult result;
        const auto backends = request.backend ? std::vector{*request.backend} : factory_.backends();
        for (const auto backend : backends) {
            const auto endpoints = factory_.create(backend)->enumerate();
            if (endpoints && !endpoints.value().empty()) {
                result.report = RouteList{backend, endpoints.value()};
                result.error.reset();
                return result;
            }
            const std::string name = backend_name(backend);
            if (endpoints) {
                result.report = RouteList{backend, {}};
                result.error.reset();
                result.warnings.push_back(name + ": keine MIDI-Ports gefunden");
            } else {
                result.error = to_error(endpoints.error());
                result.warnings.push_back(name + " ist nicht verfügbar");
            }
        }
        return result;
    }

    JobResult operator()(const TestPorts& request) {
        JobResult result;
        const auto connection = connect(request.receive, request.transmit, result);
        if (!connection) return result;
        result.error = finish(*connection, result);  // here a port that stays open is the finding
        if (!result.error) result.report = PortsTested{};
        return result;
    }

    JobResult operator()(const PreviewPatch& request) {
        JobResult result;
        result.report = PreviewReport{};
        const auto messages = protocol::preview_messages(request.patch, request.device);
        if (!messages) return failed(std::move(result), messages.error());
        if (request.delay < protocol::minimum_preview_delay || request.delay > protocol::maximum_preview_delay) {
            return failed(std::move(result), {ErrorCode::protocol_violation, "Ungültige Pause zwischen Nachrichten"});
        }
        const auto connection = connect(std::nullopt, request.transmit, result);
        if (!connection) return result;
        if (mailbox_->cancelled()) {
            finish(*connection, result);
            return failed(std::move(result), cancelled_error());
        }

        std::vector<engine::NativeMidiMessage> native;
        for (const auto& frame : messages.value()) {
            auto message = to_native(frame, request.transmit);
            if (!message) return failed(std::move(result), message.error());
            native.push_back(std::move(message).value());
        }
        result.report = PreviewReport{transfer(*connection, std::move(native), request.delay, result)};
        mailbox_->wait(mailbox_->now() + final_port_settle);
        finish(*connection, result);
        return result;
    }

    JobResult operator()(const SendBank& request) {
        JobResult result;
        result.report = SendReport{};
        // The last line of defence before the device memory; callers have checked already.
        if (const auto issues = request.bank.parameter_issues(); !issues.empty()) {
            return failed(std::move(result), {ErrorCode::parameter_out_of_range, issues.front().describe()});
        }
        protocol::BankSender sender(request.bank, request.device, request.limits);
        run(sender, request.receive, request.transmit, result);
        result.report = SendReport{sender.device_memory(), sender.statistics()};
        return result;
    }

    JobResult operator()(const ReceiveBank& request) {
        JobResult result;
        protocol::BankReceiver receiver(request.device, request.limits);
        run(receiver, request.receive, request.transmit, result);
        result.report = ReceiveReport{receiver.take_bank(), receiver.statistics()};
        return result;
    }

private:
    static JobResult failed(JobResult result, Error error) {
        result.error = std::move(error);
        return result;
    }

    std::unique_ptr<Connection> connect(const std::optional<Route>& receive, const Route& transmit,
                                        JobResult& result) {
        const auto valid =
            receive ? check_routes(*receive, transmit) : check_route(transmit, engine::MidiDirection::output);
        if (!valid) {
            result.error = valid.error();
            return nullptr;
        }
        if (mailbox_->cancelled()) {
            result.error = cancelled_error();
            return nullptr;
        }
        auto connection = Connection::open(factory_, receive, transmit, mailbox_);
        if (!connection) {
            result.error = connection.error();
            return nullptr;
        }
        observer_.log(std::string(backend_name(transmit.backend)) + ": Port geöffnet");
        return std::move(connection).value();
    }

    // A result that is already certain stays valid if only closing fails.
    std::optional<Error> finish(Connection& connection, JobResult& result) {
        const auto closed = connection.close();
        const auto counts = connection.transport().diagnostics();
        observer_.log("Port geschlossen. Gesendet: " + std::to_string(counts.transmitted_messages) +
                      ", empfangen: " + std::to_string(counts.delivered_messages) +
                      ", verworfen: " + std::to_string(counts.dropped_events));
        if (!closed) {
            result.warnings.push_back("Der MIDI-Port wurde nicht sauber geschlossen. " + closed.error().message);
            return closed.error();
        }
        return std::nullopt;
    }

    std::size_t transfer(Connection& connection, std::vector<engine::NativeMidiMessage> messages,
                         const std::chrono::milliseconds delay, JobResult& result) {
        constexpr auto send_allowance = 10s;
        const auto count = messages.size();
        taureon::transfer::TransferEngine transfer_engine(connection.transport());
        const auto started = transfer_engine.start(
            std::move(messages), {delay, delay * static_cast<int>(count) + send_allowance},
            [this, count](const taureon::transfer::TransferProgress& progress) {
                const auto accepted = static_cast<std::size_t>(progress.messages_accepted);
                observer_.progress({protocol::Stage::transferring, accepted * patch_block_size,
                                    count * patch_block_size});
            });
        if (!started) {
            result.error = to_error(started.error());
            return 0;
        }
        taureon::transfer::TransferResult outcome;
        {
            const Mailbox::CancelGuard guard(*mailbox_, [&transfer_engine] { transfer_engine.request_cancel(); });
            outcome = transfer_engine.wait();
        }
        if (outcome.error) result.error = to_error(*outcome.error);
        return static_cast<std::size_t>(outcome.progress.messages_accepted);
    }

    // Messages from before the job, e.g. from driver buffers, must not enter the session.
    void flush_input() {
        const auto limit = mailbox_->now() + flush_limit;
        std::size_t discarded = 0;
        for (;;) {
            const auto now = mailbox_->now();
            if (now >= limit || mailbox_->cancelled() || mailbox_->loss()) break;
            mailbox_->wait(std::min(limit, now + flush_quiet_time));
            const auto events = mailbox_->take();
            if (events.empty()) break;
            discarded += events.size();
        }
        if (discarded > 0) observer_.log(std::to_string(discarded) + " ältere Eingangsereignisse verworfen");
    }

    void run(protocol::Session& session, const Route& receive, const Route& transmit, JobResult& result) {
        const auto connection = connect(receive, transmit, result);
        if (!connection) return;
        flush_input();
        drive(session, *connection);
        result.error = session.error();
        finish(*connection, result);
    }

    void publish(protocol::Session& session) {
        for (auto& line : session.take_log()) observer_.log(std::move(line));
        observer_.progress(session.progress());
    }

    // Ends the session if it must not go on. A finished session ignores this, so its last
    // RJC still leaves.
    void enforce_limits(protocol::Session& session) {
        if (mailbox_->cancelled()) session.cancel();
        if (const auto loss = mailbox_->loss()) session.on_data_loss(describe(*loss));
        session.check_total_limit(mailbox_->now());
    }

    // Judges everything that has arrived before the next own message leaves, and sends
    // at most one message in between: an RJC that is already here must stop the next block.
    void drive(protocol::Session& session, Connection& connection) {
        FrameReader reader;
        session.start(mailbox_->now());
        while (!session.finished()) {
            if (!session.has_outgoing()) mailbox_->wait(session.deadline());
            // Read before taking the input, so that no input from before `now` is missed.
            const auto now = mailbox_->now();
            for (const auto& received : mailbox_->take()) {
                for (const auto& [frame, began] : reader.read(received)) {
                    if (frame.status == taureon::sysex::SysExFrameStatus::complete && !frame.affected_by_data_loss) {
                        session.on_frame(frame.bytes, began, received.time);
                    } else {
                        session.on_damaged_frame(frame.bytes, began, received.time);
                    }
                }
            }
            enforce_limits(session);
            session.on_deadline(now);
            if (const auto message = session.take_outgoing()) send(session, connection, reader, *message);
            publish(session);
        }
    }

    // A failed send ends the session, which may queue one last RJC. If that fails too, the
    // line is gone and there is nothing to add.
    void send(protocol::Session& session, Connection& connection, FrameReader& reader, const ByteVector& message) {
        const auto next_arrival = mailbox_->next_arrival();
        const auto sent = connection.send(message);
        if (sent) {
            reader.message_sent(next_arrival);
            session.on_message_sent(next_arrival, mailbox_->now());
        } else if (!session.error()) {
            session.on_send_failed(sent.error());
        } else {
            observer_.log("Auch das Abbruchsignal (RJC) konnte nicht gesendet werden");
        }
    }

    const TransportFactory& factory_;
    const std::shared_ptr<Mailbox>& mailbox_;
    const JobObserver& observer_;
};

}  // namespace

JobResult run_job(const JobRequest& request, const TransportFactory& factory, const std::shared_ptr<Mailbox>& mailbox,
                  const JobObserver& observer) {
    return std::visit(Job(factory, mailbox, observer), request);
}

}  // namespace d50::midi
