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

#include "frame/command_icon.h"
#include "settings/exact_font.h"
#include "settings/program_scale.h"
#include "text/text_pane.h"
#include "text/text_pane_link.h"
#include "textdocument/line_columns.h"

#include <QPainter>
#include <QPaintEvent>
#include <QScrollBar>

#include <set>

// --- Version ------------------------------------------------------------
// text_pane_paint.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.16: Lines shown with numbers of their own
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

constexpr int textMargin = 2;
constexpr int bookmarkSize = 13;
// Beyond this many characters only what is on the screen gets its colors.
constexpr int edgeCharacters = 4;

void apply(StyledRun& run, const TextStyle& style)
{
    if (style.text.isValid()) {
        run.text = style.text;
    }
    if (style.textBackground.isValid()) {
        run.background = style.textBackground;
    }
    run.bold = run.bold || style.bold;
    run.italic = run.italic || style.italic;
}

QChar endingMark(LineEnding ending)
{
    switch (ending) {
    case LineEnding::LineFeed:
        return QChar(0x00b6);
    case LineEnding::CarriageReturnLineFeed:
        return QChar(0x00a4);
    case LineEnding::CarriageReturn:
        return QChar(0x00ab);
    case LineEnding::None:
    case LineEnding::Artificial:
        break;
    }
    return {};
}

} // namespace

void TextPane::paintEvent(QPaintEvent* event)
{
    QPainter painter(viewport());
    const QRect area = event->rect();
    const QColor gutter = m_colors.style(TextElement::Gutter).background;
    painter.fillRect(area, gutter);
    const int lineHeight = m_metrics->lineHeight();
    const int total = m_rows->rowCount() == 0 ? 0 : heights().total();
    int screenLine = std::max(0, screenLineAt(area.top()));
    for (; screenLine < total && yOfScreenLine(screenLine) <= area.bottom(); ++screenLine) {
        const RowHeights::Place place = heights().placeAt(screenLine);
        if (place.row < m_rows->rowCount()) {
            paintRow(painter, place.row, place.part, yOfScreenLine(screenLine));
        }
    }
    const QRect text = textRectangle();
    const int below = yOfScreenLine(total);
    if (m_settings.columnLine > 0) {
        const int x = text.left() + scaledSize(textMargin) + qRound(m_settings.columnLine * m_metrics->spaceWidth())
                      - horizontalScrollBar()->value();
        if (x >= text.left()) {
            painter.setPen(m_colors.columnLine);
            painter.drawLine(x, 0, x, std::min(below, text.bottom()));
        }
    }
    painter.setClipRect(text);
    paintCaret(painter);
    if (m_dropPlace) {
        const int row = m_rows->rowOfLine(m_dropPlace->line);
        const LineLayout& layout = layoutOf(m_dropPlace->line);
        const int part = layout.partOf(m_dropPlace->column);
        const qreal x = text.left() + scaledSize(textMargin) + layout.xOf(m_dropPlace->column, part) - horizontalScrollBar()->value();
        painter.fillRect(QRectF(x, yOfScreenLine(heights().startOfRow(row) + part), 2, lineHeight),
                         m_colors.bookmark);
    }
    if (isDimmed()) {
        painter.setClipping(false);
        painter.fillRect(area, QColor(0, 0, 0, 255 * m_settings.dimInactivePercent / 100));
    }
}

