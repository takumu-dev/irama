// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/fonts.hpp"

#include <irama/engine/base/assertion.hpp>
#include <irama/engine/base/narrow.hpp>

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <span>
#include <string_view>

namespace irama_studio {
namespace {

// The name the pattern grid's font goes by in the atlas, where pattern_font() finds it.
constexpr std::string_view pattern_font_name = "JetBrains Mono Medium";

// Adds a font from bytes that live as long as the program, so the atlas reads them in place and
// never frees them.
void add_font(std::span<const unsigned char> ttf, float size, std::string_view name) {
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    const std::size_t length = std::min(name.size(), std::size(config.Name) - 1);
    std::ranges::copy(name.substr(0, length), std::begin(config.Name));
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): ImGui only reads data it doesn't own
    void* const data = const_cast<unsigned char*>(ttf.data());
    ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data, irama::narrow<int>(ttf.size()), size, &config);
}

} // namespace

void load_fonts(float size) {
    add_font(inter_regular_ttf(), size, "Inter Regular");
    add_font(jetbrains_mono_medium_ttf(), size, pattern_font_name);
}

ImFont* pattern_font() {
    for (ImFont* const font : ImGui::GetIO().Fonts->Fonts) {
        if (font->GetDebugName() == pattern_font_name) {
            return font;
        }
    }
    IRAMA_ASSERT(false, "load_fonts() loads the pattern grid's font");
    return nullptr;
}

} // namespace irama_studio
