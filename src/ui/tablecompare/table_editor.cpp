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

#include "tablecompare/table_editor.h"

#include <QClipboard>
#include <QGuiApplication>

#include <algorithm>
#include <memory>
#include <numeric>

// --- Version ------------------------------------------------------------
// table_editor.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Sort works out the new order on another thread
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

// Cells go over the clipboard as spreadsheets take and give them.
TableRecordSyntax clipboardSyntax()
{
    TableRecordSyntax syntax;
    syntax.delimiters = QStringLiteral("\t");
    syntax.qualifier = u'"';
    syntax.trims = false;
    return syntax;
}

} // namespace

TableEditor::TableEditor(TableDisplay& display, TableCursor& cursor, QObject* parent)
    : QObject(parent)
    , m_display(display)
    , m_cursor(cursor)
    , m_session(display.session())
{
}

int TableEditor::sheetIndex(TableSide side) const
{
    const TableSheetComparison* compared = m_display.compared();
    return compared == nullptr ? -1 : side == TableSide::Left ? compared->place.left : compared->place.right;
}

std::pair<int, int> TableEditor::selectedRows() const
{
    if (m_cursor.selection() == TableCursor::Selection::Columns) {
        return {0, m_display.rowCount() - 1};
    }
    return {m_cursor.firstRow(), std::min(m_cursor.lastRow(), m_display.rowCount() - 1)};
}

std::pair<int, int> TableEditor::selectedColumns() const
{
    if (m_cursor.selection() == TableCursor::Selection::Rows) {
        return {0, m_display.columnCount() - 1};
    }
    return {m_cursor.firstColumn(), std::min(m_cursor.lastColumn(), m_display.columnCount() - 1)};
}

// Behind the names of the columns, as far as they are there.
int TableEditor::headerEnd(TableSide side) const
{
    const TableSheet& sheet = *m_session.sheet(side, m_display.sheet());
    return std::min(sheet.headerRows, int(sheet.rows.size()));
}

// A new file starts with the names of the columns of the other one.
std::optional<TableRow> TableEditor::missingHeader(TableSide side) const
{
    const TableSheet& sheet = *m_session.sheet(side, m_display.sheet());
    const TableSheet* other = m_session.sheet(otherSide(side), m_display.sheet());
    if (headerEnd(side) < sheet.headerRows && other != nullptr && headerEnd(otherSide(side)) > 0) {
        return other->rows.front();
    }
    return std::nullopt;
}

bool TableEditor::canEdit() const
{
    return m_session.canEdit(m_cursor.side()) && sheetIndex(m_cursor.side()) >= 0;
}

bool TableEditor::canModify() const
{
    return canEdit() && m_cursor.isValid() && m_cursor.fileRow() >= 0
        && m_display.fileColumn(m_cursor.side(), m_cursor.column()) >= 0;
}

bool TableEditor::canCopyFrom(TableSide from) const
{
    return m_session.hasBothSides() && m_session.canEdit(otherSide(from)) && sheetIndex(from) >= 0
        && sheetIndex(otherSide(from)) >= 0 && m_cursor.isValid();
}

void TableEditor::tellRefused()
{
    emit message(tr("The cell of this file cannot hold that text."));
}

// Puts the splices in order, and keeps a line ending between all rows.
void TableEditor::apply(TableSide side, TableEdit edit, QHash<int, int> partners)
{
    if (edit.empty()) {
        return;
    }
    std::ranges::stable_sort(edit, [](const TableSplice& one, const TableSplice& other) {
        return std::pair(one.sheet, one.first) < std::pair(other.sheet, other.first);
    });
    const TableDocument& document = m_session.document(side);
    const LineEnding usual = m_session.side(side).content.newLineEnding;
    for (size_t i = 0; i < edit.size(); ++i) {
        const TableSheet& sheet = document.sheet(edit[i].sheet);
        const bool reachesEnd = edit[i].first + edit[i].removed == int(sheet.rows.size());
        const bool isLast = i + 1 == edit.size() || edit[i + 1].sheet != edit[i].sheet;
        if (!isLast || !reachesEnd || sheet.rows.empty()) {
            for (TableRow& row : edit[i].inserted) {
                row.ending = row.ending == LineEnding::None ? usual : row.ending;
            }
            continue;
        }
        // The end of the file stays as it is: with or without a line ending.
        const LineEnding end = sheet.rows.back().ending;
        for (TableRow& row : edit[i].inserted) {
            row.ending = row.ending == LineEnding::None ? usual : row.ending;
        }
        if (!edit[i].inserted.empty()) {
            edit[i].inserted.back().ending = end;
        }
        const bool leavesOldEnd = edit[i].removed == 0 && !edit[i].inserted.empty();
        const bool cutsEnd = edit[i].inserted.empty() && end == LineEnding::None;
        if (end == LineEnding::None && (leavesOldEnd || cutsEnd) && edit[i].first > 0) {
            // The row before it is no longer, or is now, the last one.
            const bool isTaken = i > 0 && edit[i - 1].sheet == edit[i].sheet
                && edit[i - 1].first + edit[i - 1].removed >= edit[i].first;
            if (!isTaken) {
                TableRow before = sheet.rows[size_t(edit[i].first) - 1];
                before.ending = leavesOldEnd ? usual : LineEnding::None;
                edit[i].first -= 1;
                edit[i].removed += 1;
                edit[i].inserted.insert(edit[i].inserted.begin(), before);
            }
        }
    }
    m_session.edit(side, edit, partners);
}

