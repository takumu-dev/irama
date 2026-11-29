// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "pattern/grid_fields.hpp"

#include <optional>

namespace irama_studio {

class PatternEditor;

/// What the mouse is doing over the pattern grid, from frame to frame.
struct GridMouse {
    /// The vertical scroll a drag holds still from its press to its release.
    std::optional<float> held_scroll_y{};
    /// The wheel's movement not yet a whole notch, from a device that scrolls smoothly.
    float wheel = 0.0F;
};

/// The Pattern window's title, which also names it to the dock layout.
inline constexpr const char* pattern_window_title = "Pattern";

/// The Pattern window: the current slot's pattern in the pattern grid, under a strip that shows the
/// pattern number.
///
/// The grid is drawn by hand into the window's draw list in JetBrains Mono Medium, at a font size
/// of its own: a header above each track, in its colour, line numbers down the left, both of which
/// stay put while the lines scroll beneath them, and coloured fields on tinted tracks. The cursor's
/// line stays in the middle of the view. A click puts the cursor on the digit or note under the
/// pointer, a drag selects, and the mouse wheel moves the cursor a line a notch.
class PatternWindow {
  public:
    /// \param font_size The grid font's size in logical pixels, before the display's scale.
    explicit PatternWindow(float font_size);

    /// Draws the window while `open`, which its close button clears.
    ///
    /// \param open Whether the window is shown.
    /// \param document The song, whose current slot's pattern the window shows.
    /// \param editor The pattern editor: the current slot, the cursor and the selection.
    void draw(bool& open, const Document& document, PatternEditor& editor);

    /// \return Whether the window had the keyboard's focus on the latest frame.
    [[nodiscard]] bool focused() const { return focused_; }

  private:
    // Draws the grid, and moves the cursor where the mouse asks.
    void draw_grid(const Document& document, PatternEditor& editor);

    float font_size_;
    bool focused_ = false;
    // The grid's horizontal scroll, and the width of its view, on the latest frame.
    float scroll_x_ = 0.0F;
    float view_width_ = 0.0F;
    // The cursor as the grid last showed it, so that the view scrolls sideways only as it moves.
    std::optional<GridPoint> shown_cursor_;
    GridMouse mouse_;
};

} // namespace irama_studio
