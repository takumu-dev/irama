// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace irama_studio {

class AudioEngine;
class Document;
class PatternEditor;
class SongEditor;
struct Edit;

/// An action on the current slot, which the Sequence window's buttons, its right-click menu, the
/// Sequence menu and the slot shortcuts run.
enum class SlotAction : std::uint8_t {
    insert,
    repeat,
    clone,
    remove,
    move_up,
    move_down,
};

/// \return The name the buttons and menus give the action.
[[nodiscard]] std::string_view slot_action_name(SlotAction action);

/// Whether the action has somewhere to go: Move up and Move down stop at the ends of the sequence.
/// Delete on the only slot stays enabled, and is refused with its reason.
[[nodiscard]] bool slot_action_enabled(SlotAction action, const Document& document,
                                       const PatternEditor& pattern);

/// Runs an action on the current slot as an edit, which leaves as the current slot the slot it
/// made, the slot it moved, or after a delete the slot now at that position or the last slot.
///
/// \return Whether the edit was made, rather than refused. An action that isn't enabled does
///         nothing.
bool run_slot_action(SlotAction action, SongEditor& editor, AudioEngine& engine,
                     PatternEditor& pattern);

/// Moves a dragged slot to where it was dropped, and makes it the current slot.
///
/// \return Whether the edit was made, rather than refused.
bool drag_slot(std::size_t from, std::size_t to, SongEditor& editor, AudioEngine& engine,
               PatternEditor& pattern);

/// Applies an edit of the sequence that leaves the current slot as it is, such as setting a slot's
/// pattern number or a section edit, with the view, so undo and redo bring the slot back in sight.
///
/// \return Whether the edit was made, rather than refused.
bool apply_at_current_slot(const Edit& edit, SongEditor& editor, AudioEngine& engine,
                           PatternEditor& pattern);

/// Makes the slot before or after the current one current, stopping at the ends with no wrap.
///
/// \param pattern The pattern editor, which holds the current slot.
/// \param document The song.
/// \param forward Whether to go to the next slot, rather than the previous one.
void step_slot(PatternEditor& pattern, const Document& document, bool forward);

} // namespace irama_studio
