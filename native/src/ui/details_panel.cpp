#include "ui/details_panel.hpp"

#include "ui/presentation.hpp"

#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTextDocument>
#include <QVBoxLayout>

#include <algorithm>

namespace d50::ui {
namespace {

using application::BankProject;
using application::PatchSlot;
using application::SlotList;

constexpr int hash_digits_shown = 16;

// The common value of a selection, or nothing if it differs.
template <typename Member>
std::optional<std::remove_cvref_t<std::invoke_result_t<Member, const PatchSlot&>>> common_value(
    const BankProject& project, const SlotList& slots, const Member member) {
    if (slots.empty()) return std::nullopt;
    const auto& first = std::invoke(member, *project.slots[slots.front()]);
    const bool same = std::all_of(slots.begin(), slots.end(), [&](const std::size_t slot) {
        return std::invoke(member, *project.slots[slot]) == first;
    });
    if (!same) return std::nullopt;
    return first;
}

QLabel* text_label(QWidget* parent) {
    auto* label = new QLabel(parent);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return label;
}

}  // namespace

DetailsPanel::DetailsPanel(QWidget* parent)
    : QWidget(parent),
      title_(text_label(this)),
      facts_(text_label(this)),
      reverb_(text_label(this)),
      category_(new QLineEdit(this)),
      rating_(new QComboBox(this)),
      notes_(new QPlainTextEdit(this)),
      apply_(new QPushButton(tr("Details übernehmen"), this)) {
    auto font = title_->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() * 1.2);
    title_->setFont(font);
    category_->setMaxLength(100);
    for (int rating = application::minimum_rating; rating <= application::maximum_rating; ++rating) {
        rating_->addItem(rating_text(rating), rating);
    }
    rating_->setPlaceholderText(tr("(verschieden)"));
    notes_->setTabChangesFocus(true);
    category_->setAccessibleName(tr("Kategorie"));
    rating_->setAccessibleName(tr("Bewertung"));
    notes_->setAccessibleName(tr("Notizen"));

    auto* form = new QFormLayout;
    form->addRow(tr("Kategorie:"), category_);
    form->addRow(tr("Bewertung:"), rating_);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(title_);
    layout->addWidget(facts_);
    layout->addWidget(reverb_);
    layout->addLayout(form);
    layout->addWidget(new QLabel(tr("Notizen:"), this));
    layout->addWidget(notes_, 1);
    layout->addWidget(apply_);

    connect(category_, &QLineEdit::textEdited, this, &DetailsPanel::update_apply_button);
    connect(category_, &QLineEdit::returnPressed, this, &DetailsPanel::commit);
    connect(rating_, &QComboBox::activated, this, [this] {
        rating_edited_ = true;
        update_apply_button();
    });
    connect(notes_, &QPlainTextEdit::textChanged, this, &DetailsPanel::update_apply_button);
    connect(apply_, &QPushButton::clicked, this, &DetailsPanel::commit);
    show_slots({}, {});
}

void DetailsPanel::show_slots(const BankProject& project, const SlotList& selection) {
    slots_.clear();
    for (const auto slot : selection) {
        if (project.slots[slot]) slots_.push_back(slot);
    }
    if (selection.size() > 1) {
        title_->setText(tr("%1 Slots ausgewählt, %2 belegt").arg(selection.size()).arg(slots_.size()));
    } else if (selection.size() == 1) {
        const auto label = slot_text(selection.front());
        title_->setText(slots_.empty() ? tr("%1  leer").arg(label)
                                       : tr("%1  %2").arg(label, text(project.slots[slots_.front()]->patch.name())));
    } else {
        title_->setText(tr("Kein Slot ausgewählt"));
    }
    show_facts(project);

    const auto category = common_value(project, slots_, &PatchSlot::category);
    const auto rating = common_value(project, slots_, &PatchSlot::rating);
    const auto notes = common_value(project, slots_, &PatchSlot::notes);
    const bool mixed = slots_.size() > 1;
    category_->setText(text(category.value_or("")));
    category_->setModified(false);
    category_->setPlaceholderText(mixed && !category ? tr("(verschieden)") : QString());
    rating_->setCurrentIndex(rating ? rating_->findData(*rating) : -1);
    rating_edited_ = false;
    {
        const QSignalBlocker blocker(notes_);
        notes_->setPlainText(text(notes.value_or("")));
        notes_->document()->setModified(false);
    }
    notes_->setPlaceholderText(mixed && !notes ? tr("(verschieden)") : QString());
    for (QWidget* field : {static_cast<QWidget*>(category_), static_cast<QWidget*>(rating_),
                           static_cast<QWidget*>(notes_)}) {
        field->setEnabled(!slots_.empty());
    }
    update_apply_button();
}

void DetailsPanel::show_facts(const BankProject& project) {
    facts_->setVisible(slots_.size() == 1);
    reverb_->setVisible(slots_.size() == 1);
    if (slots_.size() != 1) return;

    const auto& slot = *project.slots[slots_.front()];
    const auto& patch = slot.patch;
    const auto unknown = tr("unbekannt");
    auto origin = slot.origin.bank.empty() ? unknown : text(slot.origin.bank);
    if (slot.origin.slot) origin += tr(", Slot %1").arg(slot_text(*slot.origin.slot));
    QStringList facts{
        tr("Upper Tone: %1").arg(text(patch.upper_tone_name())),
        tr("Lower Tone: %1").arg(text(patch.lower_tone_name())),
        tr("Key Mode: %1").arg(key_mode_name(patch.key_mode())),
        tr("Quelle: %1").arg(origin),
        tr("SHA-256: %1…").arg(text(patch.sha256().substr(0, hash_digits_shown))),
    };
    const auto issues = check_parameters(patch);
    if (!issues.empty()) {
        facts.append(tr("Achtung: %1 Werte außerhalb der dokumentierten Bereiche, zuerst %2. "
                        "Der Patch lässt sich bearbeiten und exportieren, aber nicht senden.")
                         .arg(issues.size())
                         .arg(text(issues.front().describe())));
    }
    facts_->setText(facts.join(u'\n'));

    const auto status = present(project.reverb_status(slot));
    const auto marker = status.marker.isEmpty() ? QString() : status.marker + u' ';
    reverb_->setText(tr("Reverb %1: %2%3\n%4")
                         .arg(patch.reverb_type())
                         .arg(marker, status.label, status.explanation));
}

void DetailsPanel::update_apply_button() {
    apply_->setEnabled(!slots_.empty() &&
                       (category_->isModified() || rating_edited_ || notes_->document()->isModified()));
}

void DetailsPanel::commit() {
    if (!apply_->isEnabled()) return;
    application::MetadataChange change;
    if (category_->isModified()) change.category = category_->text().trimmed().toStdString();
    if (rating_edited_) change.rating = rating_->currentData().toInt();
    if (notes_->document()->isModified()) change.notes = notes_->toPlainText().toStdString();
    // Receivers refresh this panel, so it must look unedited before the signal.
    category_->setModified(false);
    rating_edited_ = false;
    {
        const QSignalBlocker blocker(notes_);
        notes_->document()->setModified(false);
    }
    update_apply_button();
    const auto slots = slots_;
    Q_EMIT metadata_edited(slots, change);
}

}  // namespace d50::ui
