// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/grid_fields.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace irama_studio {

/// A way the cursor moves through the pattern grid.
enum class CursorMove : std::uint8_t {
    /// One digit left, into the previous field, column and track, stopping at the grid's first.
    left,
    /// One digit right, into the next field, column and track, stopping at the grid's last.
    right,
    /// One line up, from line 0 to the last line.
    up,
    /// One line down, from the last line to line 0.
    down,
    /// One bar up, stopping at line 0.
    previous_bar,
    /// One bar down, stopping at the last line.
    next_bar,
    first_line,
    last_line,
    /// To the first field of the previous track, stopping at the first track.
    previous_track,
    /// To the first field of the next track, stopping at the last track.
    next_track,
};

/// A rectangle of whole fields over lines, which may span columns and tracks.
struct GridSelection {
    /// The first line, and the leftmost field.
    GridPosition first{};
    /// The last line, and the rightmost field.
    GridPosition last{};

    friend bool operator==(const GridSelection&, const GridSelection&) = default;
};

/// What the pattern editor shows and where its cursor is: the current slot, whose pattern it
/// shows, the cursor, and the selection. This is view state, never an edit.
///
/// Every function that takes the Document first fits the cursor, the selection and the current
/// slot to it, so they stay inside the song as edits change it.
class PatternEditor {
  public:
    /// \return The current slot, whose pattern the editor shows.
    [[nodiscard]] std::size_t slot() const { return slot_; }

    /// Makes another slot current. The cursor keeps its track and column, and its line is clamped
    /// to the new pattern. The selection is cleared.
    void set_slot(std::size_t slot, const Document& document);

    /// \return The digit or note the cursor is on.
    [[nodiscard]] const GridPoint& cursor() const { return cursor_; }

    /// \return The selection, if there is one.
    [[nodiscard]] std::optional<GridSelection> selection() const;

    /// \return What undo and redo would show of the editor.
    [[nodiscard]] View view() const;

    /// Shows a view that undo or redo gives back: its slot, its cursor, on the field's first digit,
    /// and its selection, fitted to the song.
    void show(const View& view, const Document& document);

    /// Moves the cursor.
    ///
    /// \param where Where to.
    /// \param select Whether the move grows the selection from the cursor, rather than clearing it.
    /// \param document The song.
    void move(CursorMove where, bool select, const Document& document);

    /// Runs a cursor shortcut of the Pattern window, with Shift for one that grows the selection.
    ///
    /// \return Whether `id` is one of the cursor shortcuts.
    bool run(ShortcutId id, const Document& document);

    /// Puts the cursor on a digit or note, as a click does, and clears the selection.
    void press(const GridPoint& point, const Document& document);

    /// Selects the rectangle from where the latest press put the cursor to `point`, which the
    /// cursor moves to, as a drag does. A drag that hasn't left the field it started on selects
    /// nothing.
    void drag(const GridPoint& point, const Document& document);

    /// Moves the cursor down by `lines`, or up for a negative count, stopping at the pattern's
    /// first and last lines, as the mouse wheel does, and clears the selection.
    void scroll(int lines, const Document& document);

    /// Fits the cursor, the selection and the current slot to the song, as it is after an edit.
    void fit(const Document& document);

  private:
    std::size_t slot_ = 0;
    GridPoint cursor_{};
    std::optional<GridPosition> anchor_;
    // Where the latest press put the cursor, which a drag selects from.
    std::optional<GridPosition> pressed_;
};

/// \return The pattern number that a slot of the song holds, the last slot's for a slot past it.
[[nodiscard]] std::size_t slot_pattern(const Document& document, std::size_t slot);

/// \return How many lines the pattern in a slot of the song has.
[[nodiscard]] std::size_t slot_lines(const Document& document, std::size_t slot);

} // namespace irama_studio
