// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "pattern/grid_fields.hpp"

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include <irama/engine/base/assertion.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <tuple>

namespace irama_studio {
namespace {

constexpr std::array<FieldKind, note_column_fields> note_kinds{
    FieldKind::note, FieldKind::instrument, FieldKind::volume, FieldKind::pan, FieldKind::delay,
};
constexpr std::array<FieldKind, effect_column_fields> effect_kinds{
    FieldKind::effect_command,
    FieldKind::effect_value,
};

constexpr std::string_view hex_digits = "0123456789ABCDEF";
constexpr std::array<std::string_view, 12> note_names{
    "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-",
};
constexpr std::size_t notes_per_octave = note_names.size();

[[nodiscard]] FieldText hex_text(std::uint8_t value) {
    return {.chars = {hex_digits.at(value >> 4U), hex_digits.at(value & 0x0FU)}, .size = 2};
}

// A note column field's text, from its byte.
[[nodiscard]] FieldText byte_text(FieldKind kind, std::uint8_t value) {
    if (value == NoteCell::empty) {
        return {};
    }
    if (kind != FieldKind::note) {
        return hex_text(value);
    }
    if (value == NoteCell::off) {
        return {.chars = {'O', 'F', 'F'}, .size = 3};
    }
    const std::string_view name = note_names.at(value % notes_per_octave);
    const auto octave = static_cast<char>('0' + (value / notes_per_octave));
    return {.chars = {name.at(0), name.at(1), octave}, .size = 3};
}

} // namespace

std::size_t column_count(const Track& track) {
    return std::size_t{track.note_columns} + track.effect_columns;
}

std::size_t field_count(const Track& track, std::size_t column) {
    IRAMA_ASSERT(column < column_count(track), "the column is one of the track's");
    return column < track.note_columns ? note_column_fields : effect_column_fields;
}

FieldKind field_kind(const Track& track, std::size_t column, std::size_t field) {
    IRAMA_ASSERT(field < field_count(track, column), "the field is one of the column's");
    return column < track.note_columns ? note_kinds.at(field) : effect_kinds.at(field);
}

std::size_t digit_count(FieldKind kind) { return kind == FieldKind::note ? 1 : 2; }

std::size_t char_count(FieldKind kind) { return kind == FieldKind::note ? 3 : 2; }

bool field_before(const GridPosition& first, const GridPosition& second) {
    return std::tie(first.track, first.column, first.field) <
           std::tie(second.track, second.column, second.field);
}

FieldText field_text(const TrackBlock& block, const Track& track, const GridPosition& position) {
    const FieldKind kind = field_kind(track, position.column, position.field);
    if (position.column >= track.note_columns) {
        const std::size_t column = position.column - track.note_columns;
        const EffectCell& cell = block.effects.at((position.line * track.effect_columns) + column);
        if (kind == FieldKind::effect_value) {
            return cell.has_value ? hex_text(cell.value) : FieldText{};
        }
        if (cell.command == std::array<char, 2>{}) {
            return {};
        }
        return {.chars = {cell.command.at(0), cell.command.at(1)}, .size = 2};
    }
    const NoteCell& cell = block.notes.at((position.line * track.note_columns) + position.column);
    const std::array<std::uint8_t, note_column_fields> bytes{
        cell.note, cell.instrument, cell.volume, cell.pan, cell.delay,
    };
    return byte_text(kind, bytes.at(position.field));
}

} // namespace irama_studio