bool TableEditor::setCells(TableSide side, const CellTexts& texts)
{
    const int index = sheetIndex(side);
    if (index < 0 || !m_session.canEdit(side)) {
        return false;
    }
    const TableSheet& sheet = m_session.document(side).sheet(index);
    TableEdit edit;
    bool allTaken = true;
    for (auto row = texts.constBegin(); row != texts.constEnd(); ++row) {
        TableRow changed = sheet.rows[size_t(row.key())];
        for (const auto& [column, text] : row.value()) {
            if (sheet.syntax.cells(changed.text).value(column) == text) {
                continue;
            }
            if (const std::optional<QString> record = sheet.syntax.withCell(changed.text, column, text)) {
                changed.text = *record;
            } else {
                allTaken = false;
            }
        }
        if (changed.text != sheet.rows[size_t(row.key())].text) {
            edit.push_back({index, row.key(), 1, {changed}});
        }
    }
    m_session.edit(side, edit);
    if (!allTaken) {
        tellRefused();
    }
    return allTaken;
}

bool TableEditor::setCell(int row, int column, const QString& text)
{
    const TableSide side = m_cursor.side();
    const int fileRow = m_display.fileRow(side, row);
    const int fileColumn = m_display.fileColumn(side, column);
    if (fileRow < 0 || fileColumn < 0) {
        return false;
    }
    return setCells(side, {{fileRow, {{fileColumn, text}}}});
}

void TableEditor::clearCells()
{
    const auto [firstRow, lastRow] = selectedRows();
    const auto [firstColumn, lastColumn] = selectedColumns();
    CellTexts texts;
    for (int row = firstRow; row <= lastRow; ++row) {
        if (const int fileRow = m_display.fileRow(m_cursor.side(), row); fileRow >= 0) {
            for (int column = firstColumn; column <= lastColumn; ++column) {
                if (const int own = m_display.fileColumn(m_cursor.side(), column); own >= 0) {
                    texts[fileRow].append({own, QString()});
                }
            }
        }
    }
    setCells(m_cursor.side(), texts);
}

void TableEditor::cut()
{
    copy();
    clearCells();
}

void TableEditor::copy() const
{
    const auto [firstRow, lastRow] = selectedRows();
    const auto [firstColumn, lastColumn] = selectedColumns();
    const TableSheet* sheet = m_session.sheet(m_cursor.side(), m_display.sheet());
    if (sheet == nullptr || !m_cursor.isValid()) {
        return;
    }
    if (!m_cursor.hasSelection()) {
        QGuiApplication::clipboard()->setText(m_cursor.text());
        return;
    }
    const TableRecordSyntax syntax = clipboardSyntax();
    QString text;
    for (int row = firstRow; row <= lastRow; ++row) {
        const int fileRow = m_display.fileRow(m_cursor.side(), row);
        if (fileRow < 0) {
            continue;
        }
        const QStringList cells = sheet->cells(fileRow);
        QStringList copied;
        for (int column = firstColumn; column <= lastColumn; ++column) {
            copied.append(cells.value(m_display.fileColumn(m_cursor.side(), column)));
        }
        text += syntax.recordOf(copied).value_or(QString()) + QLatin1Char('\n');
    }
    QGuiApplication::clipboard()->setText(text);
}

