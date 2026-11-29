// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "input/note_keys.hpp"

#include "input/key_map.hpp"
#include "input/note_message.hpp"
#include <irama/engine/base/assertion.hpp>
#include <irama/engine/base/narrow.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace irama_studio {
namespace {

[[nodiscard]] std::optional<std::size_t> key_index(int key, std::size_t count) {
    if (key < 0 || irama::narrow<std::size_t>(key) >= count) {
        return std::nullopt;
    }
    return irama::narrow<std::size_t>(key);
}

} // namespace

NoteKeys::NoteKeys(int octave) : octave_(clamp_octave(octave)) {}

void NoteKeys::set_octave(int octave) { octave_ = clamp_octave(octave); }

void NoteKeys::set_instrument(int instrument) {
    IRAMA_ASSERT(instrument >= 0x01 && instrument <= 0xFE, "an instrument number is 01 to FE");
    instrument_ = instrument;
}

std::optional<NoteMessage> NoteKeys::press(int key, bool repeat) {
    const std::optional index = key_index(key, key_count);
    if (repeat || !index || held_notes_.at(*index)) {
        return std::nullopt;
    }
    const std::optional note = note_for_key(key, octave_);
    if (!note) {
        return std::nullopt;
    }
    held_notes_.at(*index) = HeldNote{
        .note = irama::narrow<std::uint8_t>(*note),
        .instrument = irama::narrow<std::uint8_t>(instrument_),
    };
    return NoteMessage{
        .kind = NoteMessage::Kind::note_on,
        .note = *note,
        .velocity = key_velocity,
        .instrument = instrument_,
    };
}

std::optional<NoteMessage> NoteKeys::release(int key) {
    const std::optional index = key_index(key, key_count);
    if (!index) {
        return std::nullopt;
    }
    const std::optional<HeldNote> held = std::exchange(held_notes_.at(*index), std::nullopt);
    if (!held || std::ranges::contains(held_notes_, held)) {
        return std::nullopt;
    }
    return NoteMessage{
        .kind = NoteMessage::Kind::note_off,
        .note = held->note,
        .instrument = held->instrument,
    };
}

NoteMessage NoteKeys::release_all() {
    forget();
    return NoteMessage{.kind = NoteMessage::Kind::release_all};
}

void NoteKeys::forget() { held_notes_.fill(std::nullopt); }

} // namespace irama_studio
