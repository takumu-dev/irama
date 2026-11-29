// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

// Studio's windows drawn by ImGui with no SDL window and no GPU: the frames are built and thrown
// away, so ImGui's own checks, and every sanitizer, watch the drawing code, where the smoke test
// can't run.

#include "app/current_instrument.hpp"
#include "app/sequence_actions.hpp"
#include "app/song_editor.hpp"
#include "audio/audio_device.hpp"
#include "audio/audio_engine.hpp"
#include "doc/document.hpp"
#include "doc/edits.hpp"
#include "doc/undo_history.hpp"
#include "document_builder.hpp"
#include "pattern/grid_fields.hpp"
#include "pattern/pattern_editor.hpp"
#include "ui/flags.hpp"
#include "ui/fonts.hpp"
#include "ui/theme.hpp"
#include "views/about.hpp"
#include "views/pattern_window.hpp"
#include "views/status_bar.hpp"
#include "views/workspace.hpp"
#include <irama/engine/base/narrow.hpp>
#include <irama/engine/voice/instrument.hpp>

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <imgui.h>
#include <imgui_internal.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using irama_studio::AudioBackend;
using irama_studio::AudioEngine;
using irama_studio::CurrentInstrument;
using irama_studio::CursorMove;
using irama_studio::Document;
using irama_studio::SongEditor;
using irama_studio::Track;

namespace {

constexpr float font_size = 15.0F;
constexpr int frames = 4;

constexpr std::size_t grid_tracks = 64;
constexpr std::size_t grid_lines = 512;

// One line of a track's cells: on even lines, notes or OFFs in every note column and an effect in
// every effect column, and on odd lines nothing.
[[nodiscard]] std::string large_song_line(const Track& track, std::size_t line) {
    const bool filled = line % 2 == 0;
    const std::string note = filled ? std::format("{} 01 40 .. 10", line % 8 == 0 ? "OFF" : "C#4")
                                    : std::string{"... .. .. .. .."};
    std::string text = note;
    for (std::size_t column = 1; column < track.note_columns; ++column) {
        text += "|" + note;
    }
    for (std::size_t column = 0; column < track.effect_columns; ++column) {
        text += filled ? "|0A FF" : "|.. ..";
    }
    return text;
}

// The largest song the grid draws: 64 tracks of every shape up to 12 note columns and 8 effect
// columns, in one pattern of 512 lines.
[[nodiscard]] Document large_song() {
    std::vector<Track> tracks(grid_tracks);
    for (std::size_t i = 0; i < grid_tracks; ++i) {
        tracks.at(i) = {
            .name = std::format("Track {} with a name too long to fit", i + 1),
            .note_columns = irama::narrow<std::uint8_t>(1 + (i % Document::max_note_columns)),
            .effect_columns = irama::narrow<std::uint8_t>(i % (Document::max_effect_columns + 1)),
        };
    }
    irama_studio::test::DocumentBuilder builder;
    builder.tracks(tracks).pattern(0, grid_lines);
    for (std::size_t track = 0; track < grid_tracks; ++track) {
        std::vector<std::string> lines(grid_lines);
        for (std::size_t line = 0; line < grid_lines; ++line) {
            lines.at(line) = large_song_line(tracks.at(track), line);
        }
        builder.cells(0, track, std::vector<std::string_view>{lines.begin(), lines.end()});
    }
    return builder.build();
}

// Moves the pattern editor's cursor before a frame of the large song: at the start, across the
// tracks with a selection over them, to the last line, to the last track, by a drag, and back to
// line 0 by the wheel.
void move_for_frame(std::size_t frame, irama_studio::PatternEditor& pattern,
                    const Document& document) {
    switch (frame) {
    case 1:
        for (int i = 0; i < 40; ++i) {
            pattern.move(CursorMove::right, true, document);
            pattern.move(CursorMove::down, true, document);
        }
        break;
    case 2:
        pattern.move(CursorMove::last_line, false, document);
        break;
    case 3:
        for (std::size_t i = 0; i < grid_tracks; ++i) {
            pattern.move(CursorMove::next_track, false, document);
        }
        pattern.move(CursorMove::previous_bar, true, document);
        break;
    case 4:
        pattern.press({.position = {.line = 300, .track = 35, .column = 12}}, document);
        pattern.drag({.position = {.line = 260, .track = 34, .column = 2, .field = 3}, .digit = 1},
                     document);
        break;
    case 5:
        pattern.scroll(-1000, document);
        break;
    default:
        break;
    }
}

constexpr std::size_t large_song_frames = 6;

// Whether the Pattern window drew on the frame just rendered.
[[nodiscard]] bool pattern_window_drawn() {
    const ImGuiWindow* const window = ImGui::FindWindowByName(irama_studio::pattern_window_title);
    return window != nullptr && window->Active && ImGui::GetDrawData()->TotalVtxCount > 0;
}

// An ImGui context with a display of its own size and a renderer that only marks each texture
// request as done, as Studio's renderer would.
class HeadlessContext {
  public:
    HeadlessContext() {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2{1280.0F, 800.0F};
        io.DeltaTime = 1.0F / 60.0F;
        io.ConfigFlags =
            irama_studio::combine_flags(io.ConfigFlags, ImGuiConfigFlags_DockingEnable);
        io.BackendFlags =
            irama_studio::combine_flags(io.BackendFlags, ImGuiBackendFlags_RendererHasTextures);
        irama_studio::apply_theme(1.0F, font_size);
        irama_studio::load_fonts(font_size);
    }

