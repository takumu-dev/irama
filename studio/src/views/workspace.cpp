// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "views/workspace.hpp"

#include "app/song_editor.hpp"
#include "doc/undo_history.hpp"
#include "input/key_map.hpp"
#include "input/shortcut_table.hpp"
#include "views/about.hpp"
#include "views/audio_window.hpp"
#include "views/instrument_window.hpp"
#include "views/instruments_window.hpp"
#include "views/pattern_window.hpp"
#include "views/sequence_window.hpp"
#include "views/status_bar.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include <optional>
#include <string>
#include <string_view>

namespace irama_studio {
namespace {

// The share of the main window's width that the Sequence window takes on the left, the share of the
// rest that the column on the right takes beside the Pattern window, the share of that column's
// height that the Instruments window takes at its top, and the share of the rest that the
// Instrument window takes above the Audio window.
constexpr float sequence_share = 0.2F;
constexpr float right_share = 0.3F;
constexpr float instruments_share = 0.35F;
constexpr float instrument_share = 0.7F;

// Lays out the dock space with no saved layout: the Sequence window on the left, the Pattern window
// in the middle, and on the right the Instruments window above the Instrument window above the
// Audio window.
void build_default_layout(ImGuiID dock_space) {
    ImGui::DockBuilderRemoveNode(dock_space);
    ImGui::DockBuilderAddNode(dock_space, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dock_space, ImGui::GetMainViewport()->WorkSize);
    ImGuiID left = 0;
    ImGuiID rest = 0;
    ImGui::DockBuilderSplitNode(dock_space, ImGuiDir_Left, sequence_share, &left, &rest);
    ImGuiID middle = 0;
    ImGuiID right = 0;
    ImGui::DockBuilderSplitNode(rest, ImGuiDir_Right, right_share, &right, &middle);
    ImGuiID right_top = 0;
    ImGuiID right_rest = 0;
    ImGui::DockBuilderSplitNode(right, ImGuiDir_Up, instruments_share, &right_top, &right_rest);
    ImGuiID right_middle = 0;
    ImGuiID right_bottom = 0;
    ImGui::DockBuilderSplitNode(right_rest, ImGuiDir_Up, instrument_share, &right_middle,
                                &right_bottom);
    ImGui::DockBuilderDockWindow(pattern_window_title, middle);
    ImGui::DockBuilderDockWindow(sequence_window_title, left);
    ImGui::DockBuilderDockWindow(instruments_window_title, right_top);
    ImGui::DockBuilderDockWindow(instrument_window_title, right_middle);
    ImGui::DockBuilderDockWindow(audio_window_title, right_bottom);
    ImGui::DockBuilderFinish(dock_space);
}

// A menu entry for a shortcut, showing its name and its chords from the shortcut table, and
// returns whether the user chose it.
[[nodiscard]] bool shortcut_menu_item(ShortcutId id, bool enabled) {
    const Shortcut& shortcut = find_shortcut(id);
    const std::string name{shortcut.name};
    return ImGui::MenuItem(name.c_str(), chords_text(shortcut).c_str(), false, enabled);
}

// The Edit menu's entry for undo or redo, named after the step it would take, as in "Undo Set
// Cutoff", and returns whether the user chose it. Its ID stays the same whatever the step.
[[nodiscard]] bool step_menu_item(ShortcutId id, std::optional<std::string_view> step) {
    const Shortcut& shortcut = find_shortcut(id);
    std::string label{shortcut.name};
    if (step) {
        label += ' ';
        label += *step;
    }
    label += "###";
    label += shortcut.name;
    return ImGui::MenuItem(label.c_str(), chords_text(shortcut).c_str(), false, step.has_value());
}

// The Edit menu, and the shortcut the user chose from it, if any.
[[nodiscard]] std::optional<ShortcutId> draw_edit_menu(const UndoHistory& history) {
    std::optional<ShortcutId> chosen;
    if (ImGui::BeginMenu("Edit")) {
        if (step_menu_item(ShortcutId::undo, history.undo_name())) {
            chosen = ShortcutId::undo;
        }
        if (step_menu_item(ShortcutId::redo, history.redo_name())) {
            chosen = ShortcutId::redo;
        }
        ImGui::EndMenu();
    }
    return chosen;
}

} // namespace

Workspace::Workspace(int pattern_font_size) : pattern_(static_cast<float>(pattern_font_size)) {}

std::optional<ShortcutContext> Workspace::focus() const {
    if (pattern_.focused()) {
        return ShortcutContext::pattern;
    }
    if (sequence_.focused()) {
        return ShortcutContext::sequence;
    }
    return std::nullopt;
}

bool Workspace::draw(StatusBar& status, AudioEngine& engine, SongEditor& editor,
                     CurrentInstrument& current) {
    bool keep_running = true;
    chosen_shortcut_.reset();
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Quit")) {
                keep_running = false;
            }
            ImGui::EndMenu();
        }
        if (const std::optional<ShortcutId> chosen = draw_edit_menu(editor.history())) {
            chosen_shortcut_ = chosen;
        }
        draw_window_menus(engine, editor);
        if (ImGui::BeginMenu("Keyboard")) {
            if (shortcut_menu_item(ShortcutId::lower_octave, status.octave > min_octave)) {
                chosen_shortcut_ = ShortcutId::lower_octave;
            }
            if (shortcut_menu_item(ShortcutId::raise_octave, status.octave < max_octave)) {
                chosen_shortcut_ = ShortcutId::raise_octave;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("About")) {
                about_open_ = true;
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
    draw_status_bar(status);

    // The menu bar and the status bar have taken their space, so the layout fills what is left.
    const ImGuiID dock_space = ImGui::GetID("workspace");
    if (ImGui::DockBuilderGetNode(dock_space) == nullptr) {
        build_default_layout(dock_space);
    }
    ImGui::DockSpaceOverViewport(dock_space);

    sequence_.draw(sequence_open_, editor, engine, pattern_editor_);
    pattern_.draw(pattern_open_, editor.document(), pattern_editor_);
    instruments_.draw(instruments_open_, editor, engine, current);
    instrument_.draw(instrument_open_, editor, engine, current);
    draw_audio_window(audio_open_, audio_window_, engine);
    draw_about(about_open_);
    return keep_running;
}

void Workspace::draw_window_menus(AudioEngine& engine, SongEditor& editor) {
    if (ImGui::BeginMenu("Sequence")) {
        if (sequence_.draw_menu_items(editor, engine, pattern_editor_)) {
            sequence_open_ = true;
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem(sequence_window_title, nullptr, &sequence_open_);
        ImGui::MenuItem(pattern_window_title, nullptr, &pattern_open_);
        ImGui::MenuItem(instruments_window_title, nullptr, &instruments_open_);
        ImGui::MenuItem(instrument_window_title, nullptr, &instrument_open_);
        ImGui::MenuItem(audio_window_title, nullptr, &audio_open_);
        ImGui::EndMenu();
    }
}

} // namespace irama_studio
