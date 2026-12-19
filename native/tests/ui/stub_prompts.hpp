#pragma once

#include "ui/user_prompts.hpp"

#include <utility>

namespace d50::testing {

// Deterministic answers and a record of every question. The defaults are the safe
// choices: cancel, refuse, no file.
class StubPrompts final : public ui::UserPrompts {
public:
    ui::SaveChoice save_choice{ui::SaveChoice::cancel};
    bool accept{};
    std::optional<QString> text_answer;
    QString open_path;
    QStringList open_paths;
    QString save_path;
    QString directory;
    std::optional<ui::BankImportChoice> import_choice;

    int save_questions{};
    int send_questions{};
    ui::BankSendTarget send_target;
    QStringList questions;
    QStringList errors;
    QStringList notes;

    ui::SaveChoice ask_save_changes(const QString&) override {
        ++save_questions;
        return save_choice;
    }
    bool confirm(const QString&, const QString& message, const QString&) override {
        questions.append(message);
        return accept;
    }
    bool confirm_bank_send(const ui::BankSendTarget& target) override {
        send_target = target;
        ++send_questions;
        return accept;
    }
    std::optional<QString> ask_text(const QString&, const QString&, const QString&) override { return text_answer; }
    std::optional<QString> ask_patch_name(const QString&) override { return text_answer; }
    QString open_file(const QString&, const QString&) override { return open_path; }
    QStringList open_files(const QString&, const QString&) override { return open_paths; }
    QString save_file(const QString&, const QString&, const QString&) override { return save_path; }
    QString choose_directory(const QString&) override { return directory; }
    std::optional<ui::BankImportChoice> choose_bank_patches(const storage::ImportSource&,
                                                            const application::BankEditor&, std::size_t) override {
        return import_choice;
    }
    void show_error(const QString&, const QString& message) override { errors.append(message); }
    void show_information(const QString&, const QString& message) override { notes.append(message); }
};

}  // namespace d50::testing
