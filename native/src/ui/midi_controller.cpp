#include "ui/midi_controller.hpp"

#include "storage/file_io.hpp"
#include "ui/presentation.hpp"

#include <taureon/core/midi/RoutePersistence.hpp>
#include <taureon/core/midi/RouteResolver.hpp>

#include <QFileInfo>
#include <QSettings>

#include <utility>

namespace d50::ui {
namespace {

using taureon::midi::MidiDirection;
using taureon::midi::RouteResolutionStatus;

constexpr auto receive_key = "midi/receive_route";
constexpr auto transmit_key = "midi/transmit_route";
constexpr int poll_interval_ms = 40;

void store_route(const char* key, const std::optional<midi::Route>& route) {
    QSettings settings;
    if (!route) return settings.remove(QLatin1StringView(key));
    const auto serialized =
        taureon::midi::serialize_route({taureon::midi::current_route_schema_version, *route});
    if (serialized) settings.setValue(QLatin1StringView(key), QString::fromStdString(serialized.value()));
}

}  // namespace

QString endpoint_text(const midi::Endpoint& endpoint) {
    const auto name = text(endpoint.display_name);
    const auto* wms = std::get_if<taureon::midi::WmsRouteIdentity>(&endpoint.identity.native);
    return wms ? MidiController::tr("%1, Gruppe %2").arg(name).arg(wms->group + 1) : name;
}

MidiController::MidiController(BankController& bank, UserPrompts& prompts,
                               std::shared_ptr<const midi::TransportFactory> factory,
                               std::shared_ptr<midi::Clock> clock, QObject* parent)
    : QObject(parent), bank_(bank), prompts_(prompts), jobs_(std::move(factory), std::move(clock)) {
    timer_.setInterval(poll_interval_ms);
    connect(&timer_, &QTimer::timeout, this, &MidiController::poll);
}

void MidiController::report(const QString& text) {
    Q_EMIT status_changed(text);
    Q_EMIT log(text);
}

void MidiController::report_problem(const QString& title, const QString& text) {
    Q_EMIT status_changed(title);
    Q_EMIT log(title + QStringLiteral(" – ") + text);
    prompts_.show_error(title, text);
}

bool MidiController::start(const Task task, midi::JobRequest request, const QString& status) {
    const auto id = jobs_.start(std::move(request));
    if (!id) {
        report_problem(tr("MIDI ist beschäftigt"), text(id.error()));
        return false;
    }
    task_ = task;
    Q_EMIT log(tr("MIDI-Vorgang %1: %2").arg(id.value()).arg(status));
    Q_EMIT status_changed(status);
    Q_EMIT state_changed();
    timer_.start();
    return true;
}

void MidiController::poll() {
    auto update = jobs_.poll();
    for (const auto& line : update.log) Q_EMIT log(tr("MIDI-Vorgang %1: %2").arg(update.id).arg(text(line)));
    if (update.progress) Q_EMIT progress_changed(*update.progress);
    if (!update.result) return;
    timer_.stop();
    finish(std::move(*update.result));
    Q_EMIT state_changed();
}

bool MidiController::is_unique(const midi::Endpoint& endpoint) const {
    return taureon::midi::resolve_route(endpoint.identity, endpoints_).status == RouteResolutionStatus::exact;
}

bool MidiController::find_routes(const std::optional<midi::Backend> backend) {
    return start(Task::list, midi::ListRoutes{backend}, tr("MIDI-Ports werden gesucht"));
}

void MidiController::select_receive_route(const std::optional<midi::Route>& route) {
    receive_ = route;
    store_route(receive_key, route);
    Q_EMIT state_changed();
}

void MidiController::select_transmit_route(const std::optional<midi::Route>& route) {
    transmit_ = route;
    store_route(transmit_key, route);
    Q_EMIT state_changed();
}

bool MidiController::require_routes(const bool receive) {
    if (busy()) {
        report_problem(tr("MIDI ist beschäftigt"), tr("Es läuft bereits ein MIDI-Vorgang."));
        return false;
    }
    if (transmit_ && (receive_ || !receive)) return true;
    report_problem(tr("MIDI-Port fehlt"), receive ? tr("Bitte zuerst einen MIDI-Eingang und einen MIDI-Ausgang wählen.")
                                                  : tr("Bitte zuerst einen MIDI-Ausgang wählen."));
    return false;
}

QString MidiController::route_text(const midi::Route& route) const {
    for (const auto& endpoint : endpoints_) {
        if (endpoint.identity == route) return endpoint_text(endpoint);
    }
    return {};
}

bool MidiController::test_ports() {
    return require_routes(true) &&
           start(Task::test, midi::TestPorts{*receive_, *transmit_}, tr("Ports werden geöffnet und geschlossen"));
}

bool MidiController::preview(const std::size_t slot, const std::chrono::milliseconds delay) {
    if (!require_routes(false)) return false;
    const auto patch = application::release_preview_patch(bank_.project(), slot);
    if (!patch) {
        report_problem(tr("Vorhören nicht möglich"), text(patch.error()));
        return false;
    }
    auto status = tr("%1 wird in den Klangspeicher des D-50 gesendet").arg(text(patch.value().name()));
    if (patch.value().uses_bank_reverb()) {
        status += tr(". Reverb %1 wird nicht mitgesendet, der Klang kann abweichen").arg(patch.value().reverb_type());
    }
    return start(Task::preview, midi::PreviewPatch{*transmit_, bank_.project().device_id, patch.value(), delay},
                 status);
}

bool MidiController::send_bank() {
    if (!require_routes(true)) return false;
    auto bank = bank_.release_bank(application::ReleaseTarget::hardware);
    if (!bank) return false;
    if (!prompts_.confirm_bank_send({text(bank_.project().label), device_text(bank_.project().device_id),
                                     route_text(*receive_), route_text(*transmit_)})) {
        return false;
    }
    return start(Task::send,
                 midi::SendBank{*receive_, *transmit_, bank_.project().device_id, std::move(*bank), {}},
                 tr("Bank wird an den D-50 gesendet"));
}

bool MidiController::receive_bank() {
    if (!require_routes(true) || !discard_received_bank()) return false;
    revision_at_start_ = bank_.editor().revision();
    return start(Task::receive, midi::ReceiveBank{*receive_, *transmit_, bank_.project().device_id, {}},
                 tr("Bereit. Jetzt am D-50 den Bankdump starten (DATA TRANSFER, B.Dump)"));
}

void MidiController::cancel() {
    if (!busy()) return;
    jobs_.cancel();
    report(tr("Abbruch angefordert"));
}

void MidiController::finish(midi::JobResult result) {
    for (const auto& warning : result.warnings) Q_EMIT log(tr("Warnung: %1").arg(text(warning)));
    switch (std::exchange(task_, Task::none)) {
    case Task::list: return finish_list(result);
    case Task::send: return finish_send(result);
    case Task::receive: return finish_receive(result);
    case Task::test:
        if (result.error) return report_problem(tr("Porttest fehlgeschlagen"), text(*result.error));
        return report(tr("Beide Ports ließen sich öffnen und schließen. Es wurde nichts gesendet."));
    case Task::preview: {
        const auto* sent = std::get_if<midi::PreviewReport>(&result.report);
        const auto count = sent ? sent->messages_accepted : 0;
        if (result.error) {
            return report_problem(tr("Vorhören abgebrochen"),
                                  tr("%1\n%2 von 7 Nachrichten wurden übergeben. Gespeicherte Patches im D-50 sind "
                                     "nicht betroffen; ein Programmwechsel am D-50 stellt den Klang wieder her.")
                                      .arg(text(*result.error))
                                      .arg(count));
        }
        return report(tr("Vom MIDI-Treiber angenommen. Der D-50 bestätigt das Vorhören nicht."));
    }
    case Task::none: return;
    }
}

void MidiController::finish_list(const midi::JobResult& result) {
    endpoints_.clear();
    receive_.reset();
    transmit_.reset();
    const auto* routes = std::get_if<midi::RouteList>(&result.report);
    if (routes && !result.error) endpoints_ = routes->endpoints;
    restore_route(receive_key, MidiDirection::input, receive_);
    restore_route(transmit_key, MidiDirection::output, transmit_);
    Q_EMIT routes_changed();
    if (result.error) return report_problem(tr("MIDI-Ports konnten nicht gelesen werden"), text(*result.error));
    if (endpoints_.empty()) return report(tr("Keine MIDI-Ports gefunden"));
    const QLatin1StringView system(midi::backend_name(routes->backend));
    if (receive_ && transmit_) return report(tr("%1: zuletzt verwendete Ports gefunden").arg(system));
    report(tr("%1: bitte Eingang und Ausgang auswählen").arg(system));
}

// A stored route is reused only if exactly this port exists. Nothing is substituted.
void MidiController::restore_route(const char* key, const MidiDirection direction,
                                   std::optional<midi::Route>& selected) {
    const auto stored = QSettings().value(QLatin1StringView(key)).toString().toStdString();
    if (stored.empty() || endpoints_.empty()) return;
    const auto route = taureon::midi::deserialize_route(stored);
    if (!route || route.value().identity.direction != direction) {
        Q_EMIT log(tr("Die gespeicherte Portauswahl ist ungültig und wird nicht verwendet"));
        return;
    }
    const auto found = taureon::midi::resolve_route(route.value().identity, endpoints_);
    if (found.status == RouteResolutionStatus::exact && found.endpoint) {
        selected = found.endpoint->identity;
    } else {
        Q_EMIT log(direction == MidiDirection::input ? tr("Der zuletzt verwendete Eingang ist nicht eindeutig vorhanden")
                                                     : tr("Der zuletzt verwendete Ausgang ist nicht eindeutig vorhanden"));
    }
}

void MidiController::finish_send(const midi::JobResult& result) {
    const auto* sent = std::get_if<midi::SendReport>(&result.report);
    if (!result.error && sent && sent->device_memory == protocol::DeviceMemory::acknowledged) {
        return report(tr("Der D-50 hat alle %1 Blöcke bestätigt. Bitte die Bank zur Kontrolle zurücklesen.")
                          .arg(sent->statistics.data_messages));
    }
    // Without a report the state is unknown and treated like a partial write.
    const bool untouched = sent && sent->device_memory == protocol::DeviceMemory::untouched;
    const auto reason = result.error ? text(*result.error) : tr("Kein Ergebnis");
    report_problem(tr("Bank wurde nicht vollständig gesendet"),
                   reason + QStringLiteral("\n\n") +
                       (untouched ? tr("Es wurden keine Bankdaten gesendet.")
                                  : tr("Die Bank im D-50 kann teilweise überschrieben sein. Es wird nicht automatisch "
                                       "erneut gesendet. Bitte zuerst den Zustand am Gerät und die Sicherung prüfen.")));
}

void MidiController::finish_receive(midi::JobResult& result) {
    auto* report_data = std::get_if<midi::ReceiveReport>(&result.report);
    if (result.error || !report_data || !report_data->bank) {
        return report_problem(tr("Keine Bank empfangen"),
                              (result.error ? text(*result.error) : tr("Kein Ergebnis")) +
                                  tr("\n\nDie Arbeitsbank ist unverändert."));
    }
    received_ = std::move(report_data->bank);
    received_revision_ = revision_at_start_;
    auto status = tr("Vollständige Bank empfangen. Sie ist noch nicht in der Arbeitsbank.");
    if (!received_->parameter_issues().empty()) {
        status += tr(" Einige Werte liegen außerhalb der dokumentierten Bereiche.");
    }
    report(status);
}

bool MidiController::adopt_received_bank() {
    if (!received_ || !bank_.adopt_received_bank(*received_, received_revision_)) return false;
    received_.reset();
    Q_EMIT state_changed();
    return true;
}

bool MidiController::save_received_bank() {
    if (!received_) return false;
    const auto path = prompts_.save_file(tr("Empfangene Bank speichern"), tr("D-50-Empfang.syx"), tr("SysEx (*.syx)"));
    if (path.isEmpty()) return false;
    const auto written = storage::write_file({path, serialize_bank(*received_, received_->device_id())},
                                             storage::Overwrite::confirmed);
    if (!written) {
        report_problem(tr("Empfangene Bank konnte nicht gespeichert werden"), text(written.error()));
        return false;
    }
    report(tr("Empfangene Bank gespeichert: %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool MidiController::discard_received_bank() {
    if (!received_) return true;
    if (!prompts_.confirm(tr("Empfangene Bank verwerfen"),
                          tr("Die empfangene Bank wurde noch nicht in die Arbeitsbank übernommen."), tr("Verwerfen"))) {
        return false;
    }
    received_.reset();
    Q_EMIT state_changed();
    return true;
}

bool MidiController::confirm_idle() {
    if (!busy()) return true;
    prompts_.show_information(tr("MIDI-Vorgang läuft"),
                              tr("Bitte den Vorgang abwarten oder abbrechen. Danach lässt sich das Fenster "
                                 "schließen."));
    return false;
}

}  // namespace d50::ui
