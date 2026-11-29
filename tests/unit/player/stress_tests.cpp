// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: Zlib

#include "counting_allocator.hpp"
#include <irama/engine/base/allocator.hpp>
#include <irama/engine/model/change_set.hpp>
#include <irama/engine/param/param_descriptor.hpp>
#include <irama/engine/player/player.hpp>
#include <irama/engine/voice/instrument.hpp>
#include <irama/test_songs/test_songs.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <random>
#include <span>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {

using irama_test_songs::Edit;
using irama_test_songs::Line;
using irama_test_songs::PatternText;
using irama_test_songs::SongText;

constexpr std::uint16_t gone = irama::ChangeSet::gone;

// The cells random edits write.
constexpr std::array<std::string_view, 10> cells{
    "",
    "",
    "",
    "OFF",
    "C-4 01",
    "E-4 02 40",
    "G-3 03 .. 20",
    "A-5 01 .. .. 80",
    "C#2 02 7F 70 F0",
    "D-6 04",
};

constexpr std::size_t pattern_count = 3;
constexpr std::size_t pattern_lines = 8;
constexpr std::size_t instrument_count = 3;
constexpr std::size_t max_tracks = 8;
constexpr std::size_t max_columns = 3;
constexpr std::size_t max_slots = 12;

// Where a slot or track that an edit didn't remove goes, when one is inserted before `at` or the
// one at `at` is removed.
[[nodiscard]] std::uint16_t moved(std::size_t old, std::size_t at, bool inserted) {
    if (old < at) {
        return static_cast<std::uint16_t>(old);
    }
    return static_cast<std::uint16_t>(inserted ? old + 1 : old - 1);
}

// A song that random edits change, as a host's document would, with each edit reporting the parts
// it rebuilt and where it moved the slots and tracks.
class RandomSong {
  public:
    explicit RandomSong(std::uint64_t seed) : random_{seed} {
        for (std::size_t number = 0; number < pattern_count; ++number) {
            PatternText& pattern = text_.patterns.emplace_back(PatternText{.number = number});
            pattern.lines.assign(pattern_lines, Line(columns(), ""));
            for (Line& line : pattern.lines) {
                std::ranges::generate(line, [this] { return draw_cell(); });
            }
        }
        for (std::size_t number = 1; number <= instrument_count; ++number) {
            text_.instruments.push_back({.number = number, .values = draw_values()});
        }
    }

    // The song as it is now.
    [[nodiscard]] const SongText& text() {
        text_.description.note_columns = note_columns_;
        text_.description.sequence = sequence_;
        return text_;
    }

    // Changes the song at random, and returns what the edit rebuilt and moved.
    [[nodiscard]] Edit edit() {
        switch (draw(0, 7)) {
        case 0:
            return insert_track();
        case 1:
            return delete_track();
        case 2:
            return insert_slot();
        case 3:
            return delete_slot();
        case 4:
            return change_columns();
        case 5:
            return change_timing();
        case 6:
            return change_instrument();
        default:
            return change_cell();
        }
    }

  private:
    [[nodiscard]] std::size_t draw(std::size_t first, std::size_t last) {
        return std::uniform_int_distribution<std::size_t>{first, last}(random_);
    }

    [[nodiscard]] std::string_view draw_cell() { return cells.at(draw(0, cells.size() - 1)); }

    [[nodiscard]] std::vector<float> draw_values() {
        std::vector<float> values(irama::instrument_params.size());
        std::ranges::transform(irama::instrument_params, values.begin(),
                               [this](const irama::ParamDescriptor& param) {
                                   const float share = static_cast<float>(draw(0, 100)) / 100.0F;
                                   return param.constrain(param.from_normalized(share));
                               });
        return values;
    }

    [[nodiscard]] std::size_t columns() const {
        return std::accumulate(note_columns_.begin(), note_columns_.end(), std::size_t{0});
    }

    // The first cell of a track on each line.
    [[nodiscard]] std::size_t offset(std::size_t track) const {
        return std::accumulate(note_columns_.begin(),
                               note_columns_.begin() + static_cast<std::ptrdiff_t>(track),
                               std::size_t{0});
    }

