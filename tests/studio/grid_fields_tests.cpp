// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include "pattern/grid_fields.hpp"

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "document_builder.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using irama_studio::FieldKind;
using irama_studio::GridPosition;
using irama_studio::Track;

TEST_CASE("a track's columns are its note columns of five fields, then its effect columns of two",
          "[studio][grid]") {
    const Track track{.note_columns = 2, .effect_columns = 1};
    CHECK(irama_studio::column_count(track) == 3);
    CHECK(irama_studio::field_count(track, 1) == 5);
    CHECK(irama_studio::field_count(track, 2) == 2);
    CHECK(irama_studio::field_kind(track, 1, 0) == FieldKind::note);
    CHECK(irama_studio::field_kind(track, 0, 4) == FieldKind::delay);
    CHECK(irama_studio::field_kind(track, 2, 0) == FieldKind::effect_command);
    CHECK(irama_studio::field_kind(track, 2, 1) == FieldKind::effect_value);
    CHECK(irama_studio::digit_count(FieldKind::note) == 1);
    CHECK(irama_studio::digit_count(FieldKind::pan) == 2);
    CHECK(irama_studio::digit_count(FieldKind::effect_command) == 2);
    CHECK(irama_studio::char_count(FieldKind::note) == 3);
    CHECK(irama_studio::char_count(FieldKind::effect_value) == 2);
}

TEST_CASE("the grid orders fields by track, then column, then field, whatever their lines",
          "[studio][grid]") {
    CHECK(irama_studio::field_before({.line = 9, .track = 0, .column = 1, .field = 0},
                                     {.line = 0, .track = 1, .column = 0, .field = 0}));
    CHECK(irama_studio::field_before({.track = 1, .column = 0, .field = 4},
                                     {.track = 1, .column = 1, .field = 0}));
    CHECK_FALSE(irama_studio::field_before({.line = 0, .track = 1, .column = 0, .field = 2},
                                           {.line = 5, .track = 1, .column = 0, .field = 2}));
    CHECK_FALSE(irama_studio::field_before({.track = 2}, {.track = 1, .column = 3, .field = 1}));
}

TEST_CASE("each field shows its value as the grid writes it, and an empty field nothing",
          "[studio][grid]") {
    const Track track{.note_columns = 1, .effect_columns = 1};
    const irama_studio::Document document = irama_studio::test::DocumentBuilder{}
                                                .tracks({track})
                                                .pattern(0, 4)
                                                .cells(0, 0,
                                                       {
                                                           "C-4 01 40 .. 00|0A 4F",
                                                           "C#9 FE 80 7F FE|.. 00",
                                                           "OFF .. .. .. 10|Z1 ..",
                                                           "... .. .. .. ..|.. ..",
                                                       })
                                                .build();
    const irama_studio::TrackBlock& block =
        irama_studio::test::held(document.pattern(0)).blocks.at(0);

    struct Shown {
        std::size_t line;
        std::size_t column;
        std::size_t field;
        std::string_view text;
    };

    const std::vector<Shown> shown{
        {.line = 0, .column = 0, .field = 0, .text = "C-4"},
        {.line = 0, .column = 0, .field = 1, .text = "01"},
        {.line = 0, .column = 0, .field = 2, .text = "40"},
        {.line = 0, .column = 0, .field = 3, .text = ""},
        {.line = 0, .column = 0, .field = 4, .text = "00"},
        {.line = 0, .column = 1, .field = 0, .text = "0A"},
        {.line = 0, .column = 1, .field = 1, .text = "4F"},
        {.line = 1, .column = 0, .field = 0, .text = "C#9"},
        {.line = 1, .column = 0, .field = 1, .text = "FE"},
        {.line = 1, .column = 0, .field = 3, .text = "7F"},
        {.line = 1, .column = 1, .field = 0, .text = ""},
        {.line = 1, .column = 1, .field = 1, .text = "00"},
        {.line = 2, .column = 0, .field = 0, .text = "OFF"},
        {.line = 2, .column = 1, .field = 0, .text = "Z1"},
        {.line = 3, .column = 0, .field = 0, .text = ""},
        {.line = 3, .column = 1, .field = 1, .text = ""},
    };
    for (const Shown& field : shown) {
        CAPTURE(field.line, field.column, field.field);
        const GridPosition position{
            .line = field.line,
            .column = field.column,
            .field = field.field,
        };
        CHECK(std::string{irama_studio::field_text(block, track, position).text()} == field.text);
    }
}
