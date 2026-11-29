// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include "app/shortcut_actions.hpp"

#include "app/song_editor.hpp"
#include "audio/audio_device.hpp"
#include "audio/audio_engine.hpp"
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
    PatternEditor pattern;
    irama_studio::run_shortcut(ShortcutId::raise_octave, keys, pattern, editor, engine);
    CHECK(keys.octave() == 5);
    irama_studio::run_shortcut(ShortcutId::lower_octave, keys, pattern, editor, engine);
    irama_studio::run_shortcut(ShortcutId::lower_octave, keys, pattern, editor, engine);
    CHECK(keys.octave() == 3);

    keys.set_octave(0);
    irama_studio::run_shortcut(ShortcutId::lower_octave, keys, pattern, editor, engine);
    CHECK(keys.octave() == 0);
    keys.set_octave(8);
    irama_studio::run_shortcut(ShortcutId::raise_octave, keys, pattern, editor, engine);
    CHECK(keys.octave() == 8);
}

TEST_CASE("numpad / and * step the keyboard octave through the router", "[studio][shortcuts]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}};
    KeyRouter router;
    PatternEditor pattern;
    const auto step = [&router, &pattern, &editor, &engine](Key key) {
        const KeyEvent event{.key = std::to_underlying(key)};
        const std::optional shortcut = router.route(event, {}).shortcut;
        REQUIRE(shortcut);
        irama_studio::run_shortcut(*shortcut, router.note_keys(), pattern, editor, engine);
        static_cast<void>(router.route(KeyEvent{.key = event.key, .down = false}, {}));
    };
    step(Key::keypad_multiply);
    CHECK(router.note_keys().octave() == 5);
    step(Key::keypad_divide);
    step(Key::keypad_divide);
    CHECK(router.note_keys().octave() == 3);
}

TEST_CASE("the cursor shortcuts move the pattern editor's cursor in the song",
          "[studio][shortcuts]") {
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    NoteKeys keys;
    PatternEditor pattern;
    irama_studio::run_shortcut(ShortcutId::cursor_up, keys, pattern, editor, engine);
    CHECK(pattern.cursor().position.line == 63);
    irama_studio::run_shortcut(ShortcutId::next_track, keys, pattern, editor, engine);
    irama_studio::run_shortcut(ShortcutId::select_right, keys, pattern, editor, engine);
    CHECK(pattern.cursor().position.track == 1);
    CHECK(pattern.cursor().digit == 0);
    CHECK(pattern.cursor().position.field == 1);
    CHECK(pattern.selection());
}