    // An edit that rebuilt the song part and every pattern.
    [[nodiscard]] static Edit whole_layout() {
        Edit edit{.song = true};
        for (std::size_t number = 0; number < pattern_count; ++number) {
            edit.patterns.push_back(number);
        }
        return edit;
    }

    [[nodiscard]] Edit insert_track() {
        if (note_columns_.size() == max_tracks) {
            return change_cell();
        }
        const std::size_t track = draw(0, note_columns_.size());
        const std::size_t count = draw(1, max_columns);
        const std::size_t at = offset(track);
        for (PatternText& pattern : text_.patterns) {
            for (Line& line : pattern.lines) {
                line.insert(line.begin() + static_cast<std::ptrdiff_t>(at), count, "");
            }
        }
        Edit edit = whole_layout();
        for (std::size_t old = 0; old < note_columns_.size(); ++old) {
            edit.tracks.push_back(moved(old, track, true));
        }
        note_columns_.insert(note_columns_.begin() + static_cast<std::ptrdiff_t>(track),
                             static_cast<std::uint8_t>(count));
        return edit;
    }

    [[nodiscard]] Edit delete_track() {
        if (note_columns_.size() == 1) {
            return change_cell();
        }
        const std::size_t track = draw(0, note_columns_.size() - 1);
        const auto at = static_cast<std::ptrdiff_t>(offset(track));
        const auto count = static_cast<std::ptrdiff_t>(note_columns_.at(track));
        for (PatternText& pattern : text_.patterns) {
            for (Line& line : pattern.lines) {
                line.erase(line.begin() + at, line.begin() + at + count);
            }
        }
        Edit edit = whole_layout();
        for (std::size_t old = 0; old < note_columns_.size(); ++old) {
            edit.tracks.push_back(old == track ? gone : moved(old, track, false));
        }
        note_columns_.erase(note_columns_.begin() + static_cast<std::ptrdiff_t>(track));
        return edit;
    }

    [[nodiscard]] Edit insert_slot() {
        if (sequence_.size() == max_slots) {
            return change_cell();
        }
        const std::size_t slot = draw(0, sequence_.size());
        Edit edit{.song = true};
        for (std::size_t old = 0; old < sequence_.size(); ++old) {
            edit.slots.push_back(moved(old, slot, true));
        }
        sequence_.insert(sequence_.begin() + static_cast<std::ptrdiff_t>(slot),
                         static_cast<std::uint16_t>(draw(0, pattern_count)));
        return edit;
    }

    [[nodiscard]] Edit delete_slot() {
        if (sequence_.size() == 1) {
            return change_cell();
        }
        const std::size_t slot = draw(0, sequence_.size() - 1);
        Edit edit{.song = true};
        for (std::size_t old = 0; old < sequence_.size(); ++old) {
            edit.slots.push_back(old == slot ? gone : moved(old, slot, false));
        }
        sequence_.erase(sequence_.begin() + static_cast<std::ptrdiff_t>(slot));
        return edit;
    }

    [[nodiscard]] Edit change_columns() {
        const std::size_t track = draw(0, note_columns_.size() - 1);
        const std::size_t before = note_columns_.at(track);
        const std::size_t after = draw(1, max_columns);
        const auto at = static_cast<std::ptrdiff_t>(offset(track) + std::min(before, after));
        for (PatternText& pattern : text_.patterns) {
            for (Line& line : pattern.lines) {
                if (after > before) {
                    line.insert(line.begin() + at, after - before, "");
                } else {
                    line.erase(line.begin() + at,
                               line.begin() + at + static_cast<std::ptrdiff_t>(before - after));
                }
            }
        }
        note_columns_.at(track) = static_cast<std::uint8_t>(after);
        return whole_layout();
    }

    [[nodiscard]] Edit change_timing() {
        text_.description.bpm100 = static_cast<std::uint32_t>(draw(6'000, 40'000));
        text_.description.lpb = static_cast<std::uint8_t>(draw(1, 8));
        return {.song = true};
    }

