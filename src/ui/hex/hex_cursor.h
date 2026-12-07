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

#include "hex/hex_session.h"

// --- Version ------------------------------------------------------------
// hex_cursor.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

enum class HexColumn { Hex, Text };

// Where the person is in both panes: the cursor, the selection, and what is
// scrolled to. Positions are visible cells; the cursor stands before its cell.
class HexCursor : public QObject
{
    Q_OBJECT

public:
    explicit HexCursor(HexSession& session, QObject* parent = nullptr);

    HexSide side() const { return m_side; }
    HexColumn column() const { return m_column; }
    qint64 position() const { return m_position; }
    qint64 cell() const;
    // The byte of the side that the cursor stands before.
    qint64 offset() const { return m_offset; }
    bool hasSelection() const { return m_position != m_anchor; }
    qint64 selectionStart() const { return std::min(m_position, m_anchor); }
    qint64 selectionEnd() const { return std::max(m_position, m_anchor); }
    // The selected cells, or those of the difference the cursor is in, or the one cell of the cursor.
    std::vector<HexVisibleCells::Run> selectedRuns() const;
    std::vector<HexVisibleCells::Run> runsToCopy() const;

    void setPosition(qint64 position, bool select = false);
    void setPlace(HexSide side, HexColumn column, qint64 position, bool select = false);
    void setSide(HexSide side);
    void setColumn(HexColumn column);
    // Selects bytes of the side when there is a length.
    void setOffset(HexSide side, qint64 offset, qint64 length = 0);
    void selectAll();

    bool isInserting() const { return m_isInserting; }
    void setInserting(bool inserting);
    // The first digit of the byte was typed; the next one completes it.
    bool isSecondDigit() const { return m_isSecondDigit; }
    void setSecondDigit(bool second);

    qint64 rowLength() const { return m_rowLength; }
    void setRowLength(qint64 length);
    qint64 rowCount() const;
    qint64 topRow() const { return m_topRow; }
    void setTopRow(qint64 row);
    qint64 rowsShown() const { return m_rowsShown; }
    void setRowsShown(qint64 rows);
    void makeVisible();

signals:
    void changed();  // cursor or selection
    void scrolled(); // rows, or how many there are
    void modeChanged();

private:
    void place(qint64 position, bool select);
    void sessionChanged();
    qint64 positionOf(qint64 offset) const;
    void rememberOffsets();

    HexSession& m_session;
    HexSide m_side = HexSide::Left;
    HexColumn m_column = HexColumn::Hex;
    qint64 m_position = 0;
    qint64 m_anchor = 0;
    qint64 m_offset = 0;
    qint64 m_anchorOffset = 0;
    bool m_isInserting = true;
    bool m_isSecondDigit = false;
    qint64 m_rowLength = 16;
    qint64 m_topRow = 0;
    qint64 m_rowsShown = 1;
};

} // namespace chrono_compare
