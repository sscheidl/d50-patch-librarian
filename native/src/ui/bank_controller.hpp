#pragma once

#include "application/bank_release.hpp"
#include "storage/project_document.hpp"
#include "ui/user_prompts.hpp"

#include <QObject>

#include <optional>

namespace d50::ui {

// File and editing workflows of the main window: asks through UserPrompts, acts on
// ProjectDocument and reports through signals. Knows no widgets.
class BankController final : public QObject {
    Q_OBJECT

public:
    explicit BankController(UserPrompts& prompts, QObject* parent = nullptr);

    [[nodiscard]] const storage::ProjectDocument& document() const noexcept { return document_; }
    [[nodiscard]] const application::BankProject& project() const noexcept { return document_.project(); }
    [[nodiscard]] const application::BankEditor& editor() const noexcept { return document_.editor(); }

    // Offers to save unsaved changes; false means the caller must not continue.
    [[nodiscard]] bool resolve_unsaved_changes();

    bool new_bank();
    bool open_dialog();
    bool open_path(const QString& path);
    bool save();
    bool save_as();

    bool export_bank();
    bool export_patches(const application::SlotList& slots);
    bool export_all_patches();

    bool import_files(std::size_t start);
    bool import_directory(std::size_t start);
    bool import_from_bank(std::size_t start);
    bool take_reverbs_from_bank();

    bool undo();
    bool redo();
    bool rename(std::size_t slot);
    bool initialize(const application::SlotList& slots);
    bool clear(const application::SlotList& slots);
    bool remove_and_close_gap(const application::SlotList& slots);
    bool move(const application::SlotList& slots, std::size_t target);
    bool sort(application::SortKey key, bool descending);
    bool copy(const application::SlotList& slots);
    bool cut(const application::SlotList& slots);
    bool paste(std::size_t start, application::InsertMode mode);
    bool duplicate(const application::SlotList& slots);
    bool accept_project_reverb(const application::SlotList& slots);
    bool update_metadata(const application::SlotList& slots, const application::MetadataChange& change);
    bool set_label(const QString& label);
    bool set_device_id(DeviceId device);

    // Applies a staged bank that was received while the project had `expected_revision`.
    bool adopt_received_bank(const Bank& bank, std::uint64_t expected_revision);

    // Shared by file export and hardware transfer; nullopt = cancelled or impossible.
    [[nodiscard]] std::optional<Bank> release_bank(application::ReleaseTarget target);

Q_SIGNALS:
    void project_changed();
    void slots_affected(const d50::application::SlotList& slots);  // new selection suggestion
    void message(const QString& text);
    void log(const QString& text);

private:
    bool apply(const Status& status, const QString& success);
    bool apply(const Result<application::SlotList>& result, const QString& success);
    bool fail(const QString& title, const Error& error);
    void report_saved(const QString& backup);
    void report_notes(const QString& title, const QStringList& notes);
    bool import_paths(const QStringList& paths, std::size_t start);
    [[nodiscard]] std::optional<storage::ImportSource> choose_bank(const QString& title);

    UserPrompts& prompts_;
    storage::ProjectDocument document_;
};

}  // namespace d50::ui
