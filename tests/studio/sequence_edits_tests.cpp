// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

// The slot and section edits through the edit helper, with the position maps they report, how
// they move section starts, and the edits they refuse.

#include "doc/sequence_edits.hpp"

#include "doc/changed_parts.hpp"
#include "doc/document.hpp"
#include "doc/edit_scope.hpp"
#include "document_builder.hpp"
#include "edit_helper.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using irama_studio::ChangedParts;
using irama_studio::Document;
using irama_studio::EditRun;
using irama_studio::PositionMap;
using irama_studio::Section;
using irama_studio::test::check_edit;
using irama_studio::test::DocumentBuilder;
using irama_studio::test::held;
using irama_studio::test::test_song;

namespace {

constexpr std::uint16_t gone = PositionMap::gone;

const ChangedParts song_part{.song = true};

[[nodiscard]] ChangedParts moved(std::vector<std::uint16_t> slots,
                                 std::vector<std::size_t> patterns = {}) {
    return {
        .song = true,
        .patterns = std::move(patterns),
        .positions = PositionMap{.slots = std::move(slots)},
    };
}

[[nodiscard]] std::string refusal(const Document& document, const irama_studio::Edit& edit) {
    Document edited = document;
    const auto run = EditRun::run(edited, edit.function);
    CHECK(edited == document);
    REQUIRE_FALSE(run);
    return run.error();
}

[[nodiscard]] std::vector<Section> sections(const Document& document) {
    return document.sequence().sections;
}

[[nodiscard]] std::vector<std::uint16_t> slots(const Document& document) {
    return document.sequence().slots;
}

} // namespace

// The test song's sequence is 000 001 000 007, with Intro on slot 0 and Verse on slot 2.

TEST_CASE("Insert puts a new empty pattern after the slot, with the slot's line count",
          "[studio][edits][sequence]") {
    const Document song = test_song();
    const Document inserted =
        check_edit(song, irama_studio::insert_slot(1), moved({0, 1, 3, 4}, {2}));
    CHECK(slots(inserted) == std::vector<std::uint16_t>{0, 1, 2, 0, 7});
    CHECK(held(inserted.pattern(2)) == irama_studio::empty_pattern(song, 4));
    CHECK(sections(inserted) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                                     {.name = "Verse", .start_slot = 3}});
    CHECK(inserted.sequence().slots.size() == 5);
}

TEST_CASE("Repeat puts the same pattern number after the slot", "[studio][edits][sequence]") {
    const Document song = test_song();
    const Document repeated = check_edit(song, irama_studio::repeat_slot(0), moved({0, 2, 3, 4}));
    CHECK(slots(repeated) == std::vector<std::uint16_t>{0, 0, 1, 0, 7});
    CHECK(sections(repeated).back().start_slot == 3);
    CHECK(slots(check_edit(song, irama_studio::repeat_slot(3), moved({0, 1, 2, 3}))) ==
          std::vector<std::uint16_t>{0, 1, 0, 7, 7});
}

TEST_CASE("Clone puts a copy of the pattern, cells and markers, at the lowest free number",
          "[studio][edits][sequence]") {
    const Document song = test_song();
    const Document cloned = check_edit(song, irama_studio::clone_slot(0), moved({0, 2, 3, 4}, {2}));
    CHECK(slots(cloned) == std::vector<std::uint16_t>{0, 2, 1, 0, 7});
    CHECK(held(cloned.pattern(2)) == held(song.pattern(0)));
    CHECK(held(cloned.pattern(2)).head.markers.size() == 1);
}

TEST_CASE("Insert and Clone are refused with no free pattern number, and every new slot with "
          "1,000 slots",
          "[studio][edits][sequence]") {
    DocumentBuilder full_patterns;
    for (std::size_t number = 1; number < Document::pattern_count; ++number) {
        full_patterns.pattern(number, 1);
    }
    CHECK(refusal(full_patterns.build(), irama_studio::insert_slot(0)) ==
          "Every pattern number holds a pattern");
    CHECK(refusal(full_patterns.build(), irama_studio::clone_slot(0)) ==
          "Every pattern number holds a pattern");

    const Document full_sequence =
        DocumentBuilder{}.sequence(std::vector<std::uint16_t>(Document::max_slots, 0)).build();
    CHECK(refusal(full_sequence, irama_studio::insert_slot(0)) ==
          "A sequence has at most 1,000 slots");
    CHECK(refusal(full_sequence, irama_studio::repeat_slot(0)) ==
          "A sequence has at most 1,000 slots");
    CHECK(refusal(full_sequence, irama_studio::clone_slot(0)) ==
          "A sequence has at most 1,000 slots");
    CHECK(refusal(test_song(), irama_studio::insert_slot(4)) == "There is no slot 004");
}

