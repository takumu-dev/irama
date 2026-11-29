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
#include <string_view>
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

// A cursor key alone moves the cursor, and with Shift grows the selection as it moves.
constexpr std::array left_chords{Chord{.key = Key::left}};
constexpr std::array right_chords{Chord{.key = Key::right}};
constexpr std::array up_chords{Chord{.key = Key::up}};
constexpr std::array down_chords{Chord{.key = Key::down}};
constexpr std::array page_up_chords{Chord{.key = Key::page_up}};
constexpr std::array page_down_chords{Chord{.key = Key::page_down}};
constexpr std::array home_chords{Chord{.key = Key::home}};
constexpr std::array end_chords{Chord{.key = Key::end}};
constexpr std::array tab_chords{Chord{.key = Key::tab}};
constexpr std::array shift_left_chords{Chord{.key = Key::left, .modifiers = {.shift = true}}};
constexpr std::array shift_right_chords{Chord{.key = Key::right, .modifiers = {.shift = true}}};
constexpr std::array shift_up_chords{Chord{.key = Key::up, .modifiers = {.shift = true}}};
constexpr std::array shift_down_chords{Chord{.key = Key::down, .modifiers = {.shift = true}}};
constexpr std::array shift_page_up_chords{Chord{.key = Key::page_up, .modifiers = {.shift = true}}};
constexpr std::array shift_page_down_chords{
    Chord{.key = Key::page_down, .modifiers = {.shift = true}},
};
constexpr std::array shift_home_chords{Chord{.key = Key::home, .modifiers = {.shift = true}}};
constexpr std::array shift_end_chords{Chord{.key = Key::end, .modifiers = {.shift = true}}};
constexpr std::array shift_tab_chords{Chord{.key = Key::tab, .modifiers = {.shift = true}}};

// A cursor shortcut of the Pattern window, which runs again while its key is held.
[[nodiscard]] constexpr Shortcut cursor_shortcut(ShortcutId id, std::string_view name,
                                                 std::span<const Chord> chords) {
    return {
        .id = id,
        .name = name,
        .context = ShortcutContext::pattern,
        .chords = chords,
        .repeats = true,
    };
}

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
    cursor_shortcut(ShortcutId::cursor_left, "Cursor left", left_chords),
    cursor_shortcut(ShortcutId::cursor_right, "Cursor right", right_chords),
    cursor_shortcut(ShortcutId::cursor_up, "Cursor up", up_chords),
    cursor_shortcut(ShortcutId::cursor_down, "Cursor down", down_chords),
    cursor_shortcut(ShortcutId::previous_bar, "Previous bar", page_up_chords),
    cursor_shortcut(ShortcutId::next_bar, "Next bar", page_down_chords),
    cursor_shortcut(ShortcutId::first_line, "First line", home_chords),
    cursor_shortcut(ShortcutId::last_line, "Last line", end_chords),
    cursor_shortcut(ShortcutId::next_track, "Next track", tab_chords),
    cursor_shortcut(ShortcutId::previous_track, "Previous track", shift_tab_chords),
    cursor_shortcut(ShortcutId::select_left, "Select left", shift_left_chords),
    cursor_shortcut(ShortcutId::select_right, "Select right", shift_right_chords),
    cursor_shortcut(ShortcutId::select_up, "Select up", shift_up_chords),
    cursor_shortcut(ShortcutId::select_down, "Select down", shift_down_chords),
    cursor_shortcut(ShortcutId::select_previous_bar, "Select to previous bar",
                    shift_page_up_chords),
    cursor_shortcut(ShortcutId::select_next_bar, "Select to next bar", shift_page_down_chords),
    cursor_shortcut(ShortcutId::select_first_line, "Select to first line", shift_home_chords),
    cursor_shortcut(ShortcutId::select_last_line, "Select to last line", shift_end_chords),
    Shortcut{
        .id = ShortcutId::previous_slot,
        .name = "Previous slot",
        .context = ShortcutContext::global,
        .chords = previous_slot_chords,
        .repeats = true,
    },
    Shortcut{
        .id = ShortcutId::next_slot,
        .name = "Next slot",
        .context = ShortcutContext::global,
        .chords = next_slot_chords,
        .repeats = true,
    },
    Shortcut{
        .id = ShortcutId::sequence_previous_slot,
        .name = "Previous slot",
        .context = ShortcutContext::sequence,
        .chords = sequence_previous_slot_chords,
        .repeats = true,
    },
    Shortcut{
        .id = ShortcutId::sequence_next_slot,
        .name = "Next slot",
        .context = ShortcutContext::sequence,
        .chords = sequence_next_slot_chords,
        .repeats = true,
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
        .repeats = true,
    },
    Shortcut{
        .id = ShortcutId::move_slot_down,
        .name = "Move slot down",
        .context = ShortcutContext::sequence,
        .chords = move_slot_down_chords,
        .repeats = true,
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
