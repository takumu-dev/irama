// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

// The current slot: where each slot and section edit leaves it, what undo and redo put back, and
// the slot shortcuts, driven through the table's functions and through the key router.

#include "app/sequence_actions.hpp"

#include "app/current_instrument.hpp"
#include "app/shortcut_actions.hpp"
#include "app/song_editor.hpp"
#include "audio/audio_device.hpp"
#include "audio/audio_engine.hpp"
#include "doc/document.hpp"
#include "doc/edit_scope.hpp"
#include "doc/edits.hpp"
#include "doc/sequence_edits.hpp"
#include "doc/undo_history.hpp"
#include "document_builder.hpp"
#include "input/chord.hpp"
#include "input/key_router.hpp"
#include "input/note_keys.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/pattern_editor.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>

using irama_studio::AudioBackend;
using irama_studio::AudioEngine;
using irama_studio::Key;
using irama_studio::KeyEvent;
using irama_studio::KeyFocus;
using irama_studio::KeyRouter;
using irama_studio::Modifiers;
using irama_studio::PatternEditor;
using irama_studio::ShortcutContext;
using irama_studio::ShortcutId;
using irama_studio::SlotAction;
using irama_studio::SongEditor;
using irama_studio::View;
using irama_studio::test::test_song;

namespace {

// A song editor over the test song, whose sequence is 000 001 000 007 with Intro on slot 0 and
// Verse on slot 2, an engine with no device, and the pattern editor that holds the current slot.
struct Studio {
    explicit Studio(const irama_studio::Document& song = test_song()) : editor{song} {}

    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    irama_studio::NoteKeys keys;
    irama_studio::CurrentInstrument instrument;
    PatternEditor pattern;

    void run(ShortcutId id) {
        irama_studio::run_shortcut(id, keys, editor, engine, instrument, pattern);
    }

    void set_slot(std::size_t slot) { pattern.set_slot(slot, editor.document()); }

    [[nodiscard]] bool enabled(SlotAction action) const {
        return irama_studio::slot_action_enabled(action, editor.document(), pattern);
    }

    bool act(SlotAction action) {
        return irama_studio::run_slot_action(action, editor, engine, pattern);
    }
};

// Runs a change from the current slot `from`, and checks the current slot after it, after its undo
// and after its redo, and the name the Edit menu gives it.
void check_slot_after(std::size_t from, const std::function<bool(Studio&)>& change,
                      const std::string& name, std::size_t after,
                      const irama_studio::Document& song = test_song()) {
    Studio studio{song};
    studio.set_slot(from);
    REQUIRE(change(studio));
    CHECK(studio.editor.history().undo_name() == name);
    CHECK(studio.pattern.slot() == after);
    studio.run(ShortcutId::undo);
    CHECK(studio.pattern.slot() == from);
    studio.run(ShortcutId::redo);
    CHECK(studio.pattern.slot() == after);
}

[[nodiscard]] std::function<bool(Studio&)> action(SlotAction slot_action) {
    return [slot_action](Studio& studio) { return studio.act(slot_action); };
}

[[nodiscard]] std::function<bool(Studio&)> at_current_slot(irama_studio::Edit edit) {
    return [edit = std::move(edit)](Studio& studio) {
        return irama_studio::apply_at_current_slot(edit, studio.editor, studio.engine,
                                                   studio.pattern);
    };
}

} // namespace

TEST_CASE("the current slot starts on slot 000", "[studio][sequence]") {
    CHECK(PatternEditor{}.view() == View{});
}

TEST_CASE("Insert, Repeat and Clone leave the new slot current", "[studio][sequence]") {
    check_slot_after(1, action(SlotAction::insert), "Insert Slot", 2);
    check_slot_after(3, action(SlotAction::repeat), "Repeat Slot", 4);
    check_slot_after(0, action(SlotAction::clone), "Clone Slot", 1);
}

