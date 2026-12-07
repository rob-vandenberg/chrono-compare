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

#include "files/text_lines.h"

// --- Version ------------------------------------------------------------
// text_fragment.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// A piece of text as lines. It always has at least one line, and the last one
// has no ending: what follows the piece continues on it.
TextLines textFragment(const QString& text, LineEnding ending);

// The text of a piece, its lines separated by line feeds.
QString fragmentText(const TextLines& fragment);

} // namespace chrono_compare
