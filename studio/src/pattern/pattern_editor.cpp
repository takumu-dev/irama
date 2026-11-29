// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "pattern/pattern_editor.hpp"

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/grid_fields.hpp"
#include <irama/engine/base/narrow.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace irama_studio {
namespace {

// The cursor shortcuts, each with its move and whether it grows the selection.
struct CursorShortcut {
    ShortcutId id;
    CursorMove move;
    bool select;
};

// Shift+Tab is Tab's move back, and since Shift is held, it selects as every Shift-move does.
constexpr std::array cursor_shortcuts{
    CursorShortcut{.id = ShortcutId::cursor_left, .move = CursorMove::left, .select = false},
    CursorShortcut{.id = ShortcutId::cursor_right, .move = CursorMove::right, .select = false},
    CursorShortcut{.id = ShortcutId::cursor_up, .move = CursorMove::up, .select = false},
    CursorShortcut{.id = ShortcutId::cursor_down, .move = CursorMove::down, .select = false},
    CursorShortcut{
        .id = ShortcutId::previous_bar,
        .move = CursorMove::previous_bar,
        .select = false,
    },
    CursorShortcut{.id = ShortcutId::next_bar, .move = CursorMove::next_bar, .select = false},
    CursorShortcut{.id = ShortcutId::first_line, .move = CursorMove::first_line, .select = false},
    CursorShortcut{.id = ShortcutId::last_line, .move = CursorMove::last_line, .select = false},
    CursorShortcut{.id = ShortcutId::next_track, .move = CursorMove::next_track, .select = false},
    CursorShortcut{
        .id = ShortcutId::previous_track,
        .move = CursorMove::previous_track,
        .select = true,
    },
    CursorShortcut{.id = ShortcutId::select_left, .move = CursorMove::left, .select = true},
    CursorShortcut{.id = ShortcutId::select_right, .move = CursorMove::right, .select = true},
    CursorShortcut{.id = ShortcutId::select_up, .move = CursorMove::up, .select = true},
    CursorShortcut{.id = ShortcutId::select_down, .move = CursorMove::down, .select = true},
    CursorShortcut{
        .id = ShortcutId::select_previous_bar,
        .move = CursorMove::previous_bar,
        .select = true,
    },
    CursorShortcut{.id = ShortcutId::select_next_bar, .move = CursorMove::next_bar, .select = true},
    CursorShortcut{
        .id = ShortcutId::select_first_line,
        .move = CursorMove::first_line,
        .select = true,
    },
    CursorShortcut{
        .id = ShortcutId::select_last_line,
        .move = CursorMove::last_line,
        .select = true,
    },
};

// The cursor shortcut with the ID `id`, if it is one.
[[nodiscard]] std::optional<CursorShortcut> find_cursor_shortcut(ShortcutId id) {
    for (const CursorShortcut& shortcut : cursor_shortcuts) {
        if (shortcut.id == id) {
            return shortcut;
        }
    }
    return std::nullopt;
}

// Fits a place in the grid to the song's tracks and to a pattern of `lines` lines.
[[nodiscard]] GridPosition fit_position(GridPosition position, const Document& document,
                                        std::size_t lines) {
    const std::vector<Track>& tracks = document.tracks();
    position.line = std::min(position.line, lines - 1);
    position.track = std::min(position.track, tracks.size() - 1);
    const Track& track = tracks.at(position.track);
    position.column = std::min(position.column, column_count(track) - 1);
    position.field = std::min(position.field, field_count(track, position.column) - 1);
    return position;
}

[[nodiscard]] std::size_t digits_at(const GridPosition& position, const Document& document) {
    const Track& track = document.tracks().at(position.track);
    return digit_count(field_kind(track, position.column, position.field));
}

// The field after a position's, left to right across the grid, if any.
[[nodiscard]] std::optional<GridPosition> next_field(GridPosition position,
                                                     const Document& document) {
    const std::vector<Track>& tracks = document.tracks();
    const Track& track = tracks.at(position.track);
    if (position.field + 1 < field_count(track, position.column)) {
        ++position.field;
    } else if (position.column + 1 < column_count(track)) {
        ++position.column;
        position.field = 0;
    } else if (position.track + 1 < tracks.size()) {
        ++position.track;
        position.column = 0;
        position.field = 0;
    } else {
        return std::nullopt;
    }
    return position;
}

// The field before a position's, if any.
[[nodiscard]] std::optional<GridPosition> previous_field(GridPosition position,
                                                         const Document& document) {
    const std::vector<Track>& tracks = document.tracks();
    if (position.field > 0) {
        --position.field;
        return position;
    }
    if (position.column > 0) {
        --position.column;
    } else if (position.track > 0) {
        --position.track;
        position.column = column_count(tracks.at(position.track)) - 1;
    } else {
        return std::nullopt;
    }
    position.field = field_count(tracks.at(position.track), position.column) - 1;
    return position;
}

} // namespace