void TableEditor::paste()
{
    if (!canModify()) {
        return;
    }
    LineSplitter splitter(0, false);
    splitter.feed(QGuiApplication::clipboard()->text());
    splitter.finish();
    const TableRecordSyntax syntax = clipboardSyntax();
    const std::vector<TableRow> rows = rowsOfLines(splitter.takeLines(), syntax);
    const int firstRow = m_cursor.firstRow();
    const int firstColumn = m_cursor.selection() == TableCursor::Selection::Rows ? 0 : m_cursor.firstColumn();
    CellTexts texts;
    int row = firstRow;
    for (const TableRow& pasted : rows) {
        while (row < m_display.rowCount() && m_display.fileRow(m_cursor.side(), row) < 0) {
            ++row;
        }
        if (row >= m_display.rowCount()) {
            break;
        }
        const QStringList cells = syntax.cells(pasted.text);
        for (int i = 0; i < cells.size() && firstColumn + i < m_display.columnCount(); ++i) {
            if (const int own = m_display.fileColumn(m_cursor.side(), firstColumn + i); own >= 0) {
                texts[m_display.fileRow(m_cursor.side(), row)].append({own, cells.at(i)});
            }
        }
        ++row;
    }
    setCells(m_cursor.side(), texts);
}

// The row as the other side holds it; the cells that side alone has stay as they are.
std::optional<TableRow> TableEditor::convertedRow(TableSide from, int sourceRow, int targetRow) const
{
    const TableSide to = otherSide(from);
    const TableSheet& source = *m_session.sheet(from, m_display.sheet());
    const TableSheet& target = *m_session.sheet(to, m_display.sheet());
    const TableRow& read = source.rows[size_t(sourceRow)];
    TableRow row{{}, m_session.side(to).content.newLineEnding, true};
    if (targetRow >= 0) {
        row = target.rows[size_t(targetRow)];
    }
    const std::vector<TableComparedColumn>& columns = m_display.compared()->columns;
    const bool hasSameColumns = std::ranges::all_of(columns, [](const TableComparedColumn& column) {
        return column.place.left == column.place.right;
    });
    if (source.syntax == target.syntax && (hasSameColumns || target.rows.empty())) {
        row.text = read.text;
        return row;
    }
    const QStringList cells = source.syntax.cells(read.text);
    if (target.rows.empty()) {
        // A new file has no columns yet that the cells could go to.
        const std::optional<QString> record = target.syntax.recordOf(cells);
        row.text = record.value_or(QString());
        return record ? std::optional(row) : std::nullopt;
    }
    if (targetRow < 0) {
        const std::optional<QString> empty = target.syntax.recordOf(QStringList(target.columnCount(), QString()));
        row.text = empty.value_or(QString());
    }
    for (const TableComparedColumn& column : columns) {
        const int sourceColumn = from == TableSide::Left ? column.place.left : column.place.right;
        const int targetColumn = from == TableSide::Left ? column.place.right : column.place.left;
        if (sourceColumn < 0 || targetColumn < 0
            || target.syntax.cells(row.text).value(targetColumn) == cells.value(sourceColumn)) {
            continue;
        }
        const std::optional<QString> text = target.syntax.withCell(row.text, targetColumn, cells.value(sourceColumn));
        if (!text) {
            return std::nullopt;
        }
        row.text = *text;
    }
    return row;
}

