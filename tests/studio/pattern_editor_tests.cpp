// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include "pattern/pattern_editor.hpp"

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "document_builder.hpp"
#include "input/key_router.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/grid_fields.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <optional>

using irama_studio::Document;
using irama_studio::GridPoint;
using irama_studio::GridPosition;
using irama_studio::GridSelection;
using irama_studio::KeyFocus;
using irama_studio::KeyRouter;
using irama_studio::PatternEditor;
using irama_studio::ShortcutContext;
using irama_studio::Track;

namespace {

// USB HID usage IDs of the keys the tests press, as SDL's scancodes number them.
constexpr int key_tab = 0x2B;
constexpr int key_home = 0x4A;
constexpr int key_page_up = 0x4B;
constexpr int key_end = 0x4D;
constexpr int key_page_down = 0x4E;
constexpr int key_right = 0x4F;
constexpr int key_left = 0x50;
constexpr int key_down = 0x51;
constexpr int key_up = 0x52;

constexpr KeyFocus pattern_focus{.window = ShortcutContext::pattern};

// Three tracks of different shapes, and two patterns of 64 and 16 lines in two slots, at the
// default timing's 16 lines to a bar. The tracks have 13, 18 and 17 cursor stops.
[[nodiscard]] Document test_song() {
    return irama_studio::test::DocumentBuilder{}
        .tracks({
            Track{.name = "Kick", .note_columns = 1, .effect_columns = 1},
            Track{.name = "Pad", .note_columns = 2, .effect_columns = 0},
            Track{.name = "Lead", .note_columns = 1, .effect_columns = 2},
        })
        .pattern(0, 64)
        .pattern(1, 16)
        .sequence({0, 1})
        .build();
}

[[nodiscard]] GridPosition at(std::size_t line, std::size_t track, std::size_t column,
                              std::size_t field) {
    return {.line = line, .track = track, .column = column, .field = field};
}

[[nodiscard]] GridPoint point(std::size_t line, std::size_t track, std::size_t column,
                              std::size_t field, std::size_t digit = 0) {
    return {.position = at(line, track, column, field), .digit = digit};
}

// The keyboard as the Pattern window with focus has it: each key goes through the key router, and
// the shortcut it runs reaches the pattern editor.
class Keyboard {
  public:
    Keyboard(PatternEditor& editor, const Document& document)
        : editor_(&editor), document_(&document) {}

    // Presses and releases a key, `count` times.
    void press(int key, bool shift = false, int count = 1) {
        for (int i = 0; i < count; ++i) {
            run(router_.route({.key = key, .modifiers = {.shift = shift}}, pattern_focus));
            static_cast<void>(router_.route({.key = key, .down = false}, pattern_focus));
        }
    }

    // Holds a key down for `repeats` repeats after its press, then lets it go.
    void hold(int key, int repeats) {
        run(router_.route({.key = key}, pattern_focus));
        for (int i = 0; i < repeats; ++i) {
            run(router_.route({.key = key, .repeat = true}, pattern_focus));
        }
        static_cast<void>(router_.route({.key = key, .down = false}, pattern_focus));
    }

  private:
    void run(const irama_studio::RoutedKey& routed) {
        CHECK(editor_->run(irama_studio::test::held(routed.shortcut), *document_));
    }

    KeyRouter router_;
    PatternEditor* editor_;
    const Document* document_;
};

} // namespace

TEST_CASE("the pattern editor starts on slot 000 with its cursor on the first note",
          "[studio][pattern]") {
    const PatternEditor editor;
    CHECK(editor.slot() == 0);
    CHECK(editor.cursor() == point(0, 0, 0, 0));
    CHECK_FALSE(editor.selection());
}

TEST_CASE("Up and Down move the cursor a line and wrap within the pattern", "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_up);
    CHECK(editor.cursor() == point(63, 0, 0, 0));
    keys.press(key_down);
    CHECK(editor.cursor() == point(0, 0, 0, 0));
    keys.press(key_down, false, 5);
    CHECK(editor.cursor() == point(5, 0, 0, 0));
    keys.press(key_up, false, 2);
    CHECK(editor.cursor() == point(3, 0, 0, 0));
}

