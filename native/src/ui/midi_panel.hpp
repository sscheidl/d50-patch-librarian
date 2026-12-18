#pragma once

#include "ui/midi_controller.hpp"

#include <QWidget>

class QAction;
class QComboBox;
class QGroupBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;

namespace d50::ui {

// Port selection, transfer actions, progress and the received bank.
class MidiPanel final : public QWidget {
    Q_OBJECT

public:
    struct Actions {
        QAction* test;
        QAction* preview;
        QAction* receive;
        QAction* send;
        QAction* adopt;
        QAction* save;
        QAction* discard;
        QAction* cancel;
    };

    MidiPanel(MidiController& controller, const Actions& actions, QWidget* parent = nullptr);

    [[nodiscard]] std::chrono::milliseconds preview_delay() const;
    void show_device(DeviceId device);

private:
    QGroupBox* create_connection_group(QAction* test);
    QGroupBox* create_transfer_group(const Actions& actions);
    QGroupBox* create_received_group(const Actions& actions);
    void show_routes();
    void show_state();
    void show_progress(const protocol::Progress& progress);

    MidiController& controller_;
    QComboBox* backend_;
    QPushButton* find_;
    QComboBox* receive_;
    QComboBox* transmit_;
    QLabel* device_;
    QSpinBox* delay_;
    QProgressBar* progress_;
    QLabel* status_;
    QGroupBox* received_{};
};

}  // namespace d50::ui
