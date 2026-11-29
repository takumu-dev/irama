// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

// The play test: note keys through the key map, into the audio engine's player, rendered by the
// real callback on miniaudio's Null backend, a device driven by a timer on miniaudio's own thread.
// So the real-time guard and every sanitizer watch Studio's callback while it plays.

#include "app/song_editor.hpp"
#include "audio/audio_device.hpp"
#include "audio/audio_engine.hpp"
#include "doc/edits.hpp"
#include "input/note_keys.hpp"
#include <irama/engine/voice/instrument.hpp>

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <vector>

using irama_studio::AudioBackend;
using irama_studio::AudioEngine;
using irama_studio::AudioGranted;
using irama_studio::NoteKeys;
using irama_studio::SongEditor;

namespace {

constexpr std::array null_backend{AudioBackend::null};

// USB HID usage IDs of Z, C and B, which play C-4, E-4 and G-4 at octave 4.
constexpr std::array chord_keys{29, 6, 5};

// Lets the callback render for at least `seconds` of audio, or gives up at a deadline far longer
// than that takes even under a sanitizer. Returns whether it rendered that much.
[[nodiscard]] bool render_for(const AudioEngine& engine, double seconds) {
    const std::optional<AudioGranted>& granted = engine.device().granted();
    if (!granted) {
        return false;
    }
    const double callbacks = seconds * granted->sample_rate / granted->callback_frames;
    const std::uint64_t until = engine.heartbeat() + static_cast<std::uint64_t>(callbacks) + 1;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{20};
    while (engine.heartbeat() < until) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    return true;
}

// Presses the chord's keys, and sends what they play to the engine.
void press_chord(NoteKeys& keys, AudioEngine& engine) {
    for (const int key : chord_keys) {
        const std::optional message = keys.press(key, false);
        CHECK(message.has_value());
        if (message) {
            engine.send(*message);
        }
    }
}

// Releases the chord's keys, sends the note-offs they send to the engine, and returns the
// instrument each note-off names.
[[nodiscard]] std::vector<int> release_chord(NoteKeys& keys, AudioEngine& engine) {
    std::vector<int> instruments;
    for (const int key : chord_keys) {
        if (const std::optional message = keys.release(key)) {
            instruments.push_back(message->instrument);
            engine.send(*message);
        }
    }
    return instruments;
}

// The peak the chord plays at, once a change has had time to glide through.
[[nodiscard]] float settled_peak(AudioEngine& engine) {
    REQUIRE(render_for(engine, 0.05));
    static_cast<void>(engine.take_output_peak());
    REQUIRE(render_for(engine, 0.1));
    return engine.take_output_peak();
}

} // namespace

TEST_CASE("the audio callback plays silence on the Null backend with no note held",
          "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE(engine.open());
    REQUIRE(engine.device().granted());
    const AudioGranted granted = engine.device().granted().value_or(AudioGranted{});
    CHECK(granted.backend == AudioBackend::null);
    CHECK(granted.callback_frames == 256);
    REQUIRE(render_for(engine, 0.1));
    CHECK(engine.heartbeat() > 0);
    CHECK(engine.take_output_peak() == 0.0F);
    CHECK(engine.active_voices() == 0);
}

TEST_CASE("held note keys sound through the audio callback on the Null backend", "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE(engine.open());
    NoteKeys keys;
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.5));
    const float peak = engine.take_output_peak();
    INFO("peak while held " << peak);
    CHECK(peak > 0.01F);
    CHECK(peak <= 1.0F);
    CHECK(engine.active_voices() == 3);
}

TEST_CASE("note keys go silent after release-all on the Null backend", "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE(engine.open());
    NoteKeys keys;
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.2));
    REQUIRE(engine.active_voices() == 3);

    // Each voice's release lasts 0.2 s at the default settings.
    engine.send(keys.release_all());
    REQUIRE(render_for(engine, 0.4));
    CHECK(engine.active_voices() == 0);
    // The releases' tails are past, so what plays from here on is silence.
    static_cast<void>(engine.take_output_peak());
    REQUIRE(render_for(engine, 0.05));
    CHECK(engine.take_output_peak() == 0.0F);

    engine.close();
    CHECK_FALSE(engine.is_open());
}

TEST_CASE("note keys play nothing on an empty current instrument", "[studio][play]") {
    SongEditor editor;
    AudioEngine engine{null_backend, editor.document()};
    REQUIRE(engine.open());
    NoteKeys keys;
    keys.set_instrument(0x05);
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.2));
    CHECK(engine.active_voices() == 0);
    CHECK(engine.take_output_peak() == 0.0F);
}

TEST_CASE("a key held while the current instrument changes ends its note on the instrument it "
          "started",
          "[studio][play]") {
    SongEditor editor;
    AudioEngine engine{null_backend, editor.document()};
    REQUIRE(editor.apply(irama_studio::new_instrument(0x02), engine));
    REQUIRE(engine.open());
    NoteKeys keys;
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.1));
    REQUIRE(engine.active_voices() == 3);

    // Released on instrument 02, the keys still end the notes they started on 01, whose voices
    // are gone once their 0.2 s release has passed.
    keys.set_instrument(0x02);
    CHECK(release_chord(keys, engine) == std::vector{0x01, 0x01, 0x01});
    REQUIRE(render_for(engine, 0.4));
    CHECK(engine.active_voices() == 0);
}

