// SPDX-FileCopyrightText: 2026 takumu-dev
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "doc/document.hpp"
#include "doc/edit_scope.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace irama_studio {

/// Puts a new slot after `slot`, holding a new empty pattern at the lowest free number with the
/// line count of the pattern in `slot`.
[[nodiscard]] Edit insert_slot(std::size_t slot);

/// Puts a new slot after `slot`, holding the same pattern number, so an edit in either slot changes
/// both.
[[nodiscard]] Edit repeat_slot(std::size_t slot);

/// Puts a new slot after `slot`, holding a copy of its pattern, cells and markers, at the lowest
/// free number.
[[nodiscard]] Edit clone_slot(std::size_t slot);

/// Removes a slot and leaves its pattern alone. The sequence's only slot can't be deleted.
///
/// A section that starts on the slot moves its start to the next slot, unless there is none or the
/// next slot already starts a section, and then the section is removed.
[[nodiscard]] Edit delete_slot(std::size_t slot);

/// Moves a slot from one position to another, the slots between shifting by one. The slot takes
/// the section it starts, if any, with it.
[[nodiscard]] Edit move_slot(std::size_t from, std::size_t to);

/// Puts another pattern number in a slot. A number that holds no pattern gets a new empty one, with
/// the line count of the pattern the slot held.
[[nodiscard]] Edit set_slot_pattern(std::size_t slot, std::size_t pattern);

/// Empties every pattern number that no slot holds. It is refused when every pattern is in use.
[[nodiscard]] Edit delete_unused_patterns();

/// Starts a section on a slot that starts none.
[[nodiscard]] Edit add_section(std::size_t slot, std::string name);

/// Renames the section that starts on a slot.
[[nodiscard]] Edit rename_section(std::size_t slot, std::string name);

/// Removes the section that starts on a slot.
[[nodiscard]] Edit remove_section(std::size_t slot);

/// \return The highest number below `number` that holds a pattern, if any.
[[nodiscard]] std::optional<std::size_t> previous_pattern(const Document& document,
                                                          std::size_t number);

/// \return The lowest number above `number` that holds a pattern, if any.
[[nodiscard]] std::optional<std::size_t> next_pattern(const Document& document, std::size_t number);

/// \return The section that starts on a slot, if any.
[[nodiscard]] const Section* section_starting_on(const Sequence& sequence, std::size_t slot);

} // namespace irama_studio
