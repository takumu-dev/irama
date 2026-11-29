// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

// The current instrument, and the Instruments window's actions on it, without a window.

#include "app/current_instrument.hpp"

#include "app/song_editor.hpp"
#include "audio/audio_device.hpp"
#include "audio/audio_engine.hpp"
#include "audio/sent_song.hpp"
#include "doc/document.hpp"
#include "document_builder.hpp"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <span>

using irama_studio::AudioBackend;
using irama_studio::AudioEngine;
using irama_studio::CurrentInstrument;
using irama_studio::Document;
using irama_studio::SongEditor;
using irama_studio::test::DocumentBuilder;
using irama_studio::test::held;

namespace {

// A song whose instruments sit at 02, 03, 05 and FD, with gaps between them.
[[nodiscard]] Document gapped_song() {
    return DocumentBuilder{}
        .instrument(0x02, "Pad")
        .instrument(0x03, "Bass")
        .instrument(0x05, "Lead")
        .instrument(0xFD, "Hat")
        .without_instrument(0x01)
        .build();
}

// A song with every instrument number filled.
[[nodiscard]] Document full_song() {
    DocumentBuilder builder;
    for (std::size_t number = Document::first_instrument; number <= Document::last_instrument;
         ++number) {
        builder.instrument(number, "");
    }
    return builder.build();
}

// An editor over `song`, with an engine that has no device but keeps the parts it was sent.
struct Editing {
    explicit Editing(const Document& song)
        : editor(song), engine(std::span<const AudioBackend>{}, editor.document()) {}

    // Checks that the song as sent equals the song built from scratch from the Document, after
    // the action, its undo and its redo, and that undo and redo leave the current instrument be.
    void check_undo_and_redo(const Document& before, const CurrentInstrument& current) {
        const Document after = editor.document();
        const std::size_t number = current.number();
        CHECK(engine.sent_song().song() == irama_studio::build_engine_song(after));
        static_cast<void>(editor.undo(engine));
        CHECK(editor.document() == before);
        CHECK(engine.sent_song().song() == irama_studio::build_engine_song(before));
        CHECK(current.number() == number);
        static_cast<void>(editor.redo(engine));
        CHECK(editor.document() == after);
        CHECK(engine.sent_song().song() == irama_studio::build_engine_song(after));
        CHECK(current.number() == number);
    }

    SongEditor editor;
    AudioEngine engine;
};

} // namespace

TEST_CASE("the current instrument starts at 01 and can be any number, filled or empty",
          "[studio][instruments]") {
    CurrentInstrument current;
    CHECK(current.number() == 0x01);
    current.choose(0x40);
    CHECK(current.number() == 0x40);
    current.choose(0xFE);
    CHECK(current.number() == 0xFE);
}

TEST_CASE("New takes the lowest free number and makes it current", "[studio][instruments]") {
    const Document song = gapped_song();
    Editing editing{song};
    CurrentInstrument current;
    current.choose(0x05);
    REQUIRE(current.add(editing.editor, editing.engine));
    CHECK(current.number() == 0x01);
    CHECK(editing.editor.document().instrument(0x01) == irama_studio::default_instrument());
    CHECK(editing.editor.history().undo_name() == "New Instrument");
    editing.check_undo_and_redo(song, current);

    // The next New fills the next gap.
    REQUIRE(current.add(editing.editor, editing.engine));
    CHECK(current.number() == 0x04);
}

TEST_CASE("Clone copies the current instrument to the lowest free number and makes it current",
          "[studio][instruments]") {
    const Document song = gapped_song();
    Editing editing{song};
    CurrentInstrument current;
    current.choose(0x05);
    REQUIRE(current.clone(editing.editor, editing.engine));
    CHECK(current.number() == 0x01);
    CHECK(held(editing.editor.document().instrument(0x01)).name == "Lead");
    CHECK(editing.editor.document().instrument(0x01) == song.instrument(0x05));
    CHECK(editing.editor.history().undo_name() == "Clone Instrument");
    editing.check_undo_and_redo(song, current);
}

