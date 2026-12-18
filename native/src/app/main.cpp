#include "ui/main_window.hpp"
#include "ui/theme.hpp"

#include <d50/version.hpp>

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QSettings>
#include <QTimer>

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("D50PatchLibrarian"));
    QApplication::setApplicationName(QStringLiteral("D50PatchLibrarian"));
    QApplication::setApplicationDisplayName(QStringLiteral("D-50 Patch Librarian"));
    QApplication::setApplicationVersion(QLatin1StringView(d50::version));
    QSettings::setDefaultFormat(QSettings::IniFormat);  // a file, not the Windows registry

    QCommandLineParser parser;
    const QCommandLineOption smoke_test(QStringLiteral("smoke-test"),
                                        QStringLiteral("Show the main window once and exit."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption(smoke_test);
    parser.addPositionalArgument(QStringLiteral("file"), QStringLiteral("Project or SysEx file to open."));
    parser.process(application);

    d50::ui::apply_theme(application);
    d50::ui::MainWindow window;
    window.show();
    const auto files = parser.positionalArguments();
    if (parser.isSet(smoke_test)) {
        QTimer::singleShot(0, &application, &QCoreApplication::quit);
    } else if (!files.isEmpty()) {
        window.controller().open_path(QFileInfo(files.first()).absoluteFilePath());
    }
    return QApplication::exec();
}
