#include "storage/project_json.hpp"

#include <d50/version.hpp>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSet>

#include <algorithm>
#include <limits>

namespace d50::storage {
namespace {

using application::BankProject;
using application::PatchSlot;
using application::ReverbStatus;

constexpr int schema_version = 1;
constexpr auto max_sequence = static_cast<qint64>(BankProject::max_sequence);

// Thrown and caught only inside this file: JSON validation is deeply nested and
// every violation ends the import with one located message.
struct InvalidProject {
    Error error;
};

[[noreturn]] void fail(const QString& message, const ErrorCode code = ErrorCode::invalid_project) {
    throw InvalidProject{{code, message.toStdString()}};
}

QJsonValue optional_number(const auto& value) {
    return value ? QJsonValue(static_cast<qint64>(*value)) : QJsonValue(QJsonValue::Null);
}

QJsonValue optional_text(const std::optional<std::string>& value) {
    return value ? QJsonValue(QString::fromStdString(*value)) : QJsonValue(QJsonValue::Null);
}

QString encode(const std::span<const std::uint8_t> bytes) {
    return QString::fromLatin1(
        QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())).toBase64());
}

// Identifiers of Python 0.4.2. They are informative: loading always recomputes them.
const char* stored_status(const ReverbStatus status) {
    switch (status) {
    case ReverbStatus::fixed: return "FIXED_1_16";
    case ReverbStatus::matching:
    case ReverbStatus::accepted: return "RESOLVED";
    case ReverbStatus::source_missing: return "SOURCE_MISSING";
    case ReverbStatus::conflict: return "CONFLICT";
    }
    return "SOURCE_MISSING";
}

QString text(const QJsonObject& object, const QString& key, const QString& where) {
    const auto value = object.value(key);
    if (!value.isString()) fail(QStringLiteral("%1: Feld „%2“ muss Text sein").arg(where, key));
    return value.toString();
}

std::optional<QString> optional_text(const QJsonObject& object, const QString& key, const QString& where) {
    const auto value = object.value(key);
    if (value.isUndefined() || value.isNull()) return std::nullopt;
    return text(object, key, where);
}

qint64 integer(const QJsonObject& object, const QString& key, const qint64 minimum, const qint64 maximum,
               const QString& where) {
    const auto value = object.value(key);
    const auto number = value.toInteger(std::numeric_limits<qint64>::min());
    if (!value.isDouble() || number < minimum || number > maximum) {
        fail(QStringLiteral("%1: Feld „%2“ muss eine ganze Zahl von %3 bis %4 sein")
                 .arg(where, key)
                 .arg(minimum)
                 .arg(maximum));
    }
    return number;
}

std::optional<qint64> optional_integer(const QJsonObject& object, const QString& key, const qint64 minimum,
                                       const qint64 maximum, const QString& where) {
    const auto value = object.value(key);
    if (value.isUndefined() || value.isNull()) return std::nullopt;
    return integer(object, key, minimum, maximum, where);
}

ByteVector bytes(const QJsonObject& object, const QString& where) {
    const auto decoded = QByteArray::fromBase64Encoding(text(object, QStringLiteral("raw"), where).toLatin1(),
                                                        QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded) fail(QStringLiteral("%1: Feld „raw“ enthält ungültige Base64-Daten").arg(where));
    return {decoded.decoded.begin(), decoded.decoded.end()};
}

std::optional<std::string> hash(const QJsonObject& object, const QString& key, const QString& where) {
    const auto value = optional_text(object, key, where);
    if (!value) return std::nullopt;
    const auto is_hex = [](const QChar ch) {
        return (ch >= u'0' && ch <= u'9') || (ch >= u'a' && ch <= u'f');
    };
    if (value->size() != 64 || !std::all_of(value->begin(), value->end(), is_hex)) {
        fail(QStringLiteral("%1: Feld „%2“ ist kein SHA-256-Wert").arg(where, key));
    }
    return value->toStdString();
}