    HeadlessContext(const HeadlessContext&) = delete;
    HeadlessContext& operator=(const HeadlessContext&) = delete;
    HeadlessContext(HeadlessContext&&) = delete;
    HeadlessContext& operator=(HeadlessContext&&) = delete;

    ~HeadlessContext() {
        for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
            if (texture->RefCount == 1) {
                texture->SetTexID(ImTextureID_Invalid);
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
        }
        ImGui::DestroyContext();
    }

    // Ends the frame, and honours its texture requests.
    static void render() {
        ImGui::Render();
        for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
            if (texture->Status == ImTextureStatus_WantCreate ||
                texture->Status == ImTextureStatus_WantUpdates) {
                texture->SetTexID(ImTextureID{1});
                texture->SetStatus(ImTextureStatus_OK);
            } else if (texture->Status == ImTextureStatus_WantDestroy &&
                       texture->UnusedFrames > 0) {
                texture->SetTexID(ImTextureID_Invalid);
                texture->SetStatus(ImTextureStatus_Destroyed);
            }
        }
    }
};

} // namespace

TEST_CASE("every window draws over a test song for a few frames with no window or GPU",
          "[studio][frames]") {
    const HeadlessContext context;
    SongEditor editor{irama_studio::test::test_song()};
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    irama_studio::Workspace workspace;
    irama_studio::StatusBar status;
    CurrentInstrument current;
    status.clipping = true;
    for (int frame = 0; frame < frames; ++frame) {
        INFO("frame " << frame);
        ImGui::NewFrame();
        CHECK(workspace.draw(status, engine, editor, current));
        bool about_open = true;
        irama_studio::draw_about(about_open);
        HeadlessContext::render();
        CHECK(ImGui::GetCurrentContext()->ErrorCountCurrentFrame == 0);
        CHECK(ImGui::GetDrawData()->TotalVtxCount > 0);

        // The next frame draws what an edit changed, and a refusal in the status bar.
        editor.apply(irama_studio::set_instrument_value(0x01, irama::InstrumentParam::cutoff,
                                                        100.0F * static_cast<float>(frame + 1)),
                     engine);
        editor.apply(irama_studio::delete_instrument(0x40), engine);
        status.refusal = editor.refusal();
        // The Instruments window's actions, and a current instrument that moves through the list.
        current.choose(0x02);
        current.clone(editor, engine);
        current.step_forward(editor.document());
        status.instrument = current.number();
        // And the Sequence window a slot it made, on another current slot.
        irama_studio::PatternEditor& pattern = workspace.pattern_editor();
        irama_studio::run_slot_action(irama_studio::SlotAction::insert, editor, engine, pattern);
        pattern.set_slot(static_cast<std::size_t>(frame), editor.document());
    }
}

TEST_CASE("the Instrument window draws an emptied instrument 01", "[studio][frames]") {
    const HeadlessContext context;
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    REQUIRE(editor.apply(irama_studio::delete_instrument(0x01), engine));
    irama_studio::Workspace workspace;
    irama_studio::StatusBar status;
    CurrentInstrument current;
    for (int frame = 0; frame < frames; ++frame) {
        ImGui::NewFrame();
        CHECK(workspace.draw(status, engine, editor, current));
        HeadlessContext::render();
        CHECK(ImGui::GetCurrentContext()->ErrorCountCurrentFrame == 0);
    }
}

TEST_CASE("the Pattern window draws a 64-track, 512-line song as its cursor moves and selects",
          "[studio][frames]") {
    const HeadlessContext context;
    SongEditor editor{large_song()};
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    CurrentInstrument current;
    irama_studio::Workspace workspace;
    irama_studio::StatusBar status;
    irama_studio::PatternEditor& pattern = workspace.pattern_editor();
    const Document& document = editor.document();
    for (std::size_t frame = 0; frame < large_song_frames; ++frame) {
        INFO("frame " << frame);
        move_for_frame(frame, pattern, document);
        ImGui::NewFrame();
        CHECK(workspace.draw(status, engine, editor, current));
        HeadlessContext::render();
        CHECK(ImGui::GetCurrentContext()->ErrorCountCurrentFrame == 0);
        CHECK(pattern_window_drawn());
    }
    CHECK(pattern.cursor().position.line == 0);
}

TEST_CASE("the Instruments window draws every number filled, and the last one current",
          "[studio][frames]") {
    const HeadlessContext context;
    SongEditor editor;
    AudioEngine engine{std::span<const AudioBackend>{}, editor.document()};
    CurrentInstrument current;
    while (CurrentInstrument::can_add(editor.document())) {
        REQUIRE(current.add(editor, engine));
    }
    REQUIRE(current.number() == 0xFE);
    irama_studio::Workspace workspace;
    irama_studio::StatusBar status;
    for (int frame = 0; frame < frames; ++frame) {
        ImGui::NewFrame();
        CHECK(workspace.draw(status, engine, editor, current));
        HeadlessContext::render();
        CHECK(ImGui::GetCurrentContext()->ErrorCountCurrentFrame == 0);
        // The list follows the current instrument back to the top.
        current.choose(Document::first_instrument + static_cast<std::size_t>(frame));
    }
}