TEST_CASE("Delete leaves the slot now at that position current, or the last slot",
          "[studio][sequence]") {
    check_slot_after(1, action(SlotAction::remove), "Delete Slot", 1);
    check_slot_after(3, action(SlotAction::remove), "Delete Slot", 2);
}

TEST_CASE("Move up, Move down and a drag leave the moved slot current", "[studio][sequence]") {
    check_slot_after(2, action(SlotAction::move_up), "Move Slot", 1);
    check_slot_after(2, action(SlotAction::move_down), "Move Slot", 3);
    check_slot_after(
        1,
        [](Studio& studio) {
            return irama_studio::drag_slot(0, 3, studio.editor, studio.engine, studio.pattern);
        },
        "Move Slot", 3);
}

TEST_CASE("the pattern number and section edits leave the current slot as it is",
          "[studio][sequence]") {
    check_slot_after(2, at_current_slot(irama_studio::set_slot_pattern(2, 7)), "Set Slot Pattern",
                     2);
    check_slot_after(1, at_current_slot(irama_studio::set_slot_pattern(1, 9)), "Set Slot Pattern",
                     1);
    check_slot_after(3, at_current_slot(irama_studio::add_section(3, "Outro")), "Add Section", 3);
    check_slot_after(2, at_current_slot(irama_studio::rename_section(2, "Chorus")),
                     "Rename Section", 2);
    check_slot_after(0, at_current_slot(irama_studio::remove_section(0)), "Remove Section", 0);
    check_slot_after(
        3, at_current_slot(irama_studio::delete_unused_patterns()), "Delete Unused Patterns", 3,
        irama_studio::test::DocumentBuilder{}.pattern(4, 8).sequence({0, 0, 0, 0}).build());
}

TEST_CASE("undo brings back the slot an edit was made on", "[studio][sequence]") {
    Studio studio;
    studio.set_slot(2);
    REQUIRE(studio.act(SlotAction::insert));
    studio.set_slot(0);
    studio.run(ShortcutId::undo);
    CHECK(studio.pattern.slot() == 2);
}

TEST_CASE("Delete on the only slot and Delete unused patterns with none unused leave a note",
          "[studio][sequence]") {
    Studio studio{irama_studio::Document{}};
    CHECK(studio.enabled(SlotAction::remove));
    CHECK_FALSE(studio.act(SlotAction::remove));
    CHECK(studio.editor.refusal() == "A sequence keeps at least one slot");
    CHECK_FALSE(irama_studio::apply_at_current_slot(irama_studio::delete_unused_patterns(),
                                                    studio.editor, studio.engine, studio.pattern));
    CHECK(studio.editor.refusal() == "Every pattern is in use");
    CHECK(studio.editor.history().undo_count() == 0);
}

TEST_CASE("Move up and Move down stop at the ends of the sequence", "[studio][sequence]") {
    Studio studio;
    CHECK_FALSE(studio.enabled(SlotAction::move_up));
    CHECK_FALSE(studio.act(SlotAction::move_up));
    studio.set_slot(3);
    CHECK_FALSE(studio.enabled(SlotAction::move_down));
    studio.run(ShortcutId::move_slot_down);
    CHECK(studio.editor.history().undo_count() == 0);
    CHECK(studio.pattern.slot() == 3);
}

TEST_CASE("a slot edit keeps the cursor's track and column and clamps its line",
          "[studio][sequence]") {
    Studio studio;
    studio.pattern.show(View{.slot = 0, .cursor = {.line = 7, .track = 1, .column = 0, .field = 2}},
                        studio.editor.document());
    REQUIRE(studio.act(SlotAction::move_down));
    const View view = studio.pattern.view();
    CHECK(view.slot == 1);
    CHECK(view.cursor.line == 7);
    CHECK(view.cursor.track == 1);
    CHECK(view.cursor.field == 2);
    studio.run(ShortcutId::next_slot);
    CHECK(studio.pattern.view().cursor.line == 7);
    // Slot 000 now holds the 4-line pattern 001.
    studio.run(ShortcutId::previous_slot);
    studio.run(ShortcutId::previous_slot);
    CHECK(studio.pattern.slot() == 0);
    CHECK(studio.pattern.view().cursor.line == 3);
    CHECK(studio.pattern.view().cursor.track == 1);
    studio.set_slot(40);
    CHECK(studio.pattern.slot() == 3);
}

