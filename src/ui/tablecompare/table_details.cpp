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

#include "tablecompare/table_details.h"

#include "settings/program_scale.h"

#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_details.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr double widest = 700;
constexpr double narrowest = 40;

} // namespace

TableDetails::TableDetails(TableDisplay& display, TableCursor& cursor, QWidget* parent)
    : QAbstractScrollArea(parent)
    , m_display(display)
    , m_cursor(cursor)
{
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::NoFocus);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    connect(&display, &TableDisplay::changed, this, &TableDetails::measure);
    connect(&cursor, &TableCursor::changed, this, &TableDetails::measure);
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] { viewport()->update(); });
    measure();
}

void TableDetails::setLook(const TableLook& look)
{
    m_look = look;
    updateGeometry();
    measure();
}

QSize TableDetails::sizeHint() const
{
    return {100, m_look.headerHeight() + 2 * m_look.rowHeight() + horizontalScrollBar()->sizeHint().height()};
}

QString TableDetails::text(TableSide side, int column) const
{
    return m_display.session().cell(side, m_display.sheet(), m_display.fileRow(side, m_cursor.row()),
                                    m_display.fileColumn(side, column));
}

void TableDetails::measure()
{
    m_starts.assign(1, 0);
    const double spot = 3.0 * m_look.widthOf(QString());
    for (int column = 0; m_cursor.isValid() && column < m_display.columnCount(); ++column) {
        double needed = narrowest;
        for (const TableSide side : {TableSide::Left, TableSide::Right}) {
            needed = std::max({needed, m_look.widthOf(m_display.columnName(side, column)) + spot,
                               m_look.widthOf(text(side, column))});
        }
        m_starts.push_back(m_starts.back() + std::min(needed, widest));
    }
    const int total = scaledSize(m_starts.back());
    horizontalScrollBar()->setPageStep(viewport()->width());
    horizontalScrollBar()->setRange(0, std::max(0, total - viewport()->width()));
    if (m_cursor.isValid()) {
        const int left = scaledSize(m_starts[size_t(m_cursor.column())]);
        const int right = scaledSize(m_starts[size_t(m_cursor.column()) + 1]);
        QScrollBar& bar = *horizontalScrollBar();
        if (left < bar.value()) {
            bar.setValue(left);
        } else if (right > bar.value() + viewport()->width()) {
            bar.setValue(std::min(left, right - viewport()->width()));
        }
    }
    viewport()->update();
}

void TableDetails::resizeEvent(QResizeEvent* event)
{
    QAbstractScrollArea::resizeEvent(event);
    measure();
}

void TableDetails::paintEvent(QPaintEvent*)
{
    QPainter painter(viewport());
    painter.fillRect(viewport()->rect(), m_look.colors().style(TextElement::EndOfFile).background);
    if (!m_cursor.isValid()) {
        return;
    }
    const bool compares = m_display.session().hasBothSides();
    const TableComparedRow& compared = m_display.row(m_cursor.row());
    for (int column = 0; column + 1 < int(m_starts.size()); ++column) {
        const int left = scaledSize(m_starts[size_t(column)]) - horizontalScrollBar()->value();
        const int width = scaledSize(m_starts[size_t(column) + 1]) - scaledSize(m_starts[size_t(column)]);
        if (left + width < 0 || left > viewport()->width()) {
            continue;
        }
        const TableComparedColumn& own = m_display.column(column);
        const TableSide named = m_display.fileColumn(TableSide::Left, column) >= 0 ? TableSide::Left : TableSide::Right;
        m_look.drawHeader(painter, {left, 0, width, m_look.headerHeight()}, m_display.columnName(named, column),
                          compares ? m_display.shown(own.kind) : DifferenceKind::Same, compares && own.namesDiffer);
        int top = m_look.headerHeight();
        for (const TableSide side : {TableSide::Left, TableSide::Right}) {
            const QRect place(left, top, width, m_look.rowHeight());
            if (m_display.fileRow(side, m_cursor.row()) < 0 || m_display.fileColumn(side, column) < 0) {
                m_look.drawGap(painter, place);
            } else {
                TableCellDrawing cell;
                cell.place = place;
                cell.text = text(side, column);
                cell.other = text(otherSide(side), column);
                cell.hasOther = !compared.isOrphan();
                cell.isOrphan = compared.isOrphan();
                cell.isLeft = side == TableSide::Left;
                cell.kind = compares ? m_display.cellKind(m_cursor.row(), column) : DifferenceKind::Same;
                m_look.drawCell(painter, cell);
            }
            if (column == m_cursor.column()) {
                m_look.drawFrame(painter, place, side == m_cursor.side());
            }
            top += m_look.rowHeight();
        }
    }
}

void TableDetails::mousePressEvent(QMouseEvent* event)
{
    const int x = event->position().toPoint().x() + horizontalScrollBar()->value();
    for (int column = 0; column + 1 < int(m_starts.size()); ++column) {
        if (x < scaledSize(m_starts[size_t(column) + 1])) {
            m_cursor.moveTo(m_cursor.row(), column);
            return;
        }
    }
}

} // namespace chrono_compare
