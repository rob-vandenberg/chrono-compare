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

#include "tablecompare/table_record.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_record.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// The place of the closing qualifier, or -1.
qsizetype TableRecordSyntax::closingQualifier(QStringView record, qsizetype opening) const
{
    for (qsizetype i = opening + 1; i < record.size(); ++i) {
        if (record.at(i) != qualifier) {
            continue;
        }
        if (i + 1 < record.size() && record.at(i + 1) == qualifier) {
            ++i;
        } else {
            return i;
        }
    }
    return -1;
}

std::vector<TableField> TableRecordSyntax::fields(QStringView record) const
{
    return kind == Kind::Fixed ? fixedFields(record) : delimitedFields(record);
}

std::vector<TableField> TableRecordSyntax::delimitedFields(QStringView record) const
{
    std::vector<TableField> result;
    const qsizetype size = record.size();
    const auto isSpace = [&](qsizetype i) { return record.at(i).isSpace() && !isDelimiter(record.at(i)); };
    qsizetype position = 0;
    if (consecutiveAsOne) {
        while (position < size && isDelimiter(record.at(position))) {
            ++position;
        }
    }
    for (;;) {
        qsizetype start = position;
        while (trims && start < size && isSpace(start)) {
            ++start;
        }
        qsizetype searchFrom = start;
        bool quoted = false;
        if (!qualifier.isNull() && start < size && record.at(start) == qualifier) {
            if (const qsizetype closing = closingQualifier(record, start); closing >= 0) {
                quoted = true;
                searchFrom = closing + 1;
            }
        }
        qsizetype end = searchFrom;
        while (end < size && !isDelimiter(record.at(end))) {
            ++end;
        }
        qsizetype last = end;
        while (trims && last > std::max(start, searchFrom) && isSpace(last - 1)) {
            --last;
        }
        result.push_back({start, last - start, quoted});
        if (end >= size) {
            return result;
        }
        position = end + 1;
        if (consecutiveAsOne) {
            while (position < size && isDelimiter(record.at(position))) {
                ++position;
            }
            if (position >= size) {
                return result;
            }
        }
    }
}

std::vector<TableField> TableRecordSyntax::fixedFields(QStringView record) const
{
    std::vector<TableField> result;
    qsizetype start = 0;
    for (size_t column = 0; column <= widths.size(); ++column) {
        const bool isRest = column == widths.size();
        if (start >= record.size() && column > 0) {
            break;
        }
        const qsizetype end = isRest ? record.size() : std::min<qsizetype>(record.size(), start + widths[column]);
        qsizetype first = start;
        qsizetype last = end;
        while (first < last && record.at(first).isSpace()) {
            ++first;
        }
        while (last > first && record.at(last - 1).isSpace()) {
            --last;
        }
        result.push_back({first, last - first, false});
        start = end;
    }
    return result;
}

QString TableRecordSyntax::value(QStringView record, const TableField& field) const
{
    const QStringView text = record.mid(field.start, field.length);
    if (!field.quoted) {
        return text.toString();
    }
    const qsizetype closing = closingQualifier(text, 0);
    QString result = text.mid(1, closing - 1).toString();
    result.replace(QString(2, qualifier), QString(qualifier));
    return result + text.mid(closing + 1);
}

QStringList TableRecordSyntax::cells(QStringView record) const
{
    QStringList result;
    for (const TableField& field : fields(record)) {
        result.append(value(record, field));
    }
    return result;
}

std::optional<QString> TableRecordSyntax::withCell(const QString& record, int column, const QString& value) const
{
    return kind == Kind::Fixed ? withFixedCell(record, column, value) : withDelimitedCell(record, column, value);
}

std::optional<QString> TableRecordSyntax::withDelimitedCell(const QString& record, int column,
                                                           const QString& value) const
{
    QString text = record;
    std::vector<TableField> all = fields(text);
    if (size_t(column) >= all.size() && value.isEmpty()) {
        return text;
    }
    while (size_t(column) >= all.size()) {
        if (delimiters.isEmpty() || (consecutiveAsOne && qualifier.isNull())) {
            return std::nullopt;
        }
        text += delimiters.front();
        if (consecutiveAsOne) {
            text += QString(2, qualifier);
        }
        const size_t before = all.size();
        all = fields(text);
        if (all.size() <= before) {
            return std::nullopt; // an open quote takes it all
        }
    }
    const TableField& field = all[size_t(column)];
    const auto needsQuotes = [&] {
        if (value.isEmpty()) {
            return consecutiveAsOne && all.size() > 1;
        }
        if (trims && (value.front().isSpace() || value.back().isSpace())) {
            return true;
        }
        return std::ranges::any_of(value, [this](QChar character) {
            return isDelimiter(character) || character == u'\n' || character == u'\r'
                || (!qualifier.isNull() && character == qualifier);
        });
    };
    const bool isNeeded = needsQuotes();
    if (isNeeded && qualifier.isNull()) {
        return std::nullopt;
    }
    QString written = value;
    if (isNeeded || (field.quoted && !qualifier.isNull())) {
        written.replace(QString(qualifier), QString(2, qualifier));
        written = qualifier + written + qualifier;
    }
    text.replace(field.start, field.length, written);
    return text;
}

