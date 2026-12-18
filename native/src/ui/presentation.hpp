#pragma once

#include "application/bank_project.hpp"

#include <d50/error.hpp>

#include <QColor>
#include <QString>

// Wording shared by the matrix, the details panel and the dialogs.
namespace d50::ui {

struct ReverbPresentation {
    QString marker;       // short symbol, always shown together with the reverb number
    QString label;        // one line
    QString explanation;  // what the user can do about it
    QColor colour;
};

[[nodiscard]] ReverbPresentation present(application::ReverbStatus status);
[[nodiscard]] QString key_mode_name(std::uint8_t key_mode);
[[nodiscard]] QString rating_text(int rating);
[[nodiscard]] QString slot_text(std::size_t slot);
[[nodiscard]] QString slot_list_text(const std::vector<std::size_t>& slots);  // "1-1, 1-2 und 5 weitere"
[[nodiscard]] QString device_text(DeviceId device);  // "00h – Basic Channel 1"
[[nodiscard]] QString text(const std::string& utf8);
[[nodiscard]] QString text(const Error& error);

}  // namespace d50::ui