// Older versions stored absolute paths. Only the file name is of use and shareable.
QString without_directory(const QString& path) {
    const auto separator = std::max(path.lastIndexOf(u'/'), path.lastIndexOf(u'\\'));
    return path.mid(separator + 1);
}

void collect_unknown(const QJsonObject& object, const QSet<QString>& known, QSet<QString>& unknown) {
    for (const auto& key : object.keys()) {
        if (!known.contains(key)) unknown.insert(key);
    }
}

const QSet<QString>& slot_fields() {
    static const QSet<QString> fields{
        QStringLiteral("raw"),          QStringLiteral("source_device_id"),
        QStringLiteral("source_bank"),  QStringLiteral("source_slot"),
        QStringLiteral("reverb_dependency_hash"), QStringLiteral("reverb_accepted_hash"),
        QStringLiteral("reverb_status"), QStringLiteral("category"),
        QStringLiteral("rating"),       QStringLiteral("notes"),
        QStringLiteral("original_position"), QStringLiteral("sequence")};
    return fields;
}

const QSet<QString>& project_fields() {
    static const QSet<QString> fields{
        QStringLiteral("format"),    QStringLiteral("schema_version"),   QStringLiteral("app_version"),
        QStringLiteral("label"),     QStringLiteral("device_id"),        QStringLiteral("source_bank_path"),
        QStringLiteral("next_sequence"), QStringLiteral("reverbs"),      QStringLiteral("slots")};
    return fields;
}

const QSet<QString>& reverb_fields() {
    static const QSet<QString> fields{QStringLiteral("number"), QStringLiteral("raw")};
    return fields;
}

QJsonObject slot_to_json(const BankProject& project, const PatchSlot& slot) {
    const auto device = slot.origin.device_id ? std::optional(slot.origin.device_id->value()) : std::nullopt;
    QJsonObject object{
        {QStringLiteral("raw"), encode(slot.patch.raw())},
        {QStringLiteral("source_device_id"), optional_number(device)},
        {QStringLiteral("source_bank"),
         slot.origin.bank.empty() ? QJsonValue(QJsonValue::Null) : QJsonValue(QString::fromStdString(slot.origin.bank))},
        {QStringLiteral("source_slot"), optional_number(slot.origin.slot)},
        {QStringLiteral("reverb_dependency_hash"), optional_text(slot.origin.reverb_sha256)},
        {QStringLiteral("reverb_status"), QLatin1StringView(stored_status(project.reverb_status(slot)))},
        {QStringLiteral("category"), QString::fromStdString(slot.category)},
        {QStringLiteral("rating"), slot.rating},
        {QStringLiteral("notes"), QString::fromStdString(slot.notes)},
        {QStringLiteral("original_position"), optional_number(slot.original_position)},
        {QStringLiteral("sequence"), static_cast<qint64>(slot.sequence)},
    };
    if (slot.accepted_reverb_sha256) {
        object.insert(QStringLiteral("reverb_accepted_hash"), optional_text(slot.accepted_reverb_sha256));
    }
    return object;
}

