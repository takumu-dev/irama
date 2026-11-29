// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "views/sequence_window.hpp"

#include "app/sequence_actions.hpp"
#include "app/song_editor.hpp"
#include "doc/document.hpp"
#include "doc/sequence_edits.hpp"
#include "input/shortcut_table.hpp"
#include "pattern/pattern_editor.hpp"
#include "ui/flags.hpp"
#include <irama/engine/base/narrow.hpp>

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace irama_studio {
namespace {

// The cursor colour, #59A6FF, as a fill under the current slot's row.
constexpr ImVec4 current_slot_color{0x59 / 255.0F, 0xA6 / 255.0F, 1.0F, 0.45F};
constexpr ImVec4 refusal_color{1.0F, 0.45F, 0.45F, 1.0F};
constexpr const char* slot_payload = "irama-slot";

constexpr std::array slot_actions{
    SlotAction::insert, SlotAction::repeat,  SlotAction::clone,
    SlotAction::remove, SlotAction::move_up, SlotAction::move_down,
};

enum class RowKind : std::uint8_t {
    // A section's header, or the field naming a new section.
    header,
    // Why a section name was refused, under its field.
    refusal,
    slot,
};

struct Row {
    RowKind kind = RowKind::slot;
    std::size_t slot = 0;
};

// The shortcut that runs an action, if it has one.
[[nodiscard]] std::optional<ShortcutId> action_shortcut(SlotAction action) {
    switch (action) {
    case SlotAction::insert:
        return ShortcutId::insert_slot;
    case SlotAction::remove:
        return ShortcutId::delete_slot;
    case SlotAction::move_up:
        return ShortcutId::move_slot_up;
    case SlotAction::move_down:
        return ShortcutId::move_slot_down;
    case SlotAction::repeat:
    case SlotAction::clone:
        return std::nullopt;
    }
    return std::nullopt;
}

[[nodiscard]] std::string chords_of(std::optional<ShortcutId> id) {
    return id ? chords_text(find_shortcut(*id)) : std::string{};
}

// A menu entry showing a shortcut's chords from the table, which returns whether it was chosen.
[[nodiscard]] bool menu_item(std::string_view name, std::optional<ShortcutId> id,
                             bool enabled = true) {
    const std::string label{name};
    const std::string chords = chords_of(id);
    return ImGui::MenuItem(label.c_str(), chords.empty() ? nullptr : chords.c_str(), false,
                           enabled);
}

[[nodiscard]] std::vector<Row> rows_of(const Sequence& sequence,
                                       std::optional<std::size_t> new_section,
                                       std::optional<std::size_t> refused) {
    std::vector<Row> rows;
    for (std::size_t slot = 0; slot < sequence.slots.size(); ++slot) {
        if (section_starting_on(sequence, slot) != nullptr || new_section == slot) {
            rows.push_back({.kind = RowKind::header, .slot = slot});
        }
        if (refused == slot) {
            rows.push_back({.kind = RowKind::refusal, .slot = slot});
        }
        rows.push_back({.kind = RowKind::slot, .slot = slot});
    }
    return rows;
}

// The number typed in a pattern number field, if it is one.
// The index of a slot's own row.
[[nodiscard]] int slot_row(const std::vector<Row>& rows, std::size_t slot) {
    const auto row = std::ranges::find_if(
        rows, [slot](const Row& r) { return r.kind == RowKind::slot && r.slot == slot; });
    return irama::narrow<int>(std::distance(rows.begin(), row));
}

[[nodiscard]] std::optional<std::size_t> parse_number(std::string_view digits) {
    if (digits.empty()) {
        return std::nullopt;
    }
    std::size_t number = 0;
    for (const char digit : digits) {
        if (digit < '0' || digit > '9') {
            return std::nullopt;
        }
        number = (number * 10) + static_cast<std::size_t>(digit - '0');
    }
    return number;
}

[[nodiscard]] int name_flags() {
    return combine_flags(ImGuiInputTextFlags_EnterReturnsTrue, ImGuiInputTextFlags_AutoSelectAll);
}

[[nodiscard]] int number_flags() {
    return combine_flags(ImGuiInputTextFlags_CharsDecimal, ImGuiInputTextFlags_AutoSelectAll);
}

[[nodiscard]] int row_flags() {
    return combine_flags(ImGuiSelectableFlags_AllowOverlap, ImGuiSelectableFlags_AllowDoubleClick);
}

// A row the full width of the window and as tall as a frame, which returns whether it was clicked.
[[nodiscard]] bool row_selectable(const char* label, bool selected) {
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2{0.0F, 0.5F});
    const bool clicked =
        ImGui::Selectable(label, selected, row_flags(), ImVec2{0.0F, ImGui::GetFrameHeight()});
    ImGui::PopStyleVar();
    return clicked;
}

// A button on the same line as the one before, unless it is the first or there is no room left
// for it there, and returns whether it was pressed.
[[nodiscard]] bool wrapped_button(const char* label, bool first) {
    if (!first) {
        const ImGuiStyle& style = ImGui::GetStyle();
        // The cursor is at the start of the line under the button before.
        const float edge = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        const float width = ImGui::CalcTextSize(label).x + (style.FramePadding.x * 2.0F);
        if (ImGui::GetItemRectMax().x + style.ItemSpacing.x + width <= edge) {
            ImGui::SameLine();
        }
    }
    return ImGui::Button(label);
}

// Draws a slot's pattern number field between buttons that step it, and edits it.
void draw_pattern_field(std::size_t slot, SongEditor& editor, AudioEngine& engine,
                        PatternEditor& pattern) {
    const Document& document = editor.document();
    const std::size_t number = document.sequence().slots.at(slot);
    const std::optional<std::size_t> previous = previous_pattern(document, number);
    const std::optional<std::size_t> next = next_pattern(document, number);
    std::optional<std::size_t> chosen;

    const ImVec2 square{ImGui::GetFrameHeight(), ImGui::GetFrameHeight()};
    ImGui::BeginDisabled(!previous);
    if (ImGui::Button("-", square)) {
        chosen = previous;
    }
    ImGui::EndDisabled();
    ImGui::SameLine(0.0F, 0.0F);

    std::array<char, 8> text{};
    std::snprintf(text.data(), text.size(), "%03zu", number);
    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::SetNextItemWidth(ImGui::CalcTextSize("0000").x + (style.FramePadding.x * 2.0F));
    ImGui::InputText("##pattern", text.data(), 4, number_flags());
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        chosen = parse_number(text.data());
    }
    ImGui::SameLine(0.0F, 0.0F);

    ImGui::BeginDisabled(!next);
    if (ImGui::Button("+", square)) {
        chosen = next;
    }
    ImGui::EndDisabled();

    if (chosen && *chosen != number) {
        if (slot != pattern.slot()) {
            pattern.set_slot(slot, editor.document());
        }
        apply_at_current_slot(set_slot_pattern(slot, *chosen), editor, engine, pattern);
    }
}

} // namespace