TEST_CASE("Delete empties the current number, keeps it current and leaves pattern data alone",
          "[studio][instruments]") {
    const Document song = irama_studio::test::test_song();
    Editing editing{song};
    CurrentInstrument current;
    current.choose(0x02);
    REQUIRE(current.remove(editing.editor, editing.engine));
    CHECK(current.number() == 0x02);
    CHECK_FALSE(editing.editor.document().instrument(0x02));
    for (std::size_t number = 0; number < Document::pattern_count; ++number) {
        INFO("pattern " << number);
        CHECK(editing.editor.document().pattern(number) == song.pattern(number));
    }
    CHECK(editing.editor.history().undo_name() == "Delete Instrument");
    editing.check_undo_and_redo(song, current);
}

TEST_CASE("the Instrument window's New fills the current, empty number", "[studio][instruments]") {
    const Document song = gapped_song();
    Editing editing{song};
    CurrentInstrument current;
    current.choose(0x80);
    REQUIRE(current.fill(editing.editor, editing.engine));
    CHECK(current.number() == 0x80);
    CHECK(editing.editor.document().instrument(0x80) == irama_studio::default_instrument());
    editing.check_undo_and_redo(song, current);
}

TEST_CASE("undoing New or Clone leaves the current instrument on the emptied number",
          "[studio][instruments]") {
    const Document song = gapped_song();
    Editing editing{song};
    CurrentInstrument current;
    current.choose(0x03);
    REQUIRE(current.clone(editing.editor, editing.engine));
    REQUIRE(current.number() == 0x01);
    static_cast<void>(editing.editor.undo(editing.engine));
    CHECK(current.number() == 0x01);
    CHECK_FALSE(editing.editor.document().instrument(0x01));
}

TEST_CASE("the actions disable at the limits of the instrument numbers", "[studio][instruments]") {
    CurrentInstrument current;
    const Document song = gapped_song();
    current.choose(0x02);
    CHECK(CurrentInstrument::can_add(song));
    CHECK(current.can_clone(song));
    CHECK(current.can_delete(song));

    // An empty current number has nothing to clone or delete.
    current.choose(0x04);
    CHECK(CurrentInstrument::can_add(song));
    CHECK_FALSE(current.can_clone(song));
    CHECK_FALSE(current.can_delete(song));

    // With every number filled, there is nowhere for New or Clone to put an instrument.
    const Document full = full_song();
    current.choose(0x80);
    CHECK_FALSE(CurrentInstrument::can_add(full));
    CHECK_FALSE(current.can_clone(full));
    CHECK(current.can_delete(full));

    // A disabled action makes no edit and leaves the current instrument where it is.
    Editing editing{full};
    CHECK_FALSE(current.add(editing.editor, editing.engine));
    CHECK_FALSE(current.clone(editing.editor, editing.engine));
    CHECK(current.number() == 0x80);
    CHECK(editing.editor.document() == full);
    CHECK_FALSE(editing.editor.history().undo_name());
}

TEST_CASE("stepping the current instrument skips empty numbers and stops at either end",
          "[studio][instruments]") {
    const Document song = gapped_song();
    CurrentInstrument current;
    current.choose(0x02);
    current.step_forward(song);
    CHECK(current.number() == 0x03);
    current.step_forward(song);
    CHECK(current.number() == 0x05);
    current.step_forward(song);
    CHECK(current.number() == 0xFD);
    current.step_forward(song);
    CHECK(current.number() == 0xFD);

    current.step_back(song);
    CHECK(current.number() == 0x05);
    current.step_back(song);
    current.step_back(song);
    CHECK(current.number() == 0x02);
    current.step_back(song);
    CHECK(current.number() == 0x02);

    // From an empty number, a step goes to the nearest filled number that way, if there is one.
    current.choose(0x04);
    current.step_back(song);
    CHECK(current.number() == 0x03);
    current.choose(0x01);
    current.step_back(song);
    CHECK(current.number() == 0x01);
    current.choose(0xFE);
    current.step_forward(song);
    CHECK(current.number() == 0xFE);
    current.step_back(song);
    CHECK(current.number() == 0xFD);
}

TEST_CASE("with every instrument deleted, stepping leaves the current instrument where it is",
          "[studio][instruments]") {
    const Document song = DocumentBuilder{}.without_instrument(0x01).build();
    CurrentInstrument current;
    current.choose(0x30);
    current.step_forward(song);
    CHECK(current.number() == 0x30);
    current.step_back(song);
    CHECK(current.number() == 0x30);
}
