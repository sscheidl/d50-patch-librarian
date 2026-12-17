#pragma once

#include <d50/constants.hpp>
#include <d50/error.hpp>

#include <QString>
#include <QStringList>

#include <vector>

namespace d50::storage {

enum class Overwrite { forbidden, confirmed };

struct OutputFile {
    QString path;
    ByteVector data;
};

// Refuses files above `size_limit` before reading them into memory.
[[nodiscard]] Result<ByteVector> read_file(const QString& path, qint64 size_limit);

// Writes a temporary sibling and renames it, so an existing file stays intact until
// the new content is complete. There is no fallback that writes in place.
[[nodiscard]] Status write_file(const OutputFile& file, Overwrite overwrite);

// All contents are prepared before the first target is replaced. The final renames are
// individually atomic; if one of them fails, the error names the files already written.
[[nodiscard]] Status write_files(const std::vector<OutputFile>& files, Overwrite overwrite);

[[nodiscard]] QStringList existing_targets(const std::vector<OutputFile>& files);

// Copies `path` to the first free "<name>.backup[-n].<suffix>" and never overwrites.
[[nodiscard]] Result<QString> create_backup(const QString& path);

}  // namespace d50::storage
