// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shortcut_actions.hpp"

#include "app/current_instrument.hpp"
#include "app/sequence_actions.hpp"
#include "app/song_editor.hpp"
#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "input/note_keys.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/pattern_editor.hpp"

#include <optional>

namespace irama_studio {
namespace {

// Shows the view of the step undo or redo took, or keeps the pattern editor inside the song as the
// step left it when the step has none.
void show_step(const std::optional<View>& view, const Document& document, PatternEditor& pattern) {
    if (view) {
        pattern.show(*view, document);
    } else {
        pattern.fit(document);
    }
}

} // namespace

void run_shortcut(ShortcutId id, NoteKeys& note_keys, SongEditor& editor, AudioEngine& engine,
                  CurrentInstrument& instrument, PatternEditor& pattern) {
    switch (id) {
    case ShortcutId::lower_octave:
        note_keys.set_octave(note_keys.octave() - 1);
        break;
    case ShortcutId::raise_octave:
        note_keys.set_octave(note_keys.octave() + 1);
        break;
    case ShortcutId::undo:
        show_step(editor.undo(engine), editor.document(), pattern);
        break;
    case ShortcutId::redo:
        show_step(editor.redo(engine), editor.document(), pattern);
        break;
    case ShortcutId::previous_instrument:
        instrument.step_back(editor.document());
        break;
    case ShortcutId::next_instrument:
        instrument.step_forward(editor.document());
        break;
    case ShortcutId::cursor_left:
    case ShortcutId::cursor_right:
    case ShortcutId::cursor_up:
    case ShortcutId::cursor_down:
    case ShortcutId::previous_bar:
    case ShortcutId::next_bar:
    case ShortcutId::first_line:
    case ShortcutId::last_line:
    case ShortcutId::next_track:
    case ShortcutId::previous_track:
    case ShortcutId::select_left:
    case ShortcutId::select_right:
    case ShortcutId::select_up:
    case ShortcutId::select_down:
    case ShortcutId::select_previous_bar:
    case ShortcutId::select_next_bar:
    case ShortcutId::select_first_line:
    case ShortcutId::select_last_line:
        static_cast<void>(pattern.run(id, editor.document()));
        break;
    case ShortcutId::previous_slot:
    case ShortcutId::sequence_previous_slot:
        step_slot(pattern, editor.document(), false);
        break;
    case ShortcutId::next_slot:
    case ShortcutId::sequence_next_slot:
        step_slot(pattern, editor.document(), true);
        break;
    case ShortcutId::insert_slot:
        run_slot_action(SlotAction::insert, editor, engine, pattern);
        break;
    case ShortcutId::delete_slot:
        run_slot_action(SlotAction::remove, editor, engine, pattern);
        break;
    case ShortcutId::move_slot_up:
        run_slot_action(SlotAction::move_up, editor, engine, pattern);
        break;
    case ShortcutId::move_slot_down:
        run_slot_action(SlotAction::move_down, editor, engine, pattern);
        break;
    }
}

} // namespace irama_studio