PatchSlot slot_from_json(const QJsonObject& object, const std::size_t index) {
    const auto where = QStringLiteral("Slot %1").arg(QString::fromStdString(application::slot_label(index)));
    auto patch = Patch::decode(bytes(object, where));
    if (!patch) {
        fail(QStringLiteral("%1: %2").arg(where, QString::fromStdString(patch.error().describe())),
             patch.error().code);
    }
    PatchSlot slot{.patch = std::move(patch).value()};
    constexpr qint64 last_slot = patch_count - 1;
    if (const auto device =
            optional_integer(object, QStringLiteral("source_device_id"), 0, DeviceId::maximum, where)) {
        slot.origin.device_id = DeviceId::from(static_cast<int>(*device));
    }
    slot.origin.bank = without_directory(
        optional_text(object, QStringLiteral("source_bank"), where).value_or(QString())).toStdString();
    if (const auto source = optional_integer(object, QStringLiteral("source_slot"), 0, last_slot, where)) {
        slot.origin.slot = static_cast<std::size_t>(*source);
    }
    slot.origin.reverb_sha256 = hash(object, QStringLiteral("reverb_dependency_hash"), where);
    slot.accepted_reverb_sha256 = hash(object, QStringLiteral("reverb_accepted_hash"), where);
    slot.category = optional_text(object, QStringLiteral("category"), where).value_or(QString()).toStdString();
    slot.rating = static_cast<int>(optional_integer(object, QStringLiteral("rating"), application::minimum_rating,
                                                    application::maximum_rating, where)
                                       .value_or(application::minimum_rating));
    slot.notes = optional_text(object, QStringLiteral("notes"), where).value_or(QString()).toStdString();
    if (const auto original = optional_integer(object, QStringLiteral("original_position"), 0, last_slot, where)) {
        slot.original_position = static_cast<std::size_t>(*original);
    }
    slot.sequence = static_cast<std::uint64_t>(
        optional_integer(object, QStringLiteral("sequence"), 0, max_sequence, where)
            .value_or(static_cast<qint64>(index)));
    return slot;
}

LoadedProject project_from_json(const QJsonObject& root) {
    const auto where = QStringLiteral("Projekt");
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("d50proj")) {
        fail(QStringLiteral("Die Datei ist kein D-50-Librarian-Projekt"));
    }
    if (root.value(QStringLiteral("schema_version")).toInteger(-1) != schema_version) {
        fail(QStringLiteral("Nicht unterstützte Projektversion; diese Anwendung liest Schema 1"),
             ErrorCode::unsupported_schema);
    }

    LoadedProject loaded;
    auto& project = loaded.project;
    loaded.app_version = root.value(QStringLiteral("app_version")).toString();
    project.label = text(root, QStringLiteral("label"), where).toStdString();
    project.device_id = *DeviceId::from(
        static_cast<int>(integer(root, QStringLiteral("device_id"), 0, DeviceId::maximum, where)));
    const auto source = optional_text(root, QStringLiteral("source_bank_path"), where).value_or(QString());
    project.source_name = without_directory(source).toStdString();
    project.next_sequence = static_cast<std::uint64_t>(
        optional_integer(root, QStringLiteral("next_sequence"), 0, max_sequence, where).value_or(0));

    const auto reverbs = root.value(QStringLiteral("reverbs"));
    if (!reverbs.isArray()) fail(QStringLiteral("Projekt: Die Reverb-Liste fehlt"));
    QSet<QString> unknown;
    for (const auto& item : reverbs.toArray()) {
        const auto object = item.toObject();
        collect_unknown(object, reverb_fields(), unknown);
        const auto number = static_cast<int>(integer(object, QStringLiteral("number"), first_bank_reverb,
                                                     last_bank_reverb, QStringLiteral("Reverb-Eintrag")));
        const auto name = QStringLiteral("Reverb %1").arg(number);
        if (project.reverbs.contains(number)) fail(QStringLiteral("%1 ist doppelt vorhanden").arg(name));
        auto reverb = Reverb::create(number, bytes(object, name));
        if (!reverb) fail(QString::fromStdString(reverb.error().describe()), reverb.error().code);
        project.reverbs[number] = std::make_shared<const Reverb>(std::move(reverb).value());
    }

    const auto slots = root.value(QStringLiteral("slots")).toArray();
    if (slots.size() != static_cast<qsizetype>(patch_count)) {
        fail(QStringLiteral("Projekt: Es werden genau 64 Sloteinträge erwartet"));
    }
    collect_unknown(root, project_fields(), unknown);
    bool legacy_rating = false;
    bool unknown_reverb_origin = false;
    for (std::size_t index = 0; index < patch_count; ++index) {
        const auto value = slots.at(static_cast<qsizetype>(index));
        if (value.isNull()) continue;
        if (!value.isObject()) {
            fail(QStringLiteral("Slot %1 ist weder leer noch ein Patch")
                     .arg(QString::fromStdString(application::slot_label(index))));
        }
        const auto object = value.toObject();
        collect_unknown(object, slot_fields(), unknown);
        auto slot = slot_from_json(object, index);
        if (!object.contains(QStringLiteral("reverb_dependency_hash"))) {
            legacy_rating = true;
            unknown_reverb_origin = unknown_reverb_origin || slot.patch.uses_bank_reverb();
        }
        project.slots[index] = std::make_shared<const PatchSlot>(std::move(slot));
    }

    if (legacy_rating) {
        loaded.notes.append(QStringLiteral(
            "Bewertungen stammen aus der Skala 0–5 der Version 0.2.1 und wurden unverändert übernommen; 0 bedeutet "
            "„nicht bewertet“."));
    }
    if (unknown_reverb_origin) {
        loaded.notes.append(QStringLiteral(
            "Das Projekt enthält keine Reverb-Herkunft. Patches mit Reverb 17–32 gelten als ungeklärt, bis der Reverb "
            "der Bank ausdrücklich übernommen wird."));
    }
    if (source != QString::fromStdString(project.source_name)) {
        loaded.notes.append(QStringLiteral("Vom Pfad der Quelldatei wird nur der Dateiname weitergeführt."));
    }
    if (!unknown.isEmpty()) {
        auto names = unknown.values();
        names.sort();
        loaded.notes.append(QStringLiteral("Unbekannte Felder werden beim Speichern nicht übernommen: %1")
                                .arg(names.join(QStringLiteral(", "))));
    }
    loaded.needs_backup = loaded.app_version != QLatin1StringView(version) || !unknown.isEmpty();
    return loaded;
}

}  // namespace

