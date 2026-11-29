// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include "app/shortcut_actions.hpp"

#include "app/current_instrument.hpp"
#include "app/song_editor.hpp"
#include "audio/audio_device.hpp"
#include "audio/audio_engine.hpp"
#include "document_builder.hpp"
#include "input/chord.hpp"
#include "input/key_router.hpp"
#include "input/note_keys.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/pattern_editor.hpp"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <span>
#include <utility>

using irama_studio::AudioBackend;
using irama_studio::AudioEngine;
using irama_studio::CurrentInstrument;
using irama_studio::Key;
using irama_studio::KeyEvent;
using irama_studio::KeyRouter;
using irama_studio::NoteKeys;
using irama_studio::PatternEditor;
using irama_studio::ShortcutId;
using irama_studio::SongEditor;

TEST_CASE("the octave shortcuts step the keyboard octave from 0 to 8", "[studio][shortcuts]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}};
    NoteKeys keys;
    CurrentInstrument instrument;
    PatternEditor pattern;
    irama_studio::run_shortcut(ShortcutId::raise_octave, keys, editor, engine, instrument, pattern);
    CHECK(keys.octave() == 5);
    irama_studio::run_shortcut(ShortcutId::lower_octave, keys, editor, engine, instrument, pattern);
    irama_studio::run_shortcut(ShortcutId::lower_octave, keys, editor, engine, instrument, pattern);
    CHECK(keys.octave() == 3);

    keys.set_octave(0);
    irama_studio::run_shortcut(ShortcutId::lower_octave, keys, editor, engine, instrument, pattern);
    CHECK(keys.octave() == 0);
    keys.set_octave(8);
    irama_studio::run_shortcut(ShortcutId::raise_octave, keys, editor, engine, instrument, pattern);
    CHECK(keys.octave() == 8);
}

TEST_CASE("numpad / and * step the keyboard octave through the router", "[studio][shortcuts]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}};
    KeyRouter router;
    CurrentInstrument instrument;
    PatternEditor pattern;
    const auto step = [&router, &editor, &engine, &instrument, &pattern](Key key) {
        const KeyEvent event{.key = std::to_underlying(key)};
        const std::optional shortcut = router.route(event, {}).shortcut;
        REQUIRE(shortcut);
        irama_studio::run_shortcut(*shortcut, router.note_keys(), editor, engine, instrument,
                                   pattern);
        static_cast<void>(router.route(KeyEvent{.key = event.key, .down = false}, {}));
    };
    step(Key::keypad_multiply);
    CHECK(router.note_keys().octave() == 5);
    step(Key::keypad_divide);
    step(Key::keypad_divide);
    CHECK(router.note_keys().octave() == 3);
}

TEST_CASE("numpad - and + step through the filled instruments through the router",
          "[studio][shortcuts]") {
    SongEditor editor{irama_studio::test::DocumentBuilder{}
                          .instrument(0x03, "Bass")
                          .instrument(0x07, "Lead")
                          .build()};
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    KeyRouter router;
    CurrentInstrument instrument;
    PatternEditor pattern;
    const auto step = [&router, &editor, &engine, &instrument, &pattern](Key key) {
        const KeyEvent event{.key = std::to_underlying(key)};
        const std::optional shortcut = router.route(event, {}).shortcut;
        REQUIRE(shortcut);
        irama_studio::run_shortcut(*shortcut, router.note_keys(), editor, engine, instrument,
                                   pattern);
        static_cast<void>(router.route(KeyEvent{.key = event.key, .down = false}, {}));
    };
    step(Key::keypad_plus);
    CHECK(instrument.number() == 0x03);
    step(Key::keypad_plus);
    step(Key::keypad_plus);
    CHECK(instrument.number() == 0x07);
    step(Key::keypad_minus);
    step(Key::keypad_minus);
    step(Key::keypad_minus);
    CHECK(instrument.number() == 0x01);
    CHECK(router.note_keys().octave() == 4);
}

TEST_CASE("undo and redo never change the current instrument", "[studio][shortcuts]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    NoteKeys keys;
    CurrentInstrument instrument;
    PatternEditor pattern;
    REQUIRE(instrument.add(editor, engine));
    REQUIRE(instrument.number() == 0x02);
    instrument.choose(0x01);
    irama_studio::run_shortcut(ShortcutId::undo, keys, editor, engine, instrument, pattern);
    CHECK(instrument.number() == 0x01);
    CHECK_FALSE(editor.document().instrument(0x02));
    irama_studio::run_shortcut(ShortcutId::redo, keys, editor, engine, instrument, pattern);
    CHECK(instrument.number() == 0x01);
    CHECK(editor.document().instrument(0x02));
}

TEST_CASE("the cursor shortcuts move the pattern editor's cursor in the song",
          "[studio][shortcuts]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    NoteKeys keys;
    CurrentInstrument instrument;
    PatternEditor pattern;
    irama_studio::run_shortcut(ShortcutId::cursor_up, keys, editor, engine, instrument, pattern);
    CHECK(pattern.cursor().position.line == 63);
    irama_studio::run_shortcut(ShortcutId::next_track, keys, editor, engine, instrument, pattern);
    irama_studio::run_shortcut(ShortcutId::select_right, keys, editor, engine, instrument, pattern);
    CHECK(pattern.cursor().position.track == 1);
    CHECK(pattern.cursor().digit == 0);
    CHECK(pattern.cursor().position.field == 1);
    CHECK(pattern.selection());
}
