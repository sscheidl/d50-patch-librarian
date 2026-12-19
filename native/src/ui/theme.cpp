#include "ui/theme.hpp"

#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

namespace d50::ui {

void apply_theme(QApplication& application) {
    application.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette palette;
    palette.setColor(QPalette::Window, theme::panel);
    palette.setColor(QPalette::WindowText, theme::text);
    palette.setColor(QPalette::Base, theme::field);
    palette.setColor(QPalette::AlternateBase, theme::panel);
    palette.setColor(QPalette::Text, theme::text);
    palette.setColor(QPalette::Button, theme::card);
    palette.setColor(QPalette::ButtonText, theme::text);
    palette.setColor(QPalette::BrightText, theme::red);
    palette.setColor(QPalette::ToolTipBase, theme::card);
    palette.setColor(QPalette::ToolTipText, theme::text);
    palette.setColor(QPalette::PlaceholderText, theme::muted);
    palette.setColor(QPalette::Highlight, theme::gold);
    palette.setColor(QPalette::HighlightedText, theme::ink);
    palette.setColor(QPalette::Link, theme::blue);
    palette.setColor(QPalette::Light, theme::border);
    palette.setColor(QPalette::Midlight, theme::card);
    palette.setColor(QPalette::Mid, theme::border);
    palette.setColor(QPalette::Dark, theme::background);
    palette.setColor(QPalette::Shadow, theme::background);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) {
        palette.setColor(QPalette::Disabled, role, theme::disabled);
    }
    palette.setColor(QPalette::Disabled, QPalette::Highlight, theme::border);
    application.setPalette(palette);

    // Fusion derives frame colours from the window colour, which makes input fields
    // nearly invisible on a dark surface.
    application.setStyleSheet(QStringLiteral("QLineEdit, QPlainTextEdit { border: 1px solid %1; border-radius: 3px; }"
                                             "QLineEdit { padding: 3px; }"
                                             "QLineEdit:focus, QPlainTextEdit:focus { border-color: %2; }")
                                  .arg(theme::border.name(), theme::gold.name()));
}

}  // namespace d50::ui
