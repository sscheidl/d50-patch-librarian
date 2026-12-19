#include "ui/presentation.hpp"

#include "ui/theme.hpp"

#include <QCoreApplication>

#include <array>

namespace d50::ui {
namespace {

QString tr(const char* source) { return QCoreApplication::translate("d50::ui", source); }

}  // namespace

ReverbPresentation present(const application::ReverbStatus status) {
    using application::ReverbStatus;
    switch (status) {
    case ReverbStatus::fixed:
        return {{}, tr("Fest im D-50"), tr("Reverb 1–16 ist in jedem D-50 gleich."), theme::muted};
    case ReverbStatus::matching:
        return {QStringLiteral("✓"), tr("Original-Reverb vorhanden"),
                tr("Diese Bank enthält genau den Reverb, mit dem der Patch erstellt wurde."), theme::green};
    case ReverbStatus::accepted:
        return {QStringLiteral("≈"), tr("Reverb der Bank übernommen"),
                tr("Der Patch verwendet bewusst den Reverb dieser Bank statt des Originals."), theme::blue};
    case ReverbStatus::source_missing:
        return {QStringLiteral("?"), tr("Original-Reverb unbekannt"),
                tr("Es ist nicht belegt, dass dieser Patch zum Reverb der Bank passt."), theme::gold};
    case ReverbStatus::conflict:
        return {QStringLiteral("‼"), tr("Reverbkonflikt"),
                tr("Die Bank enthält unter dieser Nummer einen anderen Reverb als das Original."), theme::red};
    }
    return {};
}

QString key_mode_name(const std::uint8_t key_mode) {
    static constexpr std::array names{"Whole",  "Dual",   "Split",    "Separate",  "Whole-S",
                                      "Dual-S", "Split-US", "Split-LS", "Separate-S"};
    if (key_mode >= names.size()) return tr("ungültig (%1)").arg(key_mode);
    return QString::fromLatin1(names[key_mode]);
}

QString rating_text(const int rating) {
    return rating == application::minimum_rating
               ? tr("nicht bewertet")
               : QStringLiteral("%1/%2").arg(rating).arg(application::maximum_rating);
}

QString slot_text(const std::size_t slot) { return text(application::slot_label(slot)); }

QString slot_list_text(const std::vector<std::size_t>& slots) {
    constexpr std::size_t visible = 8;
    QStringList labels;
    for (std::size_t index = 0; index < slots.size() && index < visible; ++index) {
        labels.append(slot_text(slots[index]));
    }
    const auto list = labels.join(QStringLiteral(", "));
    if (slots.size() <= visible) return list;
    return tr("%1 und %2 weitere").arg(list).arg(slots.size() - visible);
}

QString device_text(const DeviceId device) {
    const auto code = QStringLiteral("%1h").arg(device.value(), 2, 16, QLatin1Char('0')).toUpper().replace(u'H', u'h');
    constexpr int midi_channels = 16;
    if (device.value() >= midi_channels) return tr("%1 – kein Basic Channel").arg(code);
    return tr("%1 – Basic Channel %2").arg(code).arg(device.value() + 1);
}

QString text(const std::string& utf8) { return QString::fromStdString(utf8); }

QString text(const Error& error) { return QString::fromStdString(error.describe()); }

}  // namespace d50::ui