TEST_CASE("a slot edit keeps the selection on the same slot, and another slot clears it",
          "[studio][sequence]") {
    Studio studio;
    studio.set_slot(1);
    studio.pattern.move(irama_studio::CursorMove::down, true, studio.editor.document());
    REQUIRE(studio.pattern.selection());
    REQUIRE(irama_studio::apply_at_current_slot(irama_studio::add_section(1, "Bridge"),
                                                studio.editor, studio.engine, studio.pattern));
    CHECK(studio.pattern.selection());
    REQUIRE(studio.act(SlotAction::insert));
    CHECK_FALSE(studio.pattern.selection());
    studio.run(ShortcutId::undo);
    CHECK(studio.pattern.slot() == 1);
    CHECK(studio.pattern.selection());
}

TEST_CASE("an edit made elsewhere leaves the current slot inside the sequence",
          "[studio][sequence]") {
    Studio studio;
    studio.set_slot(3);
    REQUIRE(studio.editor.apply(irama_studio::delete_slot(3), studio.engine));
    studio.pattern.fit(studio.editor.document());
    CHECK(studio.pattern.slot() == 2);
    studio.set_slot(3);
    REQUIRE(studio.editor.apply(irama_studio::delete_slot(2), studio.engine));
    // An action fits the slot first, so Insert inserts after the last slot.
    REQUIRE(studio.act(SlotAction::insert));
    CHECK(studio.pattern.slot() == 2);
    REQUIRE(studio.editor.apply(irama_studio::rename_instrument(0x01, "Lead"), studio.engine));
    studio.run(ShortcutId::undo);
    CHECK(studio.pattern.slot() == 2);
}

TEST_CASE("the slot shortcuts step the current slot, stopping at the ends", "[studio][sequence]") {
    Studio studio;
    studio.run(ShortcutId::previous_slot);
    CHECK(studio.pattern.slot() == 0);
    studio.run(ShortcutId::next_slot);
    studio.run(ShortcutId::sequence_next_slot);
    CHECK(studio.pattern.slot() == 2);
    studio.run(ShortcutId::sequence_previous_slot);
    CHECK(studio.pattern.slot() == 1);
    for (int step = 0; step < 5; ++step) {
        studio.run(ShortcutId::next_slot);
    }
    CHECK(studio.pattern.slot() == 3);
}

TEST_CASE("the Insert, Delete and Move shortcuts edit the current slot", "[studio][sequence]") {
    Studio studio;
    studio.set_slot(1);
    studio.run(ShortcutId::insert_slot);
    CHECK(studio.editor.document().sequence().slots.size() == 5);
    CHECK(studio.pattern.slot() == 2);
    studio.run(ShortcutId::delete_slot);
    CHECK(studio.editor.document().sequence() == test_song().sequence());
    CHECK(studio.pattern.slot() == 2);
    studio.run(ShortcutId::move_slot_up);
    CHECK(studio.pattern.slot() == 1);
    studio.run(ShortcutId::move_slot_down);
    CHECK(studio.pattern.slot() == 2);
    CHECK(studio.editor.document().sequence() == test_song().sequence());
}