std::optional<QString> TableRecordSyntax::withFixedCell(const QString& record, int column, const QString& value) const
{
    if (value.contains(QLatin1Char('\n')) || value.contains(QLatin1Char('\r')) || size_t(column) > widths.size()) {
        return std::nullopt;
    }
    qsizetype start = 0;
    for (int before = 0; before < column; ++before) {
        start += widths[size_t(before)];
    }
    const bool isRest = size_t(column) == widths.size();
    const qsizetype width =
        isRest ? std::max<qsizetype>(value.size(), record.size() - start) : widths[size_t(column)];
    if (value.size() > width) {
        return std::nullopt;
    }
    if (value.isEmpty() && start >= record.size()) {
        return record;
    }
    QString text = record;
    const QString old = text.mid(start, width);
    // Numbers stand at the right of their column.
    const bool atRight =
        old.size() == width && !old.trimmed().isEmpty() && old.front().isSpace() && !old.back().isSpace();
    if (text.size() < start) {
        text += QString(start - text.size(), QLatin1Char(' '));
    }
    QString written = value;
    if (atRight) {
        written = value.rightJustified(width);
    } else if (text.size() > start + width) {
        written = value.leftJustified(width);
    } else {
        written = value.leftJustified(std::max<qsizetype>(0, text.size() - start));
    }
    text.replace(start, old.size(), written);
    return text;
}

std::optional<QString> TableRecordSyntax::recordOf(const QStringList& cells) const
{
    QString record;
    if (kind == Kind::Delimited && cells.size() > 1 && !delimiters.isEmpty()) {
        // An empty record with that many cells first.
        const QString empty = consecutiveAsOne && !qualifier.isNull() ? QString(2, qualifier) : QString();
        record = empty;
        for (qsizetype i = 1; i < cells.size(); ++i) {
            record += delimiters.front() + empty;
        }
        if (fields(record).size() != size_t(cells.size())) {
            return std::nullopt;
        }
    }
    for (qsizetype column = 0; column < cells.size(); ++column) {
        const std::optional<QString> next = withCell(record, int(column), cells.at(column));
        if (!next) {
            return std::nullopt;
        }
        record = *next;
    }
    return record;
}

std::optional<QString> TableRecordSyntax::withoutColumn(const QString& record, int column) const
{
    const std::vector<TableField> all = fields(record);
    if (kind == Kind::Fixed) {
        return std::nullopt; // the columns of all rows would move
    }
    if (size_t(column) >= all.size()) {
        return record;
    }
    if (all.size() == 1) {
        return QString();
    }
    const auto delimiterBefore = [&](size_t index) {
        qsizetype place = all[index].start - 1;
        while (!isDelimiter(record.at(place))) {
            --place;
        }
        return place;
    };
    const size_t index = size_t(column);
    QString text = record;
    if (index + 1 < all.size()) {
        const qsizetype from = index == 0 ? 0 : delimiterBefore(index) + 1;
        text.remove(from, delimiterBefore(index + 1) + 1 - from);
    } else {
        text.truncate(delimiterBefore(index));
    }
    return text;
}

std::optional<QString> TableRecordSyntax::withNewColumn(const QString& record, int column) const
{
    if (kind == Kind::Fixed || delimiters.isEmpty() || (consecutiveAsOne && qualifier.isNull())) {
        return std::nullopt;
    }
    const QString empty = consecutiveAsOne ? QString(2, qualifier) : QString();
    const std::vector<TableField> all = fields(record);
    if (size_t(column) > all.size()) {
        return record; // the row is shorter than that
    }
    QString text = record;
    if (size_t(column) == all.size()) {
        return text + delimiters.front() + empty;
    }
    qsizetype place = all[size_t(column)].start;
    while (place > 0 && !isDelimiter(record.at(place - 1))) {
        --place;
    }
    text.insert(place, empty + delimiters.front());
    return text;
}

bool TableRecordSyntax::isOpen(QStringView record) const
{
    if (kind == Kind::Fixed || qualifier.isNull() || !record.contains(qualifier)) {
        return false;
    }
    bool atStart = true;
    for (qsizetype i = 0; i < record.size(); ++i) {
        const QChar character = record.at(i);
        if (atStart && character == qualifier) {
            const qsizetype closing = closingQualifier(record, i);
            if (closing < 0) {
                return true;
            }
            i = closing;
            atStart = false;
        } else if (isDelimiter(character)) {
            atStart = true;
        } else if (!trims || !character.isSpace()) {
            atStart = false;
        }
    }
    return false;
}

} // namespace chrono_compare
