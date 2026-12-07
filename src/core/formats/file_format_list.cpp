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

#include "formats/file_format_list.h"

#include <QSet>

#include <algorithm>

// --- Version ------------------------------------------------------------
// file_format_list.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

std::optional<FileFormat> defaultFileFormat(const QString& id)
{
    const FileFormatList defaults = defaultFileFormats();
    const qsizetype index = indexOfFileFormat(defaults, id);
    return index >= 0 ? std::optional<FileFormat>(defaults[index]) : std::nullopt;
}

qsizetype indexOfFileFormat(const FileFormatList& formats, const QString& id)
{
    for (qsizetype index = 0; index < formats.size(); ++index) {
        if (formats[index].id == id) {
            return index;
        }
    }
    return -1;
}

bool isFileFormatHidden(const FileFormatList& formats, qsizetype index)
{
    if (formats[index].isFallback) {
        return false; // they are still found by the kind of the view
    }
    QString above;
    for (qsizetype other = 0; other < index; ++other) {
        if (!formats[other].enabled) {
            continue;
        }
        if (FormatMask::covers(formats[other].mask, formats[index].mask)) {
            return true;
        }
        if (!formats[other].mask.contains(QLatin1Char('-'))) {
            above += formats[other].mask + QLatin1Char(';');
        }
    }
    return FormatMask::covers(above, formats[index].mask);
}

void putFileFormatsInOrder(FileFormatList& formats)
{
    std::stable_partition(formats.begin(), formats.end(),
                          [](const FileFormat& format) { return !format.isFallback; });
    QSet<QString> ids;
    for (FileFormat& format : formats) {
        if (format.isFallback) {
            format.enabled = true;
        }
        if (format.id.isEmpty() || ids.contains(format.id)) {
            format.id = newFileFormatId();
        }
        ids.insert(format.id);
    }
}

QString freeFileFormatName(const FileFormatList& formats, const QString& wanted, FileFormatKind kind)
{
    QString name = wanted;
    for (int number = 2;; ++number) {
        const bool taken = std::any_of(formats.begin(), formats.end(), [&](const FileFormat& format) {
            return format.kind == kind && format.name.compare(name, Qt::CaseInsensitive) == 0;
        });
        if (!taken) {
            return name;
        }
        name = QStringLiteral("%1 (%2)").arg(wanted).arg(number);
    }
}

FileFormatFinder::FileFormatFinder(const FileFormatList& formats, const QHash<QString, bool>& overrides)
{
    for (const FileFormat& format : formats) {
        if (format.isFallback || overrides.value(format.id, format.enabled)) {
            m_formats.append(format);
            m_masks.emplace_back(format.mask);
        }
    }
}

std::optional<FileFormat> FileFormatFinder::find(const QString& path, std::optional<FileFormatKind> kind) const
{
    for (qsizetype index = 0; index < m_formats.size(); ++index) {
        if ((!kind || m_formats[index].kind == *kind) && m_masks[static_cast<std::size_t>(index)].matches(path)) {
            return m_formats[index];
        }
    }
    return std::nullopt;
}

FileFormatFinder::Pair FileFormatFinder::findForPair(const QString& leftPath, const QString& rightPath,
                                                     std::optional<FileFormatKind> kind) const
{
    Pair pair;
    if (!leftPath.isEmpty()) {
        pair.left = find(leftPath, kind);
    }
    pair.right = rightPath.isEmpty() ? pair.left : find(rightPath, kind);
    if (leftPath.isEmpty()) {
        pair.left = pair.right;
    }
    return pair;
}

} // namespace chrono_compare
