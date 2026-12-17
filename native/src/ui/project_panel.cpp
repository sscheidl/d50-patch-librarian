#include "ui/project_panel.hpp"

#include "ui/presentation.hpp"

#include <QAction>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QToolButton>
#include <QVBoxLayout>

namespace d50::ui {

ProjectPanel::ProjectPanel(QWidget* parent)
    : QWidget(parent),
      layout_(new QVBoxLayout(this)),
      label_(new QLineEdit(this)),
      device_(new QComboBox(this)),
      summary_(new QLabel(this)) {
    label_->setMaxLength(100);
    label_->setAccessibleName(tr("Bankname"));
    device_->setAccessibleName(tr("Device ID"));
    device_->setToolTip(tr("Muss mit dem Basic Channel am D-50 übereinstimmen: Basic Channel 1 = 00h."));
    for (int value = 0; value <= DeviceId::maximum; ++value) device_->addItem(device_text(*DeviceId::from(value)));
    summary_->setWordWrap(true);
    summary_->setTextFormat(Qt::PlainText);

    auto* group = new QGroupBox(tr("Arbeitsbank"), this);
    auto* form = new QFormLayout(group);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->addRow(tr("Name:"), label_);
    form->addRow(tr("Device ID:"), device_);
    form->addRow(summary_);
    layout_->addWidget(group);
    layout_->addStretch(1);

    connect(label_, &QLineEdit::editingFinished, this, &ProjectPanel::commit);
    connect(device_, &QComboBox::activated, this,
            [this](const int index) { Q_EMIT device_selected(*DeviceId::from(index)); });
}

void ProjectPanel::add_group(const QString& title, const QList<QAction*>& actions) {
    auto* group = new QGroupBox(title, this);
    auto* column = new QVBoxLayout(group);
    for (auto* action : actions) {
        auto* button = new QToolButton(group);
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setFocusPolicy(Qt::StrongFocus);
        column->addWidget(button);
    }
    layout_->insertWidget(layout_->count() - 1, group);
}

void ProjectPanel::commit() {
    if (!label_->isModified()) return;
    label_->setModified(false);
    Q_EMIT label_edited(label_->text());
}

void ProjectPanel::show_project(const application::BankProject& project) {
    if (!label_->isModified()) label_->setText(text(project.label));
    device_->setCurrentIndex(project.device_id.value());

    const auto review = application::review_bank(project);
    QStringList lines{
        tr("%1 von %2 Slots belegt").arg(project.occupied_count()).arg(patch_count),
        review.missing_reverbs.empty() ? tr("✓ Reverbs 17–32 vollständig")
                                       : tr("✗ %1 von 16 Reverbs fehlen").arg(review.missing_reverbs.size()),
    };
    if (!review.conflicting_reverb_slots.empty()) {
        lines.append(tr("‼ Reverbkonflikt: %1 Patches").arg(review.conflicting_reverb_slots.size()));
    }
    if (!review.unknown_reverb_slots.empty()) {
        lines.append(tr("? Original-Reverb unbekannt: %1 Patches").arg(review.unknown_reverb_slots.size()));
    }
    if (review.has_parameter_issues()) {
        lines.append(tr("✗ %1 Werte außerhalb der dokumentierten Bereiche")
                         .arg(review.patch_issues.size() + review.reverb_issues.size()));
    }
    if (!project.source_name.empty()) lines.append(tr("Quelle: %1").arg(text(project.source_name)));
    summary_->setText(lines.join(u'\n'));
}

}  // namespace d50::ui