void SequenceWindow::draw(bool& open, SongEditor& editor, AudioEngine& engine,
                          PatternEditor& pattern) {
    focused_ = false;
    if (!open) {
        return;
    }
    if (ImGui::Begin(sequence_window_title, &open)) {
        focused_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        pattern.fit(editor.document());
        draw_actions(editor, engine, pattern);
        draw_rows(editor, engine, pattern);
    }
    ImGui::End();
}

bool SequenceWindow::draw_menu_items(SongEditor& editor, AudioEngine& engine,
                                     PatternEditor& pattern) {
    if (menu_item(find_shortcut(ShortcutId::previous_slot).name, ShortcutId::previous_slot,
                  pattern.slot() > 0)) {
        step_slot(pattern, editor.document(), false);
    }
    if (menu_item(find_shortcut(ShortcutId::next_slot).name, ShortcutId::next_slot,
                  pattern.slot() + 1 < editor.document().sequence().slots.size())) {
        step_slot(pattern, editor.document(), true);
    }
    ImGui::Separator();
    for (const SlotAction action : slot_actions) {
        if (menu_item(slot_action_name(action), action_shortcut(action),
                      slot_action_enabled(action, editor.document(), pattern))) {
            run_slot_action(action, editor, engine, pattern);
        }
    }
    ImGui::Separator();
    if (menu_item("Delete unused patterns", std::nullopt)) {
        apply_at_current_slot(delete_unused_patterns(), editor, engine, pattern);
    }
    ImGui::Separator();
    const std::size_t slot = pattern.slot();
    if (menu_item("Add section", std::nullopt,
                  section_starting_on(editor.document().sequence(), slot) == nullptr)) {
        start_naming(slot, {}, false);
        return true;
    }
    return false;
}

