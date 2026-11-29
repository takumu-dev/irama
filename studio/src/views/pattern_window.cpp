// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "views/pattern_window.hpp"

#include "doc/document.hpp"
#include "doc/undo_history.hpp"
#include "pattern/grid_fields.hpp"
#include "pattern/grid_layout.hpp"
#include "pattern/pattern_editor.hpp"
#include "ui/flags.hpp"
#include "ui/fonts.hpp"
#include <irama/engine/base/narrow.hpp>

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace irama_studio {
namespace {

constexpr ImU32 grid_background = IM_COL32(0x1A, 0x1B, 0x1D, 0xFF);
constexpr ImU32 cursor_color = IM_COL32(0x59, 0xA6, 0xFF, 0xFF);
constexpr ImU32 cursor_fill = IM_COL32(0x59, 0xA6, 0xFF, 0x70);
constexpr ImU32 selection_fill = IM_COL32(0x59, 0xA6, 0xFF, 0x38);
constexpr ImU32 selection_outline = IM_COL32(0x59, 0xA6, 0xFF, 0xE6);
constexpr ImU32 cursor_line_band = IM_COL32(0x8C, 0xB3, 0xFF, 0x12);
constexpr ImU32 beat_band = IM_COL32(0xFF, 0xFF, 0xFF, 0x08);
constexpr ImU32 bar_band = IM_COL32(0xFF, 0xFF, 0xFF, 0x0F);
constexpr ImU32 field_box = IM_COL32(0xFF, 0xFF, 0xFF, 0x0F);
constexpr ImU32 column_line = IM_COL32(0xFF, 0xFF, 0xFF, 0x10);
constexpr ImU32 track_name_color = IM_COL32(0xFA, 0xFA, 0xFC, 0xFF);
constexpr ImU32 column_label_color = IM_COL32(0xF0, 0xF0, 0xF5, 0xAA);
constexpr ImU32 bar_number_color = IM_COL32(0xE6, 0xE6, 0xEB, 0xE6);
constexpr ImU32 beat_number_color = IM_COL32(0xBE, 0xBE, 0xC8, 0xBE);
constexpr ImU32 line_number_color = IM_COL32(0x82, 0x82, 0x8C, 0x96);
constexpr ImU32 corner_number_color = IM_COL32(0x96, 0x96, 0xA0, 0xC8);

// Each field's text colour, the same in every track, in the order of FieldKind.
constexpr std::array field_colors{
    IM_COL32(0xEB, 0xEB, 0xF0, 0xFF), IM_COL32(0xF2, 0xC7, 0x6E, 0xFF),
    IM_COL32(0x80, 0xD4, 0x80, 0xFF), IM_COL32(0xC7, 0x91, 0xEB, 0xFF),
    IM_COL32(0x6B, 0xC4, 0xE0, 0xFF), IM_COL32(0xF7, 0x8C, 0x6B, 0xFF),
    IM_COL32(0xF7, 0xB3, 0x8C, 0xFF),
};

// The track colours, by position, repeated past the tenth track.
constexpr std::array track_colors{
    IM_COL32(222, 92, 92, 255),   IM_COL32(230, 150, 70, 255),  IM_COL32(214, 196, 80, 255),
    IM_COL32(120, 200, 100, 255), IM_COL32(80, 196, 170, 255),  IM_COL32(90, 160, 230, 255),
    IM_COL32(140, 120, 230, 255), IM_COL32(200, 110, 210, 255), IM_COL32(230, 110, 160, 255),
    IM_COL32(160, 160, 170, 255),
};

// How much of a track's colour its lines take, and its header, and the cursor track's header.
constexpr float track_tint = 0.07F;
constexpr float header_tint = 0.38F;
constexpr float cursor_header_tint = 0.55F;
// How much darker than the grid the line numbers and the header are behind their text.
constexpr float numbers_shade = 0.25F;
constexpr float header_shade = 0.3F;
// The column labels' size, as a share of the grid font's.
constexpr float label_scale = 0.8F;
// The line numbers' width beside their three digits, and the space left of them, in characters.
constexpr float numbers_margin = 1.5F;
constexpr float numbers_indent = 0.75F;
constexpr float corner_indent = 0.5F;
// Space the header leaves around its rows, and inside each track's block, in pixels.
constexpr float header_space = 8.0F;
constexpr float header_inset = 4.0F;
constexpr float name_inset = 6.0F;
constexpr float header_rounding = 3.0F;
constexpr float cursor_rounding = 2.0F;
constexpr float selection_thickness = 1.5F;
// How many characters a notch of the sideways wheel scrolls.
constexpr float wheel_chars = 6.0F;

[[nodiscard]] ImU32 blend(ImU32 from, ImU32 to, float amount) {
    const ImVec4 a = ImGui::ColorConvertU32ToFloat4(from);
    const ImVec4 b = ImGui::ColorConvertU32ToFloat4(to);
    return ImGui::ColorConvertFloat4ToU32(ImVec4{a.x + ((b.x - a.x) * amount),
                                                 a.y + ((b.y - a.y) * amount),
                                                 a.z + ((b.z - a.z) * amount), 1.0F});
}

[[nodiscard]] ImU32 with_alpha(ImU32 color, float alpha) {
    ImVec4 value = ImGui::ColorConvertU32ToFloat4(color);
    value.w = alpha;
    return ImGui::ColorConvertFloat4ToU32(value);
}

[[nodiscard]] ImU32 track_color(std::size_t track) {
    return track_colors.at(track % track_colors.size());
}

// A line number, or a pattern number, as its three decimal digits.
struct Number {
    std::array<char, 8> chars{};
    std::size_t size = 0;

    explicit Number(std::size_t value)
        : size(irama::narrow<std::size_t>(
              std::format_to_n(chars.data(), std::ssize(chars), "{:03}", value).size)) {}

    [[nodiscard]] std::string_view text() const { return {chars.data(), size}; }
};

// Draws text from a view of its characters.
void add_text(ImDrawList& draw_list, ImFont* font, float size, ImVec2 position, ImU32 color,
              std::string_view text) {
    draw_list.AddText(font, size, position, color, std::to_address(text.begin()),
                      std::to_address(text.end()));
}

// Where the grid is on the screen this frame, and what it draws with.
struct GridFrame {
    ImDrawList* draw_list = nullptr;
    const GridLayout* layout = nullptr;
    ImFont* font = nullptr;
    float font_size = 0.0F;
    ImFont* ui_font = nullptr;
    float ui_font_size = 0.0F;
    // The part of the grid's child window that can be seen.
    ImVec2 view_min{};
    ImVec2 view_max{};
    // Where the top of line 0 is at the first track's left edge.
    float origin_x = 0.0F;
    float origin_y = 0.0F;
    float numbers_width = 0.0F;
    float header_height = 0.0F;
    // How far a line's text sits below the line's top.
    float text_y = 0.0F;

    [[nodiscard]] float line_y(std::size_t line) const {
        return origin_y + (static_cast<float>(line) * layout->line_height());
    }

    // The fields whose boxes the view can show some of, as a range of layout->fields().
    [[nodiscard]] std::span<const FieldBox> visible_fields() const {
        const std::vector<FieldBox>& fields = layout->fields();
        const float left = view_min.x + numbers_width - origin_x;
        const float right = view_max.x - origin_x;
        const auto first = std::ranges::partition_point(fields, [left](const FieldBox& box) {
            return box.x + box.width + GridLayout::box_margin < left;
        });
        const auto last = std::ranges::partition_point(fields, [right](const FieldBox& box) {
            return box.x - GridLayout::box_margin <= right;
        });
        return first < last ? std::span{first, last} : std::span<const FieldBox>{};
    }
};

// The tints of the tracks and the lines between columns, down every line in view.
void draw_tracks(const GridFrame& frame, std::size_t lines) {
    const GridLayout& layout = *frame.layout;
    const float top = std::max(frame.view_min.y, frame.origin_y);
    const float bottom = std::min(frame.view_max.y, frame.line_y(lines));
    std::size_t tracks = 0;
    if (!layout.fields().empty()) {
        tracks = layout.fields().back().track + 1;
    }
    for (std::size_t track = 0; track < tracks; ++track) {
        const float left = frame.origin_x + layout.track_x(track);
        const float right = left + layout.track_width(track);
        if (right >= frame.view_min.x && left <= frame.view_max.x) {
            frame.draw_list->AddRectFilled({left, top}, {right, bottom},
                                           with_alpha(track_color(track), track_tint));
        }
    }
    const std::vector<FieldBox>& fields = layout.fields();
    for (std::size_t i = 1; i < fields.size(); ++i) {
        const FieldBox& box = fields.at(i);
        if (box.field == 0 && box.column > 0) {
            const FieldBox& before = fields.at(i - 1);
            const float x = frame.origin_x + std::floor((before.x + before.width + box.x) * 0.5F);
            frame.draw_list->AddLine({x, top}, {x, bottom}, column_line);
        }
    }
}

// One line of the grid: its highlight, the cursor's band, its part of the selection, and its
// fields.
void draw_line(const GridFrame& frame, const Document& document, const Pattern& pattern,
               std::size_t line, const PatternEditor& editor) {
    const GridLayout& layout = *frame.layout;
    ImDrawList& draw_list = *frame.draw_list;
    const float top = frame.line_y(line);
    const float bottom = top + layout.line_height();
    const float left = frame.origin_x;
    const float right = frame.origin_x + layout.width();
    const Timing& timing = document.info().timing;
    const std::size_t bar = std::size_t{timing.lpb} * timing.beats_per_bar;
    if (line % bar == 0) {
        draw_list.AddRectFilled({left, top}, {right, bottom}, bar_band);
    } else if (line % timing.lpb == 0) {
        draw_list.AddRectFilled({left, top}, {right, bottom}, beat_band);
    }
    if (line == editor.cursor().position.line) {
        draw_list.AddRectFilled({left, top}, {right, bottom}, cursor_line_band);
    }
    if (const std::optional selection = editor.selection();
        selection && line >= selection->first.line && line <= selection->last.line) {
        const FieldBox& first = layout.fields().at(layout.field_index(selection->first));
        const FieldBox& last = layout.fields().at(layout.field_index(selection->last));
        const ImVec2 a{frame.origin_x + first.x - GridLayout::box_margin, top};
        const ImVec2 b{frame.origin_x + last.x + last.width + GridLayout::box_margin, bottom};
        draw_list.AddRectFilled(a, b, selection_fill);
        draw_list.AddLine({a.x, a.y}, {a.x, b.y}, selection_outline, selection_thickness);
        draw_list.AddLine({b.x, a.y}, {b.x, b.y}, selection_outline, selection_thickness);
        if (line == selection->first.line) {
            draw_list.AddLine({a.x, a.y}, {b.x, a.y}, selection_outline, selection_thickness);
        }
        if (line == selection->last.line) {
            draw_list.AddLine({a.x, b.y - 1.0F}, {b.x, b.y - 1.0F}, selection_outline,
                              selection_thickness);
        }
    }
    const std::vector<Track>& tracks = document.tracks();
    for (const FieldBox& box : frame.visible_fields()) {
        const float x = frame.origin_x + box.x;
        draw_list.AddRect({x - GridLayout::box_margin, top},
                          {x + box.width + GridLayout::box_margin, bottom}, field_box);
        const GridPosition position{
            .line = line,
            .track = box.track,
            .column = box.column,
            .field = box.field,
        };
        const FieldText text =
            field_text(pattern.blocks.at(box.track), tracks.at(box.track), position);
        if (text.size > 0) {
            add_text(draw_list, frame.font, frame.font_size, {x, top + frame.text_y},
                     field_colors.at(static_cast<std::size_t>(box.kind)), text.text());
        }
    }
}

// The cursor's box, over the digit or note it is on.
void draw_cursor(const GridFrame& frame, const PatternEditor& editor) {
    const GridLayout& layout = *frame.layout;
    const GridPoint& cursor = editor.cursor();
    const FieldBox& box = layout.fields().at(layout.field_index(cursor.position));
    float left = frame.origin_x + box.x;
    float right = left + box.width;
    if (digit_count(box.kind) > 1) {
        left += static_cast<float>(cursor.digit) * layout.char_width();
        right = left + layout.char_width();
    }
    const float top = frame.line_y(cursor.position.line);
    const ImVec2 a{left - 1.0F, top};
    const ImVec2 b{right + 1.0F, top + layout.line_height()};
    frame.draw_list->AddRectFilled(a, b, cursor_fill, cursor_rounding);
    frame.draw_list->AddRect(a, b, cursor_color, cursor_rounding);
}

// The line numbers down the left of the view, which stay put while the grid scrolls sideways.
void draw_line_numbers(const GridFrame& frame, const Document& document, std::size_t lines,
                       std::size_t cursor_line) {
    const GridLayout& layout = *frame.layout;
    const float left = frame.view_min.x;
    frame.draw_list->AddRectFilled(frame.view_min,
                                   {frame.view_min.x + frame.numbers_width, frame.view_max.y},
                                   blend(grid_background, IM_COL32_BLACK, numbers_shade));
    const float first = std::floor((frame.view_min.y - frame.origin_y) / layout.line_height());
    const float last = std::floor((frame.view_max.y - frame.origin_y) / layout.line_height());
    const auto first_line = irama::narrow<std::size_t>(std::max(0, static_cast<int>(first)));
    const auto end_line = irama::narrow<std::size_t>(
        std::clamp(static_cast<int>(last) + 1, 0, irama::narrow<int>(lines)));
    const Timing& timing = document.info().timing;
    const std::size_t bar = std::size_t{timing.lpb} * timing.beats_per_bar;
    for (std::size_t line = first_line; line < end_line; ++line) {
        ImU32 color = line_number_color;
        if (line == cursor_line) {
            color = cursor_color;
        } else if (line % bar == 0) {
            color = bar_number_color;
        } else if (line % timing.lpb == 0) {
            color = beat_number_color;
        }
        const float x = left + std::floor(layout.char_width() * numbers_indent);
        add_text(*frame.draw_list, frame.font, frame.font_size,
                 {x, frame.line_y(line) + frame.text_y}, color, Number{line}.text());
    }
}

// The header above each track, which stays put while the lines scroll, and the pattern number in
// the corner above the line numbers.
void draw_header(const GridFrame& frame, const std::vector<Track>& tracks, std::size_t pattern,
                 std::size_t cursor_track) {
    const GridLayout& layout = *frame.layout;
    ImDrawList& draw_list = *frame.draw_list;
    const float top = frame.view_min.y;
    const float bottom = top + frame.header_height;
    const ImU32 shade = blend(grid_background, IM_COL32_BLACK, header_shade);
    draw_list.AddRectFilled({frame.view_min.x, top}, {frame.view_max.x, bottom}, shade);
    draw_list.PushClipRect({frame.view_min.x + frame.numbers_width, top},
                           {frame.view_max.x, bottom}, true);
    const float line_size = layout.line_height();
    const float name_y = top + header_inset + std::floor((line_size - frame.ui_font_size) * 0.5F);
    const float label_size = frame.font_size * label_scale;
    const float label_y =
        top + header_inset + line_size + std::floor((line_size - label_size) * 0.5F);
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const float left = frame.origin_x + layout.track_x(track);
        const float right = left + layout.track_width(track);
        if (right < frame.view_min.x || left > frame.view_max.x) {
            continue;
        }
        const float tint = track == cursor_track ? cursor_header_tint : header_tint;
        draw_list.AddRectFilled({left, top + 2.0F}, {right, bottom - 1.0F},
                                blend(grid_background, track_color(track), tint), header_rounding);
        // A name too long for its track is clipped at the track's edge.
        draw_list.PushClipRect({left, top}, {right - 1.0F, bottom}, true);
        add_text(draw_list, frame.ui_font, frame.ui_font_size, {left + name_inset, name_y},
                 track_name_color, tracks.at(track).name);
        draw_list.PopClipRect();
    }
    for (const FieldBox& box : frame.visible_fields()) {
        std::string_view label;
        switch (box.kind) {
        case FieldKind::note:
            label = "N";
            break;
        case FieldKind::instrument:
            label = "I";
            break;
        case FieldKind::volume:
            label = "V";
            break;
        case FieldKind::pan:
            label = "P";
            break;
        case FieldKind::delay:
            label = "D";
            break;
        case FieldKind::effect_command:
            label = "FX";
            break;
        case FieldKind::effect_value:
            break;
        }
        if (!label.empty()) {
            add_text(draw_list, frame.font, label_size, {frame.origin_x + box.x, label_y},
                     column_label_color, label);
        }
    }
    draw_list.PopClipRect();
    draw_list.AddRectFilled({frame.view_min.x, top},
                            {frame.view_min.x + frame.numbers_width, bottom}, shade);
    add_text(draw_list, frame.font, frame.font_size,
             {frame.view_min.x + std::floor(layout.char_width() * corner_indent),
              top + header_inset + frame.text_y},
             corner_number_color, Number{pattern}.text());
}

// The mouse over the grid: a click places the cursor, a drag selects, and the wheel moves the
// cursor.
void handle_mouse(const GridFrame& frame, std::size_t lines, const Document& document,
                  PatternEditor& editor, GridMouse& mouse) {
    const GridLayout& layout = *frame.layout;
    const float line_size = layout.line_height();
    const ImGuiIO& io = ImGui::GetIO();
    const bool hovered = ImGui::IsWindowHovered();
    const float lines_top = frame.view_min.y + frame.header_height;
    const float lines_left = frame.view_min.x + frame.numbers_width;
    const bool in_lines = io.MousePos.x >= lines_left && io.MousePos.y >= lines_top;
    if (hovered && in_lines && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (const std::optional point =
                layout.hit(io.MousePos.x - frame.origin_x, io.MousePos.y - frame.origin_y, lines)) {
            editor.press(*point, document);
            mouse.held_scroll_y = ImGui::GetScrollY();
        }
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        mouse.held_scroll_y.reset();
    }
    if (mouse.held_scroll_y) {
        // Past the top or bottom of the view, the drag scrolls a line each frame.
        const float max_scroll = static_cast<float>(lines - 1) * line_size;
        if (io.MousePos.y < lines_top) {
            mouse.held_scroll_y = std::max(0.0F, *mouse.held_scroll_y - line_size);
        } else if (io.MousePos.y > frame.view_max.y) {
            mouse.held_scroll_y = std::min(max_scroll, *mouse.held_scroll_y + line_size);
        }
        // The pointer, held inside the lines in view and the grid's fields.
        const FieldBox& first = layout.fields().front();
        const FieldBox& last = layout.fields().back();
        const float x = std::clamp(
            std::clamp(io.MousePos.x, lines_left, frame.view_max.x) - frame.origin_x,
            first.x - GridLayout::box_margin, last.x + last.width + GridLayout::box_margin);
        const float y =
            std::clamp(std::clamp(io.MousePos.y, lines_top, frame.view_max.y) - frame.origin_y,
                       0.0F, (static_cast<float>(lines) * line_size) - 1.0F);
        if (const std::optional point = layout.hit(x, y, lines)) {
            editor.drag(*point, document);
        }
    }
    if (hovered && io.MouseWheel != 0.0F) {
        mouse.wheel -= io.MouseWheel;
        const auto notches = static_cast<int>(mouse.wheel);
        mouse.wheel -= static_cast<float>(notches);
        editor.scroll(notches, document);
    }
    if (hovered && io.MouseWheelH != 0.0F) {
        ImGui::SetScrollX(ImGui::GetScrollX() -
                          (io.MouseWheelH * layout.char_width() * wheel_chars));
    }
}

} // namespace

