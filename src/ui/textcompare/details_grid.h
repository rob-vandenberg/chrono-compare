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
#include <QAbstractScrollArea>

// --- Version ------------------------------------------------------------
// details_grid.h 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: Initial release

namespace chrono_compare {

// One place of a line in the hex or the alignment details.
struct DetailsCell
{
    QString text{};
    DifferenceKind kind = DifferenceKind::Same;
    bool replacement = false;
    bool gap = false; // nothing on this side
};

using DetailsCells = QList<DetailsCell>;

// The current line of each side as cells above each other, read-only.
class DetailsGrid : public QAbstractScrollArea
{
    Q_OBJECT

public:
    // `cellWidth`: in characters.
    explicit DetailsGrid(int cellWidth, QWidget* parent = nullptr);

    void setCells(const DetailsCells& left, const DetailsCells& right);
    void setFontAndColors(const QFont& font, const TextColors& colors);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    int rowHeight() const;
    qreal cellPixels() const;
    void updateScrollBar();

    const int m_cellWidth;
    std::array<DetailsCells, 2> m_cells;
    QFont m_font; // at 100%
    TextColors m_colors;
};

// The bytes of a line in its encoding, and where the differences are in them.
DetailsCells hexCells(const QString& line, const QString& encoding, const QList<LineDifference>& differences,
                      bool left);

// The characters of both lines, with gaps where one side has none, so that
// what belongs together stands together.
std::pair<DetailsCells, DetailsCells> alignmentCells(const QString& left, const QString& right,
                                                     const QList<LineDifference>& differences);

} // namespace chrono_compare
