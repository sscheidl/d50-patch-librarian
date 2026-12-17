#include "application/bank_release.hpp"

#include <d50/parameter_spec.hpp>

namespace d50::application {

BankReview review_bank(const BankProject& project) {
    BankReview review;
    review.missing_reverbs = project.missing_reverbs();
    for (std::size_t slot = 0; slot < patch_count; ++slot) {
        const auto& entry = project.slots[slot];
        if (!entry) {
            review.empty_slots.push_back(slot);
            continue;
        }
        const auto status = project.reverb_status(*entry);
        if (status == ReverbStatus::source_missing) review.unknown_reverb_slots.push_back(slot);
        if (status == ReverbStatus::conflict) review.conflicting_reverb_slots.push_back(slot);
        for (auto& issue : check_parameters(entry->patch)) review.patch_issues.emplace_back(slot, std::move(issue));
    }
    for (const auto& [number, reverb] : project.reverbs) {
        for (auto& issue : check_parameters(*reverb)) review.reverb_issues.push_back(std::move(issue));
    }
    return review;
}

Result<Bank> release_bank(const BankProject& project, const ReleaseDecisions decisions, const ReleaseTarget target) {
    const auto review = review_bank(project);
    if (!review.missing_reverbs.empty()) {
        return Error{ErrorCode::missing_reverbs,
                     "Die Reverbs 17–32 sind unvollständig. Bitte zuerst Reverbs aus einer Bank übernehmen."};
    }
    if (!review.empty_slots.empty() && !decisions.fill_empty_slots_with_init) {
        return Error{ErrorCode::empty_slots_unfilled, "Die Arbeitsbank enthält " +
                                                          std::to_string(review.empty_slots.size()) +
                                                          " leere Slots; das Auffüllen muss bestätigt werden."};
    }
    if (review.has_unresolved_reverbs() && !decisions.keep_unresolved_reverbs) {
        const auto count = review.unknown_reverb_slots.size() + review.conflicting_reverb_slots.size();
        return Error{ErrorCode::unresolved_reverbs,
                     std::to_string(count) + " Patches passen nicht nachweislich zu den Reverbs dieser Bank."};
    }
    if (target == ReleaseTarget::hardware && review.has_parameter_issues()) {
        const auto first = review.patch_issues.empty()
                               ? review.reverb_issues.front().describe()
                               : "Patch " + slot_label(review.patch_issues.front().first) + ", " +
                                     review.patch_issues.front().second.describe();
        return Error{ErrorCode::parameter_out_of_range,
                     "Senden gesperrt, weil Werte außerhalb der dokumentierten Bereiche liegen: " + first};
    }

    std::vector<Patch> patches;
    patches.reserve(patch_count);
    for (const auto& slot : project.slots) patches.push_back(slot ? slot->patch : Patch::init_saw());
    std::vector<Reverb> reverbs;
    reverbs.reserve(reverb_count);
    for (const auto& [number, reverb] : project.reverbs) reverbs.push_back(*reverb);
    return Bank::create(std::move(patches), std::move(reverbs), project.device_id);
}

Result<Patch> release_preview_patch(const BankProject& project, const std::size_t slot) {
    if (slot >= patch_count) return Error{ErrorCode::invalid_slot, "Slot liegt außerhalb von 1-1 bis 8-8"};
    const auto& entry = project.slots[slot];
    if (!entry) return Error{ErrorCode::empty_slot, "Der ausgewählte Slot ist leer"};
    if (const auto issues = check_parameters(entry->patch); !issues.empty()) {
        return Error{ErrorCode::parameter_out_of_range,
                     "Senden gesperrt, weil Werte außerhalb der dokumentierten Bereiche liegen: " +
                         issues.front().describe()};
    }
    return entry->patch;
}

std::string single_patch_file_name(const std::size_t slot, const Patch& patch) {
    // D-50 names contain only letters, digits, '-' and spaces, so they are always
    // valid file names once runs of spaces are collapsed.
    std::string name;
    for (const char ch : patch.name()) {
        if (ch != ' ') {
            name.push_back(ch);
        } else if (!name.empty() && name.back() != '_') {
            name.push_back('_');
        }
    }
    if (name.empty()) name = "Patch";
    return "0" + slot_label(slot) + "_" + name + ".syx";
}

}  // namespace d50::application
