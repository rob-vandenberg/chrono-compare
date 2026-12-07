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

#include <QStringView>

#include <optional>

// --- Version ------------------------------------------------------------
// table_values.h 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Tells how the region writes
// v0.2.27: Initial release

namespace chrono_compare {

// Reads the numbers and the dates of cells, as the region of the file format writes them.
class TableValueReader
{
public:
    TableValueReader() = default;
    explicit TableValueReader(const TableFormatSettings& settings);

    // Not a text of digits that starts with a zero, such as an article number.
    std::optional<double> number(QStringView text) const;
    // In seconds; the date alone, or with a time.
    std::optional<qint64> date(QStringView text) const;

    const QString& decimalSeparator() const { return m_decimal; }
    const QString& thousandsSeparator() const { return m_thousands; }
    TableFormatSettings::DateOrder dateOrder() const { return m_order; }
    const QString& dateSeparator() const { return m_dateSeparator; }

    bool operator==(const TableValueReader& other) const = default;

private:
    QString m_decimal = QStringLiteral(".");
    QString m_thousands = QStringLiteral(",");
    TableFormatSettings::DateOrder m_order = TableFormatSettings::DateOrder::MonthDayYear;
    QString m_dateSeparator = QStringLiteral("/");
};

} // namespace chrono_compare