void TableEditor::copyRows(TableSide from)
{
    if (!canCopyFrom(from)) {
        return;
    }
    const TableSide to = otherSide(from);
    const int index = sheetIndex(to);
    const TableSheet& target = m_session.document(to).sheet(index);
    const auto [firstRow, lastRow] = selectedRows();
    // New rows by the row of the file they come behind, in their order.
    QMap<int, std::vector<TableRow>> added;
    QHash<int, QList<int>> addedFrom;
    QMap<int, TableSplice> changed;
    bool allTaken = true;
    if (const std::optional<TableRow> header = missingHeader(to)) {
        added[-1].push_back(*header);
        addedFrom[-1].append(-1);
    }
    for (int row = firstRow; row <= lastRow; ++row) {
        const int sourceRow = m_display.fileRow(from, row);
        const int targetRow = m_display.fileRow(to, row);
        if (sourceRow < 0) {
            changed.insert(targetRow, {index, targetRow, 1, {}});
            continue;
        }
        const std::optional<TableRow> converted = convertedRow(from, sourceRow, targetRow);
        if (!converted) {
            allTaken = false;
        } else if (targetRow >= 0) {
            if (converted->text != target.rows[size_t(targetRow)].text) {
                changed.insert(targetRow, {index, targetRow, 1, {*converted}});
            }
        } else {
            const int before = std::max(m_display.fileRowBefore(to, row), headerEnd(to) - 1);
            added[before].push_back(*converted);
            addedFrom[before].append(sourceRow);
        }
    }
    TableEdit edit(changed.begin(), changed.end());
    for (auto rows = added.constBegin(); rows != added.constEnd(); ++rows) {
        edit.push_back({index, rows.key() + 1, 0, rows.value()});
    }
    // Where the new rows come to stand: an added splice comes before the one that starts at the same row.
    std::ranges::sort(edit, [](const TableSplice& one, const TableSplice& other) {
        return std::pair(one.first, one.removed) < std::pair(other.first, other.removed);
    });
    QHash<int, int> partners;
    int shift = 0;
    for (const TableSplice& splice : edit) {
        const QList<int> sources = splice.removed == 0 ? addedFrom.value(splice.first - 1) : QList<int>();
        for (int i = 0; i < sources.size(); ++i) {
            partners.insert(splice.first + shift + i, sources.at(i));
        }
        shift += int(splice.inserted.size()) - splice.removed;
    }
    apply(to, edit, partners);
    if (!allTaken) {
        tellRefused();
    }
}

void TableEditor::copyCells(TableSide from)
{
    if (!canCopyFrom(from)) {
        return;
    }
    const TableSide to = otherSide(from);
    const auto [firstRow, lastRow] = selectedRows();
    const auto [firstColumn, lastColumn] = selectedColumns();
    const TableSheet& source = *m_session.sheet(from, m_display.sheet());
    CellTexts texts;
    for (int row = firstRow; row <= lastRow; ++row) {
        const int sourceRow = m_display.fileRow(from, row);
        const int targetRow = m_display.fileRow(to, row);
        if (sourceRow < 0 || targetRow < 0) {
            continue;
        }
        const QStringList cells = source.cells(sourceRow);
        for (int column = firstColumn; column <= lastColumn; ++column) {
            const int sourceColumn = m_display.fileColumn(from, column);
            const int targetColumn = m_display.fileColumn(to, column);
            if (sourceColumn >= 0 && targetColumn >= 0) {
                texts[targetRow].append({targetColumn, cells.value(sourceColumn)});
            }
        }
    }
    setCells(to, texts);
}

bool TableEditor::copyFile(TableSide from)
{
    const TableSide to = otherSide(from);
    const TableDocument& source = m_session.document(from);
    const TableDocument& target = m_session.document(to);
    if (!m_session.hasBothSides() || !m_session.canEdit(to) || source.sheetCount() != target.sheetCount()) {
        return false;
    }
    TableEdit edit;
    for (int i = 0; i < source.sheetCount(); ++i) {
        if (source.sheet(i).syntax != target.sheet(i).syntax) {
            return false;
        }
        edit.push_back({i, 0, int(target.sheet(i).rows.size()), source.sheet(i).rows});
    }
    m_session.edit(to, edit);
    return true;
}

// Rows and columns ----------------------------------------------------------

void TableEditor::deleteRows()
{
    if (!canEdit()) {
        return;
    }
    const int index = sheetIndex(m_cursor.side());
    const auto [firstRow, lastRow] = selectedRows();
    QMap<int, TableSplice> removed;
    for (int row = firstRow; row <= lastRow; ++row) {
        if (const int fileRow = m_display.fileRow(m_cursor.side(), row); fileRow >= 0) {
            removed.insert(fileRow, {index, fileRow, 1, {}});
        }
    }
    apply(m_cursor.side(), TableEdit(removed.begin(), removed.end()));
}

void TableEditor::insertRow(bool after)
{
    if (!canEdit()) {
        return;
    }
    const TableSide side = m_cursor.side();
    const int index = sheetIndex(side);
    const TableSheet& sheet = m_session.document(side).sheet(index);
    const int columns = std::max(1, sheet.columnCount());
    const TableRow row{sheet.syntax.recordOf(QStringList(columns, QString())).value_or(QString()),
                       m_session.side(side).content.newLineEnding, true};
    int place = m_cursor.isValid() ? m_cursor.fileRow() : int(sheet.rows.size()) - 1;
    if (place < 0) {
        place = std::max(m_display.fileRowBefore(side, m_cursor.row()), headerEnd(side) - 1);
        after = true;
    }
    TableSplice splice{index, place + (after ? 1 : 0), 0, {row}};
    if (const std::optional<TableRow> header = missingHeader(side)) {
        splice.inserted.insert(splice.inserted.begin(), *header);
    }
    apply(side, {splice});
}

