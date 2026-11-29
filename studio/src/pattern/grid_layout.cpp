// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "pattern/grid_layout.hpp"

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "pattern/grid_fields.hpp"
#include <irama/engine/base/assertion.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <optional>
#include <vector>

namespace irama_studio {
namespace {

// The space between a track's fields, and the extra space between its columns, in characters.
constexpr float field_gap = 0.9F;
constexpr float column_gap = 0.6F;
// How much taller than the font a line is.
constexpr float line_spacing = 0.4F;

} // namespace

float line_height(float font_size) { return std::floor(font_size * (1.0F + line_spacing)); }

GridLayout::GridLayout(const std::vector<Track>& tracks, float font_size, float character_width)
    : line_height_(irama_studio::line_height(font_size)), char_width_(character_width) {
    const float field_space = std::round(field_gap * character_width);
    const float column_space = std::round(column_gap * character_width);
    float x = 0.0F;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        track_fields_.push_back(fields_.size());
        track_x_.push_back(x);
        float field_x = x + track_padding;
        for (std::size_t column = 0; column < column_count(tracks.at(track)); ++column) {
            if (column > 0) {
                field_x += column_space;
            }
            for (std::size_t field = 0; field < field_count(tracks.at(track), column); ++field) {
                const FieldKind kind = field_kind(tracks.at(track), column, field);
                const float text_width = static_cast<float>(char_count(kind)) * character_width;
                fields_.push_back({
                    .track = track,
                    .column = column,
                    .field = field,
                    .kind = kind,
                    .x = std::round(field_x),
                    .width = text_width,
                });
                field_x += text_width + field_space;
            }
        }
        // The space after the last field is the track's padding alone.
        const float right = std::round(field_x - field_space + track_padding);
        track_width_.push_back(right - x);
        width_ = right;
        x = right + track_gap;
    }
    track_fields_.push_back(fields_.size());
}

std::size_t GridLayout::field_index(const GridPosition& position) const {
    IRAMA_ASSERT(position.track + 1 < track_fields_.size(), "the track is one of the song's");
    const std::size_t end = track_fields_.at(position.track + 1);
    std::size_t index = track_fields_.at(position.track);
    while (index < end && (fields_.at(index).column != position.column ||
                           fields_.at(index).field != position.field)) {
        ++index;
    }
    IRAMA_ASSERT(index < end, "the field is one of the track's");
    return index;
}

float GridLayout::track_x(std::size_t track) const { return track_x_.at(track); }

float GridLayout::track_width(std::size_t track) const { return track_width_.at(track); }

std::optional<GridPoint> GridLayout::hit(float x, float y, std::size_t lines) const {
    const float right = fields_.empty() ? 0.0F : fields_.back().x + fields_.back().width;
    if (fields_.empty() || x < fields_.front().x - box_margin || x > right + box_margin ||
        y < 0.0F || y >= static_cast<float>(lines) * line_height_) {
        return std::nullopt;
    }
    const std::size_t line =
        std::min(static_cast<std::size_t>(std::floor(y / line_height_)), lines - 1);
    // The first field whose box starts right of the point is the one after the point's field.
    const auto after = std::ranges::upper_bound(
        fields_, x, {}, [](const FieldBox& box) { return box.x - box_margin; });
    const FieldBox& box = *std::prev(after);
    const std::size_t digit = digit_count(box.kind) > 1 && x >= box.x + char_width_ ? 1 : 0;
    return GridPoint{
        .position = {.line = line, .track = box.track, .column = box.column, .field = box.field},
        .digit = digit,
    };
}

} // namespace irama_studio
