#pragma once

#include <taureon/transports/IMidiTransport.hpp>

#include <memory>
#include <vector>

namespace d50::midi {

using Backend = taureon::midi::MidiBackend;
using Endpoint = taureon::midi::MidiEndpointDescriptor;
using Route = taureon::midi::MidiRouteIdentity;

// The only place that knows concrete transports. Creating one opens no port.
class TransportFactory {
public:
    virtual ~TransportFactory() = default;
    // In order of preference for the automatic choice.
    [[nodiscard]] virtual std::vector<Backend> backends() const = 0;
    [[nodiscard]] virtual std::unique_ptr<taureon::midi::IMidiTransport> create(Backend backend) const = 0;
};

class EngineTransportFactory final : public TransportFactory {
public:
    [[nodiscard]] std::vector<Backend> backends() const override;
    [[nodiscard]] std::unique_ptr<taureon::midi::IMidiTransport> create(Backend backend) const override;
};

[[nodiscard]] const char* backend_name(Backend backend) noexcept;

}  // namespace d50::midi
