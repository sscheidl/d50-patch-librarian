#pragma once

#include "ui/user_prompts.hpp"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace d50::ui {

// Accepts only names the D-50 can store and says why another name is refused.
class NameDialog final : public QDialog {
    Q_OBJECT

public:
    explicit NameDialog(const QString& initial, QWidget* parent = nullptr);

    [[nodiscard]] QString name() const;

private:
    void validate();

    QLineEdit* edit_;
    QLabel* hint_;
    QPushButton* accept_;
};

// Choice of patches, target mode and reverbs. The preview runs the real insertion on a
// copy of the working bank, so it cannot disagree with the result.
class BankImportDialog final : public QDialog {
    Q_OBJECT

public:
    BankImportDialog(const storage::ImportSource& source, const application::BankEditor& editor, std::size_t start,
                     QWidget* parent = nullptr);

    [[nodiscard]] BankImportChoice choice() const;

private:
    void update_preview();

    const storage::ImportSource& source_;
    const application::BankEditor& editor_;
    std::size_t start_;
    QTableWidget* table_;
    QComboBox* mode_;
    QCheckBox* reverbs_;
    QLabel* preview_;
    QPushButton* accept_;
};

// Last step before the D-50 memory is overwritten. Every precondition is ticked by hand.
class BankSendDialog final : public QDialog {
    Q_OBJECT

public:
    BankSendDialog(const QString& bank, const QString& device, QWidget* parent = nullptr);
};

class DialogPrompts final : public UserPrompts {
public:
    explicit DialogPrompts(QWidget& parent) : parent_(parent) {}

    [[nodiscard]] SaveChoice ask_save_changes(const QString& document) override;
    [[nodiscard]] bool confirm(const QString& title, const QString& message, const QString& accept) override;
    [[nodiscard]] bool confirm_bank_send(const QString& bank, const QString& device) override;
    [[nodiscard]] std::optional<QString> ask_text(const QString& title, const QString& label,
                                                  const QString& initial) override;
    [[nodiscard]] std::optional<QString> ask_patch_name(const QString& initial) override;
    [[nodiscard]] QString open_file(const QString& title, const QString& filter) override;
    [[nodiscard]] QStringList open_files(const QString& title, const QString& filter) override;
    [[nodiscard]] QString save_file(const QString& title, const QString& suggestion, const QString& filter) override;
    [[nodiscard]] QString choose_directory(const QString& title) override;
    [[nodiscard]] std::optional<BankImportChoice> choose_bank_patches(const storage::ImportSource& source,
                                                                      const application::BankEditor& editor,
                                                                      std::size_t start) override;
    void show_error(const QString& title, const QString& message) override;
    void show_information(const QString& title, const QString& message) override;

private:
    QWidget& parent_;
    QString directory_;  // last used folder of this session, never stored
};

}  // namespace d50::ui
