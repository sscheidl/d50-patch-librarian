#include "ui/diagnostics_panel.hpp"

#include <d50/version.hpp>

#include <QApplication>
#include <QClipboard>
#include <QFontDatabase>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTime>
#include <QVBoxLayout>

namespace d50::ui {
namespace {

constexpr int max_log_lines = 5'000;

}  // namespace

QString version_text() {
    return QStringLiteral("D-50 Patch Librarian %1\nTAUREON Midi Engine %2\nQt %3\n%4")
        .arg(QLatin1StringView(version), QLatin1StringView(engine_revision), QLatin1StringView(qVersion()),
             QSysInfo::prettyProductName());
}

DiagnosticsPanel::DiagnosticsPanel(QWidget* parent) : QWidget(parent), log_(new QPlainTextEdit(this)) {
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(max_log_lines);
    log_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    log_->setAccessibleName(tr("Ereignisprotokoll"));

    auto* version_label = new QLabel(version_text(), this);
    version_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* copy = new QPushButton(tr("Diagnose kopieren"), this);
    auto* note = new QLabel(tr("Das Protokoll enthält Datei- und Patchnamen, aber keine Ordner und keine "
                               "MIDI-Portnamen. Es wird nicht gespeichert."),
                            this);
    note->setWordWrap(true);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(version_label);
    layout->addWidget(note);
    layout->addWidget(log_, 1);
    layout->addWidget(copy, 0, Qt::AlignLeft);
    connect(copy, &QPushButton::clicked, this, [this] { QApplication::clipboard()->setText(report()); });
}

void DiagnosticsPanel::append(const QString& text) {
    log_->appendPlainText(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz  ")) + text);
}

QString DiagnosticsPanel::report() const { return version_text() + u"\n\n" + log_->toPlainText(); }

}  // namespace d50::ui
