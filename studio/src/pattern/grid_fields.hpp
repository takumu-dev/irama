// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "doc/undo_history.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace irama_studio {

/// What a field of the pattern grid holds.
enum class FieldKind : std::uint8_t {
    note,
    instrument,
    volume,
    pan,
    delay,
    effect_command,
    effect_value,
};

/// The fields of a note column, in the order the grid shows them.
inline constexpr std::size_t note_column_fields = 5;
/// The fields of an effect column: its command, then its value.
inline constexpr std::size_t effect_column_fields = 2;

/// A digit or character of a field in the grid: where the cursor sits. A note is one stop, and
/// every other field has two, one for each hex digit or character.
struct GridPoint {
    GridPosition position{};
    /// The digit within the field, 0 for the first.
    std::size_t digit = 0;

    friend bool operator==(const GridPoint&, const GridPoint&) = default;
};

/// \return How many columns a track has: its note columns, then its effect columns.
[[nodiscard]] std::size_t column_count(const Track& track);

/// \param track The track.
/// \param column One of the track's columns, which is checked.
/// \return How many fields the column has.
[[nodiscard]] std::size_t field_count(const Track& track, std::size_t column);

/// \param track The track.
/// \param column One of the track's columns, which is checked.
/// \param field One of the column's fields, which is checked.
/// \return What the field holds.
[[nodiscard]] FieldKind field_kind(const Track& track, std::size_t column, std::size_t field);

/// \return How many stops the cursor makes in a field of `kind`.
[[nodiscard]] std::size_t digit_count(FieldKind kind);

/// \return How many characters wide a field of `kind` is.
[[nodiscard]] std::size_t char_count(FieldKind kind);

/// \return Whether `first` comes before `second` in the grid's order of fields, left to right,
///         whatever their lines.
[[nodiscard]] bool field_before(const GridPosition& first, const GridPosition& second);

/// The text a field shows: at most three characters, and none for an empty field.
struct FieldText {
    std::array<char, 3> chars{};
    std::size_t size = 0;

    [[nodiscard]] std::string_view text() const { return {chars.data(), size}; }
};

/// \param block The track's cells in the pattern.
/// \param track The track.
/// \param position A line of the pattern and a field of the track, which are checked.
/// \return The field's text: a note as `C-4`, `C#4` or `OFF`, an effect command as its two
///         characters, any other field as two hex digits, and an empty field as nothing.
[[nodiscard]] FieldText field_text(const TrackBlock& block, const Track& track,
                                   const GridPosition& position);

} // namespace irama_studio
