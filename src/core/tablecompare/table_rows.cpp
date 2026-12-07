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

#include "tablecompare/table_rows.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_rows.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

// A quote that is never closed must not swallow the rest of the file.
constexpr size_t mostLinesOfRecord = 1000;
constexpr qsizetype longestJoinedRecord = 1024 * 1024;

} // namespace

int TableSheet::columnCount() const
{
    size_t count = syntax.kind == TableRecordSyntax::Kind::Fixed ? syntax.widths.size() : 0;
    for (const TableRow& row : rows) {
        count = std::max(count, syntax.fields(row.text).size());
    }
    return int(count);
}

std::vector<TableRow> rowsOfLines(TextLines lines, const TableRecordSyntax& syntax, const std::stop_token& stop)
{
    std::vector<TableRow> rows;
    rows.reserve(lines.size());
    // Below a quote without its end nothing is joined as far as it was looked for.
    size_t noEndUntil = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        if ((i & 4095) == 0 && stop.stop_requested()) {
            return rows;
        }
        TableRow row{lines[i].text, lines[i].ending, false};
        if (i >= noEndUntil && syntax.isOpen(row.text)) {
            QString joined = row.text;
            size_t last = i;
            bool closed = false;
            while (!closed && last + 1 < lines.size() && last - i < mostLinesOfRecord
                   && joined.size() < longestJoinedRecord) {
                joined += lineEndingText(lines[last].ending);
                ++last;
                joined += lines[last].text;
                // Only a line with a quote can close it.
                closed = lines[last].text.contains(syntax.qualifier) && !syntax.isOpen(joined);
            }
            if (closed) {
                row.text = joined;
                row.ending = lines[last].ending;
                for (; i < last; ++i) {
                    lines[i].text = QString();
                }
            } else {
                noEndUntil = last + 1;
            }
        }
        lines[i].text = QString();
        rows.push_back(std::move(row));
    }
    return rows;
}

QString columnLetter(int column)
{
    QString name;
    for (int rest = column; rest >= 0; rest = rest / 26 - 1) {
        name.prepend(QChar(u'A' + rest % 26));
    }
    return name;
}

} // namespace chrono_compare
