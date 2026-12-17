#include "storage/file_io.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <memory>

namespace d50::storage {
namespace {

// Messages name the file but not its directory, so they can be shared safely. Some of
// Qt's own error texts contain the complete path.
Error io_error(const QString& action, const QString& path, QString reason) {
    const QFileInfo info(path);
    for (const auto& directory : {info.path() + u'/', info.absolutePath() + u'/'}) {
        reason.remove(directory, Qt::CaseInsensitive);
        reason.remove(QDir::toNativeSeparators(directory), Qt::CaseInsensitive);
    }
    return {ErrorCode::io_error,
            QStringLiteral("%1 „%2“: %3").arg(action, QFileInfo(path).fileName(), reason).toStdString()};
}

Error target_exists(const QStringList& names) {
    return {ErrorCode::target_exists,
            QStringLiteral("Zieldatei existiert bereits: %1").arg(names.join(QStringLiteral(", "))).toStdString()};
}

Result<std::unique_ptr<QSaveFile>> prepare(const OutputFile& file) {
    auto output = std::make_unique<QSaveFile>(file.path);
    output->setDirectWriteFallback(false);
    const auto size = static_cast<qint64>(file.data.size());
    if (!output->open(QIODevice::WriteOnly) ||
        output->write(reinterpret_cast<const char*>(file.data.data()), size) != size) {
        return io_error(QStringLiteral("Datei konnte nicht geschrieben werden"), file.path, output->errorString());
    }
    return output;
}

}  // namespace

Result<ByteVector> read_file(const QString& path, const qint64 size_limit) {
    const auto action = QStringLiteral("Datei konnte nicht gelesen werden");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return io_error(action, path, file.errorString());
    // Reading one byte beyond the limit also covers files that grow or report no size.
    const auto data = file.read(size_limit + 1);
    if (file.error() != QFileDevice::NoError) return io_error(action, path, file.errorString());
    if (data.size() > size_limit) {
        return Error{ErrorCode::input_too_large,
                     QStringLiteral("„%1“ ist größer als das Limit von %2 Byte")
                         .arg(QFileInfo(path).fileName())
                         .arg(size_limit)
                         .toStdString()};
    }
    return ByteVector(data.begin(), data.end());
}

Status write_file(const OutputFile& file, const Overwrite overwrite) { return write_files({file}, overwrite); }

Status write_files(const std::vector<OutputFile>& files, const Overwrite overwrite) {
    if (overwrite == Overwrite::forbidden) {
        if (const auto existing = existing_targets(files); !existing.isEmpty()) return target_exists(existing);
    }
    std::vector<std::unique_ptr<QSaveFile>> outputs;
    outputs.reserve(files.size());
    for (const auto& file : files) {
        auto output = prepare(file);
        if (!output) return output.error();  // uncommitted QSaveFiles discard themselves
        outputs.push_back(std::move(output).value());
    }
    QStringList written;
    for (const auto& output : outputs) {
        const auto name = QFileInfo(output->fileName()).fileName();
        if (!output->commit()) {
            auto error = io_error(QStringLiteral("Datei konnte nicht ersetzt werden"), output->fileName(),
                                  output->errorString());
            if (!written.isEmpty()) {
                error.message +=
                    QStringLiteral(" Bereits geschrieben: %1").arg(written.join(QStringLiteral(", "))).toStdString();
            }
            return error;
        }
        written.append(name);
    }
    return ok();
}

QStringList existing_targets(const std::vector<OutputFile>& files) {
    QStringList names;
    for (const auto& file : files) {
        if (QFileInfo::exists(file.path)) names.append(QFileInfo(file.path).fileName());
    }
    return names;
}

Result<QString> create_backup(const QString& path) {
    const QFileInfo source(path);
    constexpr int attempts = 1000;
    for (int number = 1; number <= attempts; ++number) {
        const auto counter = number == 1 ? QString() : QStringLiteral("-%1").arg(number);
        const auto target = source.dir().filePath(
            QStringLiteral("%1.backup%2.%3").arg(source.completeBaseName(), counter, source.suffix()));
        if (QFileInfo::exists(target)) continue;
        QFile file(path);
        if (file.copy(target)) return target;
        return io_error(QStringLiteral("Sicherungskopie konnte nicht erstellt werden"), target, file.errorString());
    }
    return io_error(QStringLiteral("Sicherungskopie konnte nicht erstellt werden"), path,
                    QStringLiteral("zu viele vorhandene Sicherungen"));
}

}  // namespace d50::storage