TEST_CASE("Delete removes the slot and leaves its pattern alone", "[studio][edits][sequence]") {
    const Document song = test_song();
    const Document deleted = check_edit(song, irama_studio::delete_slot(1), moved({0, gone, 1, 2}));
    CHECK(slots(deleted) == std::vector<std::uint16_t>{0, 0, 7});
    CHECK(deleted.pattern(1).has_value());
    CHECK(sections(deleted) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                                    {.name = "Verse", .start_slot = 1}});
}

TEST_CASE("Delete is refused on the only slot", "[studio][edits][sequence]") {
    CHECK(refusal(Document{}, irama_studio::delete_slot(0)) ==
          "A sequence keeps at least one slot");
    CHECK(refusal(test_song(), irama_studio::delete_slot(9)) == "There is no slot 009");
}

TEST_CASE("deleting the slot a section starts on moves the start to the next slot",
          "[studio][edits][sequence]") {
    const Document deleted =
        check_edit(test_song(), irama_studio::delete_slot(2), moved({0, 1, gone, 2}));
    CHECK(slots(deleted) == std::vector<std::uint16_t>{0, 1, 7});
    CHECK(sections(deleted) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                                    {.name = "Verse", .start_slot = 2}});
}

TEST_CASE("deleting a start's slot removes the section when there is no next slot",
          "[studio][edits][sequence]") {
    const Document song =
        DocumentBuilder{}.sequence({0, 0, 0}).section("Intro", 0).section("Outro", 2).build();
    const Document deleted = check_edit(song, irama_studio::delete_slot(2), moved({0, 1, gone}));
    CHECK(sections(deleted) == std::vector<Section>{{.name = "Intro", .start_slot = 0}});
}

TEST_CASE("deleting a start's slot removes the section when the next slot starts one",
          "[studio][edits][sequence]") {
    const Document song =
        DocumentBuilder{}.sequence({0, 0, 0}).section("A", 0).section("B", 1).build();
    const Document deleted = check_edit(song, irama_studio::delete_slot(0), moved({gone, 0, 1}));
    CHECK(sections(deleted) == std::vector<Section>{{.name = "B", .start_slot = 0}});
}

TEST_CASE("Move takes the slot's start with it", "[studio][edits][sequence]") {
    const Document song = test_song();
    const Document up = check_edit(song, irama_studio::move_slot(2, 1), moved({0, 2, 1, 3}));
    CHECK(slots(up) == std::vector<std::uint16_t>{0, 0, 1, 7});
    CHECK(sections(up) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                               {.name = "Verse", .start_slot = 1}});

    const Document down = check_edit(song, irama_studio::move_slot(1, 2), moved({0, 2, 1, 3}));
    CHECK(slots(down) == std::vector<std::uint16_t>{0, 0, 1, 7});
    CHECK(sections(down) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                                 {.name = "Verse", .start_slot = 1}});

    // A drag from the first slot to the last.
    const Document dragged = check_edit(song, irama_studio::move_slot(0, 3), moved({3, 0, 1, 2}));
    CHECK(slots(dragged) == std::vector<std::uint16_t>{1, 0, 7, 0});
    CHECK(sections(dragged) == std::vector<Section>{{.name = "Verse", .start_slot = 1},
                                                    {.name = "Intro", .start_slot = 3}});

    CHECK(refusal(song, irama_studio::move_slot(0, 4)) == "There is no slot 004");
    CHECK(refusal(song, irama_studio::move_slot(4, 0)) == "There is no slot 004");
}

