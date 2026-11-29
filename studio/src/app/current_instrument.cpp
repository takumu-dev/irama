// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/current_instrument.hpp"

#include "app/song_editor.hpp"
#include "doc/document.hpp"
#include "doc/edits.hpp"
#include <irama/engine/base/assertion.hpp>

#include <cstddef>
#include <optional>

namespace irama_studio {

void CurrentInstrument::choose(std::size_t number) {
    IRAMA_ASSERT(number >= Document::first_instrument && number <= Document::last_instrument,
                 "an instrument number is from 01 to FE");
    number_ = number;
}

void CurrentInstrument::step_back(const Document& document) {
    for (std::size_t number = number_ - 1; number >= Document::first_instrument; --number) {
        if (document.instrument(number)) {
            number_ = number;
            return;
        }
    }
}

void CurrentInstrument::step_forward(const Document& document) {
    for (std::size_t number = number_ + 1; number <= Document::last_instrument; ++number) {
        if (document.instrument(number)) {
            number_ = number;
            return;
        }
    }
}

bool CurrentInstrument::can_add(const Document& document) {
    return lowest_free_instrument(document).has_value();
}

bool CurrentInstrument::can_clone(const Document& document) const {
    return can_delete(document) && can_add(document);
}

bool CurrentInstrument::can_delete(const Document& document) const {
    return document.instrument(number_).has_value();
}

bool CurrentInstrument::add(SongEditor& editor, AudioEngine& engine) {
    const std::optional<std::size_t> free = lowest_free_instrument(editor.document());
    if (!free || !editor.apply(new_instrument(*free), engine)) {
        return false;
    }
    number_ = *free;
    return true;
}

bool CurrentInstrument::clone(SongEditor& editor, AudioEngine& engine) {
    const std::optional<std::size_t> free = lowest_free_instrument(editor.document());
    if (!free || !editor.apply(clone_instrument(number_, *free), engine)) {
        return false;
    }
    number_ = *free;
    return true;
}

bool CurrentInstrument::remove(SongEditor& editor, AudioEngine& engine) const {
    return editor.apply(delete_instrument(number_), engine);
}

bool CurrentInstrument::fill(SongEditor& editor, AudioEngine& engine) const {
    return editor.apply(new_instrument(number_), engine);
}

} // namespace irama_studio
