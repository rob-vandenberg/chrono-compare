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

#include <functional>

// --- Version ------------------------------------------------------------
// text_file_merge.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::foldermerge {

struct TextFileMerge
{
    QString left;
    QString center;
    QString right;
    QString result; // a new file
};

// Puts the changes of two versions of a text file together. Not for the GUI thread. Fails, and makes no file, when there
// is a conflict or the files cannot be put together without a person.
FileError mergeTextFiles(const TextFileMerge& merge, const FileFormatFinder& formats,
                         const std::function<bool()>& isCancelled);

} // namespace chrono_compare::foldermerge
