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

#include "tablecompare/table_settings.h"

#include <algorithm>
#include <cmath>

// --- Version ------------------------------------------------------------
// table_settings.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

const std::array<QString, 2> sideKeys{QStringLiteral("left"), QStringLiteral("right")};
const QString formatKey = QStringLiteral("format");
const QString encodingKey = QStringLiteral("encoding");
const QString disableEditingKey = QStringLiteral("disable-editing");
const QString sameFormatKey = QStringLiteral("right-format-same-as-left");
const QString sheetAlignmentKey = QStringLiteral("sheet-alignment");
const QString customSheetsKey = QStringLiteral("custom-sheets");
const QString defaultColumnKey = QStringLiteral("default-column");
const QString defaultRowsKey = QStringLiteral("default-rows");
const QString sheetsKey = QStringLiteral("sheets");
const QString columnAlignmentKey = QStringLiteral("column-alignment");
const QString customColumnsKey = QStringLiteral("custom-columns");
const QString columnsKey = QStringLiteral("columns");
const QString useDefaultRowsKey = QStringLiteral("use-default-rows");
const QString rowsKey = QStringLiteral("rows");
const QString keyKey = QStringLiteral("key");
const QString useDefaultKey = QStringLiteral("use-default");
const QString typeKey = QStringLiteral("type");
const QString unimportantKey = QStringLiteral("unimportant");
const QString ignoreCaseKey = QStringLiteral("ignore-case");
const QString ignoreWhitespaceKey = QStringLiteral("ignore-whitespace");
const QString numericToleranceKey = QStringLiteral("numeric-tolerance");
const QString dateToleranceKey = QStringLiteral("date-tolerance");
const QString methodKey = QStringLiteral("method");
const QString neverAlignKey = QStringLiteral("never-align-differences");
const QString skewKey = QStringLiteral("skew-tolerance");
const QString closenessKey = QStringLiteral("closeness-matching");

const QStringList alignmentNames{QStringLiteral("unaligned"), QStringLiteral("by-left-name"),
                                 QStringLiteral("by-right-name"), QStringLiteral("custom")};
const QStringList methodNames{QStringLiteral("unaligned"), QStringLiteral("standard"), QStringLiteral("myers"),
                              QStringLiteral("patience"), QStringLiteral("sorted")};
const QStringList typeNames{QStringLiteral("general"), QStringLiteral("text")};

template <typename Value>
Value named(const QStringList& names, const QVariant& stored, Value usual)
{
    const qsizetype index = names.indexOf(stored.toString());
    return index < 0 ? usual : static_cast<Value>(index);
}

QVariantMap stored(const TableColumnHandling& column)
{
    return {{keyKey, column.key},
            {useDefaultKey, column.useDefault},
            {typeKey, typeNames.at(int(column.type))},
            {unimportantKey, column.unimportant},
            {ignoreCaseKey, column.ignoreCase},
            {ignoreWhitespaceKey, column.ignoreWhitespace},
            {numericToleranceKey, column.numericTolerance},
            {dateToleranceKey, column.dateTolerance}};
}

TableColumnHandling columnFrom(const QVariantMap& map)
{
    TableColumnHandling column;
    column.key = map.value(keyKey).toBool();
    column.useDefault = map.value(useDefaultKey, true).toBool();
    column.type = named(typeNames, map.value(typeKey), column.type);
    column.unimportant = map.value(unimportantKey).toBool();
    column.ignoreCase = map.value(ignoreCaseKey).toBool();
    column.ignoreWhitespace = map.value(ignoreWhitespaceKey).toBool();
    const double tolerance = map.value(numericToleranceKey).toDouble();
    column.numericTolerance = std::isfinite(tolerance) ? std::max(0.0, tolerance) : 0;
    column.dateTolerance = std::max<qint64>(0, map.value(dateToleranceKey).toLongLong());
    return column;
}

QVariantMap stored(const TableRowAlignment& rows)
{
    return {{methodKey, methodNames.at(int(rows.method))},
            {neverAlignKey, rows.neverAlignDifferences},
            {skewKey, rows.skewTolerance},
            {closenessKey, rows.closenessMatching}};
}

