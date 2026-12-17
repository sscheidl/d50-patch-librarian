#pragma once

#include "application/bank_release.hpp"

#include <QWidget>

class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QVBoxLayout;

namespace d50::ui {

// Left column: name, device ID and completeness of the working bank, plus its sources.
class ProjectPanel final : public QWidget {
    Q_OBJECT

public:
    explicit ProjectPanel(QWidget* parent = nullptr);

    void show_project(const application::BankProject& project);
    void add_group(const QString& title, const QList<QAction*>& actions);
    void commit();

Q_SIGNALS:
    void label_edited(const QString& label);
    void device_selected(d50::DeviceId device);

private:
    QVBoxLayout* layout_;
    QLineEdit* label_;
    QComboBox* device_;
    QLabel* summary_;
};

}  // namespace d50::ui
