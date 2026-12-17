#include "support/simulated_midi.hpp"
#include "support/test_data.hpp"
#include "ui/bank_view.hpp"
#include "ui/details_panel.hpp"
#include "ui/diagnostics_panel.hpp"
#include "ui/dialogs.hpp"
#include "ui/main_window.hpp"
#include "ui/midi_controller.hpp"
#include "ui/midi_panel.hpp"
#include "ui/presentation.hpp"
#include "ui/project_panel.hpp"
#include "ui/theme.hpp"
#include "ui/stub_prompts.hpp"

#include <QAbstractItemModelTester>
#include <QAction>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

using namespace d50;
using namespace d50::application;
using namespace d50::ui;
using namespace Qt::StringLiterals;
using d50::testing::StubPrompts;

namespace {

QString fixture(const char* name) { return QString::fromStdWString(d50::testing::fixture_path(name).wstring()); }

QString legacy_fixture(const char* name) {
    return QString::fromStdWString(d50::testing::legacy_fixture_path(name).wstring());
}

// A main window on the documented synthetic bank, with scripted answers.
struct Desk {
    explicit Desk(const bool with_bank = true) {
        auto owned = std::make_unique<StubPrompts>();
        prompts = owned.get();
        window = std::make_unique<MainWindow>(Environment{std::move(owned), factory, wire->clock});
        window->show();
        if (with_bank && !window->controller().open_path(fixture("documented_bank.syx"))) {
            throw std::runtime_error("fixture bank did not open");
        }
        window->activateWindow();
        view().setFocus();
        QTest::qWait(0);
    }

    [[nodiscard]] BankView& view() const { return window->bank_view(); }
    [[nodiscard]] const BankProject& project() const { return window->controller().project(); }
    [[nodiscard]] QString name(const std::size_t slot) const {
        return project().slots[slot] ? text(project().slots[slot]->patch.name()) : u"<leer>"_s;
    }
    [[nodiscard]] QAction* action(const QString& text) const {
        for (auto* action : window->findChildren<QAction*>()) {
            if (action->text().remove(u'&') == text) return action;
        }
        throw std::runtime_error("no action " + text.toStdString());
    }

