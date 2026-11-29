// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#include "doc/sequence_edits.hpp"

#include "doc/changed_parts.hpp"
#include "doc/document.hpp"
#include "doc/edit_scope.hpp"
#include "doc/limits.hpp"
#include <irama/engine/base/narrow.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace irama_studio {
namespace {

using Outcome = std::expected<void, Refusal>;

[[nodiscard]] std::ptrdiff_t offset(std::size_t position) {
    return irama::narrow<std::ptrdiff_t>(position);
}

[[nodiscard]] Outcome check_slot(const Document& document, std::size_t slot) {
    if (slot >= document.sequence().slots.size()) {
        return std::unexpected{std::format("There is no slot {:03}", slot)};
    }
    return {};
}

// Refuses a slot that doesn't exist, or a new slot that the sequence has no room for.
[[nodiscard]] Outcome check_room_after(const Document& document, std::size_t slot) {
    if (Outcome checked = check_slot(document, slot); !checked) {
        return checked;
    }
    if (document.sequence().slots.size() >= Document::max_slots) {
        return std::unexpected{"A sequence has at most 1,000 slots"};
    }
    return {};
}

[[nodiscard]] std::expected<std::size_t, Refusal> free_pattern(const Document& document) {
    const std::optional<std::size_t> number = lowest_free_pattern(document);
    if (!number) {
        return std::unexpected{"Every pattern number holds a pattern"};
    }
    return *number;
}

// The line count of the pattern a slot that exists holds.
[[nodiscard]] std::size_t slot_lines(const Document& document, std::size_t slot) {
    const std::optional<Pattern>& pattern = document.pattern(document.sequence().slots.at(slot));
    return pattern ? pattern->head.lines : PatternHead{}.lines;
}

// Moves each section's start to its slot's new position, and keeps the sections in the order of
// their starts.
void move_starts(std::vector<Section>& sections, const std::vector<std::uint16_t>& slot_map) {
    for (Section& section : sections) {
        section.start_slot = slot_map.at(section.start_slot);
    }
    std::ranges::sort(sections, {}, &Section::start_slot);
}

// Puts a slot holding `number` after `slot`, which the caller has checked, and reports where the
// slots went.
void insert_after(EditScope& scope, std::size_t slot, std::size_t number) {
    Sequence& sequence = scope.sequence();
    PositionMap positions;
    for (std::size_t old_slot = 0; old_slot < sequence.slots.size(); ++old_slot) {
        positions.slots.push_back(
            irama::narrow<std::uint16_t>(old_slot <= slot ? old_slot : old_slot + 1));
    }
    sequence.slots.insert(sequence.slots.begin() + offset(slot + 1),
                          irama::narrow<std::uint16_t>(number));
    move_starts(sequence.sections, positions.slots);
    scope.set_positions(std::move(positions));
}

[[nodiscard]] Outcome check_section_name(const Sequence& sequence, const std::string& name,
                                         std::optional<std::size_t> renamed_slot) {
    if (name.empty()) {
        return std::unexpected{"A section has a name"};
    }
    if (!is_lookup_name(name)) {
        return std::unexpected{"A section's name has no space at either end"};
    }
    const auto taken = std::ranges::find(sequence.sections, name, &Section::name);
    if (taken != sequence.sections.end() && taken->start_slot != renamed_slot) {
        return std::unexpected{std::format("There is already a section named {}", name)};
    }
    return {};
}

[[nodiscard]] Outcome check_section(const Document& document, std::size_t slot) {
    if (Outcome checked = check_slot(document, slot); !checked) {
        return checked;
    }
    if (section_starting_on(document.sequence(), slot) == nullptr) {
        return std::unexpected{std::format("No section starts on slot {:03}", slot)};
    }
    return {};
}

[[nodiscard]] std::vector<Section>::iterator find_section(std::vector<Section>& sections,
                                                          std::size_t slot) {
    return std::ranges::find(sections, slot, &Section::start_slot);
}

} // namespace

