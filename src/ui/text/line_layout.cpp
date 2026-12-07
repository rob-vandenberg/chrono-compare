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

#include "text/line_layout.h"

#include <QPainter>
#include <QTextOption>

#include <algorithm>

// --- Version ------------------------------------------------------------
// line_layout.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

// From here on a line is measured by itself even when it holds other scripts,
// so that a line of a megabyte does not stop the window.
constexpr int longLine = 20000;

// The character that starts at a place; a lone or second half stands for itself.
char32_t characterAt(QStringView line, qsizetype column)
{
    const QChar unit = line.at(column);
    if (unit.isHighSurrogate() && column + 1 < line.size() && line.at(column + 1).isLowSurrogate()) {
        return QChar::surrogateToUcs4(unit, line.at(column + 1));
    }
    return unit.unicode();
}

bool isSecondHalf(QStringView line, qsizetype column)
{
    return column > 0 && line.at(column).isLowSurrogate() && line.at(column - 1).isHighSurrogate();
}

void layOut(QTextLayout& layout)
{
    layout.beginLayout();
    QTextLine line = layout.createLine();
    line.setPosition({0, 0});
    layout.endLayout();
}

} // namespace

LineLayout::LineLayout(const QString& line, const TextMetrics& metrics, qreal wrapWidth)
    : m_text(shownText(line))
    , m_metrics(metrics)
    , m_starts(partStarts(m_text, metrics, wrapWidth))
{
    if (line.size() >= longLine || metrics.isGrid(m_text)) {
        m_places.reserve(size_t(m_text.size()) + 1);
        qreal x = 0;
        for (qsizetype column = 0; column < m_text.size(); ++column) {
            m_places.push_back(x);
            if (!isSecondHalf(m_text, column)) {
                x = metrics.advanced(x, characterAt(m_text, column));
            }
        }
        m_places.push_back(x);
        return;
    }
    QTextOption option;
    option.setTabStopDistance(metrics.tabWidth());
    option.setWrapMode(QTextOption::NoWrap);
    for (int part = 0; part < partCount(); ++part) {
        const QString text = m_text.mid(partStart(part), partEnd(part) - partStart(part));
        auto layout = std::make_unique<QTextLayout>(text, metrics.font());
        layout->setTextOption(option);
        layout->setCacheEnabled(true);
        layOut(*layout);
        m_layouts.push_back(std::move(layout));
    }
}

std::vector<int> LineLayout::partStarts(QStringView line, const TextMetrics& metrics, qreal wrapWidth)
{
    std::vector<int> starts{0};
    if (wrapWidth <= 0 || metrics.fits(line, wrapWidth)) {
        return starts;
    }
    const qreal room = std::max(wrapWidth, metrics.spaceWidth() * 2);
    qreal x = 0;
    qreal partX = 0;      // where the part starts on the unwrapped line
    int breakColumn = 0;  // the last place the part may end
    qreal breakX = 0;
    for (int column = 0; column < line.size(); ++column) {
        if (isSecondHalf(line, column)) {
            continue;
        }
        const bool isSpace = line.at(column).isSpace();
        const qreal next = metrics.advanced(x, characterAt(line, column));
        if (next - partX > room && !isSpace && column > starts.back()) {
            if (breakColumn > starts.back()) {
                starts.push_back(breakColumn);
                partX = breakX;
            }
            if (next - partX > room && column > starts.back()) {
                starts.push_back(column);
                partX = x;
            }
        }
        x = next;
        if (isSpace) {
            breakColumn = column + 1;
            breakX = x;
        }
    }
    return starts;
}

int LineLayout::partOf(int column) const
{
    const auto next = std::upper_bound(m_starts.begin(), m_starts.end(), column);
    return std::max(0, int(next - m_starts.begin()) - 1);
}

int LineLayout::partEnd(int part) const
{
    return part + 1 < partCount() ? m_starts[size_t(part) + 1] : int(m_text.size());
}

qreal LineLayout::xOf(int column, int part) const
{
    // Behind the end of the line: as if spaces stood there.
    const int beyond = std::max(0, column - int(m_text.size()));
    column = std::min(column, int(m_text.size()));
    qreal x = 0;
    if (!m_layouts.empty()) {
        const int start = partStart(part);
        const int within = std::clamp(column, start, partEnd(part)) - start;
        x = m_layouts[size_t(part)]->lineAt(0).cursorToX(within);
    } else {
        x = m_places[size_t(column)] - m_places[size_t(partStart(part))];
    }
    return x + beyond * m_metrics.spaceWidth();
}

