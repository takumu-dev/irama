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
using irama_studio::ShortcutContext;
using irama_studio::ShortcutId;
using irama_studio::SlotAction;
using irama_studio::SongEditor;
using irama_studio::View;
using irama_studio::test::test_song;

namespace {

// A song editor over the test song, whose sequence is 000 001 000 007 with Intro on slot 0 and
// Verse on slot 2, and an engine with no device.
struct Studio {
    explicit Studio(const irama_studio::Document& song = test_song()) : editor{song} {}

    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    irama_studio::NoteKeys keys;
    irama_studio::CurrentInstrument instrument;

    void run(ShortcutId id) { irama_studio::run_shortcut(id, keys, editor, engine, instrument); }
};

// Runs a change from the current slot `from`, and checks the current slot after it, after its undo
// and after its redo, and the name the Edit menu gives it.
void check_slot_after(std::size_t from, const std::function<bool(Studio&)>& change,
                      const std::string& name, std::size_t after,
                      const irama_studio::Document& song = test_song()) {
    Studio studio{song};
    studio.editor.set_slot(from);
    REQUIRE(change(studio));
    CHECK(studio.editor.history().undo_name() == name);
    CHECK(studio.editor.view().slot == after);
    static_cast<void>(studio.editor.undo(studio.engine));
    CHECK(studio.editor.view().slot == from);
    static_cast<void>(studio.editor.redo(studio.engine));
    CHECK(studio.editor.view().slot == after);
}

[[nodiscard]] std::function<bool(Studio&)> action(SlotAction slot_action) {
    return [slot_action](Studio& studio) {
        return irama_studio::run_slot_action(slot_action, studio.editor, studio.engine);
    };
}

[[nodiscard]] std::function<bool(Studio&)> at_current_slot(irama_studio::Edit edit) {
    return [edit = std::move(edit)](Studio& studio) {
        return irama_studio::apply_at_current_slot(edit, studio.editor, studio.engine);
    };
}

} // namespace

TEST_CASE("the current slot starts on slot 000", "[studio][sequence]") {
    CHECK(SongEditor{test_song()}.view() == View{});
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
        [](Studio& studio) { return irama_studio::drag_slot(0, 3, studio.editor, studio.engine); },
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
    studio.editor.set_slot(2);
    REQUIRE(irama_studio::run_slot_action(SlotAction::insert, studio.editor, studio.engine));
    studio.editor.set_slot(0);
    static_cast<void>(studio.editor.undo(studio.engine));
    CHECK(studio.editor.view().slot == 2);
}

TEST_CASE("Delete on the only slot and Delete unused patterns with none unused leave a note",
          "[studio][sequence]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    CHECK(irama_studio::slot_action_enabled(SlotAction::remove, editor));
    CHECK_FALSE(irama_studio::run_slot_action(SlotAction::remove, editor, engine));
    CHECK(editor.refusal() == "A sequence keeps at least one slot");
    CHECK_FALSE(irama_studio::apply_at_current_slot(irama_studio::delete_unused_patterns(), editor,
                                                    engine));
    CHECK(editor.refusal() == "Every pattern is in use");
    CHECK(editor.history().undo_count() == 0);
}

TEST_CASE("Move up and Move down stop at the ends of the sequence", "[studio][sequence]") {
    Studio studio;
    CHECK_FALSE(irama_studio::slot_action_enabled(SlotAction::move_up, studio.editor));
    CHECK_FALSE(irama_studio::run_slot_action(SlotAction::move_up, studio.editor, studio.engine));
    studio.editor.set_slot(3);
    CHECK_FALSE(irama_studio::slot_action_enabled(SlotAction::move_down, studio.editor));
    studio.run(ShortcutId::move_slot_down);
    CHECK(studio.editor.history().undo_count() == 0);
    CHECK(studio.editor.view().slot == 3);
}

TEST_CASE("a new current slot keeps the cursor's track and column and clamps its line",
          "[studio][sequence]") {
    Studio studio;
    studio.editor.set_view(
        View{.slot = 0, .cursor = {.line = 7, .track = 1, .column = 0, .field = 2}});
    studio.editor.set_slot(1);
    const View view = studio.editor.view();
    CHECK(view.slot == 1);
    CHECK(view.cursor.line == 3);
    CHECK(view.cursor.track == 1);
    CHECK(view.cursor.field == 2);
    studio.editor.set_slot(40);
    CHECK(studio.editor.view().slot == 3);
}

TEST_CASE("an edit made elsewhere leaves the current slot inside the sequence",
          "[studio][sequence]") {
    Studio studio;
    studio.editor.set_slot(3);
    REQUIRE(studio.editor.apply(irama_studio::delete_slot(3), studio.engine));
    CHECK(studio.editor.view().slot == 2);
    REQUIRE(studio.editor.apply(irama_studio::rename_instrument(0x01, "Lead"), studio.engine));
    static_cast<void>(studio.editor.undo(studio.engine));
    CHECK(studio.editor.view().slot == 2);
}

TEST_CASE("the slot shortcuts step the current slot, stopping at the ends", "[studio][sequence]") {
    Studio studio;
    studio.run(ShortcutId::previous_slot);
    CHECK(studio.editor.view().slot == 0);
    studio.run(ShortcutId::next_slot);
    studio.run(ShortcutId::sequence_next_slot);
    CHECK(studio.editor.view().slot == 2);
    studio.run(ShortcutId::sequence_previous_slot);
    CHECK(studio.editor.view().slot == 1);
    for (int step = 0; step < 5; ++step) {
        studio.run(ShortcutId::next_slot);
    }
    CHECK(studio.editor.view().slot == 3);
}

TEST_CASE("the Insert, Delete and Move shortcuts edit the current slot", "[studio][sequence]") {
    Studio studio;
    studio.editor.set_slot(1);
    studio.run(ShortcutId::insert_slot);
    CHECK(studio.editor.document().sequence().slots.size() == 5);
    CHECK(studio.editor.view().slot == 2);
    studio.run(ShortcutId::delete_slot);
    CHECK(studio.editor.document().sequence() == test_song().sequence());
    CHECK(studio.editor.view().slot == 2);
    studio.run(ShortcutId::move_slot_up);
    CHECK(studio.editor.view().slot == 1);
    studio.run(ShortcutId::move_slot_down);
    CHECK(studio.editor.view().slot == 2);
    CHECK(studio.editor.document().sequence() == test_song().sequence());
}

TEST_CASE("Ctrl+Page Up and Down are global, and the Sequence keys work only in its window",
          "[studio][sequence]") {
    struct Case {
        Key key = Key::none;
        Modifiers modifiers{};
        std::optional<ShortcutId> in_sequence{};
        std::optional<ShortcutId> elsewhere{};
    };

    const Modifiers ctrl{.ctrl = true};
    const std::array cases{
        Case{
            .key = Key::page_up,
            .modifiers = ctrl,
            .in_sequence = ShortcutId::previous_slot,
            .elsewhere = ShortcutId::previous_slot,
        },
        Case{
            .key = Key::page_down,
            .modifiers = ctrl,
            .in_sequence = ShortcutId::next_slot,
            .elsewhere = ShortcutId::next_slot,
        },
        Case{.key = Key::up, .in_sequence = ShortcutId::sequence_previous_slot},
        Case{.key = Key::down, .in_sequence = ShortcutId::sequence_next_slot},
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
        CHECK(route(key, {}) == key.elsewhere);
        CHECK_FALSE(route(key, {.text_field = true, .window = ShortcutContext::sequence}));
    }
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
