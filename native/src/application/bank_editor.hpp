#pragma once

#include "application/bank_project.hpp"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace d50::application {

struct ImportedPatch {
    Patch patch;
    PatchOrigin origin;
};

enum class InsertMode {
    free_slots,  // next empty slots from the start position, wrapping around once
    replace,     // consecutive slots from the start position, overwriting content
};

struct InsertionPlan {
    std::vector<std::size_t> targets;
    std::vector<std::size_t> overwritten;  // occupied targets
};

// Unset members stay unchanged, which makes the same command usable for a selection.
struct MetadataChange {
    std::optional<std::string> category;
    std::optional<int> rating;
    std::optional<std::string> notes;
};

enum class SortKey { name, category, reverb, original_order, rating };

using SlotList = std::vector<std::size_t>;

// All editing commands of the working bank. Every command either applies completely
// and becomes one undo step, or returns an error and changes nothing.
class BankEditor {
public:
    static constexpr std::size_t undo_limit = 200;

    explicit BankEditor(BankProject project = {});

    [[nodiscard]] const BankProject& project() const noexcept { return current().project; }
    // Identifies the content state; undoing back to a state restores its revision.
    [[nodiscard]] std::uint64_t revision() const noexcept { return current().revision; }

    // Changes when another bank is opened or adopted; undo brings the former number back.
    [[nodiscard]] std::uint64_t document() const noexcept { return current().document; }

    [[nodiscard]] bool is_dirty() const noexcept { return saved_revision_ != revision(); }
    void mark_saved() noexcept { saved_revision_ = revision(); }
    // Starts a new history, for opening a file. The caller has handled unsaved changes.
    void open_project(BankProject project, bool saved);

    [[nodiscard]] bool can_undo() const noexcept { return position_ > 0; }
    [[nodiscard]] bool can_redo() const noexcept { return position_ + 1 < history_.size(); }
    [[nodiscard]] std::string undo_text() const;
    [[nodiscard]] std::string redo_text() const;
    bool undo();
    bool redo();

    // Replaces the content as an undoable step, for adopting a received bank.
    [[nodiscard]] Status adopt(BankProject project, std::string description);

    [[nodiscard]] Status set_label(std::string label);
    [[nodiscard]] Status set_device_id(DeviceId device);
    [[nodiscard]] Status rename(std::size_t slot, std::string_view name);
    [[nodiscard]] Status update_metadata(const SlotList& slots, const MetadataChange& change);
    [[nodiscard]] Status accept_project_reverb(const SlotList& slots);
    [[nodiscard]] Status set_reverbs(const std::vector<Reverb>& reverbs);

    [[nodiscard]] Status clear(const SlotList& slots);
    [[nodiscard]] Status initialize(const SlotList& slots);
    [[nodiscard]] Status remove_and_close_gap(const SlotList& slots);
    // Moves the selection so that its first slot lands on `target`; displaced
    // content takes the vacated places. A single slot is therefore a plain swap.
    [[nodiscard]] Status move(const SlotList& slots, std::size_t target);
    [[nodiscard]] Status sort(SortKey key, bool descending);

    // Capacity preview; the commands below use the same plan.
    [[nodiscard]] Result<InsertionPlan> plan_insertion(std::size_t count, std::size_t start, InsertMode mode) const;
    [[nodiscard]] Result<SlotList> insert(const std::vector<ImportedPatch>& patches, std::size_t start,
                                          InsertMode mode, const std::vector<Reverb>* reverbs = nullptr);
    [[nodiscard]] Result<SlotList> duplicate(const SlotList& slots);

    // Returns the number of copied patches; an empty selection keeps the clipboard.
    [[nodiscard]] std::size_t copy(const SlotList& slots);
    [[nodiscard]] Status cut(const SlotList& slots);
    [[nodiscard]] Result<SlotList> paste(std::size_t start, InsertMode mode);
    [[nodiscard]] std::size_t clipboard_size() const noexcept { return clipboard_.size(); }

private:
    struct State {
        BankProject project;
        std::uint64_t revision{};
        std::uint64_t document{};
        std::string description;
    };

    [[nodiscard]] const State& current() const noexcept { return history_[position_]; }
    Status change(std::string description, const std::function<Status(BankProject&)>& operation);
    Status empty_out(std::string description, const SlotList& slots);
    [[nodiscard]] Result<SlotList> place(std::string description, std::vector<PatchSlot> entries, std::size_t start,
                                         InsertMode mode, const std::vector<Reverb>* reverbs);

    std::vector<State> history_;
    std::size_t position_{};
    std::uint64_t last_revision_{};
    std::uint64_t last_document_{};
    std::optional<std::uint64_t> saved_revision_;
    std::vector<PatchSlot> clipboard_;
};

}  // namespace d50::application