TEST_CASE("a held cursor key moves the cursor again with each repeat", "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.hold(key_down, 9);
    CHECK(editor.cursor() == point(10, 0, 0, 0));
    keys.hold(key_right, 2);
    CHECK(editor.cursor() == point(10, 0, 0, 2, 0));
}

TEST_CASE("Page Up and Page Down move the cursor a bar and stop at the pattern's ends",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_page_down);
    CHECK(editor.cursor().position.line == 16);
    keys.press(key_page_down, false, 2);
    CHECK(editor.cursor().position.line == 48);
    keys.press(key_page_down);
    CHECK(editor.cursor().position.line == 63);
    keys.press(key_page_down);
    CHECK(editor.cursor().position.line == 63);
    keys.press(key_page_up);
    CHECK(editor.cursor().position.line == 47);
    keys.press(key_up, false, 42);
    keys.press(key_page_up);
    CHECK(editor.cursor().position.line == 0);
    keys.press(key_page_up);
    CHECK(editor.cursor().position.line == 0);
}

TEST_CASE("Home and End move the cursor to the pattern's first and last lines",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_right, false, 3);
    keys.press(key_end);
    CHECK(editor.cursor() == point(63, 0, 0, 2, 0));
    keys.press(key_home);
    CHECK(editor.cursor() == point(0, 0, 0, 2, 0));
}

TEST_CASE("Left and Right move the cursor by digit, crossing columns and tracks",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    // The note is one stop, and the instrument two.
    keys.press(key_right);
    CHECK(editor.cursor() == point(0, 0, 0, 1, 0));
    keys.press(key_right);
    CHECK(editor.cursor() == point(0, 0, 0, 1, 1));
    keys.press(key_right);
    CHECK(editor.cursor() == point(0, 0, 0, 2, 0));
    // From the delay's second digit into the effect column's command.
    keys.press(key_right, false, 5);
    CHECK(editor.cursor() == point(0, 0, 0, 4, 1));
    keys.press(key_right);
    CHECK(editor.cursor() == point(0, 0, 1, 0, 0));
    // From the effect value's second digit into the next track's note.
    keys.press(key_right, false, 3);
    CHECK(editor.cursor() == point(0, 0, 1, 1, 1));
    keys.press(key_right);
    CHECK(editor.cursor() == point(0, 1, 0, 0, 0));
    // From one note column into the next.
    keys.press(key_right, false, 9);
    CHECK(editor.cursor() == point(0, 1, 1, 0, 0));
    // Back again, onto the second digit of the field before.
    keys.press(key_left);
    CHECK(editor.cursor() == point(0, 1, 0, 4, 1));
    keys.press(key_left, false, 9);
    CHECK(editor.cursor() == point(0, 0, 1, 1, 1));
}

TEST_CASE("Left and Right stop at the grid's first and last digits", "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_down, false, 7);
    keys.press(key_left);
    CHECK(editor.cursor() == point(7, 0, 0, 0));
    // 13, 18 and 17 stops: the last is 47 to the right of the first.
    keys.press(key_right, false, 47);
    CHECK(editor.cursor() == point(7, 2, 2, 1, 1));
    keys.press(key_right);
    CHECK(editor.cursor() == point(7, 2, 2, 1, 1));
    keys.press(key_left, false, 47);
    CHECK(editor.cursor() == point(7, 0, 0, 0));
}

