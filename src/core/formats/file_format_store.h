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

#include "files/file_error.h"
#include "formats/file_format_list.h"

#include <QString>

// --- Version ------------------------------------------------------------
// file_format_store.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

struct StoredFileFormats
{
    FileFormatList formats; // always usable: the defaults when nothing could be read
    FileError error;        // why the stored formats could not be read, when they could not
};

// The file of the settings folder that holds the file formats.
QString fileFormatsPath(const QString& settingsFolder);

// Not for the GUI thread, both. Built-in formats that were not changed are
// stored by their id only, so that a newer program brings its newer ones;
// built-in formats the person removed stay removed.
StoredFileFormats loadFileFormats(const QString& settingsFolder);
// Writes the file in one step. A file that could not be understood is kept
// next to it, as "file-formats.json.damaged", before it is replaced.
FileError saveFileFormats(const QString& settingsFolder, const FileFormatList& formats);

} // namespace chrono_compare
