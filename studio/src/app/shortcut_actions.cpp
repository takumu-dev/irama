// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shortcut_actions.hpp"

#include "app/current_instrument.hpp"
#include "app/sequence_actions.hpp"
#include "app/song_editor.hpp"
#include "input/note_keys.hpp"
#include "input/shortcut_table.hpp"

namespace irama_studio {

void run_shortcut(ShortcutId id, NoteKeys& note_keys, SongEditor& editor, AudioEngine& engine,
                  CurrentInstrument& instrument) {
    switch (id) {
    case ShortcutId::lower_octave:
        note_keys.set_octave(note_keys.octave() - 1);
        break;
    case ShortcutId::raise_octave:
        note_keys.set_octave(note_keys.octave() + 1);
        break;
    case ShortcutId::undo:
        // The editor puts back the step's view itself.
        static_cast<void>(editor.undo(engine));
        break;
    case ShortcutId::redo:
        static_cast<void>(editor.redo(engine));
        break;
    case ShortcutId::previous_instrument:
        instrument.step_back(editor.document());
        break;
    case ShortcutId::next_instrument:
        instrument.step_forward(editor.document());
        break;
    case ShortcutId::previous_slot:
    case ShortcutId::sequence_previous_slot:
        step_slot(editor, false);
        break;
    case ShortcutId::next_slot:
    case ShortcutId::sequence_next_slot:
        step_slot(editor, true);
        break;
    case ShortcutId::insert_slot:
        run_slot_action(SlotAction::insert, editor, engine);
        break;
    case ShortcutId::delete_slot:
        run_slot_action(SlotAction::remove, editor, engine);
        break;
    case ShortcutId::move_slot_up:
        run_slot_action(SlotAction::move_up, editor, engine);
        break;
    case ShortcutId::move_slot_down:
        run_slot_action(SlotAction::move_down, editor, engine);
        break;
    }
}

} // namespace irama_studio
