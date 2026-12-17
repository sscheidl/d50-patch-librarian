#include "midi/transport_factory.hpp"

#include <taureon/transports/winmm/WinmmTransport.hpp>
#ifdef D50_HAS_WMS
#include <taureon/transports/wms/WmsTransport.hpp>
#endif

#include <stdexcept>

namespace d50::midi {

std::vector<Backend> EngineTransportFactory::backends() const {
#ifdef D50_HAS_WMS
    return {Backend::windows_midi_services, Backend::winmm};
#else
    return {Backend::winmm};
#endif
}

std::unique_ptr<taureon::midi::IMidiTransport> EngineTransportFactory::create(const Backend backend) const {
#ifdef D50_HAS_WMS
    if (backend == Backend::windows_midi_services) return std::make_unique<taureon::midi::wms::WmsTransport>();
#endif
    if (backend == Backend::winmm) return std::make_unique<taureon::midi::winmm::WinmmTransport>();
    throw std::invalid_argument("this build does not contain the requested MIDI backend");
}

const char* backend_name(const Backend backend) noexcept {
    switch (backend) {
    case Backend::windows_midi_services: return "Windows MIDI Services";
    case Backend::winmm: return "WinMM";
    case Backend::external: return "Extern";
    }
    return "?";
}

}  // namespace d50::midi