Edit insert_slot(std::size_t slot) {
    return {
        .name = "Insert Slot",
        .function = [slot](EditScope& scope) -> Outcome {
            const Document& document = scope.document();
            if (Outcome checked = check_room_after(document, slot); !checked) {
                return checked;
            }
            const std::expected<std::size_t, Refusal> number = free_pattern(document);
            if (!number) {
                return std::unexpected{number.error()};
            }
            scope.pattern(*number) = empty_pattern(document, slot_lines(document, slot));
            insert_after(scope, slot, *number);
            return {};
        },
    };
}

Edit repeat_slot(std::size_t slot) {
    return {
        .name = "Repeat Slot",
        .function = [slot](EditScope& scope) -> Outcome {
            if (Outcome checked = check_room_after(scope.document(), slot); !checked) {
                return checked;
            }
            insert_after(scope, slot, scope.document().sequence().slots.at(slot));
            return {};
        },
    };
}

Edit clone_slot(std::size_t slot) {
    return {
        .name = "Clone Slot",
        .function = [slot](EditScope& scope) -> Outcome {
            const Document& document = scope.document();
            if (Outcome checked = check_room_after(document, slot); !checked) {
                return checked;
            }
            const std::expected<std::size_t, Refusal> number = free_pattern(document);
            if (!number) {
                return std::unexpected{number.error()};
            }
            scope.pattern(*number) = document.pattern(document.sequence().slots.at(slot));
            insert_after(scope, slot, *number);
            return {};
        },
    };
}

Edit delete_slot(std::size_t slot) {
    return {
        .name = "Delete Slot",
        .function = [slot](EditScope& scope) -> Outcome {
            if (Outcome checked = check_slot(scope.document(), slot); !checked) {
                return checked;
            }
            if (scope.document().sequence().slots.size() == 1) {
                return std::unexpected{"A sequence keeps at least one slot"};
            }
            Sequence& sequence = scope.sequence();
            PositionMap positions;
            for (std::size_t old_slot = 0; old_slot < sequence.slots.size(); ++old_slot) {
                positions.slots.push_back(
                    old_slot == slot
                        ? PositionMap::gone
                        : irama::narrow<std::uint16_t>(old_slot < slot ? old_slot : old_slot - 1));
            }
            sequence.slots.erase(sequence.slots.begin() + offset(slot));

            // The start on the deleted slot moves to the next slot, which is now at the same
            // position, unless that slot starts a section of its own.
            const auto deleted = find_section(sequence.sections, slot);
            if (deleted != sequence.sections.end()) {
                const bool next_is_free =
                    slot < sequence.slots.size() &&
                    find_section(sequence.sections, slot + 1) == sequence.sections.end();
                if (next_is_free) {
                    deleted->start_slot = slot + 1;
                } else {
                    sequence.sections.erase(deleted);
                }
            }
            for (Section& section : sequence.sections) {
                if (section.start_slot > slot) {
                    --section.start_slot;
                }
            }
            scope.set_positions(std::move(positions));
            return {};
        },
    };
}

Edit move_slot(std::size_t from, std::size_t to) {
    return {
        .name = "Move Slot",
        .function = [from, to](EditScope& scope) -> Outcome {
            if (Outcome checked = check_slot(scope.document(), from); !checked) {
                return checked;
            }
            if (Outcome checked = check_slot(scope.document(), to); !checked) {
                return checked;
            }
            Sequence& sequence = scope.sequence();
            PositionMap positions;
            for (std::size_t old_slot = 0; old_slot < sequence.slots.size(); ++old_slot) {
                std::size_t new_slot = old_slot;
                if (old_slot == from) {
                    new_slot = to;
                } else if (from < to && old_slot > from && old_slot <= to) {
                    new_slot = old_slot - 1;
                } else if (to < from && old_slot >= to && old_slot < from) {
                    new_slot = old_slot + 1;
                }
                positions.slots.push_back(irama::narrow<std::uint16_t>(new_slot));
            }
            const std::uint16_t moved = sequence.slots.at(from);
            sequence.slots.erase(sequence.slots.begin() + offset(from));
            sequence.slots.insert(sequence.slots.begin() + offset(to), moved);
            move_starts(sequence.sections, positions.slots);
            scope.set_positions(std::move(positions));
            return {};
        },
    };
}