bool TableEditor::canChangeColumns() const
{
    if (!canModify()) {
        return false;
    }
    return m_session.sheet(m_cursor.side(), m_display.sheet())->syntax.kind == TableRecordSyntax::Kind::Delimited;
}

void TableEditor::deleteColumns()
{
    if (!canChangeColumns()) {
        return;
    }
    const TableSide side = m_cursor.side();
    const int index = sheetIndex(side);
    const TableSheet& sheet = m_session.document(side).sheet(index);
    QList<int> columns;
    for (int column = m_cursor.firstColumn(); column <= m_cursor.lastColumn(); ++column) {
        if (const int own = m_display.fileColumn(side, column); own >= 0) {
            columns.append(own);
        }
    }
    std::ranges::sort(columns, std::greater());
    TableSplice splice{index, 0, int(sheet.rows.size()), sheet.rows};
    for (TableRow& row : splice.inserted) {
        for (const int column : std::as_const(columns)) {
            row.text = sheet.syntax.withoutColumn(row.text, column).value_or(row.text);
        }
    }
    m_session.edit(side, {splice});
}

void TableEditor::insertColumn(bool after)
{
    if (!canChangeColumns()) {
        return;
    }
    const TableSide side = m_cursor.side();
    const int index = sheetIndex(side);
    const TableSheet& sheet = m_session.document(side).sheet(index);
    const int column = m_display.fileColumn(side, m_cursor.column()) + (after ? 1 : 0);
    TableSplice splice{index, 0, int(sheet.rows.size()), sheet.rows};
    for (TableRow& row : splice.inserted) {
        const std::optional<QString> text = sheet.syntax.withNewColumn(row.text, column);
        if (!text) {
            tellRefused();
            return;
        }
        row.text = *text;
    }
    m_session.edit(side, {splice});
}

void TableEditor::sort(const SortOrder& order)
{
    const TableSide side = m_cursor.side();
    const int column = m_display.fileColumn(side, order.column);
    if (!canEdit() || column < 0) {
        return;
    }
    const int index = sheetIndex(side);
    auto [firstRow, lastRow] = selectedRows();
    if (firstRow == lastRow) {
        firstRow = 0;
        lastRow = m_display.rowCount() - 1;
    }
    std::vector<int> places;
    for (int row = firstRow; row <= lastRow; ++row) {
        if (const int fileRow = m_display.fileRow(side, row); fileRow >= 0) {
            places.push_back(fileRow);
        }
    }
    // Copies for the other thread: the sheet as it is now, how its cells are read.
    const std::shared_ptr<const TableSheet> sheet = m_session.document(side).snapshot()[size_t(index)];
    const TableCellComparer comparer = m_session.comparer();
    const TableColumnHandling handling = m_display.column(order.column).handling;
    const TableSession::ContentStamp stamp = m_session.contentStamp();
    m_session.setWorking(true);
    m_jobs.start([this, side, index, column, order, sheet, comparer, handling, stamp,
                  places = std::move(places)](const folders::JobToken& token) mutable -> folders::BackgroundJobs::Delivery {
        std::ranges::sort(places);
        std::vector<std::pair<TableCellKey, int>> keys;
        keys.reserve(places.size());
        for (const int place : places) {
            if (token.isCancelled()) {
                return {};
            }
            keys.emplace_back(comparer.key(sheet->cells(place).value(column), side == TableSide::Left, handling),
                              place);
        }
        std::ranges::stable_sort(keys, [&order](const auto& one, const auto& other) {
            const int result = compareKeys(one.first, other.first);
            return order.descending ? result > 0 : result < 0;
        });
        auto edit = std::make_shared<TableEdit>();
        for (size_t i = 0; i < places.size(); ++i) {
            if (keys[i].second != places[i]) {
                TableRow row = sheet->rows[size_t(keys[i].second)];
                row.ending = sheet->rows[size_t(places[i])].ending;
                edit->push_back({index, places[i], 1, {row}});
            }
        }
        return [this, side, stamp, edit] {
            m_session.setWorking(false);
            // Tables read anew meanwhile: the order was worked out for others, and is dropped.
            if (m_session.contentStamp() == stamp) {
                m_session.edit(side, *edit);
            }
        };
    });
}

} // namespace chrono_compare
