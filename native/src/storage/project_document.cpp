#include "storage/project_document.hpp"

#include "application/bank_release.hpp"
#include "storage/project_json.hpp"

#include <d50/bank.hpp>

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace d50::storage {
namespace {

using application::BankProject;

Result<Inspection> inspect_file(const QString& path) {
    const auto data = read_file(path, static_cast<qint64>(max_sysex_file_size));
    if (!data) return data.error();
    auto inspection = inspect_sysex(data.value());
    if (!inspection.importable()) {
        auto error = inspection.issues.empty() ? Error{ErrorCode::not_sysex, "Kein importierbarer Inhalt"}
                                               : inspection.issues.front();
        error.message = "„" + QFileInfo(path).fileName().toStdString() + "“: " + error.message;
        return error;
    }
    return inspection;
}

QStringList range_notes(const Inspection& inspection) {
    if (inspection.parameter_issues.empty()) return {};
    return {QStringLiteral("%1 Werte liegen außerhalb der dokumentierten Bereiche. Sie bleiben unverändert erhalten, "
                           "das Senden an einen D-50 ist aber gesperrt. Erster Wert: %2")
                .arg(inspection.parameter_issues.size())
                .arg(QString::fromStdString(inspection.parameter_issues.front().describe()))};
}

bool same_file(const QString& left, const QString& right) {
    if (left.isEmpty() || right.isEmpty()) return false;
    return QFileInfo(left) == QFileInfo(right);
}

}  // namespace

void ProjectDocument::create(const QString& label) {
    BankProject project;
    if (const auto trimmed = label.trimmed(); !trimmed.isEmpty()) project.label = trimmed.toStdString();
    editor_.open_project(std::move(project), true);
    files_.clear();
}

ProjectDocument::File ProjectDocument::file() const {
    const auto found = files_.find(editor_.document());
    return found == files_.end() ? File{} : found->second;
}

Result<OpenReport> ProjectDocument::open(const QString& path) {
    return QFileInfo(path).suffix().compare(QStringLiteral("d50proj"), Qt::CaseInsensitive) == 0 ? open_project(path)
                                                                                                  : open_sysex(path);
}

Result<OpenReport> ProjectDocument::open_project(const QString& path) {
    const auto data = read_file(path, max_project_file_size);
    if (!data) return data.error();
    auto loaded = parse_project(QByteArray(reinterpret_cast<const char*>(data.value().data()),
                                           static_cast<qsizetype>(data.value().size())));
    if (!loaded) return loaded.error();
    auto result = std::move(loaded).value();
    editor_.open_project(std::move(result.project), true);
    files_ = {{editor_.document(), {path, result.needs_backup}}};
    return OpenReport{QStringLiteral("Projekt geöffnet: %1").arg(QFileInfo(path).fileName()), result.notes};
}

Result<OpenReport> ProjectDocument::open_sysex(const QString& path) {
    auto inspected = inspect_file(path);
    if (!inspected) return inspected.error();
    const auto& inspection = inspected.value();
    const auto name = QFileInfo(path).fileName();
    OpenReport report{QStringLiteral("Bank geöffnet: %1").arg(name), range_notes(inspection)};
    if (inspection.bank) {
        auto project = BankProject::from_bank(*inspection.bank, name.toStdString());
        project.label = QFileInfo(path).completeBaseName().toStdString();
        editor_.open_project(std::move(project), true);
    } else {
        application::BankEditor staged(BankProject{.label = QFileInfo(path).completeBaseName().toStdString(),
                                                   .device_id = inspection.single->device_id});
        const auto inserted =
            staged.insert({{inspection.single->patch, application::origin_of_single(*inspection.single, name.toStdString())}},
                          0, application::InsertMode::free_slots);
        if (!inserted) return inserted.error();
        editor_.open_project(staged.project(), true);
        report.summary = QStringLiteral("Einzelpatch geöffnet: %1").arg(name);
    }
    // A SysEx file is a source, not the document: saving creates a new project file.
    files_.clear();
    return report;
}

Result<QString> ProjectDocument::save() {
    if (path().isEmpty()) return Error{ErrorCode::io_error, "Das Projekt hat noch keinen Dateinamen"};
    return save_as(path(), Overwrite::confirmed);
}

Result<QString> ProjectDocument::save_as(const QString& path, const Overwrite overwrite) {
    const auto json = serialize_project(editor_.project());
    if (json.size() > max_project_file_size) {
        return Error{ErrorCode::input_too_large,
                     "Das Projekt ist größer als 8 MiB und ließe sich nicht wieder öffnen. Bitte Notizen kürzen."};
    }
    // Nothing this version could not open again may replace a file.
    if (const auto readable = parse_project(json); !readable) return readable.error();
    QString backup;
    // Any file of this session that another release wrote, also one reached only by undo.
    const auto original = std::find_if(files_.begin(), files_.end(), [&path](const auto& entry) {
        return entry.second.needs_backup && same_file(path, entry.second.path);
    });
    if (original != files_.end() && QFileInfo::exists(path)) {
        const auto created = create_backup(path);
        if (!created) return created.error();
        backup = created.value();
    }
    if (auto written = write_file({path, ByteVector(json.begin(), json.end())}, overwrite); !written) {
        return written.error();
    }
    if (original != files_.end()) original->second.needs_backup = false;
    files_[editor_.document()] = {path, false};
    editor_.mark_saved();
    return backup;
}

Result<ImportSource> read_import_source(const QString& path) {
    auto inspected = inspect_file(path);
    if (!inspected) return inspected.error();
    auto& inspection = inspected.value();
    ImportSource source;
    source.name = QFileInfo(path).fileName();
    source.parameter_issues = std::move(inspection.parameter_issues);
    if (inspection.bank) {
        for (std::size_t slot = 0; slot < patch_count; ++slot) {
            source.patches.push_back({inspection.bank->patches()[slot],
                                      application::origin_in_bank(*inspection.bank, slot, source.name.toStdString())});
        }
        source.reverbs = inspection.bank->reverbs();
    } else {
        source.patches.push_back(
            {inspection.single->patch, application::origin_of_single(*inspection.single, source.name.toStdString())});
    }
    return source;
}

std::vector<OutputFile> single_patch_files(const BankProject& project, const application::SlotList& slots,
                                           const QString& directory) {
    std::vector<OutputFile> files;
    for (const auto slot : slots) {
        const auto& entry = project.slots.at(slot);
        if (!entry) continue;
        files.push_back({QDir(directory).filePath(
                             QString::fromStdString(application::single_patch_file_name(slot, entry->patch))),
                         serialize_single_patch(entry->patch, project.device_id)});
    }
    return files;
}

QString suggested_file_name(const BankProject& project, const QString& suffix) {
    static const QRegularExpression unsafe(QStringLiteral(R"([<>:"/\\|?*\x00-\x1F]+)"));
    static const QRegularExpression trailing(QStringLiteral("[. ]+$"));
    static const QRegularExpression reserved(QStringLiteral("^(CON|PRN|AUX|NUL|COM[0-9]|LPT[0-9])(\\..*)?$"),
                                             QRegularExpression::CaseInsensitiveOption);
    constexpr qsizetype max_length = 100;
    auto name = QString::fromStdString(project.label);
    name.replace(unsafe, QStringLiteral("-"));
    name = name.left(max_length).trimmed();
    name.remove(trailing);
    if (name.isEmpty()) name = QStringLiteral("D-50-Bank");
    if (reserved.match(name).hasMatch()) name.prepend(u'_');
    return name + u'.' + suffix;
}

}  // namespace d50::storage
