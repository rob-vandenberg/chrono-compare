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

#include "tablecompare/table_formats.h"

#include "formats/file_format_library.h"

#include <QCoreApplication>

// --- Version ------------------------------------------------------------
// table_formats.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

FileFormat formatFor(const FileFormatFinder& finder, const QStringList& paths, int side, bool same)
{
    const FileFormatFinder::Pair pair = finder.findForPair(paths.value(0), paths.value(1), FileFormatKind::Table);
    const std::optional<FileFormat>& found = side == 1 && !same ? pair.right : pair.left;
    // Without any path: the format of everything else.
    return found ? *found : finder.find(QStringLiteral("x.x"), FileFormatKind::Table).value_or(FileFormat{});
}

} // namespace

QList<FileFormat> tableFormats()
{
    QList<FileFormat> formats;
    for (const FileFormat& format : FileFormatLibrary::instance().formats()) {
        if (format.kind == FileFormatKind::Table && format.enabled) {
            formats.append(format);
        }
    }
    return formats;
}

FileFormat tableFormatFor(const TableSessionSettings& settings, const QStringList& paths, int side)
{
    const FileFormatLibrary& library = FileFormatLibrary::instance();
    const std::shared_ptr<const FileFormatFinder> finder = library.finderWhenLoaded();
    const FileFormatList all = library.allFormats();
    if (const qsizetype index = indexOfFileFormat(all, settings.formatId(side));
        index >= 0 && all.at(index).kind == FileFormatKind::Table) {
        return all.at(index);
    }
    return formatFor(*finder, paths, side, settings.rightFormatSameAsLeft);
}

QString detectedTableFormat(const QString& path)
{
    const FileFormat format = formatFor(*FileFormatLibrary::instance().finder(), {path}, 0, true);
    return QCoreApplication::translate("chrono_compare::FormatChoice", "Detected (%1)").arg(format.name);
}

} // namespace chrono_compare
