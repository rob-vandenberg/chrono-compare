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

#include "formats/file_format.h"
#include "formats/format_mask.h"

#include <QHash>
#include <QList>
#include <QString>

#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// file_format_list.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// The formats in the order they are tried in.
using FileFormatList = QList<FileFormat>;

// The built-in formats, as they come with the program.
FileFormatList defaultFileFormats();
std::optional<FileFormat> defaultFileFormat(const QString& id);

// The position of the format with this id, or -1.
qsizetype indexOfFileFormat(const FileFormatList& formats, const QString& id);
// Whether a format higher in the list takes every file this one could match.
bool isFileFormatHidden(const FileFormatList& formats, qsizetype index);
// The fallbacks at the end and enabled; every format with an id of its own.
void putFileFormatsInOrder(FileFormatList& formats);
// A name that no other format of this kind has: "Name", "Name (2)", ...
QString freeFileFormatName(const FileFormatList& formats, const QString& wanted, FileFormatKind kind);

// Finds formats by file name. Made ready once; safe from several threads at once.
class FileFormatFinder
{
public:
    // overrides: the formats a session enables (true) or disables (false) for itself, by id.
    explicit FileFormatFinder(const FileFormatList& formats, const QHash<QString, bool>& overrides = {});

    // The first enabled format that matches. With a kind only formats of that
    // kind are looked at. Nothing when none matches.
    std::optional<FileFormat> find(const QString& path, std::optional<FileFormatKind> kind = {}) const;

    struct Pair
    {
        std::optional<FileFormat> left;
        std::optional<FileFormat> right;
    };
    // For the view of a pair: a side without a file takes the format of the other.
    Pair findForPair(const QString& leftPath, const QString& rightPath,
                     std::optional<FileFormatKind> kind = {}) const;

    const FileFormatList& formats() const { return m_formats; }

private:
    FileFormatList m_formats; // the enabled ones
    std::vector<FormatMask> m_masks;
};

} // namespace chrono_compare
