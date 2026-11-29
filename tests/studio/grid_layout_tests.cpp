// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include "pattern/grid_layout.hpp"

#include "doc/document.hpp"
#include "pattern/grid_fields.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>
#include <vector>

using irama_studio::FieldBox;
using irama_studio::FieldKind;
using irama_studio::GridLayout;
using irama_studio::GridPoint;
using irama_studio::Track;

namespace {

// JetBrains Mono's characters are 0.6 of its size wide, so 9 pixels at 15.
constexpr float font_size = 15.0F;
constexpr float char_width = 9.0F;

// A track of one note column and one effect column, then one of two note columns and none.
[[nodiscard]] std::vector<Track> two_tracks() {
    return {
        Track{.name = "Kick", .note_columns = 1, .effect_columns = 1},
        Track{.name = "Pad", .note_columns = 2, .effect_columns = 0},
    };
}

[[nodiscard]] GridPoint point(std::size_t line, std::size_t track, std::size_t column,
                              std::size_t field, std::size_t digit = 0) {
    return {
        .position = {.line = line, .track = track, .column = column, .field = field},
        .digit = digit,
    };
}

} // namespace

TEST_CASE("a line of the grid is the font size and 0.4 of it, in whole pixels", "[studio][grid]") {
    CHECK(irama_studio::line_height(15.0F) == 21.0F);
    CHECK(irama_studio::line_height(10.0F) == 14.0F);
    CHECK(irama_studio::line_height(24.0F) == 33.0F);
    // At a content scale of 1.5.
    CHECK(irama_studio::line_height(22.5F) == 31.0F);
    CHECK(GridLayout{two_tracks(), font_size, char_width}.line_height() == 21.0F);
}

TEST_CASE("the grid lays out each field and column at whole pixels", "[studio][grid]") {
    const GridLayout layout{two_tracks(), font_size, char_width};
    const std::vector<FieldBox> expected{
        // Kick: 3 pixels of padding, fields 8 pixels apart, the effect column 5 further.
        {.track = 0, .column = 0, .field = 0, .kind = FieldKind::note, .x = 3, .width = 27},
        {.track = 0, .column = 0, .field = 1, .kind = FieldKind::instrument, .x = 38, .width = 18},
        {.track = 0, .column = 0, .field = 2, .kind = FieldKind::volume, .x = 64, .width = 18},
        {.track = 0, .column = 0, .field = 3, .kind = FieldKind::pan, .x = 90, .width = 18},
        {.track = 0, .column = 0, .field = 4, .kind = FieldKind::delay, .x = 116, .width = 18},
        {
            .track = 0,
            .column = 1,
            .field = 0,
            .kind = FieldKind::effect_command,
            .x = 147,
            .width = 18,
        },
        {
            .track = 0,
            .column = 1,
            .field = 1,
            .kind = FieldKind::effect_value,
            .x = 173,
            .width = 18,
        },
        // Pad, 3 pixels after Kick's right edge at 194.
        {.track = 1, .column = 0, .field = 0, .kind = FieldKind::note, .x = 200, .width = 27},
        {.track = 1, .column = 0, .field = 1, .kind = FieldKind::instrument, .x = 235, .width = 18},
        {.track = 1, .column = 0, .field = 2, .kind = FieldKind::volume, .x = 261, .width = 18},
        {.track = 1, .column = 0, .field = 3, .kind = FieldKind::pan, .x = 287, .width = 18},
        {.track = 1, .column = 0, .field = 4, .kind = FieldKind::delay, .x = 313, .width = 18},
        {.track = 1, .column = 1, .field = 0, .kind = FieldKind::note, .x = 344, .width = 27},
        {.track = 1, .column = 1, .field = 1, .kind = FieldKind::instrument, .x = 379, .width = 18},
        {.track = 1, .column = 1, .field = 2, .kind = FieldKind::volume, .x = 405, .width = 18},
        {.track = 1, .column = 1, .field = 3, .kind = FieldKind::pan, .x = 431, .width = 18},
        {.track = 1, .column = 1, .field = 4, .kind = FieldKind::delay, .x = 457, .width = 18},
    };
    REQUIRE(layout.fields().size() == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const FieldBox& box = layout.fields().at(i);
        CAPTURE(i, box.track, box.column, box.field, box.x, box.width);
        CHECK(box == expected.at(i));
    }
}

