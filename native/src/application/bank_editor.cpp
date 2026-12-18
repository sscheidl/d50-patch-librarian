#include "application/bank_editor.hpp"

#include <algorithm>

namespace d50::application {
namespace {

using SlotPtr = std::shared_ptr<const PatchSlot>;

// Sorted, unique and in range, so every command treats a selection the same way.
Result<SlotList> normalized(SlotList slots) {
    std::sort(slots.begin(), slots.end());
    slots.erase(std::unique(slots.begin(), slots.end()), slots.end());
    if (!slots.empty() && slots.back() >= patch_count) {
        return Error{ErrorCode::invalid_slot, "Slot liegt außerhalb von 1-1 bis 8-8"};
    }
    return slots;
}

void modify(SlotPtr& slot, const std::function<void(PatchSlot&)>& edit) {
    auto copy = *slot;
    edit(copy);
    slot = std::make_shared<const PatchSlot>(std::move(copy));
}

std::string lower_ascii(std::string text) {
    for (auto& ch : text) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    }
    return text;
}

std::function<bool(const PatchSlot&, const PatchSlot&)> ordering(const SortKey key) {
    switch (key) {
    case SortKey::name:
        return [](const PatchSlot& a, const PatchSlot& b) {
            return lower_ascii(a.patch.name()) < lower_ascii(b.patch.name());
        };
    case SortKey::category:
        return [](const PatchSlot& a, const PatchSlot& b) {
            return lower_ascii(a.category) < lower_ascii(b.category);
        };
    case SortKey::reverb:
        return [](const PatchSlot& a, const PatchSlot& b) { return a.patch.reverb_type() < b.patch.reverb_type(); };
    case SortKey::rating:
        return [](const PatchSlot& a, const PatchSlot& b) { return a.rating < b.rating; };
    case SortKey::original_order:
        break;
    }
    // Patches without an original position follow in the order they were added.
    return [](const PatchSlot& a, const PatchSlot& b) {
        const auto rank = [](const PatchSlot& slot) {
            return std::pair(!slot.original_position.has_value(),
                             slot.original_position ? std::uint64_t{*slot.original_position} : slot.sequence);
        };
        return rank(a) < rank(b);
    };
}

Status replace_reverbs(BankProject& project, const std::vector<Reverb>& reverbs) {
    std::map<int, std::shared_ptr<const Reverb>> complete;
    for (const auto& reverb : reverbs) complete[reverb.number()] = std::make_shared<const Reverb>(reverb);
    if (complete.size() != reverb_count) {
        return Error{ErrorCode::missing_reverbs, "Eine Reverb-Basis muss alle Programme 17 bis 32 enthalten"};
    }
    project.reverbs = std::move(complete);
    return ok();
}

}  // namespace

BankEditor::BankEditor(BankProject project) { open_project(std::move(project), true); }

void BankEditor::open_project(BankProject project, const bool saved) {
    history_.clear();
    history_.push_back({std::move(project), ++last_revision_, ++last_document_, {}});
    position_ = 0;
    saved_revision_ = saved ? std::optional(last_revision_) : std::nullopt;
}

std::string BankEditor::undo_text() const { return can_undo() ? current().description : std::string(); }

std::string BankEditor::redo_text() const {
    return can_redo() ? history_[position_ + 1].description : std::string();
}

bool BankEditor::undo() {
    if (!can_undo()) return false;
    --position_;
    return true;
}

bool BankEditor::redo() {
    if (!can_redo()) return false;
    ++position_;
    return true;
}

Status BankEditor::change(std::string description, const std::function<Status(BankProject&)>& operation) {
    auto project = current().project;
    if (auto result = operation(project); !result) return result;
    if (project == current().project) return ok();
    history_.resize(position_ + 1);
    history_.push_back({std::move(project), ++last_revision_, current().document, std::move(description)});
    if (history_.size() > undo_limit + 1) history_.erase(history_.begin());
    position_ = history_.size() - 1;
    return ok();
}

Status BankEditor::adopt(BankProject project, std::string description) {
    const auto before = revision();
    const auto status = change(std::move(description), [&project](BankProject& target) {
        target = std::move(project);
        return ok();
    });
    if (revision() != before) history_[position_].document = ++last_document_;
    return status;
}

Status BankEditor::set_label(std::string label) {
    return change("Bankname ändern", [&label](BankProject& project) {
        project.label = std::move(label);
        return ok();
    });
}

Status BankEditor::set_device_id(const DeviceId device) {
    return change("Device ID ändern", [device](BankProject& project) {
        project.device_id = device;
        return ok();
    });
}

