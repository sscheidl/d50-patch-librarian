#pragma once

#include "midi/job_controller.hpp"
#include "ui/bank_controller.hpp"

#include <QObject>
#include <QTimer>

#include <optional>
#include <vector>

namespace d50::ui {

[[nodiscard]] QString endpoint_text(const midi::Endpoint& endpoint);

// MIDI workflows of the main window. Starts jobs only on an explicit user action and
// allows one at a time, no matter whether it comes from a button, menu or shortcut.
class MidiController final : public QObject {
    Q_OBJECT

public:
    MidiController(BankController& bank, UserPrompts& prompts, std::shared_ptr<const midi::TransportFactory> factory,
                   std::shared_ptr<midi::Clock> clock, QObject* parent = nullptr);

    [[nodiscard]] bool busy() const noexcept { return jobs_.busy(); }
    [[nodiscard]] std::vector<midi::Backend> backends() const { return jobs_.backends(); }
    [[nodiscard]] const std::vector<midi::Endpoint>& endpoints() const noexcept { return endpoints_; }
    // Several endpoints with the same identity cannot be told apart and are never opened.
    [[nodiscard]] bool is_unique(const midi::Endpoint& endpoint) const;
    [[nodiscard]] const std::optional<midi::Route>& receive_route() const noexcept { return receive_; }
    [[nodiscard]] const std::optional<midi::Route>& transmit_route() const noexcept { return transmit_; }
    [[nodiscard]] bool has_received_bank() const noexcept { return received_.has_value(); }

    // Only lists ports. nullopt lets the librarian choose the MIDI system.
    bool find_routes(std::optional<midi::Backend> backend);
    void select_receive_route(const std::optional<midi::Route>& route);
    void select_transmit_route(const std::optional<midi::Route>& route);

    bool test_ports();
    bool preview(std::size_t slot, std::chrono::milliseconds delay);
    bool send_bank();
    bool receive_bank();
    void cancel();

    // The received bank is kept apart until the user decides.
    bool adopt_received_bank();
    bool save_received_bank();
    bool discard_received_bank();  // asks first; true if none is left

    // Tells the user and returns false while a job runs.
    [[nodiscard]] bool confirm_idle();

Q_SIGNALS:
    void routes_changed();
    void state_changed();  // busy, selection or received bank
    void progress_changed(const d50::protocol::Progress& progress);
    void status_changed(const QString& text);
    void log(const QString& text);

private:
    enum class Task { none, list, test, preview, send, receive };

    bool start(Task task, midi::JobRequest request, const QString& status);
    bool require_routes(bool receive);
    [[nodiscard]] QString route_text(const midi::Route& route) const;
    void poll();
    void finish(midi::JobResult result);
    void finish_list(const midi::JobResult& result);
    void finish_send(const midi::JobResult& result);
    void finish_receive(midi::JobResult& result);
    void restore_route(const char* key, taureon::midi::MidiDirection direction, std::optional<midi::Route>& selected);
    void report(const QString& text);
    void report_problem(const QString& title, const QString& text);

    BankController& bank_;
    UserPrompts& prompts_;
    midi::JobController jobs_;
    QTimer timer_;
    Task task_{Task::none};
    std::vector<midi::Endpoint> endpoints_;
    std::optional<midi::Route> receive_;
    std::optional<midi::Route> transmit_;
    std::uint64_t revision_at_start_{};
    std::optional<Bank> received_;
    std::uint64_t received_revision_{};
};

}  // namespace d50::ui
