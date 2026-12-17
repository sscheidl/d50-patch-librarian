#include "ui/midi_panel.hpp"

#include "ui/presentation.hpp"

#include <QAction>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace d50::ui {
namespace {

using taureon::midi::MidiDirection;

constexpr int automatic_backend = -1;
constexpr int no_endpoint = -1;

QToolButton* action_button(QAction* action, QWidget* parent) {
    auto* button = new QToolButton(parent);
    button->setDefaultAction(action);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setFocusPolicy(Qt::StrongFocus);
    return button;
}

QLabel* note(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setWordWrap(true);
    return label;
}

QString endpoint_text(const midi::Endpoint& endpoint, const bool unique) {
    auto name = text(endpoint.display_name);
    if (const auto* wms = std::get_if<taureon::midi::WmsRouteIdentity>(&endpoint.identity.native)) {
        name += MidiPanel::tr(", Gruppe %1").arg(wms->group + 1);
    }
    return unique ? name : MidiPanel::tr("%1 (mehrfach vorhanden, nicht nutzbar)").arg(name);
}

}  // namespace

MidiPanel::MidiPanel(MidiController& controller, const Actions& actions, QWidget* parent)
    : QWidget(parent),
      controller_(controller),
      backend_(new QComboBox(this)),
      find_(new QPushButton(tr("Ports suchen"), this)),
      receive_(new QComboBox(this)),
      transmit_(new QComboBox(this)),
      device_(new QLabel(this)),
      delay_(new QSpinBox(this)),
      progress_(new QProgressBar(this)),
      status_(new QLabel(this)) {
    status_->setWordWrap(true);
    status_->setTextFormat(Qt::PlainText);
    status_->setText(tr("Noch keine Ports gesucht. Das Programm öffnet von sich aus keinen MIDI-Port."));
    status_->setAccessibleName(tr("MIDI-Status"));
    progress_->setRange(0, 100);
    progress_->setAccessibleName(tr("Fortschritt der Übertragung"));

    received_ = create_received_group();
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(create_connection_group(actions.test));
    layout->addWidget(create_transfer_group(actions));
    layout->addWidget(status_);
    auto* progress_row = new QHBoxLayout;
    progress_row->addWidget(progress_, 1);
    progress_row->addWidget(action_button(actions.cancel, this));
    layout->addLayout(progress_row);
    layout->addWidget(received_);
    layout->addStretch(1);

    connect(&controller_, &MidiController::routes_changed, this, &MidiPanel::show_routes);
    connect(&controller_, &MidiController::state_changed, this, &MidiPanel::show_state);
    connect(&controller_, &MidiController::progress_changed, this, &MidiPanel::show_progress);
    connect(&controller_, &MidiController::status_changed, status_, &QLabel::setText);
    show_routes();
    show_state();
}

QGroupBox* MidiPanel::create_connection_group(QAction* test) {
    auto* group = new QGroupBox(tr("Verbindung"), this);
    backend_->setAccessibleName(tr("MIDI-System"));
    receive_->setAccessibleName(tr("MIDI-Eingang"));
    transmit_->setAccessibleName(tr("MIDI-Ausgang"));
    for (auto* box : {receive_, transmit_}) {
        box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        box->setPlaceholderText(tr("(nicht ausgewählt)"));
    }
    backend_->addItem(tr("Automatisch"), automatic_backend);
    for (const auto backend : controller_.backends()) {
        backend_->addItem(QLatin1StringView(midi::backend_name(backend)), static_cast<int>(backend));
    }

    auto* search = new QHBoxLayout;
    search->addWidget(backend_, 1);
    search->addWidget(find_);
    auto* form = new QFormLayout(group);
    form->addRow(tr("MIDI-System:"), search);
    form->addRow(tr("Eingang (vom D-50):"), receive_);
    form->addRow(tr("Ausgang (zum D-50):"), transmit_);
    form->addRow(tr("Device ID:"), device_);
    form->addRow(QString(), action_button(test, group));

    connect(find_, &QPushButton::clicked, this, [this] {
        const int backend = backend_->currentData().toInt();
        controller_.find_routes(backend == automatic_backend ? std::nullopt
                                                             : std::optional(static_cast<midi::Backend>(backend)));
    });
    const auto chosen = [this](const QComboBox* box) -> std::optional<midi::Route> {
        const int index = box->currentIndex() < 0 ? no_endpoint : box->currentData().toInt();
        if (index == no_endpoint) return std::nullopt;
        return controller_.endpoints().at(static_cast<std::size_t>(index)).identity;
    };
    connect(receive_, &QComboBox::activated, this, [this, chosen] {
        controller_.select_receive_route(chosen(receive_));
        if (!controller_.receive_route()) receive_->setCurrentIndex(-1);
    });
    connect(transmit_, &QComboBox::activated, this, [this, chosen] {
        controller_.select_transmit_route(chosen(transmit_));
        if (!controller_.transmit_route()) transmit_->setCurrentIndex(-1);
    });
    return group;
}

