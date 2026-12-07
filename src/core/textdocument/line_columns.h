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

#include <QString>

// --- Version ------------------------------------------------------------
// line_columns.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// Steps within one line. A step goes over a whole character, whatever number
// of code units it has.
int nextCharacter(const QString& line, int column);
int previousCharacter(const QString& line, int column);

// The start of the next word or run of signs, and of the one before; the end
// of the line, or its start, when there is none.
int nextWordStart(const QString& line, int column);
int previousWordStart(const QString& line, int column);
// The word or run of signs around a column.
int wordStart(const QString& line, int column);
int wordEnd(const QString& line, int column);
// The word at or just before a column; empty when there is none.
QString wordAt(const QString& line, int column);

// How far the whitespace at the start of the line reaches.
int indentationEnd(const QString& line);
// The column as displayed, with tabs, and the column that is displayed there.
int displayColumn(const QString& line, int column, int tabStop);
int columnAtDisplay(const QString& line, int display, int tabStop);

} // namespace chrono_compare