int LineLayout::columnAt(int part, qreal x) const
{
    const int start = partStart(part);
    const int end = partEnd(part);
    int column = 0;
    if (!m_layouts.empty()) {
        column = start + m_layouts[size_t(part)]->lineAt(0).xToCursor(x);
    } else {
        const qreal place = x + m_places[size_t(start)];
        const auto first = m_places.begin() + start;
        const auto next = std::lower_bound(first, m_places.begin() + end + 1, place);
        column = int(next - m_places.begin());
        if (column > start && (column > end || place - m_places[size_t(column) - 1] < m_places[size_t(column)] - place)) {
            --column;
        }
        if (column < m_text.size() && column > start && isSecondHalf(m_text, column)) {
            --column;
        }
    }
    // The place behind the last character of a wrapped part belongs to the next part.
    const int last = part + 1 < partCount() ? std::max(start, end - 1) : end;
    return std::clamp(column, start, last);
}

qreal LineLayout::width() const
{
    if (m_layouts.empty()) {
        return m_places.back();
    }
    qreal width = 0;
    for (const auto& layout : m_layouts) {
        width = std::max(width, layout->lineAt(0).naturalTextWidth());
    }
    return width;
}

void LineLayout::draw(QPainter& painter, QPointF origin, int part, const std::vector<StyledRun>& runs, qreal left,
                      qreal right) const
{
    if (m_layouts.empty()) {
        drawGrid(painter, origin, part, runs, left, right);
        return;
    }
    const int start = partStart(part);
    const int length = partEnd(part) - start;
    QList<QTextLayout::FormatRange> formats;
    for (const StyledRun& run : runs) {
        QTextLayout::FormatRange range;
        range.start = std::clamp(run.start - start, 0, length);
        range.length = std::clamp(run.start + run.length - start, 0, length) - range.start;
        range.format.setForeground(run.text);
        if (run.background.isValid()) {
            range.format.setBackground(run.background);
        }
        if (run.bold) {
            range.format.setFontWeight(QFont::Bold);
        }
        range.format.setFontItalic(run.italic);
        formats.append(range);
    }
    // New formats undo the layout.
    QTextLayout& layout = *m_layouts[size_t(part)];
    layout.setFormats(formats);
    layOut(layout);
    const QTextLine line = layout.lineAt(0);
    line.draw(&painter, {origin.x(), origin.y() - line.ascent()});
}

void LineLayout::drawGrid(QPainter& painter, QPointF origin, int part, const std::vector<StyledRun>& runs, qreal left,
                          qreal right) const
{
    const qreal partPlace = m_places[size_t(partStart(part))];
    const auto xAt = [&](int column) { return origin.x() + m_places[size_t(column)] - partPlace; };
    const auto begin = m_places.begin();
    int from = int(std::upper_bound(begin, m_places.end(), left - origin.x() + partPlace) - begin) - 1;
    int to = int(std::lower_bound(begin, m_places.end(), right - origin.x() + partPlace) - begin);
    from = std::max(from, partStart(part));
    to = std::min(to, partEnd(part));
    for (const StyledRun& run : runs) {
        int column = std::max(run.start, from);
        const int end = std::min(run.start + run.length, to);
        if (column >= end) {
            continue;
        }
        if (run.background.isValid()) {
            painter.fillRect(QRectF(xAt(column), origin.y() - m_metrics.ascent(), xAt(end) - xAt(column),
                                    m_metrics.lineHeight()),
                             run.background);
        }
        QFont font = m_metrics.font();
        font.setBold(run.bold || font.bold());
        font.setItalic(run.italic || font.italic());
        painter.setFont(font);
        painter.setPen(run.text);
        const bool alone = run.bold || run.italic;
        while (column < end) {
            // What stands together without a tab, or anything of its own width.
            int stop = column;
            while (stop < end && m_text.at(stop) != QLatin1Char('\t') && m_text.at(stop).unicode() < 0x100
                   && (!alone || stop == column)) {
                ++stop;
            }
            if (stop == column) {
                stop = column + 1;
                if (stop < m_text.size() && isSecondHalf(m_text, stop)) {
                    ++stop;
                }
            }
            const QString piece = m_text.mid(column, stop - column);
            if (piece != QLatin1String("\t") && !piece.trimmed().isEmpty()) {
                painter.drawText(QPointF(xAt(column), origin.y()), piece);
            }
            column = stop;
        }
    }
}

} // namespace chrono_compare
