// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "pattern/grid_fields.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace irama_studio {

/// \param font_size The grid font's size in pixels, after the display's scale.
/// \return The height of one line of the grid: the font size and 0.4 of it, in whole pixels.
[[nodiscard]] float line_height(float font_size);

/// Where one field of the grid sits across a line, in pixels from the first track's left edge.
struct FieldBox {
    std::size_t track = 0;
    std::size_t column = 0;
    std::size_t field = 0;
    FieldKind kind = FieldKind::note;
    /// The left edge of the field's text, in whole pixels.
    float x = 0.0F;
    /// The width of the field's text.
    float width = 0.0F;

    friend bool operator==(const FieldBox&, const FieldBox&) = default;
};

/// Where the pattern grid puts each track and field across a line, and the height of a line, for
/// the grid font at one size. The fields of a track are a character width × 0.9 apart, its note
/// columns a character width × 0.6 further, and the tracks 3 pixels apart with 3 pixels of padding
/// inside, all rounded to whole pixels.
class GridLayout {
  public:
    /// The space between tracks, in pixels.
    static constexpr float track_gap = 3.0F;
    /// The space inside each track, on either side of its fields, in pixels.
    static constexpr float track_padding = 3.0F;
    /// How far a field's box and its hit area reach either side of its text, in pixels.
    static constexpr float box_margin = 2.0F;

    /// Lays out the tracks.
    ///
    /// \param tracks The song's tracks.
    /// \param font_size The grid font's size in pixels, after the display's scale.
    /// \param character_width The width of one of the grid font's characters at that size.
    GridLayout(const std::vector<Track>& tracks, float font_size, float character_width);

    [[nodiscard]] float line_height() const { return line_height_; }

    [[nodiscard]] float char_width() const { return char_width_; }

    /// \return Every field of every track, left to right.
    [[nodiscard]] const std::vector<FieldBox>& fields() const { return fields_; }

    /// \param position A field of one of the tracks, which is checked. Its line is ignored.
    /// \return The field's place in `fields()`.
    [[nodiscard]] std::size_t field_index(const GridPosition& position) const;

    /// \return The left edge of a track, which is checked, in pixels from the first track's.
    [[nodiscard]] float track_x(std::size_t track) const;

    /// \return The width of a track, which is checked, in pixels.
    [[nodiscard]] float track_width(std::size_t track) const;

    /// \return The width of every track, from the first track's left edge to the last one's right.
    [[nodiscard]] float width() const { return width_; }

    /// Finds the digit or note under a point. A field takes the point from the left edge of its box
    /// to the left edge of the next field's box, and the last field to the right edge of its own.
    ///
    /// \param x The point across, in pixels from the first track's left edge.
    /// \param y The point down, in pixels from the top of line 0.
    /// \param lines How many lines the pattern has.
    /// \return The digit or note, or nothing for a point outside every line or field.
    [[nodiscard]] std::optional<GridPoint> hit(float x, float y, std::size_t lines) const;

  private:
    float line_height_;
    float char_width_;
    std::vector<FieldBox> fields_;
    // Where each track's fields start in fields_, with the count of fields after the last.
    std::vector<std::size_t> track_fields_;
    std::vector<float> track_x_;
    std::vector<float> track_width_;
    float width_ = 0.0F;
};

} // namespace irama_studio
