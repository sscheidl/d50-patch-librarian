#include "application/bank_editor.hpp"
#include "application/bank_release.hpp"
#include "support/test_data.hpp"
#include "support/test_harness.hpp"

#include <d50/parameter_spec.hpp>

#include <algorithm>

using namespace d50;
using namespace d50::application;
using namespace d50::testing;

namespace {

BankProject documented_project() { return BankProject::from_bank(documented_bank(), "bank.syx"); }

std::string name_at(const BankEditor& editor, const std::size_t slot) {
    const auto& entry = editor.project().slots[slot];
    return entry ? entry->patch.name() : "<leer>";
}

// Editor holding patches named A, B, C, ... in the first slots.
BankEditor small_editor(const std::size_t count) {
    BankEditor editor;
    std::vector<ImportedPatch> patches;
    for (std::size_t index = 0; index < count; ++index) {
        patches.push_back({Patch::init_saw().renamed(std::string(1, static_cast<char>('A' + index))).value(), {}});
    }
    if (!editor.insert(patches, 0, InsertMode::free_slots)) throw std::runtime_error("setup failed");
    return editor;
}

std::string order(const BankEditor& editor, const std::size_t count) {
    std::string text;
    for (std::size_t slot = 0; slot < count; ++slot) {
        const auto& entry = editor.project().slots[slot];
        text += entry ? entry->patch.name() : ".";
    }
    return text;
}

std::vector<Reverb> changed_reverbs() {
    const auto bank = documented_bank();
    std::vector<Reverb> reverbs;
    for (const auto& reverb : bank.reverbs()) {
        auto raw = reverb.raw();
        raw[0] = static_cast<std::uint8_t>(raw[0] ^ 1U);
        reverbs.push_back(Reverb::create(reverb.number(), raw).value());
    }
    return reverbs;
}

}  // namespace

TEST("an opened bank is complete, clean and fully resolved") {
    const BankEditor editor(documented_project());
    CHECK_EQUAL(editor.project().occupied_count(), 64U);
    CHECK(editor.project().missing_reverbs().empty());
    CHECK(!editor.is_dirty());
    CHECK(!editor.can_undo());
    for (const auto& slot : editor.project().slots) {
        const auto expected = slot->patch.uses_bank_reverb() ? ReverbStatus::matching : ReverbStatus::fixed;
        CHECK(editor.project().reverb_status(*slot) == expected);
    }
    const auto bank = release_bank(editor.project(), {}, ReleaseTarget::hardware);
    REQUIRE(bank.has_value());
    CHECK(bank.value() == documented_bank());
}

TEST("undo, redo and the dirty state follow the saved revision") {
    auto editor = small_editor(2);
    editor.mark_saved();
    const auto saved = editor.revision();
    REQUIRE(editor.rename(0, "X").has_value());
    CHECK(editor.is_dirty());
    CHECK_EQUAL(editor.undo_text(), "Patch umbenennen");
    CHECK(editor.undo());
    CHECK(!editor.is_dirty());
    CHECK_EQUAL(editor.revision(), saved);
    CHECK_EQUAL(name_at(editor, 0), "A");
    CHECK(editor.redo());
    CHECK(editor.is_dirty());
    CHECK_EQUAL(name_at(editor, 0), "X");

    CHECK(editor.undo());
    REQUIRE(editor.rename(1, "Y").has_value());
    CHECK(!editor.can_redo());
    CHECK(editor.is_dirty());
}

TEST("commands without effect create no undo step") {
    auto editor = small_editor(1);
    const auto revision = editor.revision();
    CHECK(editor.rename(0, "A").has_value());
    CHECK(editor.clear({5, 6}).has_value());
    CHECK(editor.move({0}, 0).has_value());
    CHECK(editor.update_metadata({0}, {}).has_value());
    CHECK_EQUAL(editor.revision(), revision);
}

TEST("the undo history keeps at least one hundred steps and stays bounded") {
    auto editor = small_editor(1);
    for (int step = 0; step < 500; ++step) REQUIRE(editor.rename(0, "N" + std::to_string(step)).has_value());
    int undone = 0;
    while (editor.undo()) ++undone;
    CHECK_EQUAL(undone, static_cast<int>(BankEditor::undo_limit));
    // The saved state fell out of the history, so the project can never look clean again.
    CHECK(editor.is_dirty());
}

