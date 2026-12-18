#include "application/bank_project.hpp"

#include <algorithm>
#include <iterator>
#include <set>

namespace d50::application {
namespace {

template <typename T>
bool same_content(const std::shared_ptr<const T>& left, const std::shared_ptr<const T>& right) {
    if (left == right) return true;
    return left && right && *left == *right;
}

}  // namespace

BankProject BankProject::from_bank(const Bank& bank, std::string source_name) {
    BankProject project;
    project.source_name = std::move(source_name);
    project.device_id = bank.device_id();
    for (const auto& reverb : bank.reverbs()) {
        project.reverbs[reverb.number()] = std::make_shared<const Reverb>(reverb);
    }
    for (std::size_t slot = 0; slot < patch_count; ++slot) {
        PatchSlot entry{.patch = bank.patches()[slot], .origin = origin_in_bank(bank, slot, project.source_name)};
        entry.original_position = slot;
        entry.sequence = slot;
        project.slots[slot] = std::make_shared<const PatchSlot>(std::move(entry));
    }
    project.next_sequence = patch_count;
    return project;
}

std::uint64_t BankProject::take_sequence() {
    std::set<std::uint64_t> used;
    for (const auto& slot : slots) {
        if (slot) used.insert(slot->sequence);
    }
    if (!used.empty()) next_sequence = std::max(next_sequence, *used.rbegin() + 1);
    if (next_sequence >= max_sequence) {
        for (auto& slot : slots) {
            if (!slot) continue;
            auto renumbered = *slot;
            renumbered.sequence = static_cast<std::uint64_t>(std::distance(used.begin(), used.find(slot->sequence)));
            slot = std::make_shared<const PatchSlot>(std::move(renumbered));
        }
        next_sequence = used.size();
    }
    return next_sequence++;
}

std::size_t BankProject::occupied_count() const {
    return static_cast<std::size_t>(
        std::count_if(slots.begin(), slots.end(), [](const auto& slot) { return slot != nullptr; }));
}

std::vector<std::size_t> BankProject::empty_slots() const {
    std::vector<std::size_t> result;
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        if (!slots[slot]) result.push_back(slot);
    }
    return result;
}

std::vector<int> BankProject::missing_reverbs() const {
    std::vector<int> result;
    for (int number = first_bank_reverb; number <= last_bank_reverb; ++number) {
        if (!reverbs.contains(number)) result.push_back(number);
    }
    return result;
}

ReverbStatus BankProject::reverb_status(const PatchSlot& slot) const {
    if (!slot.patch.uses_bank_reverb()) return ReverbStatus::fixed;
    const auto target = reverbs.find(slot.patch.reverb_type());
    if (target == reverbs.end()) return ReverbStatus::source_missing;
    const auto& hash = target->second->sha256();
    if (slot.origin.reverb_sha256 == hash) return ReverbStatus::matching;
    if (slot.accepted_reverb_sha256 == hash) return ReverbStatus::accepted;
    return slot.origin.reverb_sha256 ? ReverbStatus::conflict : ReverbStatus::source_missing;
}

bool BankProject::operator==(const BankProject& other) const {
    return label == other.label && device_id == other.device_id && source_name == other.source_name &&
           next_sequence == other.next_sequence &&
           std::equal(slots.begin(), slots.end(), other.slots.begin(), same_content<PatchSlot>) &&
           std::equal(reverbs.begin(), reverbs.end(), other.reverbs.begin(), other.reverbs.end(),
                      [](const auto& left, const auto& right) {
                          return left.first == right.first && same_content(left.second, right.second);
                      });
}

PatchOrigin origin_in_bank(const Bank& bank, const std::size_t slot, std::string source_name) {
    PatchOrigin origin{bank.device_id(), std::move(source_name), slot, std::nullopt};
    const auto& patch = bank.patches().at(slot);
    if (patch.uses_bank_reverb()) {
        const auto index = static_cast<std::size_t>(patch.reverb_type() - first_bank_reverb);
        origin.reverb_sha256 = bank.reverbs()[index].sha256();
    }
    return origin;
}

PatchOrigin origin_of_single(const SinglePatch& single, std::string source_name) {
    // A single-patch dump carries no reverb memory, so its reverb stays unknown.
    return {single.device_id, std::move(source_name), single.source_slot, std::nullopt};
}

std::string slot_label(const std::size_t slot) {
    return std::to_string(slot / 8 + 1) + '-' + std::to_string(slot % 8 + 1);
}

}  // namespace d50::application
