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

#include "formats/file_format_list.h"
#include "tablecompare/table_settings.h"

// --- Version ------------------------------------------------------------
// table_formats.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// The enabled table formats, in their order. For the GUI thread.
QList<FileFormat> tableFormats();

// The table format a side of a session is read with. Not for the GUI thread: it waits until the formats are read.
FileFormat tableFormatFor(const TableSessionSettings& settings, const QStringList& paths, int side);

// "Detected (Comma Separated Values)"; for the GUI thread.
QString detectedTableFormat(const QString& path);

} // namespace chrono_compare