TEST("failing commands change nothing") {
    auto editor = small_editor(2);
    const auto before = editor.project();
    const auto revision = editor.revision();
    CHECK(editor.rename(0, "Ungültig!").error().code == ErrorCode::invalid_character);
    CHECK(editor.rename(5, "X").error().code == ErrorCode::empty_slot);
    CHECK(editor.rename(64, "X").error().code == ErrorCode::invalid_slot);
    CHECK(editor.clear({0, 64}).error().code == ErrorCode::invalid_slot);
    CHECK(editor.move({0, 1}, 63).error().code == ErrorCode::invalid_slot);
    CHECK(editor.update_metadata({0}, {.rating = 7}).error().code == ErrorCode::invalid_rating);
    CHECK(editor.duplicate({7}).error().code == ErrorCode::empty_slot);
    CHECK(editor.set_reverbs({}).error().code == ErrorCode::missing_reverbs);
    const std::vector<ImportedPatch> too_many(63, ImportedPatch{Patch::init_saw(), {}});
    CHECK(editor.insert(too_many, 0, InsertMode::free_slots).error().code == ErrorCode::insufficient_capacity);
    CHECK(editor.insert(too_many, 2, InsertMode::replace).error().code == ErrorCode::insufficient_capacity);
    CHECK(editor.project() == before);
    CHECK_EQUAL(editor.revision(), revision);
}

TEST("moving swaps single slots and keeps every patch of a block move") {
    auto editor = small_editor(6);
    REQUIRE(editor.move({0}, 3).has_value());
    CHECK_EQUAL(order(editor, 6), "DBCAEF");
    CHECK(editor.undo());
    REQUIRE(editor.move({0}, 7).has_value());
    CHECK_EQUAL(order(editor, 8), ".BCDEF.A");
    CHECK(editor.undo());
    REQUIRE(editor.move({0, 1, 2}, 1).has_value());
    CHECK_EQUAL(order(editor, 6), "DABCEF");
    CHECK(editor.undo());
    REQUIRE(editor.move({2, 3}, 0).has_value());
    CHECK_EQUAL(order(editor, 6), "CDABEF");
    CHECK(editor.undo());
    REQUIRE(editor.move({0, 2}, 3).has_value());
    auto sorted = order(editor, 6);
    CHECK_EQUAL(sorted, "DBFAEC");
    std::sort(sorted.begin(), sorted.end());
    CHECK_EQUAL(sorted, "ABCDEF");
}

TEST("clear, INIT SAW and close-gap are different operations") {
    auto editor = small_editor(4);
    REQUIRE(editor.clear({1}).has_value());
    CHECK_EQUAL(order(editor, 4), "A.CD");
    CHECK(editor.project().slots[1] == nullptr);
    CHECK(editor.undo());

    REQUIRE(editor.initialize({1}).has_value());
    CHECK_EQUAL(name_at(editor, 1), "INIT SAW");
    CHECK_EQUAL(editor.project().occupied_count(), 4U);
    CHECK(editor.undo());

    REQUIRE(editor.clear({2}).has_value());
    REQUIRE(editor.remove_and_close_gap({0}).has_value());
    CHECK_EQUAL(order(editor, 4), "B.D.");  // the older empty slot survives
}

TEST("sorting is stable, reversible and keeps empty slots at the end") {
    auto editor = small_editor(5);
    REQUIRE(editor.clear({1}).has_value());
    REQUIRE(editor.update_metadata({0, 3}, {.category = "pad"}).has_value());
    REQUIRE(editor.update_metadata({2, 4}, {.category = "Bass"}).has_value());
    REQUIRE(editor.sort(SortKey::category, false).has_value());
    CHECK_EQUAL(order(editor, 5), "CEAD.");
    REQUIRE(editor.sort(SortKey::category, true).has_value());
    CHECK_EQUAL(order(editor, 5), "ADCE.");  // equal categories keep their order
    REQUIRE(editor.sort(SortKey::name, true).has_value());
    CHECK_EQUAL(order(editor, 5), "EDCA.");

    BankEditor bank(documented_project());
    REQUIRE(bank.sort(SortKey::name, true).has_value());
    REQUIRE(bank.sort(SortKey::original_order, false).has_value());
    CHECK(bank.project() == documented_project());
}

TEST("copy, cut, paste and duplicate keep metadata and respect capacity") {
    auto editor = small_editor(3);
    REQUIRE(editor.update_metadata({1}, {.category = "Lead", .rating = 4, .notes = "Notiz"}).has_value());
    CHECK_EQUAL(editor.copy({1, 2, 9}), 2U);
    CHECK_EQUAL(editor.copy({9}), 0U);
    CHECK_EQUAL(editor.clipboard_size(), 2U);

    const auto pasted = editor.paste(62, InsertMode::free_slots);
    REQUIRE(pasted.has_value());
    CHECK((pasted.value() == SlotList{62, 63}));
    CHECK_EQUAL(editor.project().slots[62]->category, "Lead");
    CHECK_EQUAL(editor.project().slots[62]->rating, 4);
    CHECK(editor.project().slots[62]->sequence != editor.project().slots[1]->sequence);

    const auto wrapped = editor.paste(62, InsertMode::free_slots);
    REQUIRE(wrapped.has_value());
    CHECK((wrapped.value() == SlotList{3, 4}));

    const auto plan = editor.plan_insertion(2, 2, InsertMode::replace);
    REQUIRE(plan.has_value());
    CHECK((plan.value().overwritten == SlotList{2, 3}));

    REQUIRE(editor.cut({0}).has_value());
    CHECK_EQUAL(editor.undo_text(), "Patches ausschneiden");
    REQUIRE(editor.paste(1, InsertMode::replace).has_value());
    CHECK_EQUAL(order(editor, 3), ".AC");
    REQUIRE(editor.duplicate({1, 2}).has_value());
    CHECK_EQUAL(name_at(editor, 5), "A");
    CHECK_EQUAL(name_at(editor, 6), "C");
}