TEST_CASE("Ctrl+Page Up and Down are global, and the Sequence keys work only in its window",
          "[studio][sequence]") {
    struct Case {
        Key key = Key::none;
        Modifiers modifiers{};
        std::optional<ShortcutId> in_sequence{};
        std::optional<ShortcutId> in_pattern{};
        std::optional<ShortcutId> elsewhere{};
    };

    const Modifiers ctrl{.ctrl = true};
    const std::array cases{
        Case{
            .key = Key::page_up,
            .modifiers = ctrl,
            .in_sequence = ShortcutId::previous_slot,
            .in_pattern = ShortcutId::previous_slot,
            .elsewhere = ShortcutId::previous_slot,
        },
        Case{
            .key = Key::page_down,
            .modifiers = ctrl,
            .in_sequence = ShortcutId::next_slot,
            .in_pattern = ShortcutId::next_slot,
            .elsewhere = ShortcutId::next_slot,
        },
        Case{
            .key = Key::up,
            .in_sequence = ShortcutId::sequence_previous_slot,
            .in_pattern = ShortcutId::cursor_up,
        },
        Case{
            .key = Key::down,
            .in_sequence = ShortcutId::sequence_next_slot,
            .in_pattern = ShortcutId::cursor_down,
        },
        Case{.key = Key::insert, .in_sequence = ShortcutId::insert_slot},
        Case{.key = Key::delete_key, .in_sequence = ShortcutId::delete_slot},
        Case{.key = Key::up, .modifiers = ctrl, .in_sequence = ShortcutId::move_slot_up},
        Case{.key = Key::down, .modifiers = ctrl, .in_sequence = ShortcutId::move_slot_down},
    };
    KeyRouter router;
    const auto route = [&router](const Case& key, const KeyFocus& focus) {
        const KeyEvent down{.key = std::to_underlying(key.key), .modifiers = key.modifiers};
        const std::optional<ShortcutId> shortcut = router.route(down, focus).shortcut;
        KeyEvent up = down;
        up.down = false;
        static_cast<void>(router.route(up, focus));
        return shortcut;
    };
    for (const Case& key : cases) {
        INFO(irama_studio::chord_text({.key = key.key, .modifiers = key.modifiers}));
        CHECK(route(key, {.window = ShortcutContext::sequence}) == key.in_sequence);
        CHECK(route(key, {.window = ShortcutContext::pattern}) == key.in_pattern);
        CHECK(route(key, {}) == key.elsewhere);
        CHECK_FALSE(route(key, {.text_field = true, .window = ShortcutContext::sequence}));
    }
}

TEST_CASE("a held Up, Down or Ctrl+Page Down steps again with each repeat", "[studio][sequence]") {
    KeyRouter router;
    const KeyFocus sequence{.window = ShortcutContext::sequence};
    const Modifiers ctrl{.ctrl = true};
    const auto held = [&router](Key key, Modifiers modifiers, const KeyFocus& focus) {
        const KeyEvent down{.key = std::to_underlying(key), .modifiers = modifiers};
        KeyEvent repeat = down;
        repeat.repeat = true;
        KeyEvent up = down;
        up.down = false;
        static_cast<void>(router.route(down, focus));
        const std::optional<ShortcutId> shortcut = router.route(repeat, focus).shortcut;
        static_cast<void>(router.route(up, focus));
        return shortcut;
    };
    CHECK(held(Key::up, {}, sequence) == ShortcutId::sequence_previous_slot);
    CHECK(held(Key::down, {}, sequence) == ShortcutId::sequence_next_slot);
    CHECK(held(Key::page_down, ctrl, {}) == ShortcutId::next_slot);
    CHECK_FALSE(held(Key::insert, {}, sequence));
    CHECK_FALSE(held(Key::delete_key, {}, sequence));
}

TEST_CASE("the Sequence menu shows the slot chords from the table", "[studio][sequence]") {
    const auto chords = [](ShortcutId id) {
        return irama_studio::chords_text(irama_studio::find_shortcut(id));
    };
    CHECK(chords(ShortcutId::previous_slot) == "Ctrl+Page Up");
    CHECK(chords(ShortcutId::next_slot) == "Ctrl+Page Down");
    CHECK(chords(ShortcutId::insert_slot) == "Insert");
    CHECK(chords(ShortcutId::delete_slot) == "Delete");
    CHECK(chords(ShortcutId::move_slot_up) == "Ctrl+Up");
    CHECK(chords(ShortcutId::move_slot_down) == "Ctrl+Down");
    CHECK(irama_studio::slot_action_name(SlotAction::insert) == "Insert");
}