void SequenceWindow::draw_actions(SongEditor& editor, AudioEngine& engine, PatternEditor& pattern) {
    for (const SlotAction action : slot_actions) {
        const std::string label{slot_action_name(action)};
        ImGui::BeginDisabled(!slot_action_enabled(action, editor.document(), pattern));
        if (wrapped_button(label.c_str(), action == slot_actions.front())) {
            run_slot_action(action, editor, engine, pattern);
        }
        if (const std::string chords = chords_of(action_shortcut(action)); !chords.empty()) {
            ImGui::SetItemTooltip("%s", chords.c_str());
        }
        ImGui::EndDisabled();
    }
    if (wrapped_button("Delete unused", false)) {
        apply_at_current_slot(delete_unused_patterns(), editor, engine, pattern);
    }
    ImGui::SetItemTooltip("Delete unused patterns");
    const std::size_t slot = pattern.slot();
    ImGui::BeginDisabled(section_starting_on(editor.document().sequence(), slot) != nullptr);
    if (wrapped_button("Add section", false)) {
        start_naming(slot, {}, false);
    }
    ImGui::EndDisabled();
}

void SequenceWindow::draw_rows(SongEditor& editor, AudioEngine& engine, PatternEditor& pattern) {
    const Sequence& sequence = editor.document().sequence();
    // A field naming a section on a slot that no longer exists, after an undo, closes.
    if (naming_ && naming_->slot >= sequence.slots.size()) {
        naming_.reset();
    }
    const std::vector<Row> rows = rows_of(sequence, new_section_slot(), refusal_slot());

    const std::size_t current = pattern.slot();
    const bool scroll_to_current = shown_slot_ != current;
    shown_slot_ = current;
    if (!ImGui::BeginChild("slots")) {
        ImGui::EndChild();
        return;
    }
    ImGuiListClipper clipper;
    clipper.Begin(irama::narrow<int>(rows.size()), ImGui::GetFrameHeightWithSpacing());
    if (scroll_to_current) {
        clipper.IncludeItemByIndex(slot_row(rows, current));
    }
    // A row that edits the sequence, or opens or closes a name field, changes what the rows were
    // laid out for, so the rows after it wait for the next frame.
    const Sequence drawn = sequence;
    const std::optional<std::size_t> drawn_naming = naming_slot();
    while (clipper.Step()) {
        for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index) {
            if (editor.document().sequence() != drawn || naming_slot() != drawn_naming) {
                ImGui::Dummy(ImVec2{0.0F, ImGui::GetFrameHeight()});
                continue;
            }
            const Row& row = rows.at(irama::narrow<std::size_t>(index));
            ImGui::PushID(index);
            switch (row.kind) {
            case RowKind::header:
                draw_header(row.slot, editor, engine, pattern);
                break;
            case RowKind::refusal:
                if (naming_) {
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextColored(refusal_color, "%s", naming_->refusal.c_str());
                }
                break;
            case RowKind::slot:
                draw_slot(row.slot, editor, engine, pattern);
                if (scroll_to_current && row.slot == current) {
                    ImGui::ScrollToItem(ImGuiScrollFlags_KeepVisibleEdgeY);
                }
                break;
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

void SequenceWindow::draw_header(std::size_t slot, SongEditor& editor, AudioEngine& engine,
                                 PatternEditor& pattern) {
    if (naming_ && naming_->slot == slot) {
        draw_name_field(*naming_, editor, engine, pattern);
        return;
    }
    const Section* section = section_starting_on(editor.document().sequence(), slot);
    if (section == nullptr) {
        return;
    }
    // Copied, since an edit from the header's menu may remove the section.
    const std::string name = section->name;
    static_cast<void>(row_selectable(name.c_str(), false));
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        start_naming(slot, name, true);
    }
    if (ImGui::BeginPopupContextItem("section")) {
        if (ImGui::MenuItem("Rename section")) {
            start_naming(slot, name, true);
        }
        if (ImGui::MenuItem("Remove section")) {
            apply_at_current_slot(remove_section(slot), editor, engine, pattern);
        }
        ImGui::EndPopup();
    }
}

void SequenceWindow::draw_name_field(NameField& field, SongEditor& editor, AudioEngine& engine,
                                     PatternEditor& pattern) {
    if (field.focus) {
        ImGui::SetKeyboardFocusHere();
        field.focus = false;
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    const char* hint = field.renaming ? "Section name" : "New section name";
    if (ImGui::InputTextWithHint("##name", hint, field.text.data(), field.text.size(),
                                 name_flags())) {
        std::string name{field.text.data()};
        const bool made = field.renaming
                              ? apply_at_current_slot(rename_section(field.slot, std::move(name)),
                                                      editor, engine, pattern)
                              : apply_at_current_slot(add_section(field.slot, std::move(name)),
                                                      editor, engine, pattern);
        if (made) {
            naming_.reset();
        } else {
            // Enter has let go of the field, which stays open with the reason under it.
            field.refusal = editor.refusal();
            field.focus = true;
        }
        return;
    }
    // Escape, or a click anywhere else, leaves the section as it was.
    if (ImGui::IsItemDeactivated()) {
        naming_.reset();
    }
}

void SequenceWindow::draw_slot(std::size_t slot, SongEditor& editor, AudioEngine& engine,
                               PatternEditor& pattern) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float pattern_x = ImGui::CalcTextSize("0000").x + (style.ItemSpacing.x * 2.0F);
    const float lines_x = pattern_x + (ImGui::GetFrameHeight() * 2.0F) +
                          ImGui::CalcTextSize("0000").x + (style.FramePadding.x * 2.0F) +
                          (style.ItemSpacing.x * 2.0F);

    std::array<char, 8> position{};
    std::snprintf(position.data(), position.size(), "%03zu", slot);
    ImGui::PushStyleColor(ImGuiCol_Header, current_slot_color);
    // A click on the current slot keeps the pattern editor's selection, which another slot clears.
    const bool chosen = row_selectable(position.data(), slot == pattern.slot());
    ImGui::PopStyleColor();
    if ((chosen || ImGui::IsItemClicked(ImGuiMouseButton_Right)) && slot != pattern.slot()) {
        pattern.set_slot(slot, editor.document());
    }
    if (ImGui::BeginDragDropSource()) {
        ImGui::SetDragDropPayload(slot_payload, &slot, sizeof slot);
        ImGui::Text("Slot %03zu", slot);
        ImGui::EndDragDropSource();
    }
    std::optional<std::size_t> dropped;
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(slot_payload)) {
            std::size_t from = 0;
            std::memcpy(&from, payload->Data, sizeof from);
            dropped = from;
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::BeginPopupContextItem("slot")) {
        draw_menu_items(editor, engine, pattern);
        ImGui::EndPopup();
    }

    ImGui::SameLine(pattern_x);
    draw_pattern_field(slot, editor, engine, pattern);
    ImGui::SameLine(lines_x);
    const std::size_t number = editor.document().sequence().slots.at(slot);
    if (const std::optional<Pattern>& contents = editor.document().pattern(number)) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%zu", contents->head.lines);
    }

    if (dropped && *dropped != slot) {
        drag_slot(*dropped, slot, editor, engine, pattern);
    }
}

std::optional<std::size_t> SequenceWindow::new_section_slot() const {
    if (!naming_ || naming_->renaming) {
        return std::nullopt;
    }
    return naming_->slot;
}

std::optional<std::size_t> SequenceWindow::refusal_slot() const {
    if (!naming_ || naming_->refusal.empty()) {
        return std::nullopt;
    }
    return naming_->slot;
}

std::optional<std::size_t> SequenceWindow::naming_slot() const {
    if (!naming_) {
        return std::nullopt;
    }
    return naming_->slot;
}

void SequenceWindow::start_naming(std::size_t slot, const std::string& name, bool renaming) {
    NameField field{.slot = slot, .renaming = renaming};
    const std::size_t length = std::min(name.size(), field.text.size() - 1);
    std::ranges::copy_n(name.begin(), irama::narrow<std::ptrdiff_t>(length), field.text.begin());
    naming_ = field;
}

} // namespace irama_studio
