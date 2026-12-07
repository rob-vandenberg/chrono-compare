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

#include "compare/line_detail.h"
#include "text/text_colors.h"

#include <QFont>
#include <QRect>

class QPainter;

// --- Version ------------------------------------------------------------
// table_look.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// What a cell is drawn with.
struct TableCellDrawing
{
    QRect place{};
    QString text{};
    QString other{};    // the cell beside it
    bool hasOther = false;
    DifferenceKind kind = DifferenceKind::Same;
    bool isOrphan = false; // the whole row
    bool isNumber = false;
    bool isSelected = false;
    bool isStriped = false;
    bool isLeft = true;
};

// The font, the colors and the sizes of the tables, and how their parts are drawn.
class TableLook
{
public:
    TableLook();
    // The font at 100%.
    TableLook(const QFont& font, const TextColors& colors);

    const TextColors& colors() const { return m_colors; }
    const QFont& font() const { return m_font; } // as it is drawn
    void setVisibleWhitespace(bool visible) { m_visibleWhitespace = visible; }

    int rowHeight() const { return m_rowHeight; }
    int headerHeight() const { return m_rowHeight + m_rowHeight / 4; }
    // Of a column that shows this text, at 100%.
    double widthOf(const QString& text) const;
    int digitsWidth(int digits) const;

    QColor spotColor(DifferenceKind kind, bool isOrphan) const;
    void drawSpot(QPainter& painter, const QPoint& center, const QColor& color) const;
    int spotSize() const;
    void drawCell(QPainter& painter, const TableCellDrawing& cell) const;
    void drawGap(QPainter& painter, const QRect& place) const;
    void drawHeader(QPainter& painter, const QRect& place, const QString& name, DifferenceKind kind,
                    bool namesDiffer) const;
    // Around the cell the person is in.
    void drawFrame(QPainter& painter, const QRect& place, bool isActive) const;
    void drawGridLines(QPainter& painter, const QRect& place) const;

private:
    const TextStyle& styleOf(const TableCellDrawing& cell) const;
    QString shownText(const QString& text) const;

    QFont m_fullSize;
    QFont m_font;
    TextColors m_colors;
    int m_rowHeight = 16;
    int m_ascent = 12;
    bool m_visibleWhitespace = false;
};

} // namespace chrono_compare