PatternWindow::PatternWindow(float font_size) : font_size_(font_size) {}

void PatternWindow::draw(bool& open, const Document& document, PatternEditor& editor) {
    focused_ = false;
    if (!open) {
        return;
    }
    if (ImGui::Begin(pattern_window_title, &open)) {
        focused_ = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        editor.fit(document);
        const std::string strip =
            std::format("Pattern {:03}", slot_pattern(document, editor.slot()));
        ImGui::TextUnformatted(strip.c_str());
        draw_grid(document, editor);
    }
    ImGui::End();
}

void PatternWindow::draw_grid(const Document& document, PatternEditor& editor) {
    const std::size_t number = slot_pattern(document, editor.slot());
    const std::optional<Pattern>& found = document.pattern(number);
    if (!found) {
        return;
    }
    const Pattern& pattern = *found;
    const std::size_t lines = pattern.head.lines;

    GridFrame frame;
    frame.ui_font = ImGui::GetFont();
    frame.ui_font_size = ImGui::GetFontSize();
    ImGui::PushFont(pattern_font(), font_size_);
    frame.font = ImGui::GetFont();
    frame.font_size = ImGui::GetFontSize();
    // Rounded so that the same font gives the same layout from frame to frame.
    constexpr float hundredths = 100.0F;
    const float char_width = std::round(ImGui::CalcTextSize("0").x * hundredths) / hundredths;
    const GridLayout layout{document.tracks(), frame.font_size, char_width};
    frame.layout = &layout;
    const float line_size = layout.line_height();
    frame.numbers_width = std::floor(char_width * (3.0F + numbers_margin));
    frame.header_height = std::floor((line_size * 2.0F) + header_space);
    frame.text_y = std::floor((line_size - frame.font_size) * 0.5F);

    // The cursor's line sits in the middle of the lines' view, with blank space above line 0 and
    // below the last line.
    const ImVec2 available = ImGui::GetContentRegionAvail();
    const float view_height = available.y - frame.header_height - ImGui::GetStyle().ScrollbarSize;
    const float space_above = std::max(0.0F, std::floor((view_height - line_size) * 0.5F));
    const float space_below = std::max(0.0F, view_height - line_size - space_above);
    const float top_space = frame.header_height + space_above;
    const GridPoint& cursor = editor.cursor();
    ImVec2 scroll{
        -1.0F, mouse_.held_scroll_y.value_or(static_cast<float>(cursor.position.line) * line_size)};
    // Sideways, the view scrolls just enough to show the cursor's whole track.
    if (shown_cursor_ != cursor) {
        const float track_x = layout.track_x(cursor.position.track);
        const float track_width = layout.track_width(cursor.position.track);
        const float tracks_width = view_width_ - frame.numbers_width;
        if (track_x < scroll_x_) {
            scroll.x = track_x;
        } else if (track_x + track_width > scroll_x_ + tracks_width) {
            scroll.x = std::max(0.0F, std::min(track_x, track_x + track_width - tracks_width));
        }
        shown_cursor_ = cursor;
    }
    ImGui::SetNextWindowScroll(scroll);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, grid_background);
    const ImGuiWindowFlags flags = combine_flags(
        ImGuiWindowFlags_HorizontalScrollbar, ImGuiWindowFlags_NoScrollWithMouse,
        ImGuiWindowFlags_AlwaysVerticalScrollbar, ImGuiWindowFlags_AlwaysHorizontalScrollbar);
    if (ImGui::BeginChild("grid", ImVec2{0.0F, 0.0F}, ImGuiChildFlags_None, flags)) {
        frame.draw_list = ImGui::GetWindowDrawList();
        const ImGuiWindow* const window = ImGui::GetCurrentWindow();
        frame.view_min = window->InnerRect.Min;
        frame.view_max = window->InnerRect.Max;
        const ImVec2 position = ImGui::GetWindowPos();
        const float scroll_x = ImGui::GetScrollX();
        const float scroll_y = ImGui::GetScrollY();
        scroll_x_ = scroll_x;
        view_width_ = frame.view_max.x - frame.view_min.x;
        frame.origin_x = position.x - scroll_x + frame.numbers_width;
        frame.origin_y = position.y - scroll_y + top_space;
        const float content_width = frame.numbers_width + layout.width() + header_space;

        handle_mouse(frame, lines, document, editor, mouse_);

        draw_tracks(frame, lines);
        ImGui::SetCursorPosY(top_space);
        ImGuiListClipper clipper;
        clipper.Begin(irama::narrow<int>(lines), line_size);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const auto line = irama::narrow<std::size_t>(i);
                draw_line(frame, document, pattern, line, editor);
                ImGui::SetCursorScreenPos({position.x - scroll_x, frame.line_y(line)});
                ImGui::Dummy({content_width, line_size});
            }
        }
        clipper.End();
        ImGui::Dummy({content_width, space_below});

        draw_cursor(frame, editor);
        draw_line_numbers(frame, document, lines, editor.cursor().position.line);
        draw_header(frame, document.tracks(), number, editor.cursor().position.track);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

} // namespace irama_studio
