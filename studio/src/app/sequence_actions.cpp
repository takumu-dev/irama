// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/sequence_actions.hpp"

#include "app/song_editor.hpp"
#include "doc/edit_scope.hpp"
#include "doc/sequence_edits.hpp"
#include "doc/undo_history.hpp"

#include <cstddef>
#include <string_view>

namespace irama_studio {
namespace {

// Applies an edit made at the current slot, which leaves `slot` current.
bool apply_leaving(const Edit& edit, std::size_t slot, SongEditor& editor, AudioEngine& engine) {
    const View before = editor.view();
    View after = before;
    after.slot = slot;
    return editor.apply(edit, engine, {.before = before, .after = after});
}

} // namespace

std::string_view slot_action_name(SlotAction action) {
    switch (action) {
    case SlotAction::insert:
        return "Insert";
    case SlotAction::repeat:
        return "Repeat";
    case SlotAction::clone:
        return "Clone";
    case SlotAction::remove:
        return "Delete";
    case SlotAction::move_up:
        return "Move up";
    case SlotAction::move_down:
        return "Move down";
    }
    return {};
}

bool slot_action_enabled(SlotAction action, const SongEditor& editor) {
    const std::size_t slot = editor.view().slot;
    switch (action) {
    case SlotAction::move_up:
        return slot > 0;
    case SlotAction::move_down:
        return slot + 1 < editor.document().sequence().slots.size();
    case SlotAction::insert:
    case SlotAction::repeat:
    case SlotAction::clone:
    case SlotAction::remove:
        return true;
    }
    return false;
}

bool run_slot_action(SlotAction action, SongEditor& editor, AudioEngine& engine) {
    if (!slot_action_enabled(action, editor)) {
        return false;
    }
    const std::size_t slot = editor.view().slot;
    const std::size_t last = editor.document().sequence().slots.size() - 1;
    switch (action) {
    case SlotAction::insert:
        return apply_leaving(insert_slot(slot), slot + 1, editor, engine);
    case SlotAction::repeat:
        return apply_leaving(repeat_slot(slot), slot + 1, editor, engine);
    case SlotAction::clone:
        return apply_leaving(clone_slot(slot), slot + 1, editor, engine);
    case SlotAction::remove:
        return apply_leaving(delete_slot(slot), slot < last ? slot : slot - 1, editor, engine);
    case SlotAction::move_up:
        return apply_leaving(move_slot(slot, slot - 1), slot - 1, editor, engine);
    case SlotAction::move_down:
        return apply_leaving(move_slot(slot, slot + 1), slot + 1, editor, engine);
    }
    return false;
}

bool drag_slot(std::size_t from, std::size_t to, SongEditor& editor, AudioEngine& engine) {
    return apply_leaving(move_slot(from, to), to, editor, engine);
}

bool apply_at_current_slot(const Edit& edit, SongEditor& editor, AudioEngine& engine) {
    return apply_leaving(edit, editor.view().slot, editor, engine);
}

void step_slot(SongEditor& editor, bool forward) {
    const std::size_t slot = editor.view().slot;
    if (forward) {
        editor.set_slot(slot + 1);
    } else if (slot > 0) {
        editor.set_slot(slot - 1);
    }
}

} // namespace irama_studio