Edit set_slot_pattern(std::size_t slot, std::size_t pattern) {
    return {
        .name = "Set Slot Pattern",
        .function = [slot, pattern](EditScope& scope) -> Outcome {
            const Document& document = scope.document();
            if (Outcome checked = check_slot(document, slot); !checked) {
                return checked;
            }
            if (pattern >= Document::pattern_count) {
                return std::unexpected{"Pattern numbers are from 000 to 999"};
            }
            if (!document.pattern(pattern)) {
                scope.pattern(pattern) = empty_pattern(document, slot_lines(document, slot));
            }
            scope.sequence().slots.at(slot) = irama::narrow<std::uint16_t>(pattern);
            return {};
        },
    };
}

Edit delete_unused_patterns() {
    return {
        .name = "Delete Unused Patterns",
        .function = [](EditScope& scope) -> Outcome {
            std::vector<bool> used(Document::pattern_count);
            for (const std::uint16_t number : scope.document().sequence().slots) {
                used.at(number) = true;
            }
            bool deleted = false;
            for (std::size_t number = 0; number < Document::pattern_count; ++number) {
                if (!used.at(number) && scope.document().pattern(number)) {
                    scope.pattern(number).reset();
                    deleted = true;
                }
            }
            if (!deleted) {
                return std::unexpected{"Every pattern is in use"};
            }
            return {};
        },
    };
}

Edit add_section(std::size_t slot, std::string name) {
    return {
        .name = "Add Section",
        .function = [slot, name = std::move(name)](EditScope& scope) -> Outcome {
            const Sequence& current = scope.document().sequence();
            if (Outcome checked = check_slot(scope.document(), slot); !checked) {
                return checked;
            }
            if (section_starting_on(current, slot) != nullptr) {
                return std::unexpected{std::format("Slot {:03} already starts a section", slot)};
            }
            if (Outcome checked = check_section_name(current, name, std::nullopt); !checked) {
                return checked;
            }
            std::vector<Section>& sections = scope.sequence().sections;
            sections.insert(std::ranges::upper_bound(sections, slot, {}, &Section::start_slot),
                            Section{.name = name, .start_slot = slot});
            return {};
        },
    };
}

Edit rename_section(std::size_t slot, std::string name) {
    return {
        .name = "Rename Section",
        .function = [slot, name = std::move(name)](EditScope& scope) -> Outcome {
            if (Outcome checked = check_section(scope.document(), slot); !checked) {
                return checked;
            }
            if (Outcome checked = check_section_name(scope.document().sequence(), name, slot);
                !checked) {
                return checked;
            }
            find_section(scope.sequence().sections, slot)->name = name;
            return {};
        },
    };
}

Edit remove_section(std::size_t slot) {
    return {
        .name = "Remove Section",
        .function = [slot](EditScope& scope) -> Outcome {
            if (Outcome checked = check_section(scope.document(), slot); !checked) {
                return checked;
            }
            std::vector<Section>& sections = scope.sequence().sections;
            sections.erase(find_section(sections, slot));
            return {};
        },
    };
}

std::optional<std::size_t> previous_pattern(const Document& document, std::size_t number) {
    for (std::size_t below = std::min(number, Document::pattern_count); below > 0; --below) {
        if (document.pattern(below - 1)) {
            return below - 1;
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> next_pattern(const Document& document, std::size_t number) {
    for (std::size_t above = number + 1; above < Document::pattern_count; ++above) {
        if (document.pattern(above)) {
            return above;
        }
    }
    return std::nullopt;
}

const Section* section_starting_on(const Sequence& sequence, std::size_t slot) {
    const auto found = std::ranges::find(sequence.sections, slot, &Section::start_slot);
    return found == sequence.sections.end() ? nullptr : &*found;
}

} // namespace irama_studio