Status BankEditor::rename(const std::size_t slot, const std::string_view name) {
    return change("Patch umbenennen", [slot, name](BankProject& project) -> Status {
        if (slot >= patch_count) return Error{ErrorCode::invalid_slot, "Slot liegt außerhalb von 1-1 bis 8-8"};
        if (!project.slots[slot]) return Error{ErrorCode::empty_slot, "Ein leerer Slot hat keinen Namen"};
        auto renamed = project.slots[slot]->patch.renamed(name);
        if (!renamed) return renamed.error();
        modify(project.slots[slot], [&renamed](PatchSlot& entry) { entry.patch = std::move(renamed).value(); });
        return ok();
    });
}

Status BankEditor::update_metadata(const SlotList& slots, const MetadataChange& change_request) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    const auto& request = change_request;
    if (request.rating && (*request.rating < minimum_rating || *request.rating > maximum_rating)) {
        return Error{ErrorCode::invalid_rating, "Die Bewertung muss zwischen 1 und 6 liegen oder leer sein"};
    }
    return change("Patchdetails ändern", [&](BankProject& project) {
        for (const auto index : selection.value()) {
            if (!project.slots[index]) continue;
            modify(project.slots[index], [&request](PatchSlot& entry) {
                if (request.category) entry.category = *request.category;
                if (request.rating) entry.rating = *request.rating;
                if (request.notes) entry.notes = *request.notes;
            });
        }
        return ok();
    });
}

Status BankEditor::accept_project_reverb(const SlotList& slots) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    return change("Reverb der Bank übernehmen", [&](BankProject& project) -> Status {
        for (const auto index : selection.value()) {
            auto& slot = project.slots[index];
            if (!slot || !slot->patch.uses_bank_reverb()) continue;
            const auto target = project.reverbs.find(slot->patch.reverb_type());
            if (target == project.reverbs.end()) {
                return Error{ErrorCode::missing_reverbs, "Patch " + slot_label(index) + ": Reverb " +
                                                             std::to_string(slot->patch.reverb_type()) +
                                                             " ist in dieser Bank nicht vorhanden"};
            }
            if (project.reverb_status(*slot) == ReverbStatus::matching) continue;
            modify(slot, [&target](PatchSlot& entry) { entry.accepted_reverb_sha256 = target->second->sha256(); });
        }
        return ok();
    });
}

Status BankEditor::set_reverbs(const std::vector<Reverb>& reverbs) {
    return change("Reverbs 17–32 übernehmen",
                  [&reverbs](BankProject& project) { return replace_reverbs(project, reverbs); });
}

Status BankEditor::clear(const SlotList& slots) { return empty_out("Slots leeren", slots); }

Status BankEditor::empty_out(std::string description, const SlotList& slots) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    return change(std::move(description), [&selection](BankProject& project) {
        for (const auto index : selection.value()) project.slots[index].reset();
        return ok();
    });
}

Status BankEditor::initialize(const SlotList& slots) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    return change("INIT SAW einsetzen", [&selection](BankProject& project) {
        for (const auto index : selection.value()) {
            PatchSlot entry{.patch = Patch::init_saw()};
            entry.sequence = project.take_sequence();
            project.slots[index] = std::make_shared<const PatchSlot>(std::move(entry));
        }
        return ok();
    });
}

Status BankEditor::remove_and_close_gap(const SlotList& slots) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    return change("Löschen und nachrücken", [&selection](BankProject& project) {
        for (const auto index : selection.value()) project.slots[index].reset();
        // Only the gaps of the selection close; other empty slots keep their meaning.
        std::size_t write = 0;
        for (std::size_t read = 0; read < patch_count; ++read) {
            if (std::binary_search(selection.value().begin(), selection.value().end(), read)) continue;
            project.slots[write++] = project.slots[read];
        }
        for (; write < patch_count; ++write) project.slots[write].reset();
        return ok();
    });
}

Status BankEditor::move(const SlotList& slots, const std::size_t target) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    const auto& sources = selection.value();
    if (sources.empty()) return ok();
    if (target >= patch_count || target + (sources.back() - sources.front()) >= patch_count) {
        return Error{ErrorCode::invalid_slot, "Die Auswahl passt ab diesem Slot nicht mehr in die Bank"};
    }
    return change("Patches verschieben", [&](BankProject& project) {
        const auto before = project.slots;
        std::array<bool, patch_count> is_target{};
        SlotList displaced;
        for (const auto source : sources) {
            const auto destination = source - sources.front() + target;
            is_target[destination] = true;
            project.slots[destination] = before[source];
            if (!std::binary_search(sources.begin(), sources.end(), destination)) displaced.push_back(destination);
        }
        auto next = displaced.begin();
        for (const auto source : sources) {
            if (!is_target[source]) project.slots[source] = before[*next++];
        }
        return ok();
    });
}

