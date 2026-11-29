// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include <irama/engine/model/change_set.hpp>
#include <irama/engine/param/param_descriptor.hpp>
#include <irama/engine/param/param_id.hpp>
#include <irama/engine/player/player.hpp>
#include <irama/engine/seq/sequencer.hpp>
#include <irama/engine/voice/instrument.hpp>
#include <irama/test_songs/test_songs.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <utility>
#include <vector>

namespace {

using irama::InstrumentParam;
using irama::PlayPosition;
using irama_test_songs::Edit;
using irama_test_songs::SongText;

constexpr std::uint16_t gone = irama::ChangeSet::gone;

// The default release at 48 kHz.
constexpr std::size_t release_frames = 9'600;

// A fade at 48 kHz.
constexpr std::size_t fade_frames = 240;

// A line at 120 BPM and LPB 4, at 48 kHz.
constexpr std::uint64_t line_frames = 6'000;

// Values that differ from the instrument's defaults, by ID.
using Changed = std::vector<std::pair<irama::ParamId, float>>;

// An instrument's values: every default but the values changed.
[[nodiscard]] std::vector<float> values(const Changed& changed = {}) {
    std::vector<float> result(irama::instrument_params.size());
    std::ranges::transform(irama::instrument_params, result.begin(),
                           &irama::ParamDescriptor::default_value);
    for (const auto& [id, value] : changed) {
        const std::size_t index = irama::find_param(irama::instrument_params, id)
                                      .value_or(irama::instrument_params.size());
        result.at(index) = irama::instrument_params.at(index).constrain(value);
    }
    return result;
}

[[nodiscard]] irama::PlayerPtr make_player() {
    auto player = irama::Player::create({.sample_rate = 48'000});
    REQUIRE(player.has_value());
    return std::move(*player);
}

// Sends the parts of a song that an edit rebuilt, at a frame.
void send_edit(irama::Player& player, std::uint64_t frame, const SongText& after,
               const Edit& edit) {
    auto changes = irama_test_songs::edit_change(after, edit);
    if (!changes) {
        FAIL(changes.error());
    }
    REQUIRE(player.change(frame, *changes));
}

// Sends a whole song at frame 0, and plays it from slot 0 there.
void load_and_play(irama::Player& player, const SongText& song) {
    auto changes = irama_test_songs::song_change(song);
    if (!changes) {
        FAIL(changes.error());
    }
    REQUIRE(player.change(0, *changes));
    REQUIRE(player.play(0, 0, 0, false));
}

// Renders in calls of a length, and drops the change sets that come back after each.
[[nodiscard]] std::vector<float> render(irama::Player& player, std::size_t frames,
                                        std::size_t length = 256) {
    std::vector<float> out(frames * 2);
    for (std::span<float> rest{out}; !rest.empty();) {
        const std::size_t samples = std::min(length * 2, rest.size());
        player.render(rest.first(samples));
        rest = rest.subspan(samples);
        while (player.take_returned() != nullptr) {
        }
    }
    return out;
}

// Renders up to, not including, a frame, from the frame rendered next.
void render_until(irama::Player& player, std::uint64_t& rendered, std::uint64_t frame) {
    static_cast<void>(render(player, static_cast<std::size_t>(frame - rendered)));
    rendered = frame;
}

[[nodiscard]] bool silent(std::span<const float> samples) {
    return std::ranges::all_of(samples, [](float sample) { return sample == 0.0F; });
}

constexpr std::array<std::uint8_t, 1> one_track{1};
constexpr std::array<std::uint8_t, 2> two_tracks{1, 1};
constexpr std::array<std::uint8_t, 3> three_tracks{1, 1, 1};
constexpr std::array<std::uint16_t, 2> two_slots{0, 1};

// A song of two tracks and two slots, on two instruments, whose notes overlap, release and steal
// across both patterns.
[[nodiscard]] SongText two_track_song() {
    return {
        .description = {.note_columns = two_tracks, .sequence = two_slots},
        .patterns =
            {
                {
                    .number = 0,
                    .lines =
                        {
                            {"C-4 01", "E-4 02"},
                            {},
                            {"OFF", "G-4 02 .. .. 80"},
                            {"D-4 01 60"},
                            {"", "OFF"},
                            {"F-4 01 .. 20"},
                            {},
                            {"OFF", "A-4 02"},
                        },
                },
                {
                    .number = 1,
                    .lines = {{"G-4 01", "C-5 02"}, {"OFF"}, {"", "OFF"}, {"E-4 01 .. .. 40"}},
                },
            },
        .instruments =
            {
                {.number = 0x01, .values = values()},
                {
                    .number = 0x02,
                    .values = values({
                        {InstrumentParam::osc1_waveform, 3.0F},
                        {InstrumentParam::release, 0.05F},
                    }),
                },
            },
    };
}

// Sends one change set of each kind, each partway through a block: a pattern edited ahead of the
// playhead, an instrument's values, a song part with a track and a slot inserted before the
// playhead, an instrument emptied while it sounds, and a BPM change.
void send_every_kind(irama::Player& player) {
    SongText song = two_track_song();
    song.patterns.at(0).lines.at(3) = {"D-4 01 60", "B-4 02"};
    send_edit(player, 1'000, song, {.patterns = {0}});

    song.instruments.at(0).values =
        values({{InstrumentParam::pan, -0.5F}, {InstrumentParam::cutoff, 800.0F}});
    send_edit(player, 7'123, song, {.instruments = {1}});

    constexpr std::array<std::uint16_t, 3> three_slots{1, 0, 1};
    song.description.note_columns = three_tracks;
    song.description.sequence = three_slots;
    for (irama_test_songs::PatternText& pattern : song.patterns) {
        for (irama_test_songs::Line& line : pattern.lines) {
            line.insert(line.begin(), "");
        }
    }
    song.patterns.at(0).lines.at(4).at(0) = "C-3 01";
    send_edit(player, 13'333, song,
              {.song = true, .patterns = {0, 1}, .slots = {1, 2}, .tracks = {1, 2}});

    song.instruments.pop_back();
    send_edit(player, 20'100, song, {.instruments = {2}});

    song.description.bpm100 = 15'000;
    send_edit(player, 26'001, song, {.song = true});
}

// Renders `two_track_song()` played from slot 0 for 40,000 frames, after `edit` sends its change
// sets.
[[nodiscard]] std::vector<float> render_edited(const std::function<void(irama::Player&)>& edit =
                                                   [](irama::Player& /*player*/) {}) {
    const auto player = make_player();
    load_and_play(*player, two_track_song());
    edit(*player);
    return render(*player, 40'000);
}

} // namespace

TEST_CASE("change sets of every kind apply partway through a block while a song plays, alike "
          "however the calls are split",
          "[player]") {
    constexpr std::size_t frames = 60'000;
    const auto whole = make_player();
    load_and_play(*whole, two_track_song());
    send_every_kind(*whole);
    const std::vector<float> expected = render(*whole, frames, frames);
    CHECK(whole->play_position() == PlayPosition{.playing = true, .slot = 2, .line = 3});
    CHECK_FALSE(silent(expected));

    const auto unedited = make_player();
    load_and_play(*unedited, two_track_song());
    CHECK(render(*unedited, frames) != expected);

    for (const std::size_t length : {1U, 7U, 255U, 256U, 4'096U}) {
        const auto split = make_player();
        load_and_play(*split, two_track_song());
        send_every_kind(*split);
        CHECK(render(*split, frames, length) == expected);
    }
}

TEST_CASE("a change set that should change nothing audible renders bit-identically to none",
          "[player]") {
    const std::vector<float> expected = render_edited();
    REQUIRE_FALSE(silent(expected));
    SongText song = two_track_song();

    SECTION("a pattern not in the sequence") {
        song.patterns.push_back({.number = 5, .lines = {{"C-4 01", "C-4 01"}}});
        CHECK(render_edited([&song](irama::Player& player) {
                  send_edit(player, 3'000, song, {.patterns = {5}});
              }) == expected);
    }

    SECTION("the line playing and a line already passed") {
        song.patterns.at(0).lines.at(0) = {"B-5 02", "B-5 01"};
        song.patterns.at(0).lines.at(1) = {"A-5 02"};
        CHECK(render_edited([&song](irama::Player& player) {
                  send_edit(player, 7'000, song, {.patterns = {0}});
              }) == expected);
    }

    SECTION("an instrument of the same values") {
        CHECK(render_edited([&song](irama::Player& player) {
                  send_edit(player, 3'000, song, {.instruments = {1, 2}});
              }) == expected);
    }

    SECTION("the same song part, with maps that move nothing") {
        CHECK(render_edited([&song](irama::Player& player) {
                  send_edit(player, 9'500, song, {.song = true, .slots = {0, 1}, .tracks = {0, 1}});
              }) == expected);
    }
}

TEST_CASE("a pattern edited under the playhead plays the lines ahead as edited", "[player]") {
    SongText edited = two_track_song();
    edited.patterns.at(0).lines.at(1) = {"A-4 01", "OFF"};
    edited.patterns.at(0).lines.at(3) = {"OFF", "C-5 02 .. .. 10"};

    // Lines 1 and 3 change during line 0, so the song plays as if they had been written so all
    // along.
    const auto played = make_player();
    load_and_play(*played, edited);
    const std::vector<float> expected = render(*played, 40'000);
    CHECK(render_edited([&edited](irama::Player& player) {
              send_edit(player, 3'000, edited, {.patterns = {0}});
          }) == expected);
    CHECK(render_edited() != expected);
}

TEST_CASE("a pattern shortened under the playhead ends its slot at the next line", "[player]") {
    const auto player = make_player();
    load_and_play(*player, two_track_song());
    SongText song = two_track_song();
    song.patterns.at(0).lines.resize(2);
    song.patterns.at(0).length = 2;
    send_edit(*player, (3 * line_frames) + 100, song, {.patterns = {0}});
    std::uint64_t rendered = 0;
    render_until(*player, rendered, (4 * line_frames) - 1);
    CHECK(player->play_position() == PlayPosition{.playing = true, .slot = 0, .line = 3});
    render_until(*player, rendered, (4 * line_frames) + 1);
    CHECK(player->play_position() == PlayPosition{.playing = true, .slot = 1, .line = 0});
}

TEST_CASE("the voices of a track that moved follow it", "[player]") {
    const SongText before{
        .description = {.note_columns = one_track},
        .patterns = {{.lines = {{"C-4 01"}, {}, {"OFF"}}, .length = 8}},
        .instruments = {{.number = 0x01, .values = values()}},
    };
    // A track inserted before it, during line 0: the OFF on line 2, now in track 1, still releases
    // the note.
    const SongText after{
        .description = {.note_columns = two_tracks},
        .patterns = {{.lines = {{"", "C-4 01"}, {}, {"", "OFF"}}, .length = 8}},
        .instruments = {{.number = 0x01, .values = values()}},
    };
    const auto unedited = make_player();
    load_and_play(*unedited, before);
    const std::vector<float> expected = render(*unedited, 30'000);

    const auto edited = make_player();
    load_and_play(*edited, before);
    send_edit(*edited, 3'000, after, {.song = true, .patterns = {0}, .tracks = {1}});
    CHECK(render(*edited, 30'000) == expected);
    CHECK(edited->active_voices() == 0);
}

TEST_CASE("the voices of a deleted track fade out over 5 ms, and the note keys' voices sound on",
          "[player]") {
    const auto player = make_player();
    load_and_play(*player,
                  {
                      .description = {.note_columns = two_tracks},
                      .patterns = {{.lines = {{"C-4 01", "E-4 01"}, {}, {"", "OFF"}}, .length = 8}},
                      .instruments = {{.number = 0x01, .values = values()}},
                  });
    REQUIRE(player->note_on(0, 55, 1.0F, 1));
    constexpr std::uint64_t deleted = 3'000;
    send_edit(*player, deleted,
              {
                  .description = {.note_columns = one_track},
                  .patterns = {{.lines = {{"E-4 01"}, {}, {"OFF"}}, .length = 8}},
                  .instruments = {{.number = 0x01, .values = values()}},
              },
              {.song = true, .patterns = {0}, .tracks = {gone, 0}});
    std::uint64_t rendered = 0;
    render_until(*player, rendered, deleted + fade_frames - 1);
    CHECK(player->active_voices() == 3);
    render_until(*player, rendered, deleted + fade_frames);
    CHECK(player->active_voices() == 2);
    // Track 1's note, now track 0's, is released by its OFF.
    render_until(*player, rendered, (2 * line_frames) + release_frames);
    CHECK(player->active_voices() == 1);
}

TEST_CASE("the voices of a note column a lower count removed fade out over 5 ms", "[player]") {
    constexpr std::array<std::uint8_t, 1> two_columns{2};
    const auto player = make_player();
    load_and_play(*player, {
                               .description = {.note_columns = two_columns},
                               .patterns = {{.lines = {{"C-4 01", "E-4 01"}}, .length = 4}},
                               .instruments = {{.number = 0x01, .values = values()}},
                           });
    constexpr std::uint64_t lowered = 1'234;
    send_edit(*player, lowered,
              {
                  .description = {.note_columns = one_track},
                  .patterns = {{.lines = {{"C-4 01"}}, .length = 4}},
                  .instruments = {{.number = 0x01, .values = values()}},
              },
              {.song = true, .patterns = {0}});
    std::uint64_t rendered = 0;
    render_until(*player, rendered, lowered + fade_frames - 1);
    CHECK(player->active_voices() == 2);
    render_until(*player, rendered, lowered + fade_frames);
    CHECK(player->active_voices() == 1);
}

TEST_CASE("a slot inserted before the playhead keeps the song playing the same pattern",
          "[player]") {
    const auto player = make_player();
    load_and_play(*player, two_track_song());
    SongText song = two_track_song();
    constexpr std::array<std::uint16_t, 3> three_slots{1, 0, 1};
    song.description.sequence = three_slots;
    send_edit(*player, 500, song, {.song = true, .slots = {1, 2}});
    std::uint64_t rendered = 0;
    render_until(*player, rendered, 501);
    CHECK(player->play_position() == PlayPosition{.playing = true, .slot = 1, .line = 0});
    render_until(*player, rendered, (7 * line_frames) + 1);
    CHECK(player->play_position() == PlayPosition{.playing = true, .slot = 1, .line = 7});
    render_until(*player, rendered, (8 * line_frames) + 1);
    CHECK(player->play_position() == PlayPosition{.playing = true, .slot = 2, .line = 0});
}
