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

#include "tablecompare/table_look.h"

#include "settings/program_scale.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QPainter>
#include <QPalette>

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_look.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

// No one reads more of a cell in its column; the whole of it is in its editor.
constexpr qsizetype longestShown = 1000;
constexpr int padding = 4;

// Every character counts, to show which ones differ.
const LineClassifier& exactClassifier()
{
    static const LineClassifier classifier = [] {
        ImportanceSettings everything;
        everything.leadingWhitespace = true;
        everything.trailingWhitespace = true;
        return LineClassifier(everything, {});
    }();
    return classifier;
}

} // namespace

TableLook::TableLook()
    : TableLook(QFont(), TextColors())
{
}

TableLook::TableLook(const QFont& font, const TextColors& colors)
    : m_fullSize(font)
    , m_font(scaledFont(font))
    , m_colors(colors)
{
    const QFontMetrics metrics(m_font);
    const int space = scaledSize(2);
    m_rowHeight = metrics.height() + 2 * space;
    m_ascent = metrics.ascent() + space;
}

double TableLook::widthOf(const QString& text) const
{
    return QFontMetricsF(m_fullSize).horizontalAdvance(shownText(text)) + 2 * padding + 1;
}

int TableLook::digitsWidth(int digits) const
{
    return QFontMetrics(m_font).horizontalAdvance(QString(digits, QLatin1Char('0')));
}

// On one line, whatever it holds.
QString TableLook::shownText(const QString& text) const
{
    QString shown = text.left(longestShown);
    shown.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    for (QChar& character : shown) {
        if (character == u'\n' || character == u'\r') {
            character = QChar(0x21B5);
        } else if (character == u'\t') {
            character = m_visibleWhitespace ? QChar(0x2192) : QChar(u' ');
        } else if (character == u' ' && m_visibleWhitespace) {
            character = QChar(0x00B7);
        } else if (character.category() == QChar::Other_Control) {
            character = QChar(0xFFFD);
        }
    }
    return shown;
}

QColor TableLook::spotColor(DifferenceKind kind, bool isOrphan) const
{
    if (kind == DifferenceKind::Same) {
        return m_colors.style(TextElement::Gutter).text;
    }
    if (isOrphan) {
        return m_colors.style(TextElement::Orphan).text;
    }
    return m_colors
        .style(kind == DifferenceKind::Important ? TextElement::ImportantDifference
                                                 : TextElement::UnimportantDifference)
        .text;
}

int TableLook::spotSize() const
{
    return std::max(3, m_rowHeight / 4);
}

void TableLook::drawSpot(QPainter& painter, const QPoint& center, const QColor& color) const
{
    const int size = spotSize();
    painter.fillRect(QRect(center.x() - size / 2, center.y() - size / 2, size, size), color);
}

const TextStyle& TableLook::styleOf(const TableCellDrawing& cell) const
{
    if (cell.kind == DifferenceKind::Same) {
        return m_colors.style(TextElement::DefaultText);
    }
    if (cell.isOrphan) {
        return m_colors.style(TextElement::Orphan);
    }
    return m_colors.style(cell.kind == DifferenceKind::Important ? TextElement::ImportantDifference
                                                                : TextElement::UnimportantDifference);
}

