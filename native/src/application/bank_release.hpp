#pragma once

#include "application/bank_project.hpp"

#include <d50/bank.hpp>

#include <string>
#include <utility>
#include <vector>

namespace d50::application {

// Everything that stands between the working bank and a complete D-50 bank. File
// export and hardware transfer use this same review.
struct BankReview {
    std::vector<std::size_t> empty_slots;
    std::vector<int> missing_reverbs;
    std::vector<std::size_t> unknown_reverb_slots;
    std::vector<std::size_t> conflicting_reverb_slots;
    std::vector<std::pair<std::size_t, ParameterIssue>> patch_issues;
    std::vector<ParameterIssue> reverb_issues;

    [[nodiscard]] bool has_unresolved_reverbs() const noexcept {
        return !unknown_reverb_slots.empty() || !conflicting_reverb_slots.empty();
    }
    [[nodiscard]] bool has_parameter_issues() const noexcept {
        return !patch_issues.empty() || !reverb_issues.empty();
    }
};

[[nodiscard]] BankReview review_bank(const BankProject& project);

// Deliberate user decisions. Nothing is filled or ignored by default.
struct ReleaseDecisions {
    bool fill_empty_slots_with_init{};
    bool keep_unresolved_reverbs{};
};

enum class ReleaseTarget {
    file,
    hardware,  // additionally requires every value inside its documented range
};

// The only way from a working bank to a complete Bank. Returns an independent snapshot.
[[nodiscard]] Result<Bank> release_bank(const BankProject& project, ReleaseDecisions decisions,
                                        ReleaseTarget target);

// Preview of one patch: refuses values outside the documented ranges.
[[nodiscard]] Result<Patch> release_preview_patch(const BankProject& project, std::size_t slot);

// "01-3_My_Patch.syx", as written by the Python releases.
[[nodiscard]] std::string single_patch_file_name(std::size_t slot, const Patch& patch);

}  // namespace d50::application
