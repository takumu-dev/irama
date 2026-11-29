// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/sequence_actions.hpp"

#include "app/song_editor.hpp"
#include "doc/edit_scope.hpp"
#include "doc/sequence_edits.hpp"
#include "doc/undo_history.hpp"
#include "pattern/pattern_editor.hpp"

#include <cstddef>
#include <string_view>

namespace irama_studio {
namespace {

// Applies an edit made at the current slot, which leaves `slot` current. The selection is kept
// only while the slot stays the same, as moving to another slot clears it.
bool apply_leaving(const Edit& edit, std::size_t slot, SongEditor& editor, AudioEngine& engine,
                   PatternEditor& pattern) {
    const View before = pattern.view();
    View after = before;
    if (slot != before.slot) {
        after.slot = slot;
        after.selection_anchor.reset();
    }
    if (!editor.apply(edit, engine, {.before = before, .after = after})) {
        return false;
    }
    pattern.show(after, editor.document());
    return true;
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

bool slot_action_enabled(SlotAction action, const Document& document,
                         const PatternEditor& pattern) {
    const std::size_t slot = pattern.slot();
    switch (action) {
    case SlotAction::move_up:
        return slot > 0;
    case SlotAction::move_down:
        return slot + 1 < document.sequence().slots.size();
    case SlotAction::insert:
    case SlotAction::repeat:
    case SlotAction::clone:
    case SlotAction::remove:
        return true;
    }
    return false;
}

bool run_slot_action(SlotAction action, SongEditor& editor, AudioEngine& engine,
                     PatternEditor& pattern) {
    pattern.fit(editor.document());
    if (!slot_action_enabled(action, editor.document(), pattern)) {
        return false;
    }
    const std::size_t slot = pattern.slot();
    const std::size_t last = editor.document().sequence().slots.size() - 1;
    switch (action) {
    case SlotAction::insert:
        return apply_leaving(insert_slot(slot), slot + 1, editor, engine, pattern);
    case SlotAction::repeat:
        return apply_leaving(repeat_slot(slot), slot + 1, editor, engine, pattern);
    case SlotAction::clone:
        return apply_leaving(clone_slot(slot), slot + 1, editor, engine, pattern);
    case SlotAction::remove:
        return apply_leaving(delete_slot(slot), slot < last ? slot : slot - 1, editor, engine,
                             pattern);
    case SlotAction::move_up:
        return apply_leaving(move_slot(slot, slot - 1), slot - 1, editor, engine, pattern);
    case SlotAction::move_down:
        return apply_leaving(move_slot(slot, slot + 1), slot + 1, editor, engine, pattern);
    }
    return false;
}

bool drag_slot(std::size_t from, std::size_t to, SongEditor& editor, AudioEngine& engine,
               PatternEditor& pattern) {
    return apply_leaving(move_slot(from, to), to, editor, engine, pattern);
}

bool apply_at_current_slot(const Edit& edit, SongEditor& editor, AudioEngine& engine,
                           PatternEditor& pattern) {
    pattern.fit(editor.document());
    return apply_leaving(edit, pattern.slot(), editor, engine, pattern);
}

void step_slot(PatternEditor& pattern, const Document& document, bool forward) {
    pattern.fit(document);
    const std::size_t slot = pattern.slot();
    if (forward) {
        if (slot + 1 < document.sequence().slots.size()) {
            pattern.set_slot(slot + 1, document);
        }
    } else if (slot > 0) {
        pattern.set_slot(slot - 1, document);
    }
}

} // namespace irama_studio
