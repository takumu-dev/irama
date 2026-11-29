// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "views/instruments_window.hpp"

#include "app/current_instrument.hpp"
#include "app/song_editor.hpp"
#include "doc/document.hpp"
#include "doc/edits.hpp"
#include "ui/flags.hpp"
#include <irama/engine/base/narrow.hpp>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>

#include <cfloat>
#include <cstddef>
#include <format>
#include <optional>
#include <string>

namespace irama_studio {
namespace {

// A row shows the number alone for an empty number or an empty name. The part after ### keeps the
// row's ID the same whatever it shows.
[[nodiscard]] std::string row_label(std::size_t number,
                                    const std::optional<Instrument>& instrument) {
    if (!instrument || instrument->name.empty()) {
        return std::format("{:02X}###row", number);
    }
    return std::format("{:02X} {}###row", number, instrument->name);
}

[[nodiscard]] int row_index(std::size_t number) {
    return irama::narrow<int>(number - Document::first_instrument);
}

// Draws New, Clone and Delete, each disabled while it has nothing to act on.
void draw_actions(SongEditor& editor, AudioEngine& engine, CurrentInstrument& current) {
    const Document& document = editor.document();
    ImGui::BeginDisabled(!CurrentInstrument::can_add(document));
    if (ImGui::Button("New")) {
        current.add(editor, engine);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!current.can_clone(document));
    if (ImGui::Button("Clone")) {
        current.clone(editor, engine);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!current.can_delete(document));
    if (ImGui::Button("Delete")) {
        current.remove(editor, engine);
    }
    ImGui::EndDisabled();
}

} // namespace

void InstrumentsWindow::draw(bool& open, SongEditor& editor, AudioEngine& engine,
                             CurrentInstrument& current) {
    if (!open) {
        return;
    }
    if (ImGui::Begin(instruments_window_title, &open)) {
        draw_actions(editor, engine, current);
        if (ImGui::BeginChild("list")) {
            const bool moved = shown_ != current.number();
            ImGuiListClipper clipper;
            clipper.Begin(irama::narrow<int>(Document::instrument_count));
            // The row being renamed keeps its field, and the current row is drawn once it moves,
            // so that the list can scroll to it.
            if (renaming_) {
                clipper.IncludeItemByIndex(row_index(*renaming_));
            }
            if (moved) {
                clipper.IncludeItemByIndex(row_index(current.number()));
            }
            while (clipper.Step()) {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                    const std::size_t number =
                        Document::first_instrument + irama::narrow<std::size_t>(row);
                    draw_row(number, editor, engine, current);
                    if (moved && number == current.number()) {
                        ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
                    }
                }
            }
            shown_ = current.number();
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void InstrumentsWindow::draw_row(std::size_t number, SongEditor& editor, AudioEngine& engine,
                                 CurrentInstrument& current) {
    ImGui::PushID(row_index(number));
    if (renaming_ == number) {
        draw_renaming(number, editor, engine);
        ImGui::PopID();
        return;
    }
    const std::optional<Instrument>& instrument = editor.document().instrument(number);
    if (!instrument) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    }
    if (ImGui::Selectable(row_label(number, instrument).c_str(), number == current.number(),
                          ImGuiSelectableFlags_AllowDoubleClick)) {
        current.choose(number);
        if (instrument && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            renaming_ = number;
            name_ = instrument->name;
            focus_name_ = true;
        }
    }
    if (!instrument) {
        ImGui::PopStyleColor();
    }
    ImGui::PopID();
}

void InstrumentsWindow::draw_renaming(std::size_t number, SongEditor& editor, AudioEngine& engine) {
    if (focus_name_) {
        ImGui::SetKeyboardFocusHere();
        focus_name_ = false;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    const int flags =
        combine_flags(ImGuiInputTextFlags_EnterReturnsTrue, ImGuiInputTextFlags_AutoSelectAll);
    const bool entered = ImGui::InputText("##name", &name_, flags);
    // Enter, or a click elsewhere after typing, commits the name. Escape puts back the name the
    // field started with, which changes nothing.
    if (entered || ImGui::IsItemDeactivatedAfterEdit()) {
        editor.apply(rename_instrument(number, name_), engine);
    }
    if (entered || ImGui::IsItemDeactivated()) {
        renaming_.reset();
    }
}

} // namespace irama_studio