TEST_CASE("the grid lays out each track 3 pixels after the one before", "[studio][grid]") {
    const GridLayout layout{two_tracks(), font_size, char_width};
    CHECK(layout.track_x(0) == 0.0F);
    CHECK(layout.track_width(0) == 194.0F);
    CHECK(layout.track_x(1) == 197.0F);
    CHECK(layout.track_width(1) == 281.0F);
    CHECK(layout.width() == 478.0F);
    CHECK(layout.field_index({.line = 40, .track = 1, .column = 1, .field = 0}) == 12);
}

TEST_CASE("the grid's places stay at whole pixels for a character width that isn't whole",
          "[studio][grid]") {
    // JetBrains Mono at 15 pixels on a display scaled by 1.25.
    const GridLayout layout{two_tracks(), 18.75F, 11.25F};
    CHECK(layout.line_height() == 26.0F);
    for (const FieldBox& box : layout.fields()) {
        CAPTURE(box.track, box.column, box.field);
        CHECK(box.x == static_cast<float>(static_cast<int>(box.x)));
    }
    CHECK(layout.track_x(1) == static_cast<float>(static_cast<int>(layout.track_x(1))));
    CHECK(layout.width() == static_cast<float>(static_cast<int>(layout.width())));
}

TEST_CASE("a point in the grid hits the line and the digit or note under it", "[studio][grid]") {
    const GridLayout layout{two_tracks(), font_size, char_width};
    constexpr std::size_t lines = 64;
    // A note is one stop.
    CHECK(layout.hit(3.0F, 0.0F, lines) == point(0, 0, 0, 0));
    CHECK(layout.hit(29.0F, 20.5F, lines) == point(0, 0, 0, 0));
    // Each hex digit is a stop of its own.
    CHECK(layout.hit(46.9F, 105.0F, lines) == point(5, 0, 0, 1, 0));
    CHECK(layout.hit(47.0F, 105.0F, lines) == point(5, 0, 0, 1, 1));
    // A field's box reaches 2 pixels left of its text, and the space after it belongs to it.
    CHECK(layout.hit(36.0F, 21.0F, lines) == point(1, 0, 0, 1));
    CHECK(layout.hit(35.9F, 21.0F, lines) == point(1, 0, 0, 0));
    CHECK(layout.hit(1.0F, 21.0F, lines) == point(1, 0, 0, 0));
    // An effect column's value, across the gap between the tracks to the next track's box.
    CHECK(layout.hit(193.0F, 0.0F, lines) == point(0, 0, 1, 1, 1));
    CHECK(layout.hit(197.9F, 0.0F, lines) == point(0, 0, 1, 1, 1));
    CHECK(layout.hit(198.0F, 0.0F, lines) == point(0, 1, 0, 0));
    // The last line, and the last field to the right edge of its box.
    CHECK(layout.hit(477.0F, (63.0F * 21.0F) + 20.0F, lines) == point(63, 1, 1, 4, 1));
}

TEST_CASE("a point outside the lines and fields of the grid hits nothing", "[studio][grid]") {
    const GridLayout layout{two_tracks(), font_size, char_width};
    constexpr std::size_t lines = 16;
    CHECK_FALSE(layout.hit(0.9F, 0.0F, lines));
    CHECK_FALSE(layout.hit(-5.0F, 0.0F, lines));
    CHECK_FALSE(layout.hit(477.1F, 0.0F, lines));
    CHECK_FALSE(layout.hit(10.0F, -0.1F, lines));
    CHECK_FALSE(layout.hit(10.0F, 16.0F * 21.0F, lines));
}
