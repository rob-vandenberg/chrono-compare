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

#include "files/text_lines.h"

#include <algorithm>
#include <array>

// --- Version ------------------------------------------------------------
// text_lines.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr char16_t controlZ = 0x1A;

// Unix, Windows, Mac.
std::array<size_t, 3> countEndings(const TextLines& lines)
{
    std::array<size_t, 3> counts{};
    for (const TextLine& line : lines) {
        if (line.ending == LineEnding::LineFeed)
            ++counts[0];
        else if (line.ending == LineEnding::CarriageReturnLineFeed)
            ++counts[1];
        else if (line.ending == LineEnding::CarriageReturn)
            ++counts[2];
    }
    return counts;
}

bool isBlank(QChar character)
{
    return character == u' ' || character == u'\t';
}

} // namespace

QString lineEndingText(LineEnding ending)
{
    switch (ending) {
    case LineEnding::LineFeed:
        return QStringLiteral("\n");
    case LineEnding::CarriageReturnLineFeed:
        return QStringLiteral("\r\n");
    case LineEnding::CarriageReturn:
        return QStringLiteral("\r");
    case LineEnding::None:
    case LineEnding::Artificial:
        break;
    }
    return {};
}

LineEnding dominantLineEnding(const TextLines& lines)
{
    const std::array<size_t, 3> counts = countEndings(lines);
    if (counts[1] > counts[0] && counts[1] >= counts[2])
        return LineEnding::CarriageReturnLineFeed;
    if (counts[2] > counts[0])
        return LineEnding::CarriageReturn;
    return LineEnding::LineFeed;
}

bool hasMixedLineEndings(const TextLines& lines)
{
    const std::array<size_t, 3> counts = countEndings(lines);
    return std::ranges::count_if(counts, [](size_t count) { return count > 0; }) > 1;
}

void convertLineEndings(TextLines& lines, LineEnding ending)
{
    for (TextLine& line : lines) {
        if (line.ending != LineEnding::None && line.ending != LineEnding::Artificial)
            line.ending = ending;
    }
}

void trimTrailingWhitespace(TextLines& lines)
{
    for (TextLine& line : lines) {
        if (line.ending == LineEnding::Artificial)
            continue; // the real line goes on
        qsizetype length = line.text.size();
        while (length > 0 && isBlank(line.text[length - 1]))
            --length;
        line.text.truncate(length);
    }
}

void convertLeadingSpacesToTabs(TextLines& lines, int tabStop)
{
    if (tabStop < 1)
        return;
    bool isContinuation = false;
    for (TextLine& line : lines) {
        if (!isContinuation) {
            qsizetype length = 0;
            qsizetype column = 0;
            for (; length < line.text.size() && isBlank(line.text[length]); ++length)
                column = line.text[length] == u'\t' ? (column / tabStop + 1) * tabStop : column + 1;
            line.text.replace(0, length, QString(column / tabStop, u'\t') + QString(column % tabStop, u' '));
        }
        isContinuation = line.ending == LineEnding::Artificial;
    }
}

LineSplitter::LineSplitter(int charactersPerLineLimit, bool controlZIsEndOfFile)
    : m_limit(std::max(0, charactersPerLineLimit)), m_controlZIsEndOfFile(controlZIsEndOfFile)
{
}

void LineSplitter::append(const QChar* begin, qsizetype length)
{
    while (m_limit > 0 && m_line.size() + length > m_limit) {
        qsizetype room = std::max<qsizetype>(0, m_limit - m_line.size());
        // A character of two units is not cut in two.
        if (room > 0 && begin[room].isLowSurrogate() && begin[room - 1].isHighSurrogate())
            --room;
        if (room == 0 && m_line.isEmpty())
            room = std::min<qsizetype>(length, 2);
        m_line.append(begin, room);
        begin += room;
        length -= room;
        if (length == 0)
            return;
        endLine(LineEnding::Artificial);
    }
    m_line.append(begin, length);
}

void LineSplitter::endLine(LineEnding ending)
{
    m_line.squeeze();
    m_lines.push_back({std::move(m_line), ending});
    m_line = QString();
}

void LineSplitter::feed(const QString& text)
{
    if (m_ended) {
        m_textAfterEnd.append(text);
        return;
    }
    const QChar* const begin = text.constData();
    const qsizetype size = text.size();
    qsizetype start = 0;
    for (qsizetype index = 0; index < size; ++index) {
        const char16_t unit = begin[index].unicode();
        if (m_afterCarriageReturn) {
            m_afterCarriageReturn = false;
            if (unit == u'\n') {
                endLine(LineEnding::CarriageReturnLineFeed);
                start = index + 1;
                continue;
            }
            endLine(LineEnding::CarriageReturn);
        }
        if (unit == u'\n' || unit == u'\r') {
            append(begin + start, index - start);
            start = index + 1;
            if (unit == u'\n')
                endLine(LineEnding::LineFeed);
            else
                m_afterCarriageReturn = true;
        } else if (unit == controlZ && m_controlZIsEndOfFile) {
            append(begin + start, index - start);
            m_ended = true;
            m_textAfterEnd = text.mid(index);
            return;
        }
    }
    append(begin + start, size - start);
}

void LineSplitter::finish()
{
    if (m_afterCarriageReturn)
        endLine(LineEnding::CarriageReturn);
    else if (!m_line.isEmpty())
        endLine(LineEnding::None);
    m_afterCarriageReturn = false;
}

} // namespace chrono_compare
