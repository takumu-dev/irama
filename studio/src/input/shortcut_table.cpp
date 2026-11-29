// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "input/shortcut_table.hpp"

#include "input/chord.hpp"
#include <irama/engine/base/assertion.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <span>
#include <string>
#include <utility>

namespace irama_studio {
namespace {

constexpr std::array lower_octave_chords{Chord{.key = Key::keypad_divide}};
constexpr std::array raise_octave_chords{Chord{.key = Key::keypad_multiply}};
constexpr std::array undo_chords{Chord{.character = 'z', .modifiers = {.ctrl = true}}};
constexpr std::array redo_chords{
    Chord{.character = 'y', .modifiers = {.ctrl = true}},
    Chord{.character = 'z', .modifiers = {.ctrl = true, .shift = true}},
};
constexpr std::array previous_instrument_chords{Chord{.key = Key::keypad_minus}};
constexpr std::array next_instrument_chords{Chord{.key = Key::keypad_plus}};
constexpr std::array previous_slot_chords{Chord{.key = Key::page_up, .modifiers = {.ctrl = true}}};
constexpr std::array next_slot_chords{Chord{.key = Key::page_down, .modifiers = {.ctrl = true}}};
constexpr std::array sequence_previous_slot_chords{Chord{.key = Key::up}};
constexpr std::array sequence_next_slot_chords{Chord{.key = Key::down}};
constexpr std::array insert_slot_chords{Chord{.key = Key::insert}};
constexpr std::array delete_slot_chords{Chord{.key = Key::delete_key}};
constexpr std::array move_slot_up_chords{Chord{.key = Key::up, .modifiers = {.ctrl = true}}};
constexpr std::array move_slot_down_chords{Chord{.key = Key::down, .modifiers = {.ctrl = true}}};

constexpr std::array table{
    Shortcut{
        .id = ShortcutId::lower_octave,
        .name = "Lower keyboard octave",
        .context = ShortcutContext::global,
        .chords = lower_octave_chords,
    },
    Shortcut{
        .id = ShortcutId::raise_octave,
        .name = "Raise keyboard octave",
        .context = ShortcutContext::global,
        .chords = raise_octave_chords,
    },
    Shortcut{
        .id = ShortcutId::undo,
        .name = "Undo",
        .context = ShortcutContext::global,
        .chords = undo_chords,
    },
    Shortcut{
        .id = ShortcutId::redo,
        .name = "Redo",
        .context = ShortcutContext::global,
        .chords = redo_chords,
    },
    Shortcut{
        .id = ShortcutId::previous_instrument,
        .name = "Previous instrument",
        .context = ShortcutContext::global,
        .chords = previous_instrument_chords,
    },
    Shortcut{
        .id = ShortcutId::next_instrument,
        .name = "Next instrument",
        .context = ShortcutContext::global,
        .chords = next_instrument_chords,
    },
    Shortcut{
        .id = ShortcutId::previous_slot,
        .name = "Previous slot",
        .context = ShortcutContext::global,
        .chords = previous_slot_chords,
    },
    Shortcut{
        .id = ShortcutId::next_slot,
        .name = "Next slot",
        .context = ShortcutContext::global,
        .chords = next_slot_chords,
    },
    Shortcut{
        .id = ShortcutId::sequence_previous_slot,
        .name = "Previous slot",
        .context = ShortcutContext::sequence,
        .chords = sequence_previous_slot_chords,
    },
    Shortcut{
        .id = ShortcutId::sequence_next_slot,
        .name = "Next slot",
        .context = ShortcutContext::sequence,
        .chords = sequence_next_slot_chords,
    },
    Shortcut{
        .id = ShortcutId::insert_slot,
        .name = "Insert slot",
        .context = ShortcutContext::sequence,
        .chords = insert_slot_chords,
    },
    Shortcut{
        .id = ShortcutId::delete_slot,
        .name = "Delete slot",
        .context = ShortcutContext::sequence,
        .chords = delete_slot_chords,
    },
    Shortcut{
        .id = ShortcutId::move_slot_up,
        .name = "Move slot up",
        .context = ShortcutContext::sequence,
        .chords = move_slot_up_chords,
    },
    Shortcut{
        .id = ShortcutId::move_slot_down,
        .name = "Move slot down",
        .context = ShortcutContext::sequence,
        .chords = move_slot_down_chords,
    },
};

// find_shortcut() finds each entry at its ID's place.
static_assert(std::ranges::all_of(std::views::iota(std::size_t{0}, table.size()),
                                  [](std::size_t i) {
                                      return std::cmp_equal(std::to_underlying(table.at(i).id), i);
                                  }));

} // namespace

std::span<const Shortcut> shortcut_table() { return table; }

const Shortcut& find_shortcut(ShortcutId id) {
    const Shortcut& shortcut = table.at(std::to_underlying(id));
    IRAMA_ASSERT(shortcut.id == id, "the table holds each shortcut at its ID's place");
    return shortcut;
}

std::string chords_text(const Shortcut& shortcut) {
    std::string text;
    for (const Chord& chord : shortcut.chords) {
        if (!text.empty()) {
            text += ", ";
        }
        text += chord_text(chord);
    }
    return text;
}

bool contexts_overlap(ShortcutContext first, ShortcutContext second) {
    return first == ShortcutContext::global || second == ShortcutContext::global || first == second;
}

} // namespace irama_studio