std::size_t slot_pattern(const Document& document, std::size_t slot) {
    const std::vector<std::uint16_t>& slots = document.sequence().slots;
    return slots.at(std::min(slot, slots.size() - 1));
}

std::size_t slot_lines(const Document& document, std::size_t slot) {
    const std::optional<Pattern>& pattern = document.pattern(slot_pattern(document, slot));
    // Every slot holds a pattern that exists, between edits.
    return pattern ? pattern->head.lines : 1;
}

void PatternEditor::set_slot(std::size_t slot, const Document& document) {
    slot_ = slot;
    anchor_.reset();
    pressed_.reset();
    fit(document);
}

std::optional<GridSelection> PatternEditor::selection() const {
    if (!anchor_) {
        return std::nullopt;
    }
    const GridPosition& cursor = cursor_.position;
    const bool cursor_first = field_before(cursor, *anchor_);
    GridSelection rectangle{
        .first = cursor_first ? cursor : *anchor_,
        .last = cursor_first ? *anchor_ : cursor,
    };
    rectangle.first.line = std::min(cursor.line, anchor_->line);
    rectangle.last.line = std::max(cursor.line, anchor_->line);
    return rectangle;
}

View PatternEditor::view() const {
    return {.slot = slot_, .cursor = cursor_.position, .selection_anchor = anchor_};
}

void PatternEditor::show(const View& view, const Document& document) {
    slot_ = view.slot;
    cursor_ = {.position = view.cursor};
    anchor_ = view.selection_anchor;
    pressed_.reset();
    fit(document);
}

void PatternEditor::move(CursorMove where, bool select, const Document& document) {
    fit(document);
    if (!select) {
        anchor_.reset();
    } else if (!anchor_) {
        anchor_ = cursor_.position;
    }
    GridPosition& position = cursor_.position;
    const std::size_t lines = slot_lines(document, slot_);
    const Timing& timing = document.info().timing;
    const std::size_t bar = std::size_t{timing.lpb} * timing.beats_per_bar;
    switch (where) {
    case CursorMove::left:
        if (cursor_.digit > 0) {
            --cursor_.digit;
        } else if (const std::optional previous = previous_field(position, document)) {
            position = *previous;
            cursor_.digit = digits_at(position, document) - 1;
        }
        break;
    case CursorMove::right:
        if (cursor_.digit + 1 < digits_at(position, document)) {
            ++cursor_.digit;
        } else if (const std::optional next = next_field(position, document)) {
            position = *next;
            cursor_.digit = 0;
        }
        break;
    case CursorMove::up:
        position.line = position.line == 0 ? lines - 1 : position.line - 1;
        break;
    case CursorMove::down:
        position.line = position.line + 1 == lines ? 0 : position.line + 1;
        break;
    case CursorMove::previous_bar:
        position.line -= std::min(position.line, bar);
        break;
    case CursorMove::next_bar:
        position.line = std::min(position.line + bar, lines - 1);
        break;
    case CursorMove::first_line:
        position.line = 0;
        break;
    case CursorMove::last_line:
        position.line = lines - 1;
        break;
    case CursorMove::previous_track:
    case CursorMove::next_track: {
        const bool forward = where == CursorMove::next_track;
        if (forward ? position.track + 1 < document.tracks().size() : position.track > 0) {
            position = {
                .line = position.line,
                .track = forward ? position.track + 1 : position.track - 1,
            };
            cursor_.digit = 0;
        }
        break;
    }
    }
}

bool PatternEditor::run(ShortcutId id, const Document& document) {
    const std::optional<CursorShortcut> shortcut = find_cursor_shortcut(id);
    if (!shortcut) {
        return false;
    }
    move(shortcut->move, shortcut->select, document);
    return true;
}

void PatternEditor::press(const GridPoint& point, const Document& document) {
    cursor_ = point;
    anchor_.reset();
    fit(document);
    pressed_ = cursor_.position;
}

void PatternEditor::drag(const GridPoint& point, const Document& document) {
    if (!pressed_ || (!anchor_ && point.position == *pressed_)) {
        return;
    }
    anchor_ = pressed_;
    cursor_ = point;
    fit(document);
}

void PatternEditor::scroll(int lines, const Document& document) {
    fit(document);
    anchor_.reset();
    const int last = irama::narrow<int>(slot_lines(document, slot_)) - 1;
    const int line = std::clamp(irama::narrow<int>(cursor_.position.line) + lines, 0, last);
    cursor_.position.line = irama::narrow<std::size_t>(line);
}

void PatternEditor::fit(const Document& document) {
    slot_ = std::min(slot_, document.sequence().slots.size() - 1);
    const std::size_t lines = slot_lines(document, slot_);
    cursor_.position = fit_position(cursor_.position, document, lines);
    cursor_.digit = std::min(cursor_.digit, digits_at(cursor_.position, document) - 1);
    if (anchor_) {
        anchor_ = fit_position(*anchor_, document, lines);
    }
    if (pressed_) {
        pressed_ = fit_position(*pressed_, document, lines);
    }
}

} // namespace irama_studio
