// SPDX-License-Identifier: AGPL-3.0-only
//
// Chrono Compare, a program that compares and merges files and folders.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
//
// This program is free software: you can redistribute it and/or modify it
// under the terms of the GNU Affero General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
// General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "formats/grammar.h"

// --- Version ------------------------------------------------------------
// grammar_building.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

// Short ways to write grammar items down.
namespace chrono_compare::grammar_building {

enum class Case { Matters, Ignored };

// Case::Ignored: the language itself does not look at case.
GrammarItem expression(const char* element, const char* pattern, Case letters = Case::Matters);
GrammarItem words(const char* element, const char* spaceSeparated, Case letters = Case::Matters);
GrammarItem toEndOfLine(const char* element, const char* start);
// Over several lines when it has to be.
GrammarItem block(const char* element, const char* start, const char* end, const char* escape = "");
// Ends at the end of the line at the latest.
GrammarItem inLine(const char* element, const char* start, const char* end, const char* escape = "");
GrammarItem blockBetween(const char* element, const char* startPattern, const char* endPattern,
                         const char* escape = "");
GrammarItem columns(const char* element, int first, int last);
GrammarItem columnsFrom(const char* element, int first);

} // namespace chrono_compare::grammar_building