Status BankEditor::sort(const SortKey key, const bool descending) {
    return change("Patches sortieren", [key, descending](BankProject& project) {
        std::vector<SlotPtr> occupied;
        for (auto& slot : project.slots) {
            if (slot) occupied.push_back(std::move(slot));
            slot.reset();
        }
        const auto less = ordering(key);
        std::stable_sort(occupied.begin(), occupied.end(), [&](const SlotPtr& a, const SlotPtr& b) {
            return descending ? less(*b, *a) : less(*a, *b);
        });
        std::move(occupied.begin(), occupied.end(), project.slots.begin());
        return ok();
    });
}

Result<InsertionPlan> BankEditor::plan_insertion(const std::size_t count, const std::size_t start,
                                                 const InsertMode mode) const {
    if (start >= patch_count) return Error{ErrorCode::invalid_slot, "Zielslot liegt außerhalb von 1-1 bis 8-8"};
    InsertionPlan plan;
    if (mode == InsertMode::replace) {
        if (count > patch_count - start) {
            return Error{ErrorCode::insufficient_capacity,
                         "Ab Slot " + slot_label(start) + " ist nur Platz für " +
                             std::to_string(patch_count - start) + " von " + std::to_string(count) + " Patches"};
        }
        for (std::size_t slot = start; slot < start + count; ++slot) {
            plan.targets.push_back(slot);
            if (project().slots[slot]) plan.overwritten.push_back(slot);
        }
        return plan;
    }
    for (std::size_t step = 0; step < patch_count && plan.targets.size() < count; ++step) {
        const auto slot = (start + step) % patch_count;
        if (!project().slots[slot]) plan.targets.push_back(slot);
    }
    if (plan.targets.size() < count) {
        return Error{ErrorCode::insufficient_capacity, "Nicht genügend freie Slots: benötigt " +
                                                           std::to_string(count) + ", frei " +
                                                           std::to_string(plan.targets.size())};
    }
    return plan;
}

Result<SlotList> BankEditor::place(std::string description, std::vector<PatchSlot> entries, const std::size_t start,
                                   const InsertMode mode, const std::vector<Reverb>* reverbs) {
    const auto plan = plan_insertion(entries.size(), start, mode);
    if (!plan) return plan.error();
    const auto& targets = plan.value().targets;
    auto status = change(std::move(description), [&](BankProject& project) -> Status {
        if (reverbs != nullptr) {
            if (auto replaced = replace_reverbs(project, *reverbs); !replaced) return replaced;
        }
        for (std::size_t index = 0; index < entries.size(); ++index) {
            entries[index].sequence = project.take_sequence();
            project.slots[targets[index]] = std::make_shared<const PatchSlot>(std::move(entries[index]));
        }
        return ok();
    });
    if (!status) return status.error();
    return targets;
}

Result<SlotList> BankEditor::insert(const std::vector<ImportedPatch>& patches, const std::size_t start,
                                    const InsertMode mode, const std::vector<Reverb>* reverbs) {
    std::vector<PatchSlot> entries;
    entries.reserve(patches.size());
    for (const auto& imported : patches) {
        PatchSlot entry{.patch = imported.patch, .origin = imported.origin};
        entry.original_position = imported.origin.slot;
        entries.push_back(std::move(entry));
    }
    return place("Patches importieren", std::move(entries), start, mode, reverbs);
}

Result<SlotList> BankEditor::duplicate(const SlotList& slots) {
    auto selection = normalized(slots);
    if (!selection) return selection.error();
    std::vector<PatchSlot> entries;
    for (const auto index : selection.value()) {
        if (project().slots[index]) entries.push_back(*project().slots[index]);
    }
    if (entries.empty()) return Error{ErrorCode::empty_slot, "Es ist kein belegter Slot ausgewählt"};
    return place("Patches duplizieren", std::move(entries), (selection.value().back() + 1) % patch_count,
                 InsertMode::free_slots, nullptr);
}

std::size_t BankEditor::copy(const SlotList& slots) {
    const auto selection = normalized(slots);
    if (!selection) return 0;
    std::vector<PatchSlot> copied;
    for (const auto index : selection.value()) {
        if (project().slots[index]) copied.push_back(*project().slots[index]);
    }
    if (copied.empty()) return 0;  // keeps the previous clipboard
    clipboard_ = std::move(copied);
    return clipboard_.size();
}

Status BankEditor::cut(const SlotList& slots) {
    if (copy(slots) == 0) return Error{ErrorCode::empty_slot, "Es ist kein belegter Slot ausgewählt"};
    return empty_out("Patches ausschneiden", slots);
}

Result<SlotList> BankEditor::paste(const std::size_t start, const InsertMode mode) {
    if (clipboard_.empty()) return Error{ErrorCode::empty_slot, "Die Zwischenablage ist leer"};
    return place("Patches einfügen", clipboard_, start, mode, nullptr);
}

}  // namespace d50::application
