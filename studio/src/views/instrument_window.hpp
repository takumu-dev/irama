// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "views/instrument_layout.hpp"
#include <irama/engine/param/param_descriptor.hpp>
#include <irama/engine/param/param_id.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace irama_studio {

class AudioEngine;
class CurrentInstrument;
class SongEditor;

/// The Instrument window's title, which also names it to the dock layout.
inline constexpr const char* instrument_window_title = "Instrument";

/// The Instrument window: the current instrument's number and name, and a widget for each of its
/// parameters, built from their descriptors, under one collapsing header for each part of the
/// instrument.
///
/// It always shows the current instrument, and each change is an edit, which reaches the audio
/// engine at once. A name typed is one step, made when the field loses focus or Enter is pressed.
/// On an empty number, it says so and offers New, which fills that number. A slider moves in
/// normalised values and shows the plain value as text, and its drag from press to release is one
/// step of the undo history. Double-clicking a slider sets its default, and Ctrl-clicking one lets
/// the user type a value.
class InstrumentWindow {
  public:
    /// Lays out the window for the instrument's parameters.
    InstrumentWindow();

    /// Draws the window while `open`, which its close button clears.
    ///
    /// \param open Whether the window is shown.
    /// \param editor The song, whose instrument the window shows and edits.
    /// \param engine The audio engine, which each edit sends the instrument to.
    /// \param current The current instrument, which the window shows.
    void draw(bool& open, SongEditor& editor, AudioEngine& engine, CurrentInstrument& current);

  private:
    // Draws the instrument's number and its name field, and renames it once a typed name is
    // committed.
    void draw_name(std::size_t number, const Instrument& instrument, SongEditor& editor,
                   AudioEngine& engine);

    // Draws a collapsing header of widgets for each part of the instrument, and edits the values
    // the user gives them.
    void draw_groups(std::size_t number, const Instrument& instrument, SongEditor& editor,
                     AudioEngine& engine);

    // Draws one parameter's widget, and returns the value the user gave it this frame, if any.
    [[nodiscard]] std::optional<float> draw_param(const irama::ParamDescriptor& param, float value);

    // Draws the text field that a Ctrl-click put in place of a slider, and returns the value typed
    // once the user presses Enter.
    [[nodiscard]] std::optional<float> draw_typing(const irama::ParamDescriptor& param);

    // Starts typing a value for the parameter, in place of its slider from the next frame.
    void start_typing(const irama::ParamDescriptor& param, float value);

    std::vector<ParamGroup> groups_;
    // The name being typed, and the number of the instrument it names, while the name field has
    // focus.
    std::string name_;
    std::optional<std::size_t> naming_;
    // The parameter whose value is being typed, and the text so far.
    std::optional<irama::ParamId> typing_;
    std::array<char, 64> typed_{};
    bool focus_typing_ = false;
    // The slider a double-click has just reset, while the mouse still holds it.
    std::optional<irama::ParamId> held_after_reset_;
};

} // namespace irama_studio
