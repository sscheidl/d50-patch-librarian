#include "ui/bank_controller.hpp"

#include "storage/file_io.hpp"
#include "ui/presentation.hpp"

#include <d50/bank.hpp>

#include <QDir>
#include <QFileInfo>

#include <algorithm>

namespace d50::ui {
namespace {

using application::InsertMode;
using application::SlotList;
using storage::OutputFile;
using storage::Overwrite;

// More files than this in one step are certainly a wrong folder.
constexpr qsizetype max_import_files = 512;

SlotList occupied(const application::BankProject& project, const SlotList& slots) {
    SlotList result;
    for (const auto slot : slots) {
        if (project.slots[slot]) result.push_back(slot);
    }
    return result;
}

}  // namespace

BankController::BankController(UserPrompts& prompts, QObject* parent) : QObject(parent), prompts_(prompts) {}

bool BankController::fail(const QString& title, const Error& error) {
    const auto detail = text(error);
    Q_EMIT log(tr("Fehler: %1 – %2 [%3]").arg(title, detail, QLatin1StringView(to_string(error.code))));
    prompts_.show_error(title, detail);
    return false;
}

void BankController::report_notes(const QString& title, const QStringList& notes) {
    if (notes.isEmpty()) return;
    for (const auto& note : notes) Q_EMIT log(tr("Hinweis: %1").arg(note));
    prompts_.show_information(title, notes.join(QStringLiteral("\n\n")));
}

bool BankController::apply(const Status& status, const QString& success) {
    if (!status) return fail(tr("Aktion nicht möglich"), status.error());
    Q_EMIT project_changed();
    Q_EMIT message(success);
    return true;
}

bool BankController::apply(const Result<SlotList>& result, const QString& success) {
    if (!result) return fail(tr("Aktion nicht möglich"), result.error());
    Q_EMIT project_changed();
    Q_EMIT slots_affected(result.value());
    Q_EMIT message(success);
    return true;
}

bool BankController::resolve_unsaved_changes() {
    if (!editor().is_dirty()) return true;
    switch (prompts_.ask_save_changes(text(project().label))) {
    case SaveChoice::save: return save();
    case SaveChoice::discard: return true;
    case SaveChoice::cancel: return false;
    }
    return false;
}

bool BankController::new_bank() {
    if (!resolve_unsaved_changes()) return false;
    const auto label = prompts_.ask_text(tr("Neue Bank"), tr("Name der Bank:"), tr("Neue Bank"));
    if (!label) return false;
    document_.create(*label);
    Q_EMIT project_changed();
    Q_EMIT slots_affected({0});
    Q_EMIT message(tr("Neue leere Bank erstellt"));
    return true;
}

bool BankController::open_dialog() {
    const auto path = prompts_.open_file(tr("Bank oder Projekt öffnen"),
                                         tr("D-50-Dateien (*.d50proj *.syx);;Alle Dateien (*)"));
    return !path.isEmpty() && open_path(path);
}

bool BankController::open_path(const QString& path) {
    if (!resolve_unsaved_changes()) return false;
    const auto report = document_.open(path);
    if (!report) return fail(tr("Datei konnte nicht geöffnet werden"), report.error());
    Q_EMIT project_changed();
    Q_EMIT slots_affected({0});
    Q_EMIT message(report.value().summary);
    Q_EMIT log(report.value().summary);
    report_notes(tr("Hinweise zur geöffneten Datei"), report.value().notes);
    return true;
}

bool BankController::save() {
    if (document_.path().isEmpty()) return save_as();
    const auto saved = document_.save();
    if (!saved) return fail(tr("Projekt konnte nicht gespeichert werden"), saved.error());
    report_saved(saved.value());
    return true;
}

void BankController::report_saved(const QString& backup) {
    Q_EMIT project_changed();
    const auto name = QFileInfo(document_.path()).fileName();
    const auto success = backup.isEmpty() ? tr("Projekt gespeichert: %1").arg(name)
                                          : tr("Projekt gespeichert: %1, vorherige Fassung gesichert als %2")
                                                .arg(name, QFileInfo(backup).fileName());
    Q_EMIT message(success);
    Q_EMIT log(success);
}

bool BankController::save_as() {
    auto suggestion = storage::suggested_file_name(project(), QStringLiteral("d50proj"));
    if (!document_.path().isEmpty()) suggestion = QFileInfo(document_.path()).dir().filePath(suggestion);
    const auto path = prompts_.save_file(tr("Projekt speichern unter"), suggestion, tr("D-50-Projekt (*.d50proj)"));
    if (path.isEmpty()) return false;
    const auto saved = document_.save_as(path, Overwrite::confirmed);
    if (!saved) return fail(tr("Projekt konnte nicht gespeichert werden"), saved.error());
    report_saved(saved.value());
    return true;
}

std::optional<Bank> BankController::release_bank(const application::ReleaseTarget target) {
    const auto review = application::review_bank(project());
    application::ReleaseDecisions decisions;
    const auto title = tr("Bank prüfen");
    // Questions make sense only if the bank can be completed at all.
    const bool blocked = !review.missing_reverbs.empty() ||
                         (target == application::ReleaseTarget::hardware && review.has_parameter_issues());
    if (!blocked && !review.empty_slots.empty()) {
        decisions.fill_empty_slots_with_init = prompts_.confirm(
            title,
            tr("%1 Slots sind leer: %2\n\nEine D-50-Bank braucht 64 Patches. Sollen die leeren Slots nur in der "
               "Ausgabe mit INIT SAW gefüllt werden? Die Arbeitsbank bleibt unverändert.")
                .arg(review.empty_slots.size())
                .arg(slot_list_text(review.empty_slots)),
            tr("Mit INIT SAW füllen"));
        if (!decisions.fill_empty_slots_with_init) return std::nullopt;
    }
    if (!blocked && review.has_unresolved_reverbs()) {
        QStringList details;
        if (!review.conflicting_reverb_slots.empty()) {
            details.append(tr("Anderer Reverb als im Original: %1")
                               .arg(slot_list_text(review.conflicting_reverb_slots)));
        }
        if (!review.unknown_reverb_slots.empty()) {
            details.append(tr("Original-Reverb unbekannt: %1").arg(slot_list_text(review.unknown_reverb_slots)));
        }
        decisions.keep_unresolved_reverbs =
            prompts_.confirm(title,
                             tr("Einige Patches klingen mit den Reverbs dieser Bank möglicherweise anders.\n\n%1")
                                 .arg(details.join(u'\n')),
                             tr("Trotzdem fortfahren"));
        if (!decisions.keep_unresolved_reverbs) return std::nullopt;
    }
    auto bank = application::release_bank(project(), decisions, target);
    if (!bank) {
        fail(tr("Bank ist noch nicht vollständig nutzbar"), bank.error());
        return std::nullopt;
    }
    return std::move(bank).value();
}

bool BankController::export_bank() {
    const auto bank = release_bank(application::ReleaseTarget::file);
    if (!bank) return false;
    const auto path = prompts_.save_file(tr("Bank als SysEx exportieren"),
                                         storage::suggested_file_name(project(), QStringLiteral("syx")),
                                         tr("SysEx (*.syx)"));
    if (path.isEmpty()) return false;
    const auto written =
        storage::write_file({path, serialize_bank(*bank, project().device_id)}, Overwrite::confirmed);
    if (!written) return fail(tr("Bank konnte nicht exportiert werden"), written.error());
    const auto success = tr("Bank exportiert: %1 (64 Patches, Reverbs 17–32)").arg(QFileInfo(path).fileName());
    Q_EMIT message(success);
    Q_EMIT log(success);
    return true;
}

bool BankController::export_all_patches() {
    SlotList all(patch_count);
    for (std::size_t slot = 0; slot < all.size(); ++slot) all[slot] = slot;
    return export_patches(all);
}

bool BankController::export_patches(const SlotList& slots) {
    const auto selected = occupied(project(), slots);
    const auto title = tr("Patches exportieren");
    if (selected.empty()) {
        return fail(title, {ErrorCode::empty_slot, tr("Es ist kein belegter Slot ausgewählt").toStdString()});
    }

    std::vector<OutputFile> files;
    auto overwrite = Overwrite::confirmed;
    if (selected.size() == 1) {
        const auto& patch = project().slots[selected.front()]->patch;
        const auto path =
            prompts_.save_file(title, text(application::single_patch_file_name(selected.front(), patch)),
                               tr("SysEx (*.syx)"));
        if (path.isEmpty()) return false;
        files.push_back({path, serialize_single_patch(patch, project().device_id)});
    } else {
        const auto directory = prompts_.choose_directory(tr("Zielordner für %1 Patches").arg(selected.size()));
        if (directory.isEmpty()) return false;
        files = storage::single_patch_files(project(), selected, directory);
        const auto existing = storage::existing_targets(files);
        overwrite = existing.isEmpty() ? Overwrite::forbidden : Overwrite::confirmed;
        if (!existing.isEmpty() &&
            !prompts_.confirm(title,
                              tr("%1 Dateien sind bereits vorhanden und würden ersetzt:\n%2")
                                  .arg(existing.size())
                                  .arg(existing.mid(0, 10).join(u'\n')),
                              tr("Ersetzen"))) {
            return false;
        }
    }
    if (const auto written = storage::write_files(files, overwrite); !written) return fail(title, written.error());

    const bool needs_reverb = std::any_of(selected.begin(), selected.end(), [this](const std::size_t slot) {
        return project().slots[slot]->patch.uses_bank_reverb();
    });
    auto success = tr("%1 Patches exportiert").arg(files.size());
    if (needs_reverb) success += tr(" – Reverbs 17–32 sind in Einzelpatches nicht enthalten");
    Q_EMIT message(success);
    Q_EMIT log(success);
    return true;
}

bool BankController::import_files(const std::size_t start) {
    return import_paths(prompts_.open_files(tr("Einzelpatches importieren"), tr("SysEx (*.syx);;Alle Dateien (*)")),
                        start);
}

bool BankController::import_directory(const std::size_t start) {
    const auto path = prompts_.choose_directory(tr("Ordner mit Einzelpatches"));
    if (path.isEmpty()) return false;
    const QDir directory(path);
    QStringList paths;
    for (const auto& name : directory.entryList({QStringLiteral("*.syx")}, QDir::Files, QDir::Name)) {
        paths.append(directory.filePath(name));
    }
    if (paths.isEmpty()) {
        return fail(tr("Ordner importieren"),
                    {ErrorCode::not_single_patch, tr("Der Ordner enthält keine .syx-Dateien").toStdString()});
    }
    return import_paths(paths, start);
}

bool BankController::import_paths(const QStringList& paths, const std::size_t start) {
    if (paths.isEmpty()) return false;
    const auto title = tr("Patches importieren");
    if (paths.size() > max_import_files) {
        return fail(title, {ErrorCode::input_too_large,
                            tr("%1 Dateien auf einmal sind zu viele").arg(paths.size()).toStdString()});
    }
    std::vector<application::ImportedPatch> patches;
    QStringList rejected;
    std::size_t out_of_range = 0;
    for (const auto& path : paths) {
        auto source = storage::read_import_source(path);
        if (!source) {
            rejected.append(text(source.error()));
        } else if (source.value().patches.size() != 1) {
            rejected.append(tr("„%1“ ist eine vollständige Bank; bitte „Aus Bank importieren“ verwenden")
                                .arg(source.value().name));
        } else {
            if (!source.value().parameter_issues.empty()) ++out_of_range;
            patches.push_back(std::move(source.value().patches.front()));
        }
    }
    for (const auto& reason : rejected) Q_EMIT log(tr("Nicht importierbar: %1").arg(reason));
    if (patches.empty()) return fail(title, {ErrorCode::not_single_patch, rejected.join(u'\n').toStdString()});
    if (!rejected.isEmpty() &&
        !prompts_.confirm(title,
                          tr("%1 von %2 Dateien können nicht importiert werden:\n%3")
                              .arg(rejected.size())
                              .arg(paths.size())
                              .arg(rejected.mid(0, 10).join(u'\n')),
                          tr("%1 gültige importieren").arg(patches.size()))) {
        return false;
    }
    auto success = tr("%1 Patches importiert").arg(patches.size());
    if (out_of_range > 0) {
        success += tr(" – %1 mit Werten außerhalb der dokumentierten Bereiche").arg(out_of_range);
    }
    return apply(document_.editor().insert(patches, start, InsertMode::free_slots), success);
}

std::optional<storage::ImportSource> BankController::choose_bank(const QString& title) {
    const auto path = prompts_.open_file(title, tr("SysEx (*.syx);;Alle Dateien (*)"));
    if (path.isEmpty()) return std::nullopt;
    auto source = storage::read_import_source(path);
    if (!source) {
        fail(title, source.error());
        return std::nullopt;
    }
    if (source.value().reverbs.empty()) {
        fail(title, {ErrorCode::not_full_bank,
                     tr("„%1“ ist keine vollständige Bank").arg(source.value().name).toStdString()});
        return std::nullopt;
    }
    return std::move(source).value();
}

bool BankController::import_from_bank(const std::size_t start) {
    const auto source = choose_bank(tr("Patches aus Bank importieren"));
    if (!source) return false;
    const auto choice = prompts_.choose_bank_patches(*source, editor(), start);
    if (!choice || choice->source_slots.empty()) return false;
    std::vector<application::ImportedPatch> patches;
    for (const auto slot : choice->source_slots) patches.push_back(source->patches.at(slot));
    return apply(document_.editor().insert(patches, start, choice->mode,
                                           choice->take_reverbs ? &source->reverbs : nullptr),
                 tr("%1 Patches aus %2 importiert").arg(patches.size()).arg(source->name));
}

bool BankController::take_reverbs_from_bank() {
    const auto source = choose_bank(tr("Reverbs 17–32 aus Bank übernehmen"));
    if (!source) return false;
    if (!apply(document_.editor().set_reverbs(source->reverbs), {})) return false;
    const auto review = application::review_bank(project());
    const auto unresolved = review.conflicting_reverb_slots.size() + review.unknown_reverb_slots.size();
    auto success = tr("Reverbs 17–32 aus %1 übernommen").arg(source->name);
    if (unresolved > 0) success += tr(" – %1 Patches sind noch ungeklärt").arg(unresolved);
    Q_EMIT message(success);
    Q_EMIT log(success);
    return true;
}

bool BankController::undo() {
    const auto description = text(editor().undo_text());
    if (!document_.editor().undo()) return false;
    Q_EMIT project_changed();
    Q_EMIT message(tr("Rückgängig: %1").arg(description));
    return true;
}

bool BankController::redo() {
    const auto description = text(editor().redo_text());
    if (!document_.editor().redo()) return false;
    Q_EMIT project_changed();
    Q_EMIT message(tr("Wiederholt: %1").arg(description));
    return true;
}

bool BankController::rename(const std::size_t slot) {
    if (slot >= patch_count || !project().slots[slot]) return false;
    const auto name = prompts_.ask_patch_name(text(project().slots[slot]->patch.name()));
    if (!name) return false;
    return apply(document_.editor().rename(slot, name->toStdString()),
                 tr("Patch %1 umbenannt").arg(slot_text(slot)));
}

bool BankController::initialize(const SlotList& slots) {
    const auto replaced = occupied(project(), slots);
    if (!replaced.empty() &&
        !prompts_.confirm(tr("INIT SAW einsetzen"),
                          tr("Diese belegten Slots würden ersetzt: %1").arg(slot_list_text(replaced)),
                          tr("Ersetzen"))) {
        return false;
    }
    return apply(document_.editor().initialize(slots), tr("INIT SAW in %1 Slots eingesetzt").arg(slots.size()));
}

bool BankController::clear(const SlotList& slots) {
    const auto count = occupied(project(), slots).size();
    return apply(document_.editor().clear(slots), tr("%1 Slots geleert").arg(count));
}

bool BankController::remove_and_close_gap(const SlotList& slots) {
    return apply(document_.editor().remove_and_close_gap(slots), tr("Gelöscht, folgende Patches sind nachgerückt"));
}

bool BankController::move(const SlotList& slots, const std::size_t target) {
    if (slots.empty()) return false;
    if (!apply(document_.editor().move(slots, target), tr("Patches nach %1 verschoben").arg(slot_text(target)))) {
        return false;
    }
    const auto first = *std::min_element(slots.begin(), slots.end());
    SlotList moved;
    for (const auto slot : slots) moved.push_back(slot - first + target);
    Q_EMIT slots_affected(moved);
    return true;
}

bool BankController::sort(const application::SortKey key, const bool descending) {
    return apply(document_.editor().sort(key, descending), tr("Bank sortiert, leere Slots stehen am Ende"));
}

bool BankController::copy(const SlotList& slots) {
    const auto count = document_.editor().copy(slots);
    Q_EMIT message(count == 0 ? tr("Nichts zu kopieren") : tr("%1 Patches kopiert").arg(count));
    return count != 0;
}

bool BankController::cut(const SlotList& slots) {
    return apply(document_.editor().cut(slots), tr("Patches ausgeschnitten"));
}

bool BankController::paste(const std::size_t start, const InsertMode mode) {
    const auto plan = editor().plan_insertion(editor().clipboard_size(), start, mode);
    if (plan && !plan.value().overwritten.empty() &&
        !prompts_.confirm(tr("Einfügen und ersetzen"),
                          tr("Diese belegten Slots würden ersetzt: %1")
                              .arg(slot_list_text(plan.value().overwritten)),
                          tr("Ersetzen"))) {
        return false;
    }
    return apply(document_.editor().paste(start, mode), tr("Patches eingefügt"));
}

bool BankController::duplicate(const SlotList& slots) {
    return apply(document_.editor().duplicate(slots), tr("Patches in freie Slots dupliziert"));
}

bool BankController::accept_project_reverb(const SlotList& slots) {
    return apply(document_.editor().accept_project_reverb(slots), tr("Reverb der Bank für die Auswahl übernommen"));
}

bool BankController::update_metadata(const SlotList& slots, const application::MetadataChange& change) {
    return apply(document_.editor().update_metadata(slots, change), tr("Patchdetails übernommen"));
}

bool BankController::set_label(const QString& label) {
    const auto trimmed = label.trimmed();
    if (trimmed.isEmpty() || trimmed == text(project().label)) {
        Q_EMIT project_changed();  // restores the shown name
        return false;
    }
    return apply(document_.editor().set_label(trimmed.toStdString()), tr("Bankname geändert"));
}

bool BankController::set_device_id(const DeviceId device) {
    if (device == project().device_id) return false;
    return apply(document_.editor().set_device_id(device), tr("Device ID: %1").arg(device_text(device)));
}

bool BankController::adopt_received_bank(const Bank& bank, const std::uint64_t expected_revision) {
    const auto title = tr("Empfangene Bank übernehmen");
    if (editor().revision() != expected_revision &&
        !prompts_.confirm(title,
                          tr("Die Arbeitsbank wurde seit dem Start des Empfangs geändert. Die empfangene Bank ersetzt "
                             "den gesamten aktuellen Inhalt; mit „Rückgängig“ lässt er sich zurückholen."),
                          tr("Arbeitsbank ersetzen"))) {
        return false;
    }
    // Undo ends with the session, so unsaved changes need their own decision.
    if (!resolve_unsaved_changes()) return false;
    auto received = application::BankProject::from_bank(bank, tr("D-50-Empfang").toStdString());
    received.label = tr("Vom D-50 empfangen").toStdString();
    const auto success = tr("Empfangene Bank übernommen");
    if (!apply(document_.editor().adopt(std::move(received), title.toStdString()), success)) return false;
    Q_EMIT log(success);
    return true;
}

}  // namespace d50::ui