TEST_CASE("Tab and Shift+Tab move the cursor to the first field of the next or previous track",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_down, false, 4);
    keys.press(key_right, false, 3);
    keys.press(key_tab);
    CHECK(editor.cursor() == point(4, 1, 0, 0));
    keys.press(key_right, false, 12);
    keys.press(key_tab);
    CHECK(editor.cursor() == point(4, 2, 0, 0));
    // The last track has no next one.
    keys.press(key_right, false, 2);
    keys.press(key_tab);
    CHECK(editor.cursor() == point(4, 2, 0, 1, 1));
    keys.press(key_tab, true);
    CHECK(editor.cursor() == point(4, 1, 0, 0));
    keys.press(key_tab, true);
    CHECK(editor.cursor() == point(4, 0, 0, 0));
    // The first track has no previous one.
    keys.press(key_tab, true);
    CHECK(editor.cursor() == point(4, 0, 0, 0));
}

TEST_CASE("the cursor's line is clamped to the pattern of a new current slot",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_down, false, 40);
    keys.press(key_tab);
    keys.press(key_right, false, 14);
    REQUIRE(editor.cursor() == point(40, 1, 1, 3, 0));

    editor.set_slot(1, document);
    CHECK(editor.slot() == 1);
    CHECK(editor.cursor() == point(15, 1, 1, 3, 0));
    editor.set_slot(0, document);
    CHECK(editor.cursor() == point(15, 1, 1, 3, 0));
    // Up wraps within the slot's own pattern.
    editor.set_slot(1, document);
    keys.press(key_home);
    keys.press(key_up);
    CHECK(editor.cursor().position.line == 15);
}

TEST_CASE("Shift with a cursor move selects a rectangle of whole fields from the cursor",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_down, false, 2);
    keys.press(key_right, false, 2);
    REQUIRE(editor.cursor() == point(2, 0, 0, 1, 1));

    keys.press(key_down, true, 2);
    CHECK(editor.selection() == GridSelection{.first = at(2, 0, 0, 1), .last = at(4, 0, 0, 1)});
    // Across the effect column into the next track, by whole fields.
    keys.press(key_right, true, 11);
    CHECK(editor.cursor() == point(4, 1, 0, 0));
    CHECK(editor.selection() == GridSelection{.first = at(2, 0, 0, 1), .last = at(4, 1, 0, 0)});
    // Back above and left of where it started.
    keys.press(key_up, true, 3);
    keys.press(key_left, true, 13);
    CHECK(editor.cursor() == point(1, 0, 0, 0));
    CHECK(editor.selection() == GridSelection{.first = at(1, 0, 0, 0), .last = at(2, 0, 0, 1)});
    keys.press(key_end, true);
    keys.press(key_page_up, true);
    CHECK(editor.selection() == GridSelection{.first = at(2, 0, 0, 0), .last = at(47, 0, 0, 1)});
    keys.press(key_home, true);
    keys.press(key_page_down, true);
    CHECK(editor.selection() == GridSelection{.first = at(2, 0, 0, 0), .last = at(16, 0, 0, 1)});
}

TEST_CASE("Shift+Tab selects from the cursor to the first field of the previous track",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    Keyboard keys{editor, document};
    keys.press(key_tab, false, 2);
    keys.press(key_right, false, 3);
    keys.press(key_tab, true);
    CHECK(editor.cursor() == point(0, 1, 0, 0));
    CHECK(editor.selection() == GridSelection{.first = at(0, 1, 0, 0), .last = at(0, 2, 0, 2)});
}

TEST_CASE("a cursor move without Shift clears the selection", "[studio][pattern]") {
    const Document document = test_song();
    for (const int key : {
             key_left,
             key_right,
             key_up,
             key_down,
             key_page_up,
             key_page_down,
             key_home,
             key_end,
             key_tab,
         }) {
        CAPTURE(key);
        PatternEditor editor;
        Keyboard keys{editor, document};
        keys.press(key_down, false, 20);
        keys.press(key_tab);
        keys.press(key_down, true, 2);
        keys.press(key_right, true, 4);
        REQUIRE(editor.selection());
        keys.press(key);
        CHECK_FALSE(editor.selection());
    }
}