TEST_CASE("note keys do nothing while no device is open", "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE_FALSE(engine.is_open());
    NoteKeys keys;
    press_chord(keys, engine);
    engine.flush();
    CHECK(engine.active_voices() == 0);
    CHECK(engine.heartbeat() == 0);
}

TEST_CASE("with no working backend the engine stays silent and says why", "[studio][play]") {
    AudioEngine engine{std::span<const AudioBackend>{}};
    CHECK_FALSE(engine.open());
    CHECK_FALSE(engine.is_open());
    CHECK_FALSE(engine.last_error().empty());
}

TEST_CASE("an edit, its undo and its redo reach the player at once while a device plays",
          "[studio][play]") {
    SongEditor editor;
    AudioEngine engine{null_backend, editor.document()};
    REQUIRE(engine.open());
    NoteKeys keys;
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.2));
    const float loud = engine.take_output_peak();
    REQUIRE(loud > 0.01F);

    // 60 dB below the default gain of -12 dB is far quieter, once the 20 ms glide has passed.
    REQUIRE(editor.apply(
        irama_studio::set_instrument_value(0x01, irama::InstrumentParam::gain, -60.0F), engine));
    engine.flush();
    const float quiet = settled_peak(engine);
    INFO("peak at the default gain " << loud << ", and at -60 dB " << quiet);
    CHECK(quiet > 0.0F);
    CHECK(quiet < loud / 100.0F);

    static_cast<void>(editor.undo(engine));
    engine.flush();
    const float undone = settled_peak(engine);
    INFO("peak after the undo " << undone);
    CHECK(undone > loud / 2.0F);

    static_cast<void>(editor.redo(engine));
    engine.flush();
    const float redone = settled_peak(engine);
    INFO("peak after the redo " << redone);
    CHECK(redone > 0.0F);
    CHECK(redone < loud / 100.0F);
}

TEST_CASE("an edit made with no device open reaches the next device's player, and a device change "
          "keeps every instrument value",
          "[studio][play]") {
    SongEditor editor;
    AudioEngine engine{null_backend, editor.document()};
    REQUIRE(editor.apply(
        irama_studio::set_instrument_value(0x01, irama::InstrumentParam::gain, -60.0F), engine));
    engine.flush();

    REQUIRE(engine.open());
    NoteKeys keys;
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.2));
    const float quiet = engine.take_output_peak();
    CHECK(quiet > 0.0F);
    CHECK(quiet < 0.01F);

    // A new buffer size reopens the device with a new player, which starts with the copy too. The
    // new player starts silent, so the keys are pressed again.
    REQUIRE(engine.open("", 512));
    NoteKeys pressed_again;
    press_chord(pressed_again, engine);
    REQUIRE(render_for(engine, 0.2));
    const float reopened = engine.take_output_peak();
    CHECK(reopened > 0.0F);
    CHECK(reopened < 0.01F);
}

TEST_CASE("a listed device opens by its name on the Null backend", "[studio][play]") {
    AudioEngine engine{null_backend};
    const std::vector<std::string> names = engine.device_names();
    REQUIRE_FALSE(names.empty());
    REQUIRE(engine.open(names.front()));
    CHECK(engine.device_setting() == names.front());
    CHECK(engine.note().empty());
    REQUIRE(render_for(engine, 0.05));
}

TEST_CASE("a named device that isn't listed opens the system default, and keeps the setting",
          "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE(engine.open("USB Headset"));
    CHECK(engine.is_open());
    CHECK(engine.device_setting() == "USB Headset");
    CHECK(engine.note() == "USB Headset not found, using system default");
    CHECK(engine.last_error().empty());
    REQUIRE(render_for(engine, 0.05));

    // Opening again with the system default leaves no note.
    REQUIRE(engine.open(""));
    CHECK(engine.device_setting().empty());
    CHECK(engine.note().empty());
}

TEST_CASE("a new buffer size reopens the device with a new player, which forgets held notes",
          "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE(engine.open("", 256));
    NoteKeys keys;
    press_chord(keys, engine);
    REQUIRE(render_for(engine, 0.1));
    REQUIRE(engine.active_voices() == 3);

    REQUIRE(engine.open("", 512));
    CHECK(engine.buffer_size() == 512);
    REQUIRE(engine.device().granted());
    CHECK(engine.device().granted().value_or(AudioGranted{}).callback_frames == 512);
    REQUIRE(render_for(engine, 0.1));
    CHECK(engine.active_voices() == 0);
    static_cast<void>(engine.take_output_peak());
    REQUIRE(render_for(engine, 0.05));
    CHECK(engine.take_output_peak() == 0.0F);

    // Reopening keeps the device and the buffer size it was last opened with.
    REQUIRE(engine.reopen());
    CHECK(engine.device().granted().value_or(AudioGranted{}).callback_frames == 512);
}

TEST_CASE("a device whose callback keeps running isn't lost", "[studio][play]") {
    AudioEngine engine{null_backend};
    REQUIRE(engine.open());
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds{200};
    while (std::chrono::steady_clock::now() < until) {
        CHECK_FALSE(engine.watch(std::chrono::steady_clock::now()));
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
    }
    CHECK(engine.is_open());
}

TEST_CASE("with no device open there is nothing to lose", "[studio][play]") {
    AudioEngine engine{null_backend};
    const auto now = std::chrono::steady_clock::now();
    CHECK_FALSE(engine.watch(now));
    CHECK_FALSE(engine.watch(now + std::chrono::seconds{5}));
}
