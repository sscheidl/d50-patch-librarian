#pragma once

#include "midi/mailbox.hpp"
#include "midi/transport_factory.hpp"
#include "protocol/bank_receiver.hpp"
#include "protocol/bank_sender.hpp"
#include "protocol/preview.hpp"

#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace d50::midi {

// Only lists routes. Without a backend the preferred one is asked first and the next
// one if it fails or finds nothing; no port is ever opened.
struct ListRoutes {
    std::optional<Backend> backend;
};

// Opens and closes both ports without sending anything.
struct TestPorts {
    Route receive;
    Route transmit;
};

struct PreviewPatch {
    Route transmit;
    DeviceId device;
    Patch patch;
    std::chrono::milliseconds delay{protocol::default_preview_delay};
};

// `bank` should come from application::release_bank(..., ReleaseTarget::hardware). The job
// checks the documented ranges again and refuses the bank before any port is opened.
struct SendBank {
    Route receive;
    Route transmit;
    DeviceId device;
    Bank bank;
    protocol::Limits limits;
};

struct ReceiveBank {
    Route receive;
    Route transmit;
    DeviceId device;
    protocol::Limits limits;
};

using JobRequest = std::variant<ListRoutes, TestPorts, PreviewPatch, SendBank, ReceiveBank>;

struct RouteList {
    Backend backend{};
    std::vector<Endpoint> endpoints;
};
struct PortsTested {};
struct PreviewReport {
    std::size_t messages_accepted{};  // by the driver; the D-50 does not confirm DT1
};
struct SendReport {
    protocol::DeviceMemory device_memory{};
    protocol::Statistics statistics;
};
struct ReceiveReport {
    std::optional<Bank> bank;  // only without an error
    protocol::Statistics statistics;
};

struct JobResult {
    std::variant<std::monostate, RouteList, PortsTested, PreviewReport, SendReport, ReceiveReport> report;
    std::optional<Error> error;
    std::vector<std::string> warnings;  // e.g. a port that did not close cleanly
};

struct JobObserver {
    std::function<void(const protocol::Progress&)> progress;
    std::function<void(std::string)> log;  // never contains endpoint names
};

// Runs one job on the calling thread, which owns the transport from creation to
// destruction. Ports are closed on every path.
[[nodiscard]] JobResult run_job(const JobRequest& request, const TransportFactory& factory,
                                const std::shared_ptr<Mailbox>& mailbox, const JobObserver& observer);

}  // namespace d50::midi
