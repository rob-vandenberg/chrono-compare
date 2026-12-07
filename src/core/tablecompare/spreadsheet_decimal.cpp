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

#include "tablecompare/spreadsheet_decimal.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// spreadsheet_decimal.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

SpreadsheetDecimal::SpreadsheetDecimal(double value)
{
    const QString text = QString::number(value, 'e', significantDigits - 1);
    const qsizetype e = text.indexOf(u'e');
    digits = text.left(e).remove(u'.');
    exponent = value == 0 ? 0 : text.mid(e + 1).toInt() + 1;
}

void SpreadsheetDecimal::round(int places)
{
    const int kept = exponent + places;
    if (kept >= digits.size()) {
        return;
    }
    if (kept < 0) {
        digits = QStringLiteral("0");
        exponent = 0;
        return;
    }
    const bool up = digits.at(kept) >= u'5';
    digits.truncate(kept);
    if (up) {
        qsizetype i = kept - 1;
        while (i >= 0 && digits.at(i) == u'9') {
            digits[i--] = u'0';
        }
        if (i >= 0) {
            digits[i] = QChar(digits.at(i).unicode() + 1);
        } else {
            digits.prepend(u'1');
            ++exponent;
        }
    }
    if (digits.isEmpty()) {
        digits = QStringLiteral("0");
        exponent = 0;
    }
}

QString SpreadsheetDecimal::beforePoint() const
{
    QString result = exponent > 0 ? digits.left(exponent).leftJustified(exponent, u'0') : QString();
    while (result.startsWith(u'0')) {
        result.remove(0, 1);
    }
    return result;
}

QString SpreadsheetDecimal::afterPoint(int places) const
{
    const QString zeros(std::clamp(-exponent, 0, places), u'0');
    return (zeros + digits.mid(std::max(0, exponent))).left(places).leftJustified(places, u'0');
}

} // namespace chrono_compare
