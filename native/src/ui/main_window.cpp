#include "ui/main_window.hpp"

#include "ui/bank_view.hpp"
#include "ui/details_panel.hpp"
#include "ui/diagnostics_panel.hpp"
#include "ui/dialogs.hpp"
#include "ui/midi_controller.hpp"
#include "ui/midi_panel.hpp"
#include "ui/presentation.hpp"
#include "ui/project_panel.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>

#include <algorithm>
#include <utility>

namespace d50::ui {
namespace {

using application::InsertMode;
using application::SlotList;
using application::SortKey;

constexpr auto geometry_key = "window/geometry";
constexpr int message_duration_ms = 10'000;

QScrollArea* scrollable(QWidget* content) {
    auto* area = new QScrollArea;
    area->setWidget(content);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setMinimumWidth(content->fontMetrics().averageCharWidth() * 38);
    return area;
}

}  // namespace

MainWindow::MainWindow(Environment environment, QWidget* parent)
    : QMainWindow(parent),
      prompts_(environment.prompts ? std::move(environment.prompts) : std::make_unique<DialogPrompts>(*this)),
      controller_(new BankController(*prompts_, this)),
      midi_(new MidiController(*controller_, *prompts_, std::move(environment.transports),
                               std::move(environment.clock), this)),
      tabs_(new QTabWidget(this)),
      view_(new BankView(this)),
      project_panel_(new ProjectPanel(this)),
      details_(new DetailsPanel(this)),
      diagnostics_(new DiagnosticsPanel(this)) {
    create_file_menu();
    create_edit_menu();
    create_import_menu();
    create_sort_menu();
    create_midi_menu();
    create_help_menu();
    create_layout();
    connect_controller();
    connect_midi();
    refresh();

    const auto geometry = QSettings().value(QLatin1StringView(geometry_key)).toByteArray();
    if (geometry.isEmpty() || !restoreGeometry(geometry)) {
        resize(fontMetrics().averageCharWidth() * 210, fontMetrics().lineSpacing() * 46);
    }
    view_->setFocus();
}

MainWindow::~MainWindow() = default;

QAction* MainWindow::add_command(QMenu* menu, const QString& text, const QList<QKeySequence>& shortcuts,
                                 const Scope scope, std::function<void()> run, std::function<bool()> available) {
    auto* action = menu->addAction(text);
    action->setShortcuts(shortcuts);
    if (scope == Scope::matrix) {
        // Text fields keep their own Del, Ctrl+C and so on.
        action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
        view_->addAction(action);
    }
    connect(action, &QAction::triggered, this, [this, run = std::move(run)] {
        commit_pending_input();
        run();
    });
    commands_.push_back({action, std::move(available)});
    return action;
}

void MainWindow::create_file_menu() {
    auto* menu = menuBar()->addMenu(tr("&Datei"));
    auto* toolbar = addToolBar(tr("Aktionen"));
    toolbar->setMovable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    const auto any_patch = [this] { return controller_->project().occupied_count() > 0; };
    auto* create = add_command(menu, tr("&Neue Bank…"), {QKeySequence::New}, Scope::window,
                               [this] { controller_->new_bank(); });
    auto* open = add_command(menu, tr("Ö&ffnen…"), {QKeySequence::Open}, Scope::window,
                             [this] { controller_->open_dialog(); });
    menu->addSeparator();
    auto* save = add_command(menu, tr("&Speichern"), {QKeySequence::Save}, Scope::window,
                             [this] { controller_->save(); });
    add_command(menu, tr("Speichern &unter…"), {Qt::CTRL | Qt::SHIFT | Qt::Key_S}, Scope::window,
                [this] { controller_->save_as(); });
    menu->addSeparator();
    auto* export_bank = add_command(menu, tr("&Bank als SysEx exportieren…"), {Qt::CTRL | Qt::Key_E}, Scope::window,
                                    [this] { controller_->export_bank(); }, any_patch);
    add_command(menu, tr("&Ausgewählte Patches exportieren…"), {}, Scope::window,
                [this] { controller_->export_patches(view_->selected_slots()); },
                [this] { return has_occupied_selection(); });
    add_command(menu, tr("A&lle Patches einzeln exportieren…"), {}, Scope::window,
                [this] { controller_->export_all_patches(); }, any_patch);
    menu->addSeparator();
    add_command(menu, tr("&Beenden"), {QKeySequence::Quit}, Scope::window, [this] { close(); });

    toolbar->addActions({create, open, save, export_bank});
    toolbar->addSeparator();
}

void MainWindow::create_edit_menu() {
    edit_menu_ = menuBar()->addMenu(tr("&Bearbeiten"));
    auto* menu = edit_menu_;
    const auto selected = [this] { return has_occupied_selection(); };
    const auto any_selected = [this] { return !view_->selected_slots().empty(); };
    const auto can_paste = [this] { return controller_->editor().clipboard_size() > 0; };

    undo_ = add_command(menu, tr("Rückgängig"), QKeySequence::keyBindings(QKeySequence::Undo), Scope::window,
                        [this] { controller_->undo(); }, [this] { return controller_->editor().can_undo(); });
    redo_ = add_command(menu, tr("Wiederholen"), QKeySequence::keyBindings(QKeySequence::Redo), Scope::window,
                        [this] { controller_->redo(); }, [this] { return controller_->editor().can_redo(); });
    menu->addSeparator();
    add_command(menu, tr("Aus&schneiden"), {QKeySequence::Cut}, Scope::matrix,
                [this] { controller_->cut(view_->selected_slots()); }, selected);
    add_command(menu, tr("&Kopieren"), {QKeySequence::Copy}, Scope::matrix,
                [this] {
                    controller_->copy(view_->selected_slots());
                    update_commands();
                },
                selected);
    add_command(menu, tr("In freie Slots &einfügen"), {QKeySequence::Paste}, Scope::matrix,
                [this] { controller_->paste(view_->current_slot(), InsertMode::free_slots); }, can_paste);
    add_command(menu, tr("Einfügen und e&rsetzen…"), {Qt::CTRL | Qt::SHIFT | Qt::Key_V}, Scope::matrix,
                [this] { controller_->paste(view_->current_slot(), InsertMode::replace); }, can_paste);
    add_command(menu, tr("&Duplizieren"), {Qt::CTRL | Qt::Key_D}, Scope::matrix,
                [this] { controller_->duplicate(view_->selected_slots()); }, selected);
    add_command(menu, tr("&Alle auswählen"), {QKeySequence::SelectAll}, Scope::matrix, [this] { view_->selectAll(); });
    menu->addSeparator();
    add_command(menu, tr("&Umbenennen…"), {Qt::Key_F2}, Scope::matrix,
                [this] { controller_->rename(view_->current_slot()); },
                [this] { return controller_->project().slots[view_->current_slot()] != nullptr; });
    add_command(menu, tr("Reverb der Bank ü&bernehmen"), {}, Scope::matrix,
                [this] { controller_->accept_project_reverb(view_->selected_slots()); },
                [this] {
                    const auto slots = view_->selected_slots();
                    return std::any_of(slots.begin(), slots.end(), [this](const std::size_t slot) {
                        const auto& entry = controller_->project().slots[slot];
                        return entry && entry->patch.uses_bank_reverb();
                    });
                });
    menu->addSeparator();
    add_command(menu, tr("&INIT SAW einsetzen"), {}, Scope::matrix,
                [this] { controller_->initialize(view_->selected_slots()); }, any_selected);
    add_command(menu, tr("Slots &leeren"), {Qt::Key_Delete}, Scope::matrix,
                [this] { controller_->clear(view_->selected_slots()); }, selected);
    add_command(menu, tr("Löschen und &nachrücken"), {Qt::CTRL | Qt::Key_Delete}, Scope::matrix,
                [this] { controller_->remove_and_close_gap(view_->selected_slots()); }, any_selected);
    menu->addSeparator();
    auto* shift = menu->addMenu(tr("&Verschieben"));
    const std::pair<QString, std::pair<Qt::Key, int>> directions[] = {
        {tr("Nach links"), {Qt::Key_Left, -1}},
        {tr("Nach rechts"), {Qt::Key_Right, 1}},
        {tr("Eine Reihe nach oben"), {Qt::Key_Up, -BankTableModel::side}},
        {tr("Eine Reihe nach unten"), {Qt::Key_Down, BankTableModel::side}},
    };
    for (const auto& [text, step] : directions) {
        add_command(shift, text, {Qt::ALT | step.first}, Scope::matrix,
                    [this, offset = step.second] { nudge_selection(offset); }, selected);
    }
    auto* toolbar = findChild<QToolBar*>();
    toolbar->addActions({undo_, redo_});
}

void MainWindow::create_import_menu() {
    auto* menu = menuBar()->addMenu(tr("&Import"));
    auto* files = add_command(menu, tr("&Einzelpatches…"), {Qt::CTRL | Qt::Key_I}, Scope::window,
                              [this] { controller_->import_files(view_->current_slot()); });
    auto* folder = add_command(menu, tr("&Ordner mit Einzelpatches…"), {}, Scope::window,
                               [this] { controller_->import_directory(view_->current_slot()); });
    auto* bank = add_command(menu, tr("Patches aus &Bank…"), {Qt::CTRL | Qt::SHIFT | Qt::Key_I}, Scope::window,
                             [this] { controller_->import_from_bank(view_->current_slot()); });
    auto* reverbs = add_command(menu, tr("&Reverbs 17–32 aus Bank…"), {}, Scope::window,
                                [this] { controller_->take_reverbs_from_bank(); });
    project_panel_->add_group(tr("Importieren"), {files, folder, bank, reverbs});
}

void MainWindow::create_sort_menu() {
    auto* menu = menuBar()->addMenu(tr("&Sortieren"));
    auto* descending = new QAction(tr("&Absteigend"), this);
    descending->setCheckable(true);
    const std::pair<QString, SortKey> keys[] = {
        {tr("Nach &Name"), SortKey::name},
        {tr("Nach &Kategorie"), SortKey::category},
        {tr("Nach &Reverb"), SortKey::reverb},
        {tr("Nach &Bewertung"), SortKey::rating},
        {tr("&Originalreihenfolge"), SortKey::original_order},
    };
    for (const auto& [text, key] : keys) {
        add_command(menu, text, {}, Scope::window,
                    [this, key = key, descending] { controller_->sort(key, descending->isChecked()); },
                    [this] { return controller_->project().occupied_count() > 1; });
    }
    menu->addSeparator();
    menu->addAction(descending);
}

void MainWindow::create_midi_menu() {
    auto* menu = menuBar()->addMenu(tr("&MIDI"));
    const auto connected = [this] { return !midi_->busy() && midi_->receive_route() && midi_->transmit_route(); };
    MidiPanel::Actions actions{};
    actions.test = add_command(menu, tr("Ports &testen"), {}, Scope::window, [this] { midi_->test_ports(); },
                               connected);
    menu->addSeparator();
    actions.preview = preview_ = add_command(
        menu, tr("Patch im D-50 &vorhören"), {Qt::CTRL | Qt::Key_P}, Scope::window,
        [this] { midi_->preview(view_->current_slot(), midi_panel_->preview_delay()); },
        [this] {
            return !midi_->busy() && midi_->transmit_route() &&
                   controller_->project().slots[view_->current_slot()] != nullptr;
        });
    actions.receive = add_command(menu, tr("Bank vom D-50 &empfangen"), {}, Scope::window,
                                  [this] { midi_->receive_bank(); }, connected);
    actions.send = add_command(menu, tr("Bank an den D-50 &senden…"), {}, Scope::window,
                               [this] { midi_->send_bank(); },
                               [this, connected] { return connected() && controller_->project().occupied_count() > 0; });
    menu->addSeparator();
    const auto received = [this] { return !midi_->busy() && midi_->has_received_bank(); };
    actions.adopt = add_command(menu, tr("Empfangene Bank über&nehmen"), {}, Scope::window,
                                [this] { midi_->adopt_received_bank(); }, received);
    actions.save = add_command(menu, tr("Empfangene Bank s&peichern…"), {}, Scope::window,
                               [this] { midi_->save_received_bank(); }, received);
    actions.discard = add_command(menu, tr("Empfangene Bank ver&werfen…"), {}, Scope::window,
                                  [this] { midi_->discard_received_bank(); }, received);
    menu->addSeparator();
    actions.cancel = add_command(menu, tr("&Abbrechen"), {}, Scope::window, [this] { midi_->cancel(); },
                                 [this] { return midi_->busy(); });
    midi_panel_ = new MidiPanel(*midi_, actions, this);
}

void MainWindow::create_help_menu() {
    auto* menu = menuBar()->addMenu(tr("&Hilfe"));
    add_command(menu, tr("Ü&ber D-50 Patch Librarian"), {}, Scope::window, [this] {
        QMessageBox::about(this, tr("Über D-50 Patch Librarian"),
                           version_text() + u"\n\n" +
                               tr("Vorabversion. Die MIDI-Übertragung ist nicht an echter Hardware bestätigt.\n"
                                  "Unabhängiges Projekt, nicht mit Roland verbunden."));
    });
    add_command(menu, tr("Über &Qt"), {}, Scope::window, [] { QApplication::aboutQt(); });
}

void MainWindow::create_layout() {
    auto* splitter = new QSplitter(this);
    splitter->addWidget(scrollable(project_panel_));
    splitter->addWidget(view_);
    splitter->addWidget(scrollable(details_));
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    splitter->setChildrenCollapsible(false);

    tabs_->addTab(splitter, tr("Bank"));
    tabs_->addTab(scrollable(midi_panel_), tr("MIDI"));
    tabs_->addTab(diagnostics_, tr("Diagnose"));
    setCentralWidget(tabs_);
    statusBar();
}

void MainWindow::connect_controller() {
    connect(controller_, &BankController::project_changed, this, &MainWindow::refresh);
    connect(controller_, &BankController::slots_affected, view_, &BankView::select_slots);
    connect(controller_, &BankController::log, diagnostics_, &DiagnosticsPanel::append);
    connect(controller_, &BankController::message, this,
            [this](const QString& text) { statusBar()->showMessage(text, message_duration_ms); });

    connect(view_, &BankView::selection_changed, this, &MainWindow::show_selection);
    connect(&view_->table(), &BankTableModel::move_requested, this,
            [this](const SlotList& slots, const std::size_t target) {
                commit_pending_input();
                controller_->move(slots, target);
            });
    connect(view_, &QAbstractItemView::activated, this, [this](const QModelIndex& index) {
        commit_pending_input();
        controller_->rename(BankTableModel::slot_of(index));
    });
    connect(view_, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& position) { edit_menu_->popup(view_->viewport()->mapToGlobal(position)); });

