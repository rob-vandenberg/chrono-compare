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

#include <QChar>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

// --- Version ------------------------------------------------------------
// table_record.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// Where a cell stands in its record, without the whitespace around it.
struct TableField
{
    qsizetype start = 0;
    qsizetype length = 0;
    bool quoted = false;
};

// How the cells of a row stand in the text of the row. A cell is changed in that text, so that everything
// else of the row stays as it was read.
struct TableRecordSyntax
{
    enum class Kind { Delimited, Fixed };

    Kind kind = Kind::Delimited;
    QString delimiters = QStringLiteral(",");
    QChar qualifier{}; // null: none
    bool consecutiveAsOne = false;
    bool trims = true; // the whitespace around a cell is no part of it
    std::vector<int> widths{}; // Fixed; what comes after them is one more column

    bool operator==(const TableRecordSyntax& other) const = default;

    std::vector<TableField> fields(QStringView record) const;
    QString value(QStringView record, const TableField& field) const;
    QStringList cells(QStringView record) const;
    // Nothing when the cell cannot hold the value in this syntax.
    std::optional<QString> withCell(const QString& record, int column, const QString& value) const;
    std::optional<QString> recordOf(const QStringList& cells) const;
    // A column taken out, or an empty one put before `column`.
    std::optional<QString> withoutColumn(const QString& record, int column) const;
    std::optional<QString> withNewColumn(const QString& record, int column) const;
    // Whether a quoted cell is still open at the end: the record goes on in the next line.
    bool isOpen(QStringView record) const;

private:
    bool isDelimiter(QChar character) const { return delimiters.contains(character); }
    std::vector<TableField> delimitedFields(QStringView record) const;
    std::vector<TableField> fixedFields(QStringView record) const;
    std::optional<QString> withDelimitedCell(const QString& record, int column, const QString& value) const;
    std::optional<QString> withFixedCell(const QString& record, int column, const QString& value) const;
    qsizetype closingQualifier(QStringView record, qsizetype opening) const;
};

} // namespace chrono_compare
