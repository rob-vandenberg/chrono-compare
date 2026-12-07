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

#include "textcompare/details_grid.h"

#include "files/text_encoder.h"
#include "settings/program_scale.h"
#include "text/text_metrics.h"
#include "text/text_pane_settings.h"

#include <QPaintEvent>
#include <QPainter>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// details_grid.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr int margin = 4;
// A line is shown as far as a person can look at; a longer one is not all made.
constexpr int mostCells = 20000;

const LineDifference* differenceAt(const QList<LineDifference>& differences, int column, bool left)
{
    for (const LineDifference& difference : differences) {
        const int start = left ? difference.leftStart : difference.rightStart;
        const int length = left ? difference.leftLength : difference.rightLength;
        if (column >= start && column < start + length) {
            return &difference;
        }
    }
    return nullptr;
}

} // namespace

DetailsGrid::DetailsGrid(int cellWidth, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_cellWidth(cellWidth)
    , m_colors(TextColors::forPalette(palette()))
{
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::NoFocus);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_font = TextPaneSettings::defaultFont();
    whenScaled(this, [this] { setFontAndColors(m_font, m_colors); });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { viewport()->update(); });
}

int DetailsGrid::rowHeight() const
{
    return QFontMetrics(viewport()->font()).height() + scaledSize(2);
}

qreal DetailsGrid::cellPixels() const
{
    return QFontMetricsF(viewport()->font()).horizontalAdvance(QLatin1Char('0')) * m_cellWidth;
}

QSize DetailsGrid::sizeHint() const
{
    return {scaledSize(200), 2 * rowHeight() + scaledSize(2) + horizontalScrollBar()->sizeHint().height()};
}

void DetailsGrid::setFontAndColors(const QFont& font, const TextColors& colors)
{
    m_font = font;
    viewport()->setFont(scaledFont(font));
    m_colors = colors;
    updateGeometry();
    updateScrollBar();
    viewport()->update();
}

void DetailsGrid::setCells(const DetailsCells& left, const DetailsCells& right)
{
    m_cells = {left, right};
    updateScrollBar();
    viewport()->update();
}

void DetailsGrid::updateScrollBar()
{
    const qsizetype count = std::max(m_cells[0].size(), m_cells[1].size());
    const int width = int(qreal(count) * cellPixels()) + 2 * scaledSize(margin);
    horizontalScrollBar()->setRange(0, std::max(0, width - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
    horizontalScrollBar()->setSingleStep(int(cellPixels()));
}

void DetailsGrid::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateScrollBar();
}

void DetailsGrid::paintEvent(QPaintEvent* event)
{
    QPainter painter(viewport());
    const TextStyle& usual = m_colors.style(TextElement::DefaultText);
    painter.fillRect(event->rect(), usual.background);
    const qreal cell = cellPixels();
    const int height = rowHeight();
    const qreal left = scaledSize(margin) - horizontalScrollBar()->value();
    const auto first = qsizetype(std::max(0.0, (event->rect().left() - left) / cell - 1));
    for (int row = 0; row < 2; ++row) {
        const int top = row * (height + scaledSize(2));
        for (qsizetype i = first; i < m_cells[size_t(row)].size(); ++i) {
            const qreal x = left + qreal(i) * cell;
            if (x > event->rect().right()) {
                break;
            }
            const DetailsCell& shown = m_cells[size_t(row)].at(i);
            const TextElement element = shown.replacement      ? TextElement::Replacement
                : shown.kind == DifferenceKind::Important      ? TextElement::ImportantDifference
                                                               : TextElement::UnimportantDifference;
            const TextStyle style = shown.kind == DifferenceKind::Same ? usual : m_colors.style(element);
            const QRectF place(x, top, cell, height);
            if (shown.gap) {
                painter.fillRect(place, QBrush(m_colors.style(TextElement::Gap).text, Qt::BDiagPattern));
                continue;
            }
            if (shown.kind != DifferenceKind::Same && style.background.isValid()) {
                painter.fillRect(place, style.background);
            }
            painter.setPen(style.text.isValid() ? style.text : usual.text);
            painter.drawText(place, Qt::AlignLeft | Qt::AlignVCenter, shown.text);
        }
    }
    painter.setPen(palette().color(QPalette::Mid));
    painter.drawLine(event->rect().left(), height, event->rect().right(), height);
}

DetailsCells hexCells(const QString& line, const QString& encoding, const QList<LineDifference>& differences,
                      bool left)
{
    DetailsCells cells;
    TextEncoder encoder(encoding, true);
    for (int column = 0; column < line.size() && cells.size() < mostCells;) {
        const bool isPair = line.at(column).isHighSurrogate() && column + 1 < line.size();
        const int length = isPair ? 2 : 1;
        const LineDifference* difference = differenceAt(differences, column, left);
        const QByteArray bytes = encoder.encode(line.mid(column, length), [](qsizetype, char32_t) {});
        for (const char byte : bytes) {
            DetailsCell cell;
            cell.text = QStringLiteral("%1").arg(uint(uchar(byte)), 2, 16, QLatin1Char('0')).toUpper();
            if (difference != nullptr) {
                cell.kind = difference->kind;
                cell.replacement = difference->replacement;
            }
            cells.append(cell);
        }
        column += length;
    }
    return cells;
}

std::pair<DetailsCells, DetailsCells> alignmentCells(const QString& left, const QString& right,
                                                     const QList<LineDifference>& differences)
{
    std::pair<DetailsCells, DetailsCells> cells;
    int leftAt = 0;
    int rightAt = 0;
    const auto add = [&cells](const QString& one, int oneCount, const QString& other, int otherCount, int oneStart,
                              int otherStart, const LineDifference* difference) {
        for (int i = 0; i < std::max(oneCount, otherCount) && cells.first.size() < mostCells; ++i) {
            const auto cellOf = [&](const QString& line, int start, int count) {
                DetailsCell cell;
                cell.gap = i >= count || start + i >= line.size();
                cell.text = cell.gap ? QString() : shownText(line.mid(start + i, 1));
                if (difference != nullptr) {
                    cell.kind = difference->kind;
                    cell.replacement = difference->replacement;
                }
                return cell;
            };
            cells.first.append(cellOf(one, oneStart, oneCount));
            cells.second.append(cellOf(other, otherStart, otherCount));
        }
    };
    const auto addSame = [&](int leftEnd, int rightEnd) {
        add(left, leftEnd - leftAt, right, rightEnd - rightAt, leftAt, rightAt, nullptr);
        leftAt = leftEnd;
        rightAt = rightEnd;
    };
    for (const LineDifference& difference : differences) {
        addSame(difference.leftStart, difference.rightStart);
        add(left, difference.leftLength, right, difference.rightLength, leftAt, rightAt, &difference);
        leftAt = difference.leftStart + difference.leftLength;
        rightAt = difference.rightStart + difference.rightLength;
    }
    addSame(int(left.size()), int(right.size()));
    return cells;
}

} // namespace chrono_compare
