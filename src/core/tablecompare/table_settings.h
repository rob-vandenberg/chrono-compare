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

#include "compare/text_compare_settings.h"

#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QVariantMap>

#include <array>

// --- Version ------------------------------------------------------------
// table_settings.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// How the cells of one column are compared.
struct TableColumnHandling
{
    enum class Type { General, Text };

    bool key = false;
    bool useDefault = true;
    Type type = Type::General;
    bool unimportant = false;
    bool ignoreCase = false;
    bool ignoreWhitespace = false;
    double numericTolerance = 0;
    qint64 dateTolerance = 0; // seconds

    bool operator==(const TableColumnHandling& other) const = default;
};

enum class TableRowMethod { Unaligned, Standard, Myers, Patience, Sorted };

struct TableRowAlignment
{
    TableRowMethod method = TableRowMethod::Standard;
    bool neverAlignDifferences = false;
    int skewTolerance = 2000;
    bool closenessMatching = true;

    bool operator==(const TableRowAlignment& other) const = default;
};

// How sheets, or columns, are put beside each other.
enum class TableNameAlignment { Unaligned, ByLeftName, ByRightName, Custom };

// Two sheets or columns beside each other; -1: nothing on that side.
struct TablePair
{
    int left = -1;
    int right = -1;

    bool operator==(const TablePair& other) const = default;
};

// The settings of one comparison sheet.
struct TableSheetSettings
{
    TableNameAlignment columnAlignment = TableNameAlignment::ByLeftName;
    QList<TablePair> customColumns{};
    QMap<QString, TableColumnHandling> columns{}; // by tableColumnKey()
    bool useDefaultRows = true;
    TableRowAlignment rows{};

    bool operator==(const TableSheetSettings& other) const = default;
};

// Names a column by its place in the left file, or in the right one when the left has none.
QString tableColumnKey(const TablePair& column);

// The rules of a Table Compare session, as its settings hold them.
struct TableSessionSettings
{
    struct Side
    {
        QString formatId{}; // empty: detected
        QString encoding{}; // empty: what the format says
        bool disableEditing = false;

        bool operator==(const Side& other) const = default;
    };

    std::array<Side, 2> sides{};
    bool rightFormatSameAsLeft = true;
    TableNameAlignment sheetAlignment = TableNameAlignment::ByLeftName;
    QList<TablePair> customSheets{};
    TableColumnHandling defaultColumn{};
    TableRowAlignment defaultRows{};
    QMap<int, TableSheetSettings> sheets{}; // by the number of the comparison sheet

    bool operator==(const TableSessionSettings& other) const = default;

    QString formatId(int side) const { return sides[side == 1 && rightFormatSameAsLeft ? 0 : size_t(side)].formatId; }
    TableSheetSettings sheet(int number) const { return sheets.value(number); }
    TableRowAlignment rowsOf(int sheet) const;
    // With the default in place where the column uses it.
    TableColumnHandling handlingOf(int sheet, const TablePair& column) const;

    // What is missing or makes no sense gets its usual value.
    static TableSessionSettings fromMap(const QVariantMap& map);
    // Keeps what else the map holds.
    void store(QVariantMap& map) const;
};

// The pairs in their order. Every place from 0 to the counts is in exactly one pair; what has no partner by
// its name goes beside what is left, in order.
QList<TablePair> alignByNames(const QStringList& left, const QStringList& right, TableNameAlignment alignment,
                              const QList<TablePair>& custom);

} // namespace chrono_compare
