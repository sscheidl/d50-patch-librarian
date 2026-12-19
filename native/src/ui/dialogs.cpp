#include "ui/dialogs.hpp"

#include "application/bank_release.hpp"
#include "ui/presentation.hpp"

#include <d50/charset.hpp>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace d50::ui {
namespace {

using application::InsertMode;
using application::SlotList;

QString tr_dialog(const char* source) { return QCoreApplication::translate("d50::ui::DialogPrompts", source); }

}  // namespace

NameDialog::NameDialog(const QString& initial, QWidget* parent)
    : QDialog(parent), edit_(new QLineEdit(initial, this)), hint_(new QLabel(this)) {
    setWindowTitle(tr("Patch umbenennen"));
    edit_->setAccessibleName(tr("Patchname"));
    edit_->selectAll();
    hint_->setWordWrap(true);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    accept_ = buttons->button(QDialogButtonBox::Ok);
    accept_->setText(tr("Umbenennen"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Abbrechen"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Neuer Name (höchstens %1 Zeichen):").arg(patch_name_length), this));
    layout->addWidget(edit_);
    layout->addWidget(hint_);
    layout->addWidget(buttons);
    setMinimumWidth(fontMetrics().averageCharWidth() * 60);

    connect(edit_, &QLineEdit::textChanged, this, &NameDialog::validate);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    validate();
}

QString NameDialog::name() const { return edit_->text(); }

void NameDialog::validate() {
    const auto status = validate_name(name().toStdString(), patch_name_length, tr("Patchname").toStdString());
    accept_->setEnabled(status.has_value());
    hint_->setText(status ? tr("%1 von %2 Zeichen").arg(name().size()).arg(patch_name_length) : text(status.error()));
}