void TextPane::paintRow(QPainter& painter, int row, int part, int y)
{
    const TextRow textRow = m_rows->row(row);
    const QRect text = textRectangle();
    const QRect rowArea(text.left(), y, text.width(), m_metrics->lineHeight());
    if (textRow.kind == TextRow::Kind::Collapsed) {
        paintCollapsed(painter, row, y, textRow.hidden);
        return;
    }
    const RowDecoration decoration = m_decorator ? m_decorator->decoration(row) : RowDecoration{};
    QColor background = m_colors.style(TextElement::DefaultText).background;
    if (m_colors.useStripes && row % 2 == 1) {
        background = m_colors.stripe;
    }
    QColor hatching = m_colors.style(TextElement::Gap).text;
    if (textRow.kind == TextRow::Kind::EndLine) {
        background = m_colors.style(TextElement::EndOfFile).background;
    } else if (decoration.element) {
        const QColor own = m_colors.style(*decoration.element).background;
        const bool isChange = *decoration.element >= TextElement::LeftChange;
        // A gap beside lines of another side is plain; one that is itself a change has its color.
        if (own.isValid() && (textRow.kind == TextRow::Kind::Line || isChange)) {
            background = own;
            hatching = m_colors.style(TextElement::Gap).text;
        }
    }
    painter.fillRect(rowArea, background);
    if (textRow.kind == TextRow::Kind::Gap) {
        painter.setBrushOrigin(0, y);
        painter.fillRect(rowArea, QBrush(hatching, Qt::BDiagPattern));
    } else if (textRow.kind == TextRow::Kind::EndLine && m_settings.crosshatchBeyondEnd) {
        painter.fillRect(rowArea, QBrush(m_colors.style(TextElement::EndOfFile).text, Qt::DiagCrossPattern));
    }
    const bool isCurrent = m_settings.showCurrentLine && row == caretRow();
    const TextStyle& current = m_colors.style(TextElement::Current);
    if (isCurrent && current.background.isValid() && !decoration.element) {
        painter.fillRect(rowArea, current.background);
    }
    if (textRow.hasLine()) {
        painter.save();
        painter.setClipRect(rowArea);
        paintText(painter, row, part, y, textRow, decoration);
        painter.restore();
    }
    if (isCurrent && current.text.isValid()) {
        painter.setPen(current.text);
        if (part == 0) {
            painter.drawLine(rowArea.topLeft(), rowArea.topRight());
        }
        if (part == heights().partsOfRow(row) - 1) {
            painter.drawLine(rowArea.bottomLeft(), rowArea.bottomRight());
        }
    }
    paintGutter(painter, row, part, y, textRow, decoration);
}

std::vector<StyledRun> TextPane::styledRuns(int line, int row, const RowDecoration& decoration, int from, int to) const
{
    struct Layer
    {
        int start;
        int end;
        TextStyle style;
    };
    std::vector<Layer> layers;
    const auto add = [&](int start, int length, const TextStyle& style) {
        const int first = std::max(start, from);
        const int last = std::min(start + length, to);
        if (first < last) {
            layers.push_back({first, last, style});
        }
    };
    const bool wantsSyntax = m_settings.syntaxHighlighting && (!decoration.differs || m_settings.syntaxOnDifferences);
    if (m_syntax && wantsSyntax) {
        for (const SyntaxRun& run : m_syntax->runs(line)) {
            add(run.start, run.length, m_colors.syntaxStyle(run.element));
        }
    }
    for (const DecorationRun& run : decoration.runs) {
        add(run.start, run.length, m_colors.style(run.element));
    }
    TextStyle selected = m_colors.style(TextElement::Selection);
    if (m_colors.useSystemSelection) {
        selected = {.text = palette().color(QPalette::HighlightedText),
                    .textBackground = palette().color(QPalette::Highlight)};
    }
    const auto addSelection = [&](const TextRange& range) {
        if (range.start.line > line || range.end.line < line) {
            return;
        }
        const int start = range.start.line < line ? 0 : range.start.column;
        const int end = range.end.line > line ? m_document.lineLength(line) : range.end.column;
        add(start, end - start, selected);
    };
    if (m_block) {
        const auto [firstRow, lastRow] = std::minmax(m_block->anchorRow, m_block->caretRow);
        if (row >= firstRow && row <= lastRow) {
            const auto [left, right] = std::minmax(m_block->anchorColumn, m_block->caretColumn);
            const int start = columnAtDisplay(m_document.line(line), left, m_settings.tabStop);
            const int end = columnAtDisplay(m_document.line(line), right, m_settings.tabStop);
            add(start, end - start, selected);
        }
    } else {
        for (const TextRange& range : m_moreRanges) {
            addSelection(range);
        }
        addSelection(selection().range());
    }

    std::set<int> places{from, to};
    for (const Layer& layer : layers) {
        places.insert(layer.start);
        places.insert(layer.end);
    }
    std::vector<StyledRun> runs;
    for (auto place = places.begin(); std::next(place) != places.end(); ++place) {
        StyledRun run;
        run.start = *place;
        run.length = *std::next(place) - *place;
        run.text = m_colors.style(TextElement::DefaultText).text;
        for (const Layer& layer : layers) {
            if (layer.start <= run.start && layer.end > run.start) {
                apply(run, layer.style);
            }
        }
        runs.push_back(run);
    }
    return runs;
}

