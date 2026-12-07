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

#include "text/text_colors.h"

#include <QStringList>

class QPalette;

// --- Version ------------------------------------------------------------
// syntax_elements.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// The numbers the panes know the elements of the grammars by: the same name
// has the same number in every view. For the GUI thread.
int syntaxElementNumber(const QString& name);
QString syntaxElementName(int number);

// Every element of the file formats, sorted.
QStringList syntaxElementNames();

// Gives the usual elements their standard colors for the windows' palette.
void addSyntaxColors(TextColors& colors, const QPalette& palette);

} // namespace chrono_compare
