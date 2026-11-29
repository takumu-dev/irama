// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <span>

struct ImFont;

namespace irama_studio {

/// Inter Regular, the UI font, as the bytes of its TTF file, which the build compiles in.
[[nodiscard]] std::span<const unsigned char> inter_regular_ttf();

/// JetBrains Mono Medium, the pattern grid's font, as the bytes of its TTF file, which the build
/// compiles in.
[[nodiscard]] std::span<const unsigned char> jetbrains_mono_medium_ttf();

/// Loads Studio's fonts into the current ImGui context: the UI font as its default font, at `size`
/// logical pixels, and the pattern grid's font beside it.
void load_fonts(float size);

/// \return The pattern grid's font in the current ImGui context, which `load_fonts()` loaded.
[[nodiscard]] ImFont* pattern_font();

} // namespace irama_studio