TEST("a foreign reverb is a conflict until the user accepts it") {
    BankEditor editor(documented_project());
    REQUIRE(editor.set_reverbs(changed_reverbs()).has_value());
    const auto review = review_bank(editor.project());
    // Slots cycle through reverb 1..32; the all-maximum slot 1-2 adds one more 32.
    CHECK_EQUAL(review.conflicting_reverb_slots.size(), 33U);
    CHECK(review.unknown_reverb_slots.empty());
    for (const auto target : {ReleaseTarget::file, ReleaseTarget::hardware}) {
        CHECK(release_bank(editor.project(), {}, target).error().code == ErrorCode::unresolved_reverbs);
        CHECK(release_bank(editor.project(), {.keep_unresolved_reverbs = true}, target).has_value());
    }

    // Renaming or moving a patch must not hide the conflict.
    const auto slot = review.conflicting_reverb_slots.front();
    REQUIRE(editor.rename(slot, "Renamed").has_value());
    CHECK(editor.project().reverb_status(*editor.project().slots[slot]) == ReverbStatus::conflict);

    REQUIRE(editor.accept_project_reverb(review.conflicting_reverb_slots).has_value());
    CHECK(editor.project().reverb_status(*editor.project().slots[slot]) == ReverbStatus::accepted);
    CHECK(release_bank(editor.project(), {}, ReleaseTarget::file).has_value());

    // The acceptance covers exactly one reverb content.
    REQUIRE(editor.set_reverbs(documented_bank().reverbs()).has_value());
    CHECK(editor.project().reverb_status(*editor.project().slots[slot]) == ReverbStatus::matching);
}

TEST("a single patch with a bank reverb has no known source") {
    const auto file = read_file(legacy_fixture_path("d50_patch_reverb_23.syx"));
    const auto single = parse_single_patch(file).value();
    BankEditor editor;
    REQUIRE(editor.insert({{single.patch, origin_of_single(single, "x.syx")}}, 0, InsertMode::free_slots).has_value());
    const auto status = [&editor] { return editor.project().reverb_status(*editor.project().slots[0]); };
    CHECK(status() == ReverbStatus::source_missing);
    CHECK(editor.accept_project_reverb({0}).error().code == ErrorCode::missing_reverbs);
    REQUIRE(editor.set_reverbs(documented_bank().reverbs()).has_value());
    CHECK(status() == ReverbStatus::source_missing);
    REQUIRE(editor.accept_project_reverb({0}).has_value());
    CHECK(status() == ReverbStatus::accepted);
}

TEST("a bank is released only with reverbs and confirmed filling") {
    auto editor = small_editor(2);
    CHECK(release_bank(editor.project(), {.fill_empty_slots_with_init = true}, ReleaseTarget::file).error().code ==
          ErrorCode::missing_reverbs);
    REQUIRE(editor.set_reverbs(documented_bank().reverbs()).has_value());
    CHECK(release_bank(editor.project(), {}, ReleaseTarget::file).error().code == ErrorCode::empty_slots_unfilled);
    const auto bank = release_bank(editor.project(), {.fill_empty_slots_with_init = true}, ReleaseTarget::hardware);
    REQUIRE(bank.has_value());
    CHECK_EQUAL(bank.value().patches()[1].name(), "B");
    CHECK(bank.value().patches()[63] == Patch::init_saw());
    CHECK_EQUAL(editor.project().occupied_count(), 2U);
}

TEST("undocumented values may be exported but never sent") {
    const auto project = BankProject::from_bank(legacy_golden_bank(), "golden.syx");
    CHECK(review_bank(project).has_parameter_issues());
    CHECK(release_bank(project, {}, ReleaseTarget::file).has_value());
    CHECK(release_bank(project, {}, ReleaseTarget::hardware).error().code == ErrorCode::parameter_out_of_range);
    CHECK(release_preview_patch(project, 0).error().code == ErrorCode::parameter_out_of_range);
    CHECK(release_preview_patch(documented_project(), 1).has_value());
    CHECK(release_preview_patch(BankProject{}, 0).error().code == ErrorCode::empty_slot);
    CHECK(release_preview_patch(BankProject{}, 64).error().code == ErrorCode::invalid_slot);
}

TEST("export file names stay compatible and safe") {
    const auto named = [](const char* name) { return Patch::init_saw().renamed(name).value(); };
    CHECK_EQUAL(single_patch_file_name(0, named("Golden Patch 01")), "01-1_Golden_Patch_01.syx");
    CHECK_EQUAL(single_patch_file_name(63, named("  A   B")), "08-8_A_B.syx");
    CHECK_EQUAL(single_patch_file_name(9, named("")), "02-2_Patch.syx");
}