    [[nodiscard]] Edit change_instrument() {
        const std::size_t number = draw(1, instrument_count + 1);
        const auto instrument = std::ranges::find(text_.instruments, number,
                                                  &irama_test_songs::InstrumentValues::number);
        // An instrument is emptied a third of the time, and filled again the next.
        if (instrument != text_.instruments.end() && draw(0, 2) == 0) {
            text_.instruments.erase(instrument);
        } else if (instrument != text_.instruments.end()) {
            instrument->values = draw_values();
        } else {
            text_.instruments.push_back({.number = number, .values = draw_values()});
        }
        return {.instruments = {number}};
    }

    [[nodiscard]] Edit change_cell() {
        const std::size_t number = draw(0, pattern_count - 1);
        Line& line = text_.patterns.at(number).lines.at(draw(0, pattern_lines - 1));
        line.at(draw(0, line.size() - 1)) = draw_cell();
        return {.patterns = {number}};
    }

    std::mt19937_64 random_;
    SongText text_;
    std::vector<std::uint8_t> note_columns_{1, 2, 1};
    std::vector<std::uint16_t> sequence_{0, 1, 2, 1};
};

// Renders blocks of every length a host might ask for, the block size's edge included, until
// `finished`.
void render_until_finished(irama::Player& player, const std::atomic<bool>& finished) {
    constexpr std::array<std::size_t, 5> lengths{1, 7, 255, 256, 1'024};
    std::vector<float> out(2 * lengths.back());
    for (std::size_t block = 0; !finished.load(std::memory_order_acquire); ++block) {
        player.render(std::span{out}.first(2 * lengths.at(block % lengths.size())));
    }
}

// Sends a count of random edits' change sets, a few on their way at a time, so they land all
// through the playing, and takes every one back, freeing the parts it replaced.
void stream_edits(irama::Player& player, RandomSong& song, std::size_t edits,
                  const irama::Allocator& allocator) {
    constexpr std::size_t in_flight = 8;
    std::size_t sent = 0;
    std::size_t returned = 0;
    const auto take_back = [&player, &returned] {
        while (player.take_returned() != nullptr) {
            ++returned;
        }
    };
    for (std::size_t index = 0; index < edits; ++index) {
        const Edit edit = song.edit();
        auto changes = irama_test_songs::edit_change(song.text(), edit, allocator);
        REQUIRE(changes.has_value());
        while (sent - returned >= in_flight || !player.change(0, *changes)) {
            take_back();
            std::this_thread::yield();
        }
        ++sent;
        take_back();
    }
    while (returned < sent) {
        take_back();
        std::this_thread::yield();
    }
}

// Makes a player of the allocator, loads the song, plays it from slot 0, and takes back the change
// set that loaded it.
[[nodiscard]] irama::PlayerPtr start_player(RandomSong& song, const irama::Allocator& allocator) {
    auto player = irama::Player::create({.sample_rate = 48'000, .allocator = allocator});
    REQUIRE(player.has_value());
    auto loaded = irama_test_songs::song_change(song.text(), allocator);
    REQUIRE(loaded.has_value());
    REQUIRE((*player)->change(0, *loaded));
    REQUIRE((*player)->play(0, 0, 0, false));
    std::array<float, 2> first{};
    (*player)->render(first);
    REQUIRE((*player)->take_returned() != nullptr);
    return std::move(*player);
}

} // namespace

TEST_CASE("random change sets streamed against a rendering player apply and free on two threads",
          "[player]") {
    irama::test::CountingAllocator counting;
    const irama::Allocator allocator = counting.allocator();
    {
        RandomSong song{0x6c69'7665};
        const irama::PlayerPtr player = start_player(song, allocator);
        std::atomic<bool> finished = false;
        std::jthread audio{[&player, &finished] { render_until_finished(*player, finished); }};
        stream_edits(*player, song, 4'000, allocator);
        finished.store(true, std::memory_order_release);
        audio.join();
        CHECK(player->play_position().playing);
        CHECK(player->take_returned() == nullptr);
    }
    CHECK(counting.frees() == counting.allocations());
    CHECK(counting.mismatched_frees() == 0);
    CHECK(counting.live().empty());
}
