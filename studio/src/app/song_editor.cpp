// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/song_editor.hpp"

#include "audio/audio_engine.hpp"
#include "doc/changed_parts.hpp"
#include "doc/document.hpp"
#include "doc/edit_scope.hpp"
#include "doc/undo_history.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <utility>

namespace irama_studio {

SongEditor::SongEditor(Document document, std::size_t budget)
    : document_(std::move(document)), history_(budget) {}

bool SongEditor::apply(const Edit& edit, AudioEngine& engine, const EditViews& views) {
    const std::expected<ChangedParts, Refusal> parts = history_.apply(document_, edit, views);
    if (!parts) {
        refusal_ = parts.error();
        return false;
    }
    refusal_.clear();
    engine.send_changes(document_, *parts);
    show(views.after.value_or(view_));
    return true;
}

std::optional<View> SongEditor::undo(AudioEngine& engine) {
    const std::optional<HistoryStep> step = history_.undo(document_);
    if (!step) {
        return std::nullopt;
    }
    refusal_.clear();
    engine.send_changes(document_, step->parts);
    show(step->view.value_or(view_));
    return step->view;
}

std::optional<View> SongEditor::redo(AudioEngine& engine) {
    const std::optional<HistoryStep> step = history_.redo(document_);
    if (!step) {
        return std::nullopt;
    }
    refusal_.clear();
    engine.send_changes(document_, step->parts);
    show(step->view.value_or(view_));
    return step->view;
}

void SongEditor::set_slot(std::size_t slot) {
    View view = view_;
    view.slot = slot;
    show(view);
}

void SongEditor::show(View view) {
    const Sequence& sequence = document_.sequence();
    view.slot = std::min(view.slot, sequence.slots.size() - 1);
    const std::optional<Pattern>& pattern = document_.pattern(sequence.slots.at(view.slot));
    const std::size_t lines = pattern ? pattern->head.lines : 1;
    view.cursor.line = std::min(view.cursor.line, lines - 1);
    if (view.selection_anchor) {
        view.selection_anchor->line = std::min(view.selection_anchor->line, lines - 1);
    }
    view_ = view;
}

} // namespace irama_studio
