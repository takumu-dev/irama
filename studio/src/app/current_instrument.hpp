// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"

#include <cstddef>

namespace irama_studio {

class AudioEngine;
class SongEditor;

/// The current instrument: the instrument number the note keys play and the Instrument window
/// edits, with the Instruments window's actions on it.
///
/// It is view state, outside the Document: undo and redo never change it, and it isn't kept in
/// `studio.ini`, since it names a number in a song the next run doesn't have. It may be an empty
/// number, and the note keys then play nothing. New, Clone and Delete are edits, each one step of
/// the undo history.
class CurrentInstrument {
  public:
    /// The number every run starts on, the new song's one instrument.
    static constexpr std::size_t first = Document::first_instrument;

    /// \return The current instrument number, from 0x01 to 0xFE.
    [[nodiscard]] std::size_t number() const { return number_; }

    /// Makes an instrument number current, filled or empty.
    ///
    /// \param number The instrument number, from 0x01 to 0xFE, which is checked.
    void choose(std::size_t number);

    /// Steps to the previous filled number, skipping empty ones. There is no wrap: with no filled
    /// number before the current one, it stays.
    void step_back(const Document& document);

    /// Steps to the next filled number, skipping empty ones. There is no wrap: with no filled
    /// number after the current one, it stays.
    void step_forward(const Document& document);

    /// \return Whether New has a number to fill: whether any number is empty.
    [[nodiscard]] static bool can_add(const Document& document);

    /// \return Whether Clone has an instrument to copy and a number to put it at.
    [[nodiscard]] bool can_clone(const Document& document) const;

    /// \return Whether Delete has an instrument to delete.
    [[nodiscard]] bool can_delete(const Document& document) const;

    /// New: puts an instrument with every default and an empty name at the lowest free number, and
    /// makes it current.
    ///
    /// \return Whether the instrument was made.
    bool add(SongEditor& editor, AudioEngine& engine);

    /// Clone: copies the current instrument, name and values, to the lowest free number, and makes
    /// the copy current.
    ///
    /// \return Whether the copy was made.
    bool clone(SongEditor& editor, AudioEngine& engine);

    /// Delete: empties the current number, which stays current. Pattern data that names it is left
    /// alone.
    ///
    /// \return Whether the instrument was deleted.
    bool remove(SongEditor& editor, AudioEngine& engine) const;

    /// The Instrument window's New: fills the current number, while it is empty, with an
    /// instrument with every default and an empty name.
    ///
    /// \return Whether the instrument was made.
    bool fill(SongEditor& editor, AudioEngine& engine) const;

  private:
    std::size_t number_ = first;
};

} // namespace irama_studio
