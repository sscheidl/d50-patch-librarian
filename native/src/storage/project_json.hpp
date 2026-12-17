#pragma once

#include "application/bank_project.hpp"

#include <QByteArray>
#include <QStringList>

namespace d50::storage {

inline constexpr qint64 max_project_file_size = 8 * 1024 * 1024;

struct LoadedProject {
    application::BankProject project;
    QString app_version;
    // The file came from another release or contains fields this version would drop.
    bool needs_backup{};
    QStringList notes;  // everything that is interpreted or not carried over
};

// .d50proj schema 1, shared with Python 0.2.1 and 0.4.2. See docs/PROJECT_FORMAT.md.
[[nodiscard]] QByteArray serialize_project(const application::BankProject& project);
[[nodiscard]] Result<LoadedProject> parse_project(const QByteArray& json);

}  // namespace d50::storage
