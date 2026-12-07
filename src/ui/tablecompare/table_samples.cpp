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

#include "tablecompare/table_samples.h"

// --- Version ------------------------------------------------------------
// table_samples.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype mostPublished = 50;
constexpr qsizetype longestSample = 60;

struct Published
{
    QStringList paths;
    TableSamples samples;
};

QList<Published>& allPublished()
{
    static QList<Published> all;
    return all;
}

} // namespace

TableSamples TableSamples::of(const TableSession& session)
{
    TableSamples samples;
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        const TableDocument& document = session.document(side);
        QList<Sheet>& sheets = samples.sides[size_t(side)];
        for (int i = 0; i < document.sheetCount(); ++i) {
            const TableSheet& sheet = document.sheet(i);
            Sheet sample{sheet.name, sheet.headerRows > 0, {}};
            const QStringList names = sheet.columnNames();
            const QStringList cells =
                int(sheet.rows.size()) > sheet.headerRows ? sheet.cells(sheet.headerRows) : QStringList();
            qsizetype count = std::max(names.size(), cells.size());
            for (const TableSheetComparison& compared : session.comparison()) {
                if ((side == TableSide::Left ? compared.place.left : compared.place.right) == i) {
                    for (const TableComparedColumn& column : compared.columns) {
                        count = std::max<qsizetype>(
                            count, 1 + (side == TableSide::Left ? column.place.left : column.place.right));
                    }
                }
            }
            for (qsizetype column = 0; column < count; ++column) {
                sample.columns.append(
                    {names.value(column).simplified(), cells.value(column).simplified().left(longestSample)});
            }
            sheets.append(sample);
        }
    }
    return samples;
}

void TableSamples::publish(const QStringList& paths, const TableSamples& samples)
{
    QList<Published>& all = allPublished();
    all.removeIf([&paths](const Published& one) { return one.paths == paths; });
    all.prepend({paths, samples});
    all.resize(std::min(all.size(), mostPublished));
}

TableSamples TableSamples::published(const QStringList& paths)
{
    for (const Published& one : std::as_const(allPublished())) {
        if (one.paths == paths) {
            return one.samples;
        }
    }
    return {};
}

} // namespace chrono_compare
