// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/settings.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/pattern_editor.hpp"
#include "views/audio_window.hpp"
#include "views/instrument_window.hpp"
#include "views/instruments_window.hpp"
#include "views/pattern_window.hpp"
#include "views/sequence_window.hpp"

#include <optional>

namespace irama_studio {

class AudioEngine;
class CurrentInstrument;
class SongEditor;
struct StatusBar;

/// Everything Studio's main window shows: the main menu bar, the dock space that fills the window
/// with the windows docked in it, the status bar, and the About window.
class Workspace {
  public:
    /// \param pattern_font_size The pattern grid's font size, in logical pixels.
    explicit Workspace(int pattern_font_size = default_pattern_font_size);

    /// Draws one frame of the workspace, and returns false once the user has chosen to quit.
    ///
    /// \param status What the status bar shows, and where it puts what the user asks of it.
    /// \param engine The audio engine, which the Audio window describes and every edit sends the
    ///               parts it changes.
    /// \param editor The song, which the Instruments and Instrument windows edit and the Edit menu
    ///               steps through.
    /// \param current The current instrument, which the Instruments window chooses and the
    ///                Instrument window shows.
    [[nodiscard]] bool draw(StatusBar& status, AudioEngine& engine, SongEditor& editor,
                            CurrentInstrument& current);

    /// \return The Audio window, with what the user asked of it on the latest frame.
    [[nodiscard]] const AudioWindow& audio_window() const { return audio_window_; }

    /// \return The shortcut whose menu entry the user chose on the latest frame, if any.
    [[nodiscard]] std::optional<ShortcutId> chosen_shortcut() const { return chosen_shortcut_; }

    /// \return The pattern editor: the current slot, the cursor and the selection.
    [[nodiscard]] PatternEditor& pattern_editor() { return pattern_editor_; }

    /// \return The context of the window that had the keyboard's focus on the latest frame, if it
    ///         has one.
    [[nodiscard]] std::optional<ShortcutContext> focus() const;

  private:
    // Draws the menus of the windows: the Sequence menu, and the View menu that shows and hides
    // them.
    void draw_window_menus(AudioEngine& engine, SongEditor& editor);

    PatternEditor pattern_editor_;
    PatternWindow pattern_;
    bool pattern_open_ = true;
    InstrumentsWindow instruments_;
    bool instruments_open_ = true;
    InstrumentWindow instrument_;
    SequenceWindow sequence_;
    bool instrument_open_ = true;
    bool sequence_open_ = true;
    bool audio_open_ = true;
    bool about_open_ = false;
    AudioWindow audio_window_;
    std::optional<ShortcutId> chosen_shortcut_;
};

} // namespace irama_studio