void TextPane::paintText(QPainter& painter, int row, int part, int y, const TextRow& textRow,
                         const RowDecoration& decoration)
{
    const int line = textRow.line;
    const LineLayout& layout = layoutOf(line);
    if (part >= layout.partCount()) {
        return;
    }
    const QRect text = textRectangle();
    const qreal left = text.left() + scaledSize(textMargin) - horizontalScrollBar()->value();
    int from = layout.partStart(part);
    int to = layout.partEnd(part);
    if (layout.isMeasuredByItself()) {
        from = std::max(from, layout.columnAt(part, text.left() - left) - edgeCharacters);
        to = std::max(from, std::min(to, layout.columnAt(part, text.right() - left) + edgeCharacters));
    }
    const std::vector<StyledRun> runs = styledRuns(line, row, decoration, from, to);

    // What is selected behind the end of the line: the line ending, or the rest of a block.
    const bool lastPart = part == layout.partCount() - 1;
    const QColor selected = m_colors.useSystemSelection ? palette().color(QPalette::Highlight)
                                                        : m_colors.style(TextElement::Selection).textBackground;
    if (lastPart) {
        const int length = m_document.lineLength(line);
        const qreal endX = layout.xOf(length, part);
        qreal selectedTo = -1;
        qreal selectedFrom = endX;
        if (m_block) {
            const auto [firstRow, lastRow] = std::minmax(m_block->anchorRow, m_block->caretRow);
            const auto [first, last] = std::minmax(m_block->anchorColumn, m_block->caretColumn);
            if (row >= firstRow && row <= lastRow) {
                selectedFrom = std::max(endX, first * m_metrics->spaceWidth());
                selectedTo = last * m_metrics->spaceWidth();
            }
        } else {
            QList<TextRange> ranges = m_moreRanges;
            ranges.append(selection().range());
            for (const TextRange& range : std::as_const(ranges)) {
                if (range.start <= TextPosition{line, length} && range.end.line > line) {
                    selectedTo = endX + m_metrics->spaceWidth();
                }
            }
        }
        if (selectedTo > selectedFrom) {
            painter.fillRect(QRectF(left + selectedFrom, y, selectedTo - selectedFrom, m_metrics->lineHeight()),
                             selected);
        }
    }
    painter.setPen(m_colors.style(TextElement::DefaultText).text);
    layout.draw(painter, {left, y + m_metrics->ascent()}, part, runs, text.left(), text.right());
    if (!m_settings.wordWrap) {
        m_widest = std::max(m_widest, layout.width());
    }
    if (m_settings.visibleWhitespace) {
        paintWhitespace(painter, layout, line, part, y);
    }
}

