#pragma once

#include <QWidget>

class QPlainTextEdit;

namespace d50::ui {

// Bounded event log plus version information. Callers pass file names without folders
// and never endpoint identities, so the copied text can be shared.
class DiagnosticsPanel final : public QWidget {
    Q_OBJECT

public:
    explicit DiagnosticsPanel(QWidget* parent = nullptr);

    void append(const QString& text);
    [[nodiscard]] QString report() const;

private:
    QPlainTextEdit* log_;
};

[[nodiscard]] QString version_text();

}  // namespace d50::ui
