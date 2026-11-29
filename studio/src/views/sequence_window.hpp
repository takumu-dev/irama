// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string>

namespace irama_studio {

class AudioEngine;
class PatternEditor;
class SongEditor;

/// The Sequence window's title, which also names it to the dock layout.
inline constexpr const char* sequence_window_title = "Sequence";

/// The Sequence window: one row for each slot, with its position, its pattern number as a field
/// and that pattern's line count, under a header row for each section that starts on it. The
/// current slot's row is highlighted.
///
/// A click on a row makes its slot current. The actions along the top act on the current slot, as
/// the right-click menu and the Sequence menu do, and dragging a row moves its slot. The pattern
/// number field takes a typed number, and its − and + step through the numbers that hold a
/// pattern. Double-clicking a header renames its section, and the header's menu removes it. A
/// section name that is refused keeps its field open, with the reason under it.
class SequenceWindow {
  public:
    /// Draws the window while `open`, which its close button clears.
    ///
    /// \param open Whether the window is shown.
    /// \param editor The song, whose sequence the window shows and edits.
    /// \param engine The audio engine, which each edit sends the parts it changed.
    void draw(bool& open, SongEditor& editor, AudioEngine& engine, PatternEditor& pattern);

    /// Draws the slot and section actions as menu entries, for the Sequence menu and the window's
    /// right-click menu, and runs the one chosen.
    ///
    /// \return Whether the entry chosen needs the window shown: Add section, which asks for a name
    ///         there.
    bool draw_menu_items(SongEditor& editor, AudioEngine& engine, PatternEditor& pattern);

    /// \return Whether the window, or a window inside it, had the keyboard's focus on the latest
    ///         frame.
    [[nodiscard]] bool focused() const { return focused_; }

  private:
    // A section name being typed: for a new section, or for the section that starts on `slot`.
    struct NameField {
        std::size_t slot = 0;
        bool renaming = false;
        std::array<char, 256> text{};
        // Why the name last entered was refused, shown under the field.
        std::string refusal{};
        // Whether the field takes the keyboard on the next frame.
        bool focus = true;
    };

    void draw_actions(SongEditor& editor, AudioEngine& engine, PatternEditor& pattern);
    void draw_rows(SongEditor& editor, AudioEngine& engine, PatternEditor& pattern);
    void draw_header(std::size_t slot, SongEditor& editor, AudioEngine& engine,
                     PatternEditor& pattern);
    // Draws the name field, and makes or refuses the edit when the user presses Enter. Escape, or
    // a click elsewhere, closes it.
    void draw_name_field(NameField& field, SongEditor& editor, AudioEngine& engine,
                         PatternEditor& pattern);
    void draw_slot(std::size_t slot, SongEditor& editor, AudioEngine& engine,
                   PatternEditor& pattern);

    // The slot of the name field open, if any.
    [[nodiscard]] std::optional<std::size_t> naming_slot() const;

    // The slot whose new section is being named, if any.
    [[nodiscard]] std::optional<std::size_t> new_section_slot() const;

    // The slot whose name field shows why its name was refused, if any.
    [[nodiscard]] std::optional<std::size_t> refusal_slot() const;

    // Opens the name field for a new section on `slot`, or for renaming the section on it.
    void start_naming(std::size_t slot, const std::string& name, bool renaming);

    std::optional<NameField> naming_;
    bool focused_ = false;
    // The current slot as last drawn, so a change from elsewhere scrolls it into view.
    std::optional<std::size_t> shown_slot_;
};

} // namespace irama_studio