    connect(details_, &DetailsPanel::metadata_edited, this,
            [this](const SlotList& slots, const application::MetadataChange& change) {
                controller_->update_metadata(slots, change);
            });
    connect(project_panel_, &ProjectPanel::label_edited, this,
            [this](const QString& label) {
                details_->commit();
                controller_->set_label(label);
            });
    connect(project_panel_, &ProjectPanel::device_selected, this,
            [this](const DeviceId device) {
                commit_pending_input();
                controller_->set_device_id(device);
            });
}

void MainWindow::connect_midi() {
    connect(midi_, &MidiController::log, diagnostics_, &DiagnosticsPanel::append);
    connect(midi_, &MidiController::state_changed, this, &MainWindow::update_commands);
    // Stays visible while a transfer runs, whichever tab is open.
    connect(midi_, &MidiController::status_changed, this,
            [this](const QString& text) { statusBar()->showMessage(text); });
}

void MainWindow::refresh() {
    view_->table().set_project(controller_->project());
    project_panel_->show_project(controller_->project());
    midi_panel_->show_device(controller_->project().device_id);
    details_->show_slots(controller_->project(), view_->selected_slots());
    update_commands();
    setWindowTitle(tr("%1[*] – D-50 Patch Librarian").arg(text(controller_->project().label)));
    setWindowModified(controller_->editor().is_dirty());
}

