#pragma once

#include "application/bank_editor.hpp"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

namespace d50::ui {

// Facts and editable metadata of the selected slots. Unsaved input is never dropped:
// commit() hands it over before the selection or the document changes.
class DetailsPanel final : public QWidget {
    Q_OBJECT

public:
    explicit DetailsPanel(QWidget* parent = nullptr);

    void show_slots(const application::BankProject& project, const application::SlotList& selection);
    void commit();

Q_SIGNALS:
    void metadata_edited(const d50::application::SlotList& slots, const d50::application::MetadataChange& change);

private:
    void show_facts(const application::BankProject& project);
    void update_apply_button();

    application::SlotList slots_;  // occupied slots of the selection
    QLabel* title_;
    QLabel* facts_;
    QLabel* reverb_;
    QLineEdit* category_;
    QComboBox* rating_;
    QPlainTextEdit* notes_;
    QPushButton* apply_;
    bool rating_edited_{};
};

}  // namespace d50::ui