TEST_CASE("a drag selects a rectangle of whole fields, and a press clears it",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    editor.press(point(10, 1, 1, 2, 1), document);
    CHECK(editor.cursor() == point(10, 1, 1, 2, 1));
    CHECK_FALSE(editor.selection());
    // A drag within the field it started on selects nothing.
    editor.drag(point(10, 1, 1, 2, 0), document);
    CHECK_FALSE(editor.selection());
    editor.drag(point(6, 0, 1, 0, 1), document);
    CHECK(editor.cursor() == point(6, 0, 1, 0, 1));
    CHECK(editor.selection() == GridSelection{.first = at(6, 0, 1, 0), .last = at(10, 1, 1, 2)});
    editor.drag(point(12, 2, 0, 0), document);
    CHECK(editor.selection() == GridSelection{.first = at(10, 1, 1, 2), .last = at(12, 2, 0, 0)});
    // Back onto the field it started on, a rectangle of one field.
    editor.drag(point(10, 1, 1, 2, 0), document);
    CHECK(editor.selection() == GridSelection{.first = at(10, 1, 1, 2), .last = at(10, 1, 1, 2)});

    editor.press(point(3, 0, 0, 4, 1), document);
    CHECK(editor.cursor() == point(3, 0, 0, 4, 1));
    CHECK_FALSE(editor.selection());
}

TEST_CASE("the mouse wheel moves the cursor a line, stopping at the pattern's ends",
          "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    editor.scroll(3, document);
    CHECK(editor.cursor().position.line == 3);
    editor.scroll(-5, document);
    CHECK(editor.cursor().position.line == 0);
    editor.scroll(100, document);
    CHECK(editor.cursor().position.line == 63);
}

TEST_CASE("the cursor keys run only while the Pattern window has focus", "[studio][pattern]") {
    KeyRouter router;
    for (const int key : {
             key_left,
             key_right,
             key_up,
             key_down,
             key_page_up,
             key_page_down,
             key_home,
             key_end,
             key_tab,
         }) {
        CAPTURE(key);
        CHECK(router.route({.key = key}, KeyFocus{}).shortcut == std::nullopt);
        static_cast<void>(router.route({.key = key, .down = false}, KeyFocus{}));
        CHECK(router.route({.key = key}, pattern_focus).shortcut);
        static_cast<void>(router.route({.key = key, .down = false}, pattern_focus));
    }
}

TEST_CASE("the pattern editor gives its view, and shows a view it is given", "[studio][pattern]") {
    const Document document = test_song();
    PatternEditor editor;
    editor.set_slot(1, document);
    editor.press(point(9, 1, 1, 2, 1), document);
    editor.drag(point(12, 2, 0, 0), document);
    const irama_studio::View view = editor.view();
    CHECK(view == irama_studio::View{
                      .slot = 1, .cursor = at(12, 2, 0, 0), .selection_anchor = at(9, 1, 1, 2)});

    PatternEditor other;
    other.show(view, document);
    CHECK(other.view() == view);
    CHECK(other.selection() == editor.selection());
    // A view from before an edit that shortened the pattern is fitted to it.
    other.show({.slot = 1, .cursor = at(63, 2, 2, 1)}, document);
    CHECK(other.cursor() == point(15, 2, 2, 1));
    CHECK_FALSE(other.selection());
}

TEST_CASE("the cursor and selection are fitted to a song whose pattern got shorter",
          "[studio][pattern]") {
    PatternEditor editor;
    const Document long_song = test_song();
    Keyboard keys{editor, long_song};
    keys.press(key_down, false, 50);
    keys.press(key_tab, false, 2);
    keys.press(key_right, false, 16);
    keys.press(key_down, true, 3);
    REQUIRE(editor.cursor() == point(53, 2, 2, 1, 1));

    const Document short_song = irama_studio::test::DocumentBuilder{}
                                    .tracks({Track{.note_columns = 2, .effect_columns = 0}})
                                    .pattern(0, 20)
                                    .build();
    editor.fit(short_song);
    CHECK(editor.cursor() == point(19, 0, 1, 1, 1));
    CHECK(editor.selection() == GridSelection{.first = at(19, 0, 1, 1), .last = at(19, 0, 1, 1)});
}