void MainWindow::show_selection() {
    details_->commit();
    details_->show_slots(controller_->project(), view_->selected_slots());
    update_commands();
}

void MainWindow::update_commands() {
    for (const auto& [action, available] : commands_) {
        if (available) action->setEnabled(available());
    }
    show_preview_target();
    const auto& editor = controller_->editor();
    undo_->setToolTip(editor.can_undo() ? tr("Rückgängig: %1").arg(text(editor.undo_text())) : tr("Rückgängig"));
    redo_->setToolTip(editor.can_redo() ? tr("Wiederholen: %1").arg(text(editor.redo_text())) : tr("Wiederholen"));
}

void MainWindow::show_preview_target() {
    const auto slot = view_->current_slot();
    const auto& entry = controller_->project().slots[slot];
    preview_->setText(entry ? tr("%1 „%2“ im D-50 &vorhören").arg(slot_text(slot), text(entry->patch.name()))
                            : tr("Patch im D-50 &vorhören"));
}

void MainWindow::commit_pending_input() {
    // Details first: every other change refreshes the panel and would drop its text.
    details_->commit();
    project_panel_->commit();
}

void MainWindow::nudge_selection(const int offset) {
    const auto slots = view_->selected_slots();
    if (slots.empty()) return;
    const int target = static_cast<int>(slots.front()) + offset;
    const int last = static_cast<int>(slots.back()) + offset;
    if (target < 0 || last >= static_cast<int>(patch_count)) return;
    controller_->move(slots, static_cast<std::size_t>(target));
}

bool MainWindow::has_occupied_selection() const {
    const auto slots = view_->selected_slots();
    return std::any_of(slots.begin(), slots.end(),
                       [this](const std::size_t slot) { return controller_->project().slots[slot] != nullptr; });
}

void MainWindow::closeEvent(QCloseEvent* event) {
    commit_pending_input();
    // The received bank is dropped last, when nothing can keep the window open any more.
    if (!midi_->confirm_idle() || !controller_->resolve_unsaved_changes() || !midi_->discard_received_bank()) {
        event->ignore();
        return;
    }
    QSettings().setValue(QLatin1StringView(geometry_key), saveGeometry());
    event->accept();
}

}  // namespace d50::ui
