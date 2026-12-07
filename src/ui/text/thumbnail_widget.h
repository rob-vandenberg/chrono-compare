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

#include "compare/difference_sections.h"
#include "text/text_colors.h"

#include <QAbstractScrollArea>

#include <optional>

// --- Version ------------------------------------------------------------
// thumbnail_widget.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// One row in the thumbnail; nothing in `element`: no difference.
struct ThumbnailRow
{
    std::optional<TextElement> element;
    bool left = true; // the left side has a line here
    bool right = true;
};

// The summary at the left of a file view: each row as a line of one pixel, the
// part on the screen and the current row. A click goes to the row.
class ThumbnailWidget : public QAbstractScrollArea
{
    Q_OBJECT

public:
    explicit ThumbnailWidget(QWidget* parent = nullptr);

    void setRows(const QList<ThumbnailRow>& rows);
    // One entry per row on display.
    void setLines(const QList<ThumbnailLine>& lines);
    void setView(int firstRow, int rowCount);
    void setCurrentRow(int row);
    // Without this call they follow the windows' palette.
    void setColors(const TextColors& colors);
    // False: the whole of it fits, several rows in one line if need be.
    void setScrolling(bool scrolling);

    QSize sizeHint() const override;

signals:
    void rowClicked(int row);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    int lineCount() const;
    int lineOfRow(int row) const;
    int rowOfLine(int line) const;
    void updateScrollBar();
    void pick(int y);
    QColor colorOf(TextElement element) const;

    QList<ThumbnailRow> m_rows;
    TextColors m_colors;
    bool m_ownColors = false;
    bool m_scrolling = false;
    int m_firstRow = 0;
    int m_shownRows = 0;
    int m_currentRow = 0;
};

} // namespace chrono_compare
