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

#include "textdocument/text_fragment.h"

// --- Version ------------------------------------------------------------
// text_fragment.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

TextLines textFragment(const QString& text, LineEnding ending)
{
    TextLines lines;
    qsizetype start = 0;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar character = text.at(i);
        if (character != QLatin1Char('\n') && character != QLatin1Char('\r')) {
            continue;
        }
        lines.push_back({text.mid(start, i - start), ending});
        if (character == QLatin1Char('\r') && i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n')) {
            ++i;
        }
        start = i + 1;
    }
    lines.push_back({text.mid(start), LineEnding::None});
    return lines;
}

QString fragmentText(const TextLines& fragment)
{
    QString text;
    for (size_t i = 0; i < fragment.size(); ++i) {
        if (i > 0) {
            text += QLatin1Char('\n');
        }
        text += fragment[i].text;
    }
    return text;
}

} // namespace chrono_compare
