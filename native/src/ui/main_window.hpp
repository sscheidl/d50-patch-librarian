#pragma once

#include "midi/job_controller.hpp"
#include "ui/bank_controller.hpp"

#include <QMainWindow>

#include <functional>
#include <memory>
#include <vector>

class QMenu;
class QTabWidget;

namespace d50::ui {

class BankView;
class DetailsPanel;
class DiagnosticsPanel;
class MidiController;
class MidiPanel;
class ProjectPanel;

// Replaceable surroundings. Tests pass scripted answers and a simulated D-50.
struct Environment {
    std::unique_ptr<UserPrompts> prompts;  // null = real dialogs
    std::shared_ptr<const midi::TransportFactory> transports = std::make_shared<midi::EngineTransportFactory>();
    std::shared_ptr<midi::Clock> clock = std::make_shared<midi::SystemClock>();
};

// Assembles the views and binds actions to controller commands. Workflows live in the
// controllers, rules in the application layer.
class MainWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(Environment environment = {}, QWidget* parent = nullptr);
    ~MainWindow() override;

    [[nodiscard]] BankController& controller() noexcept { return *controller_; }
    [[nodiscard]] MidiController& midi() noexcept { return *midi_; }
    [[nodiscard]] BankView& bank_view() noexcept { return *view_; }

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    enum class Scope { window, matrix };  // where a shortcut works
    struct Command {
        QAction* action;
        std::function<bool()> available;
    };

    QAction* add_command(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts, Scope scope,
                         std::function<void()> run, std::function<bool()> available = {});
    void create_file_menu();
    void create_edit_menu();
    void create_import_menu();
    void create_sort_menu();
    void create_midi_menu();
    void create_help_menu();
    void create_layout();
    void connect_controller();
    void connect_midi();

    void refresh();
    void show_selection();
    void update_commands();
    void show_preview_target();
    void commit_pending_input();
    void nudge_selection(int offset);
    [[nodiscard]] bool has_occupied_selection() const;

    std::unique_ptr<UserPrompts> prompts_;
    BankController* controller_;
    MidiController* midi_;
    QTabWidget* tabs_;
    BankView* view_;
    ProjectPanel* project_panel_;
    DetailsPanel* details_;
    DiagnosticsPanel* diagnostics_;
    MidiPanel* midi_panel_{};
    QMenu* edit_menu_{};
    QAction* undo_{};
    QAction* redo_{};
    QAction* preview_{};
    std::vector<Command> commands_;
};

}  // namespace d50::ui