void TextPane::paintWhitespace(QPainter& painter, const LineLayout& layout, int line, int part, int y)
{
    const QRect text = textRectangle();
    const qreal left = text.left() + scaledSize(textMargin) - horizontalScrollBar()->value();
    const QString& content = m_document.line(line);
    QFont font = m_metrics->font();
    painter.setFont(font);
    painter.setPen(m_colors.style(TextElement::VisibleWhitespace).text);
    const qreal baseline = y + m_metrics->ascent();
    const int from = layout.isMeasuredByItself() ? layout.columnAt(part, text.left() - left) : layout.partStart(part);
    for (int column = from; column < layout.partEnd(part); ++column) {
        const qreal x = left + layout.xOf(column, part);
        if (x > text.right()) {
            if (layout.isMeasuredByItself()) {
                return;
            }
            continue;
        }
        if (content.at(column) == QLatin1Char(' ')) {
            painter.drawText(QPointF(x, baseline), QString(QChar(0x00b7)));
        } else if (content.at(column) == QLatin1Char('\t')) {
            painter.drawText(QPointF(x, baseline), QString(QChar(0x00bb)));
        }
    }
    const QChar mark = endingMark(m_document.ending(line));
    if (part == layout.partCount() - 1 && !mark.isNull()) {
        painter.drawText(QPointF(left + layout.xOf(int(content.size()), part), baseline), QString(mark));
    }
}

void TextPane::paintCollapsed(QPainter& painter, int row, int y, int hidden)
{
    Q_UNUSED(row)
    const int lineHeight = m_metrics->lineHeight();
    const QRect area(0, y, viewport()->width(), lineHeight);
    const QColor ink = m_colors.style(TextElement::Gutter).text;
    const int middle = y + lineHeight / 2;
    painter.setPen(ink);
    painter.drawLine(0, middle, area.right(), middle);
    const QRect box = collapseBox(y);
    painter.fillRect(box, m_colors.style(TextElement::Gutter).background);
    painter.drawRect(box.adjusted(0, 0, -1, -1));
    painter.drawLine(box.left() + scaledSize(2), box.center().y(), box.right() - scaledSize(2), box.center().y());
    painter.drawLine(box.center().x(), box.top() + scaledSize(2), box.center().x(), box.bottom() - scaledSize(2));

    QFont font = QWidget::font();
    QFont small = m_settings.font;
    small.setPointSizeF(std::max(5.0, small.pointSizeF() * 0.75));
    font = exactFont(font, exactPixelSize(scaledFont(small)));
    painter.setFont(font);
    const QString label = hidden == 1 ? tr("1 FILTERED LINE") : tr("%1 FILTERED LINES").arg(hidden);
    QRect bounds = painter.fontMetrics().boundingRect(label).adjusted(-scaledSize(6), 0, scaledSize(6), 0);
    bounds.moveCenter(textRectangle().center());
    bounds.moveTop(y);
    bounds.setHeight(lineHeight);
    painter.fillRect(bounds, m_colors.style(TextElement::Gutter).background);
    painter.drawText(bounds, Qt::AlignCenter, label);
}