QGroupBox* MidiPanel::create_transfer_group(const Actions& actions) {
    auto* group = new QGroupBox(tr("Übertragung (experimentell, nicht an echter Hardware bestätigt)"), this);
    delay_->setRange(static_cast<int>(protocol::minimum_preview_delay.count()),
                     static_cast<int>(protocol::maximum_preview_delay.count()));
    delay_->setValue(static_cast<int>(protocol::default_preview_delay.count()));
    delay_->setSuffix(tr(" ms"));
    delay_->setAccessibleName(tr("Pause zwischen Vorhör-Nachrichten"));

    auto* layout = new QVBoxLayout(group);
    layout->addWidget(note(tr("Bank empfangen: zuerst hier starten, dann am D-50 den Bankdump auslösen. Der D-50 wird "
                              "dabei nicht verändert."),
                           group));
    layout->addWidget(action_button(actions.receive, group));
    layout->addWidget(note(tr("Vorhören: überträgt den gewählten Patch in den Klangspeicher des D-50. Gespeicherte "
                              "Patches bleiben erhalten, Reverbs 17–32 werden nicht mitgesendet."),
                           group));
    auto* preview = new QHBoxLayout;
    preview->addWidget(action_button(actions.preview, group));
    preview->addWidget(new QLabel(tr("Pause:"), group));
    preview->addWidget(delay_);
    preview->addStretch(1);
    layout->addLayout(preview);
    layout->addWidget(note(tr("Bank senden: überschreibt alle 64 Patches und die Reverbs 17–32 im D-50."), group));
    layout->addWidget(action_button(actions.send, group));
    return group;
}

QGroupBox* MidiPanel::create_received_group() {
    auto* group = new QGroupBox(tr("Empfangene Bank"), this);
    auto* adopt = new QPushButton(tr("Als Arbeitsbank übernehmen"), group);
    auto* save = new QPushButton(tr("Als SysEx speichern…"), group);
    auto* discard = new QPushButton(tr("Verwerfen…"), group);
    auto* layout = new QHBoxLayout(group);
    for (auto* button : {adopt, save, discard}) layout->addWidget(button);
    layout->addStretch(1);
    connect(adopt, &QPushButton::clicked, &controller_, &MidiController::adopt_received_bank);
    connect(save, &QPushButton::clicked, &controller_, &MidiController::save_received_bank);
    connect(discard, &QPushButton::clicked, &controller_, &MidiController::discard_received_bank);
    return group;
}

std::chrono::milliseconds MidiPanel::preview_delay() const { return std::chrono::milliseconds(delay_->value()); }

void MidiPanel::show_device(const DeviceId device) {
    device_->setText(tr("%1 (wird in der Arbeitsbank eingestellt)").arg(device_text(device)));
}

void MidiPanel::show_routes() {
    const auto fill = [this](QComboBox* box, const MidiDirection direction, const std::optional<midi::Route>& selected) {
        box->clear();
        box->setCurrentIndex(-1);
        const auto& endpoints = controller_.endpoints();
        for (std::size_t index = 0; index < endpoints.size(); ++index) {
            const auto& endpoint = endpoints[index];
            if (endpoint.identity.direction != direction) continue;
            const bool unique = controller_.is_unique(endpoint);
            box->addItem(endpoint_text(endpoint, unique), unique ? static_cast<int>(index) : no_endpoint);
            if (selected == endpoint.identity) box->setCurrentIndex(box->count() - 1);
        }
        // QComboBox selects the first item by itself; a port must be an explicit choice.
        if (!selected) box->setCurrentIndex(-1);
    };
    fill(receive_, MidiDirection::input, controller_.receive_route());
    fill(transmit_, MidiDirection::output, controller_.transmit_route());
}

void MidiPanel::show_state() {
    const bool idle = !controller_.busy();
    for (QWidget* field : {static_cast<QWidget*>(backend_), static_cast<QWidget*>(find_),
                           static_cast<QWidget*>(receive_), static_cast<QWidget*>(transmit_),
                           static_cast<QWidget*>(delay_), static_cast<QWidget*>(received_)}) {
        field->setEnabled(idle);
    }
    received_->setVisible(controller_.has_received_bank());
    if (idle) progress_->setRange(0, 100);
}

void MidiPanel::show_progress(const protocol::Progress& progress) {
    // An endless bar means: waiting for the device.
    const bool waiting = progress.stage == protocol::Stage::waiting_for_device;
    progress_->setRange(0, waiting ? 0 : static_cast<int>(progress.bytes_total));
    progress_->setValue(static_cast<int>(progress.bytes_done));
}

}  // namespace d50::ui
