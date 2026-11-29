// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace irama_studio {

class AudioEngine;
class CurrentInstrument;
class SongEditor;

/// The Instruments window's title, which also names it to the dock layout.
inline constexpr const char* instruments_window_title = "Instruments";

/// The Instruments window: every instrument number, 01 to FE, one row each as `01 Name`, under
/// New, Clone and Delete.
///
/// An empty number's row is dimmed and shows the number alone, as does a filled instrument with an
/// empty name, undimmed. Clicking a row makes its number current, filled or empty, and
/// double-clicking a filled one renames it, as one step once the name is committed. The list keeps
/// the current instrument in sight when it changes.
class InstrumentsWindow {
  public:
    /// Draws the window while `open`, which its close button clears.
    ///
    /// \param open Whether the window is shown.
    /// \param editor The song, whose instruments the window lists and edits.
    /// \param engine The audio engine, which each edit sends the instruments it changes.
    /// \param current The current instrument, which the window shows and chooses.
    void draw(bool& open, SongEditor& editor, AudioEngine& engine, CurrentInstrument& current);

  private:
    // Draws one number's row, and chooses it or starts renaming it as the user asks.
    void draw_row(std::size_t number, SongEditor& editor, AudioEngine& engine,
                  CurrentInstrument& current);

    // Draws the name field in place of the row being renamed, and renames the instrument once the
    // name is committed.
    void draw_renaming(std::size_t number, SongEditor& editor, AudioEngine& engine);

    // The number being renamed, and the name typed so far.
    std::optional<std::size_t> renaming_;
    std::string name_;
    bool focus_name_ = false;
    // The current instrument the list last kept in sight.
    std::optional<std::size_t> shown_;
};

} // namespace irama_studio