    // Lists the simulated ports and selects them like a user would.
    void connect_midi() {
        auto& midi = window->midi();
        midi.find_routes(std::nullopt);
        wait_for_midi();
        midi.select_receive_route(midi.endpoints().at(0).identity);
        midi.select_transmit_route(midi.endpoints().at(1).identity);
    }
    void wait_for_midi() {
        if (!QTest::qWaitFor([this] { return !window->midi().busy(); }, 10'000)) {
            throw std::runtime_error("the MIDI job did not finish");
        }
    }

    std::shared_ptr<d50::testing::Wire> wire = d50::testing::simulated_wire(midi::Backend::winmm);
    std::shared_ptr<d50::testing::SimulatedFactory> factory = std::make_shared<d50::testing::SimulatedFactory>(
        std::map<midi::Backend, std::shared_ptr<d50::testing::Wire>>{{midi::Backend::winmm, wire}},
        std::vector{midi::Backend::winmm});
    StubPrompts* prompts;
    std::unique_ptr<MainWindow> window;
};

double luminance(const QColor& colour) {
    const auto channel = [](const double value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(colour.redF()) + 0.7152 * channel(colour.greenF()) + 0.0722 * channel(colour.blueF());
}

double contrast(const QColor& first, const QColor& second) {
    const auto a = luminance(first);
    const auto b = luminance(second);
    return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

}  // namespace

class UiTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() {
        QVERIFY(settings_.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings_.path());
        QApplication::setFont(QFont(u"Segoe UI"_s, 9));
        apply_theme(*qApp);
    }

    void starts_empty_and_clean() {
        Desk desk(false);
        QCOMPARE(desk.project().occupied_count(), 0U);
        QVERIFY(!desk.window->isWindowModified());
        QVERIFY(!desk.action(u"Bank als SysEx exportieren…"_s)->isEnabled());
        QVERIFY(!desk.action(u"Slots leeren"_s)->isEnabled());
        QVERIFY(!desk.action(u"Rückgängig"_s)->isEnabled());
        QVERIFY(desk.action(u"Öffnen…"_s)->isEnabled());
        QVERIFY(desk.window->close());
        QCOMPARE(desk.prompts->save_questions, 0);
    }

    void model_follows_the_item_model_contract() {
        BankTableModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.set_project(BankProject::from_bank(d50::testing::documented_bank(), "x"));
        QCOMPARE(model.rowCount() * model.columnCount(), 64);
        QCOMPARE(BankTableModel::slot_of(model.index(7, 7)), 63U);
        QCOMPARE(model.index_of(10), model.index(1, 2));
        QCOMPARE(model.index_of(22).data(BankTableModel::ReverbRole).toString(), u"R23"_s);
        QCOMPARE(model.index_of(22).data(BankTableModel::ReverbStatusRole).toInt(),
                 static_cast<int>(ReverbStatus::matching));
        // Assistive technology gets the status as words, not as colour or symbol.
        QVERIFY(model.index_of(22).data(Qt::AccessibleTextRole).toString().contains(u"Original-Reverb vorhanden"_s));
        model.set_project({});
        QCOMPARE(model.index_of(0).data(BankTableModel::OccupiedRole).toBool(), false);
        QVERIFY(!model.flags(model.index_of(0)).testFlag(Qt::ItemIsDragEnabled));
    }

    void drop_requests_a_move_and_rejects_foreign_data() {
        Desk desk;
        auto& model = desk.view().table();
        const auto first = desk.name(0);
        const auto third = desk.name(2);
        const std::unique_ptr<QMimeData> dragged(model.mimeData({model.index_of(0)}));
        QVERIFY(model.dropMimeData(dragged.get(), Qt::MoveAction, -1, -1, model.index_of(2)));
        QCOMPARE(desk.name(2), first);
        QCOMPARE(desk.name(0), third);
        QCOMPARE(desk.view().selected_slots(), SlotList{2});

        QMimeData foreign;
        foreign.setText(u"0"_s);
        QVERIFY(!model.dropMimeData(&foreign, Qt::MoveAction, -1, -1, model.index_of(1)));
        QMimeData invalid;
        invalid.setData(model.mimeTypes().front(), QByteArray("\x40"));
        QVERIFY(!model.dropMimeData(&invalid, Qt::MoveAction, -1, -1, model.index_of(1)));
        QVERIFY(!model.dropMimeData(dragged.get(), Qt::MoveAction, 1, 1, {}));
    }

    void keyboard_edits_the_matrix() {
        Desk desk;
        const auto first = desk.name(0);
        desk.view().select_slots({0});
        QTest::keyClick(&desk.view(), Qt::Key_Right, Qt::AltModifier);
        QCOMPARE(desk.name(1), first);
        QCOMPARE(desk.view().selected_slots(), SlotList{1});
        QTest::keyClick(&desk.view(), Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(desk.name(9), first);
        QTest::keyClick(&desk.view(), Qt::Key_Delete);
        QCOMPARE(desk.name(9), u"<leer>"_s);
        QTest::keyClick(&desk.view(), Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(desk.name(9), first);

        desk.prompts->text_answer = u"Neu"_s;
        QTest::keyClick(&desk.view(), Qt::Key_F2);
        QCOMPARE(desk.name(9), u"Neu"_s);

        QTest::keyClick(&desk.view(), Qt::Key_A, Qt::ControlModifier);
        QCOMPARE(desk.view().selected_slots().size(), 64U);
        // A full selection cannot move anywhere.
        QTest::keyClick(&desk.view(), Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(desk.name(9), u"Neu"_s);
    }

    void clipboard_shortcuts_work_on_slots() {
        Desk desk;
        const auto third = desk.name(2);
        desk.view().select_slots({0, 1});
        QTest::keyClick(&desk.view(), Qt::Key_Delete);
        desk.view().select_slots({2});
        QTest::keyClick(&desk.view(), Qt::Key_C, Qt::ControlModifier);
        QTest::keyClick(&desk.view(), Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(desk.name(0), third);

        // Replacing asks first and names the affected slot.
        desk.view().select_slots({5});
        const auto sixth = desk.name(5);
        QTest::keyClick(&desk.view(), Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(desk.name(5), sixth);
        QVERIFY(desk.prompts->questions.back().contains(u"1-6"_s));
        desk.prompts->accept = true;
        QTest::keyClick(&desk.view(), Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
        QCOMPARE(desk.name(5), third);
    }

    void text_fields_keep_their_own_shortcuts() {
        Desk desk;
        desk.view().select_slots({0});
        auto* panel = desk.window->findChild<DetailsPanel*>();
        auto* category = panel->findChild<QLineEdit*>();
        category->setFocus();
        QTest::keyClicks(category, u"Pad"_s);
        QTest::keyClick(category, Qt::Key_Home);
        QTest::keyClick(category, Qt::Key_Delete);
        QCOMPARE(category->text(), u"ad"_s);
        QVERIFY(desk.project().slots[0] != nullptr);
    }

    void pending_details_are_kept_when_the_selection_changes() {
        Desk desk;
        desk.view().select_slots({0});
        auto* panel = desk.window->findChild<DetailsPanel*>();
        QTest::keyClicks(panel->findChild<QLineEdit*>(), u"Pad"_s);
        panel->findChild<QPlainTextEdit*>()->insertPlainText(u"Notiz ä"_s);
        desk.view().select_slots({1});
        QCOMPARE(desk.project().slots[0]->category, std::string("Pad"));
        QCOMPARE(desk.project().slots[0]->notes, std::string("Notiz ä"));
        QVERIFY(desk.project().slots[1]->category.empty());
        QCOMPARE(panel->findChild<QLineEdit*>()->text(), QString());
    }

    void pending_details_survive_other_changes() {
        Desk desk;
        auto* panel = desk.window->findChild<DetailsPanel*>();
        auto* notes = panel->findChild<QPlainTextEdit*>();
        auto* project_panel = desk.window->findChild<ProjectPanel*>();
        auto* label = project_panel->findChild<QLineEdit*>();
        auto* device = project_panel->findChild<QComboBox*>();
        desk.window->bank_view().select_slots({0});

        notes->insertPlainText(u"eins"_s);
        label->selectAll();
        QTest::keyClicks(label, u"Neuer Name"_s);
        Q_EMIT label->editingFinished();
        QCOMPARE(desk.project().slots[0]->notes, std::string("eins"));
        QCOMPARE(desk.project().label, std::string("Neuer Name"));

        notes->moveCursor(QTextCursor::End);
        notes->insertPlainText(u" zwei"_s);
        device->setCurrentIndex(3);
        Q_EMIT device->activated(3);
        QCOMPARE(desk.project().slots[0]->notes, std::string("eins zwei"));
        QCOMPARE(desk.project().device_id.value(), std::uint8_t{3});

        // Both fields pending when a command runs.
        notes->moveCursor(QTextCursor::End);
        notes->insertPlainText(u" drei"_s);
        label->selectAll();
        QTest::keyClicks(label, u"Letzter Name"_s);
        desk.action(u"Alle auswählen"_s)->trigger();
        QCOMPARE(desk.project().slots[0]->notes, std::string("eins zwei drei"));
        QCOMPARE(desk.project().label, std::string("Letzter Name"));
    }

    void several_patches_share_only_edited_details() {
        Desk desk;
        auto& controller = desk.window->controller();
        QVERIFY(controller.update_metadata({0}, {.category = "Bass", .notes = "eins"}));
        desk.view().select_slots({0, 1});
        auto* panel = desk.window->findChild<DetailsPanel*>();
        auto* rating = panel->findChild<QComboBox*>();
        rating->setCurrentIndex(4);
        Q_EMIT rating->activated(4);
        panel->commit();
        QCOMPARE(desk.project().slots[0]->rating, 4);
        QCOMPARE(desk.project().slots[1]->rating, 4);
        QCOMPARE(desk.project().slots[0]->category, std::string("Bass"));
        QVERIFY(desk.project().slots[1]->category.empty());
        QCOMPARE(desk.project().slots[0]->notes, std::string("eins"));
    }

    void closing_asks_for_unsaved_changes() {
        Desk desk;
        desk.prompts->text_answer = u"Neu"_s;
        QVERIFY(desk.window->controller().rename(0));
        QVERIFY(desk.window->isWindowModified());
        QVERIFY(!desk.window->close());
        QVERIFY(desk.window->isVisible());

        // "Save" without a chosen file must not lose the window either.
        desk.prompts->save_choice = SaveChoice::save;
        QVERIFY(!desk.window->close());

        QTemporaryDir folder;
        desk.prompts->save_path = folder.filePath(u"bank.d50proj"_s);
        QVERIFY(desk.window->close());
        QVERIFY(QFile::exists(desk.prompts->save_path));
        QCOMPARE(desk.prompts->save_questions, 3);
    }

    void opening_and_creating_respect_unsaved_changes() {
        Desk desk;
        desk.prompts->text_answer = u"Neu"_s;
        QVERIFY(desk.window->controller().rename(0));
        const auto before = desk.project();
        desk.prompts->open_path = fixture("project_v0_4_2.d50proj");
        QVERIFY(!desk.window->controller().open_dialog());
        QVERIFY(!desk.window->controller().new_bank());
        QVERIFY(desk.project() == before);

        desk.prompts->save_choice = SaveChoice::discard;
        QVERIFY(desk.window->controller().open_dialog());
        QCOMPARE(desk.project().slots[4]->original_position, std::optional<std::size_t>(0));
        QVERIFY(!desk.window->isWindowModified());

        const auto loaded = desk.project();
        desk.prompts->open_path = legacy_fixture("corrupt_checksum.syx");
        QVERIFY(!desk.window->controller().open_dialog());
        QCOMPARE(desk.prompts->errors.size(), 1);
        QVERIFY(desk.project() == loaded);
    }

    void bank_export_is_byte_exact_and_confirms_every_gap() {
        QTemporaryDir folder;
        Desk desk;
        auto& controller = desk.window->controller();
        desk.prompts->save_path = folder.filePath(u"out.syx"_s);
        QVERIFY(controller.export_bank());
        QVERIFY(desk.prompts->questions.isEmpty());
        QFile exported(desk.prompts->save_path);
        QFile original(fixture("documented_bank.syx"));
        QVERIFY(exported.open(QIODevice::ReadOnly) && original.open(QIODevice::ReadOnly));
        QCOMPARE(exported.readAll(), original.readAll());

        QVERIFY(controller.clear({3}));
        desk.prompts->save_path = folder.filePath(u"gap.syx"_s);
        QVERIFY(!controller.export_bank());
        QVERIFY(desk.prompts->questions.back().contains(u"1-4"_s));
        QVERIFY(!QFile::exists(desk.prompts->save_path));
        desk.prompts->accept = true;
        QVERIFY(controller.export_bank());
        QVERIFY(QFile::exists(desk.prompts->save_path));
        QVERIFY(!desk.project().slots[3]);
    }

    void patch_export_reports_collisions() {
        QTemporaryDir folder;
        Desk desk;
        auto& controller = desk.window->controller();
        desk.prompts->directory = folder.path();
        QVERIFY(controller.export_patches({0, 1}));
        QCOMPARE(QDir(folder.path()).entryList(QDir::Files).size(), 2);
        QVERIFY(desk.prompts->questions.isEmpty());
        QVERIFY(!controller.export_patches({0, 1, 2}));
        QCOMPARE(desk.prompts->questions.size(), 1);
        QCOMPARE(QDir(folder.path()).entryList(QDir::Files).size(), 2);
        desk.prompts->accept = true;
        QVERIFY(controller.export_all_patches());
        QCOMPARE(QDir(folder.path()).entryList(QDir::Files).size(), 64);
    }

    void import_names_rejected_files_before_changing_anything() {
        Desk desk(false);
        auto& controller = desk.window->controller();
        desk.prompts->open_paths = {legacy_fixture("valid_generated_single.syx"), legacy_fixture("corrupt_checksum.syx"),
                                    fixture("documented_bank.syx")};
        QVERIFY(!controller.import_files(0));
        QCOMPARE(desk.project().occupied_count(), 0U);
        QVERIFY(desk.prompts->questions.back().contains(u"corrupt_checksum.syx"_s));
        QVERIFY(desk.prompts->questions.back().contains(u"documented_bank.syx"_s));
        desk.prompts->accept = true;
        QVERIFY(controller.import_files(62));
        QCOMPARE(desk.project().occupied_count(), 1U);
        QVERIFY(desk.project().slots[62]);
        QCOMPARE(desk.view().selected_slots(), SlotList{62});
    }

    void bank_import_takes_exactly_the_chosen_patches() {
        Desk desk(false);
        auto& controller = desk.window->controller();
        desk.prompts->open_path = fixture("documented_bank.syx");
        QVERIFY(!controller.import_from_bank(0));  // cancelled dialog
        desk.prompts->import_choice = BankImportChoice{{5, 22}, InsertMode::free_slots, false};
        QVERIFY(controller.import_from_bank(8));
        const auto bank = d50::testing::documented_bank();
        QVERIFY(desk.project().slots[8]->patch == bank.patches()[5]);
        QVERIFY(desk.project().slots[9]->patch == bank.patches()[22]);
        QVERIFY(desk.project().reverbs.empty());
        QCOMPARE(desk.project().reverb_status(*desk.project().slots[9]), ReverbStatus::source_missing);
        QVERIFY(controller.take_reverbs_from_bank());
        QCOMPARE(desk.project().reverb_status(*desk.project().slots[9]), ReverbStatus::matching);
    }

    void bank_import_dialog_previews_the_result() {
        const auto source = storage::read_import_source(fixture("documented_bank.syx"));
        QVERIFY(source.has_value());
        BankEditor editor(BankProject::from_bank(d50::testing::documented_bank(), "x"));
        QVERIFY(editor.clear({0, 1}).has_value());
        BankImportDialog dialog(source.value(), editor, 0);
        auto* accept = dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        auto* table = dialog.findChild<QTableWidget*>();
        auto* mode = dialog.findChild<QComboBox*>();
        QVERIFY(!accept->isEnabled());
        QVERIFY(!dialog.choice().take_reverbs);
        table->selectRow(7);
        QVERIFY(accept->isEnabled());
        table->selectAll();
        QVERIFY(!accept->isEnabled());  // 64 patches do not fit into two free slots
        mode->setCurrentIndex(1);
        QVERIFY(accept->isEnabled());
        QCOMPARE(dialog.choice().source_slots.size(), 64U);
        QCOMPARE(dialog.choice().mode, InsertMode::replace);
    }

    void name_dialog_accepts_only_storable_names() {
        NameDialog dialog(u"INIT SAW"_s);
        auto* edit = dialog.findChild<QLineEdit*>();
        auto* accept = dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        QVERIFY(accept->isEnabled());
        edit->setText(u"Größe"_s);
        QVERIFY(!accept->isEnabled());
        edit->setText(QString(19, u'A'));
        QVERIFY(!accept->isEnabled());
        edit->setText(QString(18, u'A'));
        QVERIFY(accept->isEnabled());
    }

    void received_bank_never_replaces_newer_edits_silently() {
        Desk desk(false);
        auto& controller = desk.window->controller();
        const auto bank = d50::testing::documented_bank();
        const auto revision = controller.editor().revision();
        QVERIFY(controller.initialize({0}));
        const auto edited = desk.project();
        QVERIFY(!controller.adopt_received_bank(bank, revision));
        QVERIFY(desk.project() == edited);
        desk.prompts->save_choice = SaveChoice::discard;
        QVERIFY(controller.adopt_received_bank(bank, controller.editor().revision()));
        QCOMPARE(desk.project().occupied_count(), 64U);
        QVERIFY(controller.undo());
        QVERIFY(desk.project() == edited);
    }

    void no_transport_is_touched_without_a_request() {
        Desk desk;
        QCOMPARE(desk.wire->created.load(), 0);
        QVERIFY(!desk.action(u"Bank vom D-50 empfangen"_s)->isEnabled());
        QVERIFY(!desk.action(u"Bank an den D-50 senden…"_s)->isEnabled());
        QVERIFY(!desk.window->midi().receive_bank());
        QVERIFY(!desk.window->midi().preview(0, std::chrono::milliseconds(20)));
        QCOMPARE(desk.wire->created.load(), 0);
        QCOMPARE(desk.prompts->errors.size(), 2);
    }

    void ports_are_listed_but_never_chosen_for_the_user() {
        Desk desk;
        QSettings().clear();
        auto& midi = desk.window->midi();
        QVERIFY(midi.find_routes(std::nullopt));
        desk.wait_for_midi();
        QCOMPARE(midi.endpoints().size(), 2U);
        QVERIFY(!midi.receive_route() && !midi.transmit_route());
        for (const auto* box : desk.window->findChild<MidiPanel*>()->findChildren<QComboBox*>()) {
            if (box->accessibleName() != u"MIDI-System"_s) QCOMPARE(box->currentIndex(), -1);
        }
        QCOMPARE(desk.wire->opened.load(), 0);
    }

    void a_stored_port_is_reused_only_if_it_is_exactly_the_same() {
        QSettings().clear();
        {
            Desk desk;
            desk.connect_midi();
        }
        Desk same;
        QVERIFY(same.window->midi().find_routes(std::nullopt));
        same.wait_for_midi();
        QVERIFY(same.window->midi().receive_route() && same.window->midi().transmit_route());

        Desk changed;
        auto& renamed = std::get<taureon::midi::WinmmRouteIdentity>(changed.wire->endpoints[0].identity.native);
        renamed.port_name = "Another port";
        changed.wire->endpoints.push_back(changed.wire->endpoints[1]);  // two identical outputs
        QVERIFY(changed.window->midi().find_routes(std::nullopt));
        changed.wait_for_midi();
        QVERIFY(!changed.window->midi().receive_route());
        QVERIFY(!changed.window->midi().transmit_route());
        QVERIFY(!changed.window->midi().is_unique(changed.wire->endpoints[1]));
    }

    void sending_needs_the_final_confirmation() {
        Desk desk;
        desk.connect_midi();
        QVERIFY(desk.action(u"Bank an den D-50 senden…"_s)->isEnabled());
        QVERIFY(!desk.window->midi().send_bank());
        QCOMPARE(desk.prompts->send_questions, 1);
        QCOMPARE(desk.wire->opened.load(), 0);

        QCOMPARE(desk.prompts->send_target.transmit_port, u"Simulated D-50"_s);
        desk.prompts->accept = true;
        QVERIFY(desk.window->midi().send_bank());
        QVERIFY(desk.window->midi().busy());
        QVERIFY(!desk.action(u"Bank an den D-50 senden…"_s)->isEnabled());
        QVERIFY(!desk.window->midi().send_bank());  // also refused without the menu
        // Edits during the transfer do not reach the snapshot.
        QVERIFY(desk.window->controller().clear({0}));
        desk.wait_for_midi();
        QVERIFY(desk.wire->device.memory == d50::testing::documented_bank().payload());
        QCOMPARE(desk.wire->opened.load(), desk.wire->closed.load());
    }

    void a_failed_send_warns_about_the_device_memory() {
        Desk desk;
        desk.connect_midi();
        desk.prompts->accept = true;
        desk.wire->device.scripted[40] = {desk.wire->device.control(0x4F)};
        QVERIFY(desk.window->midi().send_bank());
        desk.wait_for_midi();
        QCOMPARE(desk.prompts->errors.size(), 1);
        QVERIFY(desk.prompts->errors.back().contains(u"teilweise überschrieben"_s));
    }

    void banks_with_undocumented_values_are_not_sent() {
        Desk desk(false);
        desk.connect_midi();
        desk.prompts->accept = true;
        QVERIFY(desk.window->controller().adopt_received_bank(d50::testing::legacy_golden_bank(),
                                                              desk.window->controller().editor().revision()));
        QVERIFY(!desk.window->midi().send_bank());
        QVERIFY(!desk.window->midi().preview(0, std::chrono::milliseconds(20)));
        QCOMPARE(desk.prompts->send_questions, 0);
        QCOMPARE(desk.wire->opened.load(), 0);
    }

    void a_received_bank_waits_for_the_user() {
        Desk desk(false);
        desk.connect_midi();
        QVERIFY(desk.window->controller().initialize({0}));
        const auto before = desk.project();
        desk.wire->device.memory = d50::testing::documented_bank().payload();
        const auto dump = [&desk] {
            desk.wire->clock->schedule(std::chrono::seconds(5),
                                       [wire = desk.wire] { wire->deliver(wire->device.start_dump()); });
            return desk.window->midi().receive_bank();
        };
        QVERIFY(dump());
        desk.wait_for_midi();
        auto& midi = desk.window->midi();
        QVERIFY(midi.has_received_bank());
        QVERIFY(desk.project() == before);

        // Neither a new job nor closing the window may lose it silently.
        QVERIFY(!midi.receive_bank());
        QVERIFY(!desk.window->close());
        QVERIFY(midi.has_received_bank());

        // Agreeing to drop it counts only if the window really closes.
        desk.prompts->accept = true;
        desk.prompts->save_choice = SaveChoice::cancel;
        QVERIFY(!desk.window->close());
        QVERIFY(midi.has_received_bank());

        // The working bank has unsaved changes: cancelling keeps both banks.
        QVERIFY(!midi.adopt_received_bank());
        QVERIFY(midi.has_received_bank());
        QVERIFY(desk.project() == before);

        desk.prompts->save_choice = SaveChoice::discard;
        QVERIFY(midi.adopt_received_bank());
        QVERIFY(!midi.has_received_bank());
        QCOMPARE(desk.project().occupied_count(), 64U);
        QVERIFY(desk.window->controller().undo());
        QVERIFY(desk.project() == before);
    }

    void adopting_a_bank_detaches_the_open_project_file() {
        QTemporaryDir folder;
        Desk desk;
        auto& controller = desk.window->controller();
        desk.prompts->save_path = folder.filePath(u"alt.d50proj"_s);
        QVERIFY(controller.save());
        QVERIFY(controller.adopt_received_bank(d50::testing::documented_bank(), controller.editor().revision()));
        desk.prompts->save_path.clear();
        QVERIFY(!controller.save());  // asks for a file instead of overwriting alt.d50proj
    }

    // Edits made before the dump started are as unsaved as later ones.
    void adopting_asks_for_unsaved_changes() {
        QTemporaryDir folder;
        Desk desk;
        auto& controller = desk.window->controller();
        const auto old_path = folder.filePath(u"A.d50proj"_s);
        const auto new_path = folder.filePath(u"B.d50proj"_s);
        desk.prompts->save_path = old_path;
        QVERIFY(controller.save());
        desk.connect_midi();
        QVERIFY(controller.update_metadata({0}, {.notes = "ungespeichert"}));
        const auto edited = desk.project();

        auto& midi = desk.window->midi();
        const auto dump = [&desk, &midi] {
            desk.wire->clock->schedule(std::chrono::seconds(5),
                                       [wire = desk.wire] { wire->deliver(wire->device.start_dump()); });
            if (!midi.receive_bank()) throw std::runtime_error("receiving did not start");
            desk.wait_for_midi();
        };
        desk.wire->device.memory = d50::testing::documented_bank().payload();
        dump();
        QVERIFY(midi.has_received_bank());

        QVERIFY(!midi.adopt_received_bank());  // cancel
        QCOMPARE(desk.prompts->save_questions, 1);
        QVERIFY(midi.has_received_bank());
        QVERIFY(desk.project() == edited);

        desk.prompts->save_choice = SaveChoice::save;
        desk.prompts->save_path = new_path;
        QVERIFY(midi.adopt_received_bank());
        QVERIFY(desk.project() != edited);
        QVERIFY(controller.save());
        const auto stored = [](const QString& path) {
            storage::ProjectDocument document;
            if (!document.open(path)) throw std::runtime_error("saved project did not open");
            return document.project();
        };
        QVERIFY(stored(old_path) == edited);
        QVERIFY(stored(new_path) == desk.project());

        // Discarding is a decision too; undo still brings the changes back as unsaved.
        QVERIFY(controller.update_metadata({1}, {.notes = "verworfen"}));
        const auto discarded = desk.project();
        dump();
        desk.prompts->save_choice = SaveChoice::discard;
        QVERIFY(midi.adopt_received_bank());
        QCOMPARE(desk.prompts->save_questions, 3);
        QVERIFY(controller.undo());
        QVERIFY(desk.project() == discarded);
        QVERIFY(controller.editor().is_dirty());
    }

    void a_failed_save_keeps_the_received_bank() {
        QTemporaryDir folder;
        Desk desk;
        auto& controller = desk.window->controller();
        QVERIFY(controller.clear({0}));
        const auto edited = desk.project();
        desk.prompts->save_choice = SaveChoice::save;
        desk.prompts->save_path = folder.path();  // a folder cannot be written as a file
        QVERIFY(!controller.adopt_received_bank(d50::testing::documented_bank(), controller.editor().revision()));
        QVERIFY(desk.project() == edited);
    }

    void saving_over_a_legacy_project_names_the_backup() {
        QTemporaryDir folder;
        const auto path = folder.filePath(u"alt.d50proj"_s);
        QVERIFY(QFile::copy(fixture("project_v0_2_1.d50proj"), path));
        Desk desk(false);
        auto& controller = desk.window->controller();
        QVERIFY(controller.open_path(path));
        QString shown;
        connect(&controller, &BankController::message, this, [&shown](const QString& text) { shown = text; });
        desk.prompts->save_path = path;
        QVERIFY(controller.save_as());
        QVERIFY2(shown.contains(u"alt.backup.d50proj"_s), qPrintable(shown));
    }

    void closing_waits_for_a_running_transfer() {
        Desk desk;
        desk.connect_midi();
        desk.wire->device.answers = false;
        desk.prompts->accept = true;
        QVERIFY(desk.window->midi().send_bank());
        QVERIFY(!desk.window->close());
        QCOMPARE(desk.prompts->notes.size(), 1);
        desk.wait_for_midi();
        QVERIFY(desk.window->close());
    }

    void the_log_names_no_ports_or_folders() {
        Desk desk;
        desk.connect_midi();
        desk.prompts->accept = true;
        QVERIFY(desk.window->midi().send_bank());
        desk.wait_for_midi();
        const auto report = desk.window->findChild<DiagnosticsPanel*>()->report();
        QVERIFY(report.contains(u"Port geöffnet"_s));
        QVERIFY(!report.contains(u"Simulated D-50"_s));
        QVERIFY(!report.contains(QDir::homePath()));
        QVERIFY(!report.contains(u"fixtures"_s));
    }

    void the_send_dialog_demands_every_condition() {
        BankSendDialog dialog({u"Bank"_s, u"00h"_s, u"Eingang"_s, u"Ausgang"_s});
        const auto boxes = dialog.findChildren<QCheckBox*>();
        QCOMPARE(boxes.size(), 3);
        QPushButton* send = nullptr;
        for (auto* button : dialog.findChildren<QPushButton*>()) {
            if (button->text().contains(u"überschreiben"_s)) send = button;
        }
        QVERIFY(send != nullptr && !send->isDefault());
        for (auto* box : boxes) {
            QVERIFY(!send->isEnabled());
            box->setChecked(true);
        }
        QVERIFY(send->isEnabled());
        boxes[1]->setChecked(false);
        QVERIFY(!send->isEnabled());
    }

    void text_colours_are_readable() {
        for (const auto& surface : {theme::panel, theme::card, theme::selection}) {
            QVERIFY(contrast(theme::text, surface) >= 4.5);
            for (const auto& colour : {theme::gold, theme::green, theme::red, theme::muted}) {
                // Large status marks need 3:1, small text on the normal surfaces 4.5:1.
                QVERIFY(contrast(colour, surface) >= (surface == theme::selection ? 3.0 : 4.5));
            }
        }
        QVERIFY(contrast(theme::ink, theme::gold) >= 4.5);
    }

    void reverb_states_differ_without_colour() {
        QSet<QString> labels;
        for (const auto status : {ReverbStatus::fixed, ReverbStatus::matching, ReverbStatus::accepted,
                                  ReverbStatus::source_missing, ReverbStatus::conflict}) {
            const auto shown = present(status);
            QVERIFY(!shown.explanation.isEmpty());
            labels.insert(shown.marker + u'|' + shown.label);
        }
        QCOMPARE(labels.size(), 5);
    }

    // Cells must show name and status at every supported font scale.
    void matrix_cells_fit_their_text_at_every_scale_data() {
        QTest::addColumn<double>("scale");
        for (const double scale : {1.0, 1.25, 1.5, 2.0}) {
            QTest::addRow("%d %%", static_cast<int>(scale * 100)) << scale;
        }
    }

    void matrix_cells_fit_their_text_at_every_scale() {
        QFETCH(double, scale);
        const auto normal = QApplication::font();
        auto scaled = normal;
        scaled.setPointSizeF(normal.pointSizeF() * scale);
        QApplication::setFont(scaled);
        {
            Desk desk;
            desk.window->resize(desk.window->minimumSizeHint());
            QTest::qWait(0);
            const auto cell = desk.view().visualRect(desk.view().table().index_of(0)).size();
            const QFontMetrics metrics(desk.view().font());
            QVERIFY2(cell.height() >= metrics.height() * 2 + metrics.height() * 8 / 10, "cell too low");
            QVERIFY2(cell.width() >= metrics.horizontalAdvance(u"1-1 R32 ‼"_s), "cell too narrow");
        }
        QApplication::setFont(normal);
    }

    // Set D50_SCREENSHOT_DIR to keep pictures of the synthetic test bank.
    void renders_the_main_window() {
        Desk desk;
        desk.window->resize(1400, 860);
        QVERIFY(desk.window->controller().clear({12, 13}));
        QVERIFY(desk.window->controller().update_metadata({22, 23, 24}, {.category = "Flächen", .rating = 5}));
        desk.view().select_slots({22});
        QTest::qWait(0);
        const auto picture = desk.window->grab();
        QVERIFY(!picture.isNull());
        const auto folder = qEnvironmentVariable("D50_SCREENSHOT_DIR");
        if (!folder.isEmpty()) QVERIFY(picture.save(QDir(folder).filePath(u"main_window.png"_s)));

        desk.connect_midi();
        auto* tabs = desk.window->findChild<QTabWidget*>();
        tabs->setCurrentIndex(1);
        QTest::qWait(0);
        if (!folder.isEmpty()) QVERIFY(desk.window->grab().save(QDir(folder).filePath(u"midi.png"_s)));
    }

private:
    QTemporaryDir settings_;
};

QTEST_MAIN(UiTests)
#include "ui_tests.moc"