TableRowAlignment rowsFrom(const QVariantMap& map)
{
    TableRowAlignment rows;
    rows.method = named(methodNames, map.value(methodKey), rows.method);
    rows.neverAlignDifferences = map.value(neverAlignKey, rows.neverAlignDifferences).toBool();
    rows.skewTolerance = std::max(1, map.value(skewKey, rows.skewTolerance).toInt());
    rows.closenessMatching = map.value(closenessKey, rows.closenessMatching).toBool();
    return rows;
}

QVariantList stored(const QList<TablePair>& pairs)
{
    QVariantList list;
    for (const TablePair& pair : pairs) {
        list.append(QVariantMap{{sideKeys[0], pair.left}, {sideKeys[1], pair.right}});
    }
    return list;
}

QList<TablePair> pairsFrom(const QVariantList& list)
{
    QList<TablePair> pairs;
    for (const QVariant& entry : list) {
        const QVariantMap map = entry.toMap();
        pairs.append({map.value(sideKeys[0], -1).toInt(), map.value(sideKeys[1], -1).toInt()});
    }
    return pairs;
}

QVariantMap stored(const TableSheetSettings& sheet)
{
    QVariantMap columns;
    for (auto column = sheet.columns.constBegin(); column != sheet.columns.constEnd(); ++column) {
        columns.insert(column.key(), stored(column.value()));
    }
    return {{columnAlignmentKey, alignmentNames.at(int(sheet.columnAlignment))},
            {customColumnsKey, stored(sheet.customColumns)},
            {columnsKey, columns},
            {useDefaultRowsKey, sheet.useDefaultRows},
            {rowsKey, stored(sheet.rows)}};
}

TableSheetSettings sheetFrom(const QVariantMap& map)
{
    TableSheetSettings sheet;
    sheet.columnAlignment = named(alignmentNames, map.value(columnAlignmentKey), sheet.columnAlignment);
    sheet.customColumns = pairsFrom(map.value(customColumnsKey).toList());
    const QVariantMap columns = map.value(columnsKey).toMap();
    for (auto column = columns.constBegin(); column != columns.constEnd(); ++column) {
        sheet.columns.insert(column.key(), columnFrom(column.value().toMap()));
    }
    sheet.useDefaultRows = map.value(useDefaultRowsKey, true).toBool();
    sheet.rows = rowsFrom(map.value(rowsKey).toMap());
    return sheet;
}

// The pairs that name places that are there, each once.
QList<TablePair> possiblePairs(const QList<TablePair>& pairs, int left, int right)
{
    QSet<int> usedLeft;
    QSet<int> usedRight;
    QList<TablePair> result;
    for (const TablePair& wanted : pairs) {
        TablePair pair;
        if (wanted.left >= 0 && wanted.left < left && !usedLeft.contains(wanted.left)) {
            pair.left = wanted.left;
            usedLeft.insert(wanted.left);
        }
        if (wanted.right >= 0 && wanted.right < right && !usedRight.contains(wanted.right)) {
            pair.right = wanted.right;
            usedRight.insert(wanted.right);
        }
        if (pair != TablePair()) {
            result.append(pair);
        }
    }
    for (int i = 0; i < left; ++i) {
        if (!usedLeft.contains(i)) {
            result.append({i, -1});
        }
    }
    for (int i = 0; i < right; ++i) {
        if (!usedRight.contains(i)) {
            result.append({-1, i});
        }
    }
    return result;
}

// Each place of the first beside the one of the second with that name; -1: none.
std::vector<int> partnersByName(const QStringList& first, const QStringList& second)
{
    QHash<QString, QList<int>> places;
    for (int i = 0; i < second.size(); ++i) {
        places[second.at(i).simplified().toCaseFolded()].append(i);
    }
    std::vector<int> partners(size_t(first.size()), -1);
    std::vector<bool> used(size_t(second.size()), false);
    for (int i = 0; i < first.size(); ++i) {
        QList<int>& same = places[first.at(i).simplified().toCaseFolded()];
        if (!same.isEmpty()) {
            partners[size_t(i)] = same.takeFirst();
            used[size_t(partners[size_t(i)])] = true;
        }
    }
    // A column that got another name is still the one at that place.
    size_t next = 0;
    for (int& partner : partners) {
        while (next < used.size() && used[next]) {
            ++next;
        }
        if (partner < 0 && next < used.size()) {
            partner = int(next);
            used[next] = true;
        }
    }
    return partners;
}

} // namespace

