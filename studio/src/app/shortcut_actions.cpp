// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shortcut_actions.hpp"

#include "app/current_instrument.hpp"
#include "app/song_editor.hpp"
#include "input/note_keys.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/pattern_editor.hpp"

namespace irama_studio {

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
        // The edits Studio makes record no view, so there is none to show.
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
    }
}

} // namespace irama_studio