void TextPane::paintGutter(QPainter& painter, int row, int part, int y, const TextRow& textRow,
                           const RowDecoration& decoration)
{
    const QRect gutter = gutterRectangle();
    if (gutter.isEmpty()) {
        return;
    }
    const int lineHeight = m_metrics->lineHeight();
    const QRect area(gutter.left(), y, gutter.width(), lineHeight);
    const TextStyle& style = m_colors.style(TextElement::Gutter);
    painter.fillRect(area, style.background);

    const int middle = buttonRectangle(0, y).center().x();
    const bool lastPart = part == heights().partsOfRow(row) - 1;
    const bool endsHere = lastPart
                          && (decoration.section == SectionPart::Last || decoration.section == SectionPart::Single);
    const bool startsHere = part == 0
                            && (decoration.section == SectionPart::First || decoration.section == SectionPart::Single);
    if (decoration.section != SectionPart::None && !(startsHere && endsHere)) {
        const int top = startsHere ? y + lineHeight - 2 : y;
        const int bottom = endsHere ? y + lineHeight - 3 : y + lineHeight - 1;
        if (decoration.conflict) {
            painter.fillRect(QRect(middle - 2, top, 5, bottom - top + 1), m_colors.conflictBar);
        } else {
            painter.setPen(m_colors.sectionMark);
            painter.drawLine(middle, top, middle, bottom);
            if (endsHere) {
                painter.drawLine(middle, bottom, middle + 4, bottom);
            }
        }
    }
    if (part > 0) {
        return;
    }
    for (int index = 0; index < decoration.buttons.size(); ++index) {
        const GutterButton& button = decoration.buttons.at(index);
        const QRect place = buttonRectangle(index, y);
        if (button.checked) {
            painter.fillRect(place.adjusted(0, 0, -1, -1), m_colors.style(TextElement::Selection).textBackground);
        }
        const int size = std::min({16, place.width(), lineHeight});
        QRect iconArea(0, 0, size, size);
        iconArea.moveCenter(place.center());
        artIcon(button.icon).paint(&painter, iconArea);
    }
    if (!textRow.hasLine()) {
        return;
    }
    const int bookmarkLeft = gutter.left() + (m_decorator ? m_decorator->buttonCount() * scaledSize(16) : 0);
    if (m_settings.lineNumbers && textRow.kind == TextRow::Kind::Line) {
        painter.setFont(m_metrics->font());
        painter.setPen(style.text);
        const QRectF numbers(gutter.right() - numbersWidth(), y, numbersWidth() - scaledSize(4), lineHeight);
        painter.drawText(QPointF(numbers.right()
                                     - QFontMetricsF(m_metrics->font())
                                           .horizontalAdvance(QString::number(m_rows->shownNumber(textRow.line))),
                                 y + m_metrics->ascent()),
                         QString::number(m_rows->shownNumber(textRow.line)));
    }
    const int bookmark = m_bookmarks ? m_bookmarks->bookmarkAt(textRow.line) : -1;
    if (bookmark >= 0) {
        const int size = std::min(scaledSize(bookmarkSize), lineHeight);
        const QRect place(bookmarkLeft + scaledSize(1), y + (lineHeight - size) / 2, size, size);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_colors.bookmark);
        painter.drawRoundedRect(place, scaledSize(2), scaledSize(2));
        painter.setRenderHint(QPainter::Antialiasing, false);
        QFont font = QWidget::font();
        font.setBold(true);
        font = exactFont(font, std::max(scaledSize(6), size - scaledSize(3)));
        painter.setFont(font);
        painter.setPen(Qt::white);
        painter.drawText(place, Qt::AlignCenter, QString::number(bookmark));
    }
}

void TextPane::paintCaret(QPainter& painter)
{
    if (!hasFocus() || m_rows->rowCount() == 0) {
        return;
    }
    const QRect place = caretRectangle();
    const TextStyle& style = m_colors.style(TextElement::DefaultText);
    if (!m_preedit.isEmpty()) {
        // What an input method is still composing.
        QFont font = m_metrics->font();
        font.setUnderline(true);
        painter.setFont(font);
        const qreal width = QFontMetricsF(font).horizontalAdvance(m_preedit);
        painter.fillRect(QRectF(place.left(), place.top(), width, place.height()), style.background);
        painter.setPen(style.text);
        painter.drawText(QPointF(place.left(), place.top() + m_metrics->ascent()), m_preedit);
        return;
    }
    if (!m_caretShown) {
        return;
    }
    if (m_block) {
        // Over every row of the block.
        const auto [first, last] = std::minmax(m_block->anchorRow, m_block->caretRow);
        const int top = yOfScreenLine(heights().startOfRow(first));
        const int bottom = yOfScreenLine(heights().startOfRow(last + 1));
        const qreal x = textRectangle().left() + scaledSize(textMargin) + m_block->caretColumn * m_metrics->spaceWidth()
                        - horizontalScrollBar()->value();
        painter.fillRect(QRectF(x, top, 2, bottom - top), style.text);
        return;
    }
    QColor ink = style.text;
    if (m_overwriting) {
        ink.setAlpha(110);
    }
    painter.fillRect(place, ink);
}

} // namespace chrono_compare
