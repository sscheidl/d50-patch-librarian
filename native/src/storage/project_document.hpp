#pragma once

#include "application/bank_editor.hpp"
#include "storage/file_io.hpp"

#include <QString>
#include <QStringList>

#include <map>
#include <vector>

namespace d50::storage {

struct OpenReport {
    QString summary;
    QStringList notes;
};

struct ImportSource {
    QString name;  // file name without directory
    std::vector<application::ImportedPatch> patches;
    std::vector<Reverb> reverbs;  // only for a complete bank
    std::vector<ParameterIssue> parameter_issues;
};

// The open working bank together with its file. Contains every file workflow so that
// the widgets only ask questions and show results.
class ProjectDocument {
public:
    [[nodiscard]] application::BankEditor& editor() noexcept { return editor_; }
    [[nodiscard]] const application::BankEditor& editor() const noexcept { return editor_; }
    [[nodiscard]] const application::BankProject& project() const noexcept { return editor_.project(); }
    [[nodiscard]] QString path() const { return file().path; }

    void create(const QString& label);

    // Opens a .d50proj, a complete bank or a single patch. On error the current
    // document stays untouched; unsaved changes are the caller's question.
    [[nodiscard]] Result<OpenReport> open(const QString& path);

    // Saves to path(). A file written by another release is copied once beforehand;
    // without that copy nothing is written. Returns the backup path or an empty string.
    [[nodiscard]] Result<QString> save();
    [[nodiscard]] Result<QString> save_as(const QString& path, Overwrite overwrite);

private:
    struct File {
        QString path;
        bool needs_backup{};
    };

    [[nodiscard]] File file() const;
    [[nodiscard]] Result<OpenReport> open_project(const QString& path);
    [[nodiscard]] Result<OpenReport> open_sysex(const QString& path);

    application::BankEditor editor_;
    // Files by BankEditor::document(). An adopted bank starts without one, and undoing the
    // adoption returns to the former file, so no save can hit the file of the other bank.
    std::map<std::uint64_t, File> files_;
};

// Reads patches from a bank or single-patch file without changing any document.
[[nodiscard]] Result<ImportSource> read_import_source(const QString& path);

// "01-1_Name.syx" files for the given slots; empty slots are skipped.
[[nodiscard]] std::vector<OutputFile> single_patch_files(const application::BankProject& project,
                                                         const application::SlotList& slots, const QString& directory);

[[nodiscard]] QString suggested_file_name(const application::BankProject& project, const QString& suffix);

}  // namespace d50::storage