TEST_CASE("Set the pattern number puts a pattern in the slot, and a free number makes one",
          "[studio][edits][sequence]") {
    const Document song = test_song();
    CHECK(slots(check_edit(song, irama_studio::set_slot_pattern(1, 7), song_part)) ==
          std::vector<std::uint16_t>{0, 7, 0, 7});

    const Document made = check_edit(song, irama_studio::set_slot_pattern(1, 5),
                                     ChangedParts{.song = true, .patterns = {5}});
    CHECK(slots(made) == std::vector<std::uint16_t>{0, 5, 0, 7});
    CHECK(held(made.pattern(5)) == irama_studio::empty_pattern(song, 4));
    CHECK(made.pattern(1).has_value());

    CHECK(refusal(song, irama_studio::set_slot_pattern(1, 1'000)) ==
          "Pattern numbers are from 000 to 999");
    CHECK(refusal(song, irama_studio::set_slot_pattern(4, 0)) == "There is no slot 004");
}

TEST_CASE("Delete unused patterns empties every number no slot holds, or is refused",
          "[studio][edits][sequence]") {
    CHECK(refusal(test_song(), irama_studio::delete_unused_patterns()) ==
          "Every pattern is in use");
    const Document song =
        DocumentBuilder{}.pattern(1, 4).pattern(2, 8).pattern(9, 2).sequence({0, 2, 0}).build();
    const Document deleted =
        check_edit(song, irama_studio::delete_unused_patterns(), ChangedParts{.patterns = {1, 9}});
    CHECK_FALSE(deleted.pattern(1).has_value());
    CHECK_FALSE(deleted.pattern(9).has_value());
    CHECK(deleted.pattern(0).has_value());
    CHECK(deleted.pattern(2).has_value());
}

TEST_CASE("the section edits add, rename and remove sections by their start slots",
          "[studio][edits][sequence]") {
    const Document song = test_song();
    const Document added = check_edit(song, irama_studio::add_section(1, "Bridge"), song_part);
    CHECK(sections(added) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                                  {.name = "Bridge", .start_slot = 1},
                                                  {.name = "Verse", .start_slot = 2}});
    const Document renamed = check_edit(song, irama_studio::rename_section(2, "Chorus"), song_part);
    CHECK(sections(renamed) == std::vector<Section>{{.name = "Intro", .start_slot = 0},
                                                    {.name = "Chorus", .start_slot = 2}});
    const Document removed = check_edit(song, irama_studio::remove_section(0), song_part);
    CHECK(sections(removed) == std::vector<Section>{{.name = "Verse", .start_slot = 2}});
}

TEST_CASE("a blank, taken or space-padded section name records nothing",
          "[studio][edits][sequence]") {
    const Document song = test_song();
    CHECK(refusal(song, irama_studio::add_section(1, "")) == "A section has a name");
    CHECK(refusal(song, irama_studio::add_section(1, "Verse")) ==
          "There is already a section named Verse");
    CHECK(refusal(song, irama_studio::add_section(1, " Bridge")) ==
          "A section's name has no space at either end");
    CHECK(refusal(song, irama_studio::add_section(1, "Bridge ")) ==
          "A section's name has no space at either end");
    CHECK(refusal(song, irama_studio::rename_section(2, "")) == "A section has a name");
    CHECK(refusal(song, irama_studio::rename_section(2, "Intro")) ==
          "There is already a section named Intro");
    CHECK(refusal(song, irama_studio::rename_section(2, "Verse ")) ==
          "A section's name has no space at either end");
}

TEST_CASE("the section edits are refused on a slot that starts the wrong number of sections",
          "[studio][edits][sequence]") {
    const Document song = test_song();
    CHECK(refusal(song, irama_studio::add_section(0, "Bridge")) ==
          "Slot 000 already starts a section");
    CHECK(refusal(song, irama_studio::add_section(4, "Bridge")) == "There is no slot 004");
    CHECK(refusal(song, irama_studio::rename_section(1, "Bridge")) ==
          "No section starts on slot 001");
    CHECK(refusal(song, irama_studio::remove_section(3)) == "No section starts on slot 003");
}

TEST_CASE("stepping the pattern number visits only numbers that hold a pattern",
          "[studio][sequence]") {
    const Document song = test_song();
    CHECK(irama_studio::next_pattern(song, 0) == 1);
    CHECK(irama_studio::next_pattern(song, 1) == 7);
    CHECK(irama_studio::next_pattern(song, 5) == 7);
    CHECK(irama_studio::next_pattern(song, 7) == std::nullopt);
    CHECK(irama_studio::previous_pattern(song, 7) == 1);
    CHECK(irama_studio::previous_pattern(song, 5) == 1);
    CHECK(irama_studio::previous_pattern(song, 0) == std::nullopt);
    CHECK(irama_studio::previous_pattern(song, 999) == 7);
}