QString tableColumnKey(const TablePair& column)
{
    return column.left >= 0 ? QStringLiteral("left-%1").arg(column.left) : QStringLiteral("right-%1").arg(column.right);
}

QList<TablePair> alignByNames(const QStringList& left, const QStringList& right, TableNameAlignment alignment,
                              const QList<TablePair>& custom)
{
    if (alignment == TableNameAlignment::Custom) {
        return possiblePairs(custom, int(left.size()), int(right.size()));
    }
    QList<TablePair> pairs;
    if (alignment == TableNameAlignment::Unaligned) {
        for (int i = 0; i < std::max(left.size(), right.size()); ++i) {
            pairs.append({i < left.size() ? i : -1, i < right.size() ? i : -1});
        }
        return pairs;
    }
    const bool byLeft = alignment == TableNameAlignment::ByLeftName;
    const std::vector<int> partners = byLeft ? partnersByName(left, right) : partnersByName(right, left);
    for (size_t i = 0; i < partners.size(); ++i) {
        pairs.append(byLeft ? TablePair{int(i), partners[i]} : TablePair{partners[i], int(i)});
    }
    return possiblePairs(pairs, int(left.size()), int(right.size()));
}

TableRowAlignment TableSessionSettings::rowsOf(int number) const
{
    const TableSheetSettings own = sheet(number);
    return own.useDefaultRows ? defaultRows : own.rows;
}

TableColumnHandling TableSessionSettings::handlingOf(int number, const TablePair& column) const
{
    const TableColumnHandling own = sheet(number).columns.value(tableColumnKey(column));
    if (!own.useDefault) {
        return own;
    }
    TableColumnHandling handling = defaultColumn;
    handling.key = own.key;
    handling.useDefault = true;
    return handling;
}

TableSessionSettings TableSessionSettings::fromMap(const QVariantMap& map)
{
    TableSessionSettings settings;
    for (size_t side = 0; side < settings.sides.size(); ++side) {
        const QVariantMap own = map.value(sideKeys[side]).toMap();
        settings.sides[side] = {own.value(formatKey).toString(), own.value(encodingKey).toString(),
                                own.value(disableEditingKey).toBool()};
    }
    settings.rightFormatSameAsLeft = map.value(sameFormatKey, true).toBool();
    settings.sheetAlignment = named(alignmentNames, map.value(sheetAlignmentKey), settings.sheetAlignment);
    settings.customSheets = pairsFrom(map.value(customSheetsKey).toList());
    settings.defaultColumn = columnFrom(map.value(defaultColumnKey).toMap());
    settings.defaultColumn.key = false;
    settings.defaultColumn.useDefault = true;
    settings.defaultRows = rowsFrom(map.value(defaultRowsKey).toMap());
    const QVariantMap sheets = map.value(sheetsKey).toMap();
    for (auto sheet = sheets.constBegin(); sheet != sheets.constEnd(); ++sheet) {
        settings.sheets.insert(sheet.key().toInt(), sheetFrom(sheet.value().toMap()));
    }
    return settings;
}

void TableSessionSettings::store(QVariantMap& map) const
{
    for (size_t side = 0; side < sides.size(); ++side) {
        map.insert(sideKeys[side], QVariantMap{{formatKey, sides[side].formatId},
                                               {encodingKey, sides[side].encoding},
                                               {disableEditingKey, sides[side].disableEditing}});
    }
    map.insert(sameFormatKey, rightFormatSameAsLeft);
    map.insert(sheetAlignmentKey, alignmentNames.at(int(sheetAlignment)));
    map.insert(customSheetsKey, stored(customSheets));
    map.insert(defaultColumnKey, stored(defaultColumn));
    map.insert(defaultRowsKey, stored(defaultRows));
    QVariantMap all;
    for (auto sheet = sheets.constBegin(); sheet != sheets.constEnd(); ++sheet) {
        if (sheet.value() != TableSheetSettings()) {
            all.insert(QString::number(sheet.key()), stored(sheet.value()));
        }
    }
    map.insert(sheetsKey, all);
}

} // namespace chrono_compare