void TableLook::drawCell(QPainter& painter, const TableCellDrawing& cell) const
{
    const TextStyle& normal = m_colors.style(TextElement::DefaultText);
    const TextStyle& style = styleOf(cell);
    const bool differs = cell.kind != DifferenceKind::Same;
    QColor background = cell.isStriped && m_colors.useStripes ? m_colors.stripe : normal.background;
    if (differs && style.background.isValid()) {
        background = style.background;
    }
    const TextStyle& selection = m_colors.style(TextElement::Selection);
    const bool systemSelection = cell.isSelected && m_colors.useSystemSelection;
    if (systemSelection) {
        background = QGuiApplication::palette().color(QPalette::Highlight);
    } else if (cell.isSelected && selection.textBackground.isValid()) {
        background = selection.textBackground;
    }
    painter.fillRect(cell.place, background);
    drawGridLines(painter, cell.place);
    if (cell.text.isEmpty()) {
        return;
    }

    QFont font = m_font;
    font.setBold(differs && style.bold);
    font.setItalic(differs && style.italic);
    painter.save();
    painter.setClipRect(cell.place.adjusted(0, 0, -1, -1), Qt::IntersectClip);
    painter.setFont(font);
    const QFontMetrics metrics(font);
    const QString shown = shownText(cell.text);
    const int space = scaledSize(padding);
    const int width = metrics.horizontalAdvance(shown);
    const bool fits = width + 2 * space <= cell.place.width();
    int x = cell.isNumber && fits ? cell.place.right() - space - width : cell.place.left() + space;
    const int y = cell.place.top() + m_ascent;
    const auto draw = [&](const QString& part, const QColor& color, const QColor& behind) {
        const int partWidth = metrics.horizontalAdvance(part);
        if (behind.isValid() && !cell.isSelected) {
            painter.fillRect(QRect(x, cell.place.top(), partWidth, cell.place.height() - 1), behind);
        }
        painter.setPen(color);
        painter.drawText(x, y, part);
        x += partWidth;
    };
    QColor textColor = normal.text;
    if (systemSelection) {
        draw(shown, QGuiApplication::palette().color(QPalette::HighlightedText), {});
    } else if (!differs) {
        draw(shown, textColor, {});
    } else if (!cell.hasOther || shown.size() != cell.text.size()) {
        draw(shown, style.text.isValid() ? style.text : textColor, style.textBackground);
    } else {
        // Only the characters that differ.
        const QList<LineDifference> differences =
            cell.isLeft ? lineDifferences(exactClassifier(), {cell.text, {}}, {cell.other, {}})
                        : lineDifferences(exactClassifier(), {cell.other, {}}, {cell.text, {}});
        qsizetype done = 0;
        for (const LineDifference& difference : differences) {
            const int start = cell.isLeft ? difference.leftStart : difference.rightStart;
            const int length = cell.isLeft ? difference.leftLength : difference.rightLength;
            draw(shown.mid(done, start - done), textColor, {});
            draw(shown.mid(start, length), style.text.isValid() ? style.text : textColor, style.textBackground);
            done = start + length;
        }
        draw(shown.mid(done), textColor, {});
    }
    painter.restore();
}

void TableLook::drawGap(QPainter& painter, const QRect& place) const
{
    const TextStyle& gap = m_colors.style(TextElement::Gap);
    const QColor background =
        gap.background.isValid() ? gap.background : m_colors.style(TextElement::DefaultText).background;
    painter.fillRect(place, background);
    painter.fillRect(place, QBrush(gap.text, Qt::BDiagPattern));
    drawGridLines(painter, place);
}

void TableLook::drawGridLines(QPainter& painter, const QRect& place) const
{
    painter.fillRect(QRect(place.right(), place.top(), 1, place.height()), m_colors.columnLine);
    painter.fillRect(QRect(place.left(), place.bottom(), place.width(), 1), m_colors.columnLine);
}

void TableLook::drawHeader(QPainter& painter, const QRect& place, const QString& name, DifferenceKind kind,
                           bool namesDiffer) const
{
    const TextStyle& gutter = m_colors.style(TextElement::Gutter);
    painter.fillRect(place, gutter.background);
    drawGridLines(painter, place);
    painter.save();
    painter.setClipRect(place.adjusted(0, 0, -1, -1), Qt::IntersectClip);
    const int space = scaledSize(padding);
    const int size = spotSize();
    drawSpot(painter, QPoint(place.left() + space + size / 2, place.center().y()),
             spotColor(namesDiffer ? DifferenceKind::Important : kind, false));
    painter.setFont(m_font);
    const QColor different = m_colors.style(TextElement::ImportantDifference).text;
    painter.setPen(namesDiffer && different.isValid() ? different : gutter.text);
    painter.drawText(place.adjusted(2 * space + size, 0, 0, 0), int(Qt::AlignLeft | Qt::AlignVCenter) | Qt::TextSingleLine,
                     shownText(name));
    painter.restore();
}

void TableLook::drawFrame(QPainter& painter, const QRect& place, bool isActive) const
{
    const QColor color = isActive ? m_colors.style(TextElement::DefaultText).text
                                  : m_colors.style(TextElement::Current).text;
    const int width = std::max(1, scaledSize(1));
    QRect frame = place.adjusted(0, 0, -1, -1);
    for (int i = 0; i < width + (isActive ? 0 : 1); ++i) {
        painter.setPen(color);
        painter.drawRect(frame.adjusted(i, i, -i, -i));
    }
}

} // namespace chrono_compare
