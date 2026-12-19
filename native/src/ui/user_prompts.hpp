#pragma once

#include "application/bank_editor.hpp"
#include "storage/project_document.hpp"

#include <QString>
#include <QStringList>

#include <optional>

namespace d50::ui {

enum class SaveChoice { save, discard, cancel };

struct BankImportChoice {
    application::SlotList source_slots;
    application::InsertMode mode{application::InsertMode::free_slots};
    bool take_reverbs{};
};

// Every question a workflow may ask. Workflows depend on this interface, so tests can
// answer deterministically and no workflow opens a modal dialog on its own.
struct BankSendTarget {
    QString bank;
    QString device;
    QString receive_port;
    QString transmit_port;
};

class UserPrompts {
public:
    virtual ~UserPrompts() = default;

    [[nodiscard]] virtual SaveChoice ask_save_changes(const QString& document) = 0;
    // `accept` names the action; the safe answer is always the default button.
    [[nodiscard]] virtual bool confirm(const QString& title, const QString& message, const QString& accept) = 0;
    [[nodiscard]] virtual std::optional<QString> ask_text(const QString& title, const QString& label,
                                                          const QString& initial) = 0;
    // The user must confirm backup, device state and connection one by one.
    [[nodiscard]] virtual bool confirm_bank_send(const BankSendTarget& target) = 0;
    // Validates while typing; only valid D-50 names are returned.
    [[nodiscard]] virtual std::optional<QString> ask_patch_name(const QString& initial) = 0;

    // Empty results mean that the user cancelled.
    [[nodiscard]] virtual QString open_file(const QString& title, const QString& filter) = 0;
    [[nodiscard]] virtual QStringList open_files(const QString& title, const QString& filter) = 0;
    // The dialog has already confirmed overwriting an existing file.
    [[nodiscard]] virtual QString save_file(const QString& title, const QString& suggestion,
                                            const QString& filter) = 0;
    [[nodiscard]] virtual QString choose_directory(const QString& title) = 0;

    [[nodiscard]] virtual std::optional<BankImportChoice> choose_bank_patches(const storage::ImportSource& source,
                                                                              const application::BankEditor& editor,
                                                                              std::size_t start) = 0;

    virtual void show_error(const QString& title, const QString& message) = 0;
    virtual void show_information(const QString& title, const QString& message) = 0;
};

}  // namespace d50::ui
