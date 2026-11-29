// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "input/shortcut_table.hpp"

namespace irama_studio {

class AudioEngine;
class CurrentInstrument;
class NoteKeys;
class PatternEditor;
class SongEditor;

/// Runs the Studio function a shortcut names, whether its chord was pressed or its menu entry
/// chosen.
///
/// \param id The shortcut.
/// \param note_keys The note keys, whose keyboard octave the octave shortcuts step.
/// \param editor The song, which undo and redo step through and the slot shortcuts edit, with its
///               current slot.
/// \param engine The audio engine, which every change sends the parts it changed.
/// \param instrument The current instrument, which the instrument shortcuts step through the
///                   filled numbers.
/// \param pattern The pattern editor, whose cursor the cursor shortcuts move.
void run_shortcut(ShortcutId id, NoteKeys& note_keys, SongEditor& editor, AudioEngine& engine,
                  CurrentInstrument& instrument, PatternEditor& pattern);

} // namespace irama_studio