BankImportDialog::BankImportDialog(const storage::ImportSource& source, const application::BankEditor& editor,
                                   const std::size_t start, QWidget* parent)
    : QDialog(parent),
      source_(source),
      editor_(editor),
      start_(start),
      table_(new QTableWidget(static_cast<int>(source.patches.size()), 5, this)),
      mode_(new QComboBox(this)),
      reverbs_(new QCheckBox(tr("Reverbs 17–32 dieser Bank übernehmen (ersetzt alle 16)"), this)),
      preview_(new QLabel(this)) {
    setWindowTitle(tr("Patches aus %1 importieren").arg(source.name));

    table_->setHorizontalHeaderLabels(
        {tr("Slot"), tr("Patch"), tr("Upper Tone"), tr("Lower Tone"), tr("Reverb")});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setTabKeyNavigation(false);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->setAccessibleName(tr("Patches der Quellbank"));
    for (int row = 0; row < table_->rowCount(); ++row) {
        const auto& patch = source.patches[static_cast<std::size_t>(row)].patch;
        const QStringList cells{slot_text(static_cast<std::size_t>(row)), text(patch.name()),
                                text(patch.upper_tone_name()), text(patch.lower_tone_name()),
                                QString::number(patch.reverb_type())};
        for (int column = 0; column < cells.size(); ++column) {
            table_->setItem(row, column, new QTableWidgetItem(cells[column]));  // owned by the table
        }
    }

    mode_->addItem(tr("In freie Slots ab %1").arg(slot_text(start)), static_cast<int>(InsertMode::free_slots));
    mode_->addItem(tr("Ab Slot %1 ersetzen").arg(slot_text(start)), static_cast<int>(InsertMode::replace));
    reverbs_->setChecked(editor.project().reverbs.empty());
    preview_->setWordWrap(true);
    preview_->setMinimumHeight(fontMetrics().lineSpacing() * 5);
    preview_->setAlignment(Qt::AlignTop | Qt::AlignLeft);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    accept_ = buttons->button(QDialogButtonBox::Ok);
    accept_->setText(tr("Importieren"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Abbrechen"));
    auto* all = buttons->addButton(tr("Alle auswählen"), QDialogButtonBox::ActionRole);

    auto* form = new QFormLayout;
    form->addRow(tr("Ziel:"), mode_);
    form->addRow(reverbs_);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Patches mit Strg oder Umschalt auswählen:"), this));
    layout->addWidget(table_, 1);
    layout->addLayout(form);
    layout->addWidget(preview_);
    layout->addWidget(buttons);
    resize(fontMetrics().averageCharWidth() * 100, fontMetrics().lineSpacing() * 36);

    connect(table_, &QTableWidget::itemSelectionChanged, this, &BankImportDialog::update_preview);
    connect(mode_, &QComboBox::currentIndexChanged, this, &BankImportDialog::update_preview);
    connect(reverbs_, &QCheckBox::toggled, this, &BankImportDialog::update_preview);
    connect(all, &QPushButton::clicked, table_, &QTableWidget::selectAll);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    update_preview();
}

BankImportChoice BankImportDialog::choice() const {
    BankImportChoice choice;
    for (const auto& index : table_->selectionModel()->selectedRows()) {
        choice.source_slots.push_back(static_cast<std::size_t>(index.row()));
    }
    std::sort(choice.source_slots.begin(), choice.source_slots.end());
    choice.mode = static_cast<InsertMode>(mode_->currentData().toInt());
    choice.take_reverbs = reverbs_->isChecked();
    return choice;
}

void BankImportDialog::update_preview() {
    const auto selected = choice();
    accept_->setEnabled(false);
    if (selected.source_slots.empty()) {
        preview_->setText(tr("Noch keine Patches ausgewählt."));
        return;
    }
    std::vector<application::ImportedPatch> patches;
    for (const auto slot : selected.source_slots) patches.push_back(source_.patches[slot]);

    const auto plan = editor_.plan_insertion(patches.size(), start_, selected.mode);
    application::BankEditor trial(editor_.project());
    const auto inserted =
        trial.insert(patches, start_, selected.mode, selected.take_reverbs ? &source_.reverbs : nullptr);
    if (!plan || !inserted) {
        preview_->setText(text(plan ? inserted.error() : plan.error()));
        return;
    }
    QStringList lines{tr("%1 Patches nach: %2").arg(patches.size()).arg(slot_list_text(inserted.value()))};
    if (!plan.value().overwritten.empty()) {
        lines.append(tr("Ersetzt werden: %1").arg(slot_list_text(plan.value().overwritten)));
    }
    const auto review = application::review_bank(trial.project());
    if (!review.conflicting_reverb_slots.empty()) {
        lines.append(tr("Danach Reverbkonflikt in: %1").arg(slot_list_text(review.conflicting_reverb_slots)));
    }
    if (!review.unknown_reverb_slots.empty()) {
        lines.append(tr("Danach Original-Reverb unbekannt in: %1").arg(slot_list_text(review.unknown_reverb_slots)));
    }
    preview_->setText(lines.join(u'\n'));
    accept_->setEnabled(true);
}

BankSendDialog::BankSendDialog(const BankSendTarget& target, QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Bank an den D-50 senden"));
    auto* layout = new QVBoxLayout(this);
    auto* warning = new QLabel(
        tr("„%1“ überschreibt im D-50 alle 64 Patches und die Reverbs 17–32. Das lässt sich im Gerät nicht "
           "rückgängig machen.\n\nDiese Funktion ist experimentell und wurde noch nicht an echter Hardware bestätigt.\n"
           "\nAusgang: %2\nEingang: %3\nDevice ID: %4")
            .arg(target.bank, target.transmit_port, target.receive_port, target.device),
        this);
    warning->setWordWrap(true);
    warning->setTextFormat(Qt::PlainText);
    layout->addWidget(warning);

    const QList<QCheckBox*> conditions{
        new QCheckBox(tr("Die Bank im D-50 ist gesichert, und die Sicherung wurde geprüft."), this),
        new QCheckBox(tr("Ausgang, Eingang und Device ID gehören zu diesem D-50."), this),
        new QCheckBox(tr("Memory Protect ist aus, und der D-50 steht auf B.Load."), this),
    };
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    auto* send = buttons->addButton(tr("Bank im D-50 überschreiben"), QDialogButtonBox::AcceptRole);
    auto* cancel = buttons->button(QDialogButtonBox::Cancel);
    cancel->setText(tr("Abbrechen"));
    cancel->setDefault(true);
    send->setAutoDefault(false);
    send->setEnabled(false);
    for (auto* condition : conditions) {
        layout->addWidget(condition);
        connect(condition, &QCheckBox::toggled, this, [conditions, send] {
            send->setEnabled(std::all_of(conditions.begin(), conditions.end(),
                                         [](const QCheckBox* box) { return box->isChecked(); }));
        });
    }
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    cancel->setFocus();
}

SaveChoice DialogPrompts::ask_save_changes(const QString& document) {
    QMessageBox box(QMessageBox::Question, tr_dialog("Ungespeicherte Änderungen"),
                    tr_dialog("„%1“ enthält ungespeicherte Änderungen. Jetzt speichern?").arg(document),
                    QMessageBox::NoButton, &parent_);
    const auto* save = box.addButton(tr_dialog("Speichern"), QMessageBox::AcceptRole);
    const auto* discard = box.addButton(tr_dialog("Verwerfen"), QMessageBox::DestructiveRole);
    auto* cancel = box.addButton(tr_dialog("Abbrechen"), QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    if (box.clickedButton() == save) return SaveChoice::save;
    if (box.clickedButton() == discard) return SaveChoice::discard;
    return SaveChoice::cancel;
}

bool DialogPrompts::confirm(const QString& title, const QString& message, const QString& accept) {
    QMessageBox box(QMessageBox::Warning, title, message, QMessageBox::NoButton, &parent_);
    box.setTextFormat(Qt::PlainText);
    const auto* accept_button = box.addButton(accept, QMessageBox::AcceptRole);
    auto* cancel = box.addButton(tr_dialog("Abbrechen"), QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.setEscapeButton(cancel);
    box.exec();
    return box.clickedButton() == accept_button;
}

bool DialogPrompts::confirm_bank_send(const BankSendTarget& target) {
    return BankSendDialog(target, &parent_).exec() == QDialog::Accepted;
}

std::optional<QString> DialogPrompts::ask_text(const QString& title, const QString& label, const QString& initial) {
    bool accepted = false;
    const auto value = QInputDialog::getText(&parent_, title, label, QLineEdit::Normal, initial, &accepted).trimmed();
    if (!accepted || value.isEmpty()) return std::nullopt;
    return value;
}

std::optional<QString> DialogPrompts::ask_patch_name(const QString& initial) {
    NameDialog dialog(initial, &parent_);
    if (dialog.exec() != QDialog::Accepted) return std::nullopt;
    return dialog.name();
}

QString DialogPrompts::open_file(const QString& title, const QString& filter) {
    const auto path = QFileDialog::getOpenFileName(&parent_, title, directory_, filter);
    if (!path.isEmpty()) directory_ = QFileInfo(path).path();
    return path;
}

QStringList DialogPrompts::open_files(const QString& title, const QString& filter) {
    const auto paths = QFileDialog::getOpenFileNames(&parent_, title, directory_, filter);
    if (!paths.isEmpty()) directory_ = QFileInfo(paths.front()).path();
    return paths;
}

QString DialogPrompts::save_file(const QString& title, const QString& suggestion, const QString& filter) {
    const auto initial = QFileInfo(suggestion).isAbsolute() || directory_.isEmpty()
                             ? suggestion
                             : directory_ + u'/' + suggestion;
    const auto path = QFileDialog::getSaveFileName(&parent_, title, initial, filter);
    if (!path.isEmpty()) directory_ = QFileInfo(path).path();
    return path;
}

QString DialogPrompts::choose_directory(const QString& title) {
    const auto path = QFileDialog::getExistingDirectory(&parent_, title, directory_);
    if (!path.isEmpty()) directory_ = path;
    return path;
}

std::optional<BankImportChoice> DialogPrompts::choose_bank_patches(const storage::ImportSource& source,
                                                                   const application::BankEditor& editor,
                                                                   const std::size_t start) {
    BankImportDialog dialog(source, editor, start, &parent_);
    if (dialog.exec() != QDialog::Accepted) return std::nullopt;
    return dialog.choice();
}

void DialogPrompts::show_error(const QString& title, const QString& message) {
    QMessageBox box(QMessageBox::Critical, title, message, QMessageBox::Ok, &parent_);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

void DialogPrompts::show_information(const QString& title, const QString& message) {
    QMessageBox box(QMessageBox::Information, title, message, QMessageBox::Ok, &parent_);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

}  // namespace d50::ui