QByteArray serialize_project(const BankProject& project) {
    QJsonArray reverbs;
    for (const auto& [number, reverb] : project.reverbs) {
        reverbs.append(QJsonObject{{QStringLiteral("number"), number}, {QStringLiteral("raw"), encode(reverb->raw())}});
    }
    QJsonArray slots;
    for (const auto& slot : project.slots) {
        slots.append(slot ? QJsonValue(slot_to_json(project, *slot)) : QJsonValue(QJsonValue::Null));
    }
    const QJsonObject root{
        {QStringLiteral("format"), QStringLiteral("d50proj")},
        {QStringLiteral("schema_version"), schema_version},
        {QStringLiteral("app_version"), QLatin1StringView(version)},
        {QStringLiteral("label"), QString::fromStdString(project.label)},
        {QStringLiteral("device_id"), project.device_id.value()},
        {QStringLiteral("source_bank_path"), project.source_name.empty()
                                                 ? QJsonValue(QJsonValue::Null)
                                                 : QJsonValue(QString::fromStdString(project.source_name))},
        {QStringLiteral("next_sequence"), static_cast<qint64>(project.next_sequence)},
        {QStringLiteral("reverbs"), reverbs},
        {QStringLiteral("slots"), slots},
    };
    return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

Result<LoadedProject> parse_project(const QByteArray& json) {
    if (json.size() > max_project_file_size) {
        return Error{ErrorCode::input_too_large, "Die Projektdatei ist zu groß"};
    }
    QJsonParseError parse_error;
    const auto document = QJsonDocument::fromJson(json, &parse_error);
    if (parse_error.error != QJsonParseError::NoError) {
        return Error{ErrorCode::invalid_project,
                     "Die Projektdatei ist kein gültiges JSON: " + parse_error.errorString().toStdString(), std::nullopt,
                     static_cast<std::size_t>(parse_error.offset)};
    }
    try {
        return project_from_json(document.object());
    } catch (const InvalidProject& invalid) {
        return invalid.error;
    }
}

}  // namespace d50::storage
