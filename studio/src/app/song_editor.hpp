// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "doc/edit_scope.hpp"
#include "doc/undo_history.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace irama_studio {

class AudioEngine;

/// Studio's song: the Document, the undo history of its edits, the path from each change to the
/// player, and the view the pattern editor shows. Views call its edits and never write the Document
/// themselves.
///
/// Every edit, undo and redo sends the audio engine the parts it changed. An edit that is refused
/// leaves its reason for the status bar until the next change.
///
/// The view, the current slot with the cursor and selection, starts on slot 000. It is never undone
/// as such and never saved, but an edit made with views leaves the view after it, and undo and redo
/// put back the view of the step they take.
class SongEditor {
  public:
    /// Starts a song, the new song unless another is given, with an empty history.
    ///
    /// \param document The song.
    /// \param budget How many bytes the undo history may take.
    explicit SongEditor(Document document = Document{},
                        std::size_t budget = UndoHistory::studio_budget);

    /// \return The Document.
    [[nodiscard]] const Document& document() const { return document_; }

    /// \return The undo history.
    [[nodiscard]] const UndoHistory& history() const { return history_; }

    /// \return The view: the current slot, the cursor and the selection.
    [[nodiscard]] const View& view() const { return view_; }

    /// Shows another view, kept inside the song: its slot clamped to the sequence, and its lines to
    /// the slot's pattern.
    void set_view(const View& view) { show(view); }

    /// Makes another slot current. The slot is clamped to the sequence, and the cursor keeps its
    /// track and column, with its line clamped to the slot's pattern.
    void set_slot(std::size_t slot);

    /// Applies an edit, records it, and sends the engine the parts it changed. The view becomes the
    /// view after the edit, if `views` has one, and otherwise stays inside the song as edited.
    ///
    /// \param edit The edit.
    /// \param engine The audio engine.
    /// \param views The views before and after the edit, if it was made in the pattern editor.
    /// \return Whether the edit was made, rather than refused.
    bool apply(const Edit& edit, AudioEngine& engine, const EditViews& views = {});

    /// Ends the gesture going on, such as a slider drag when the mouse is let go.
    void end_gesture() { history_.end_gesture(); }

    /// Undoes the latest step, sends the engine the parts it changed, and puts back the view
    /// before the step, if it has one.
    ///
    /// \return The view to show, if the step has one.
    std::optional<View> undo(AudioEngine& engine);

    /// Redoes the step undone last, sends the engine the parts it changed, and puts back the view
    /// after the step, if it has one.
    ///
    /// \return The view to show, if the step has one.
    std::optional<View> redo(AudioEngine& engine);

    /// \return Why the latest edit was refused, or nothing since a change.
    [[nodiscard]] const std::string& refusal() const { return refusal_; }

  private:
    // Shows `view`, kept inside the song as it now is.
    void show(View view);

    Document document_;
    UndoHistory history_;
    std::string refusal_;
    View view_;
};

} // namespace irama_studio
