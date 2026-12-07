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

#include "hex/hex_cursor.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_cursor.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

HexCursor::HexCursor(HexSession& session, QObject* parent)
    : QObject(parent)
    , m_session(session)
{
    connect(&session, &HexSession::alignmentChanged, this, &HexCursor::sessionChanged);
    connect(&session, &HexSession::edited, this, [this](HexSide side, qint64 offset) { setOffset(side, offset); });
}

qint64 HexCursor::cell() const
{
    return m_session.visible().toCell(m_position);
}

std::vector<HexVisibleCells::Run> HexCursor::selectedRuns() const
{
    return m_session.visible().runs(selectionStart(), selectionEnd());
}

std::vector<HexVisibleCells::Run> HexCursor::runsToCopy() const
{
    if (hasSelection()) {
        return selectedRuns();
    }
    const HexAlignment::Run difference = m_session.alignment().runAt(cell());
    if (!difference.isEmpty()) {
        return {{difference.start, difference.end}};
    }
    return m_session.visible().runs(m_position, m_position + 1);
}

void HexCursor::rememberOffsets()
{
    const HexVisibleCells& visible = m_session.visible();
    m_offset = m_session.alignment().offsetAt(m_side, visible.toCell(m_position));
    m_anchorOffset = m_session.alignment().offsetAt(m_side, visible.toCell(m_anchor));
}

void HexCursor::place(qint64 position, bool select)
{
    m_position = std::clamp<qint64>(position, 0, m_session.visible().count());
    if (!select) {
        m_anchor = m_position;
    }
    m_isSecondDigit = false;
    rememberOffsets();
}

void HexCursor::setPosition(qint64 position, bool select)
{
    place(position, select);
    emit changed();
    makeVisible();
}

void HexCursor::setPlace(HexSide side, HexColumn column, qint64 position, bool select)
{
    m_side = side;
    m_column = column;
    setPosition(position, select);
}

void HexCursor::setSide(HexSide side)
{
    if (m_side != side) {
        m_side = side;
        place(m_position, false);
        emit changed();
    }
}

void HexCursor::setColumn(HexColumn column)
{
    if (m_column != column) {
        m_column = column;
        m_isSecondDigit = false;
        emit changed();
    }
}

qint64 HexCursor::positionOf(qint64 offset) const
{
    const qint64 end = m_session.content(m_side).size();
    return m_session.visible().fromCell(m_session.alignment().cellOf(m_side, std::clamp<qint64>(offset, 0, end)));
}

void HexCursor::setOffset(HexSide side, qint64 offset, qint64 length)
{
    m_side = side;
    if (length > 0) {
        // The last byte itself, not what comes after a gap behind it.
        m_anchor = positionOf(offset);
        place(positionOf(offset + length - 1) + 1, true);
    } else {
        place(positionOf(offset), false);
    }
    emit changed();
    makeVisible();
}

void HexCursor::selectAll()
{
    m_anchor = 0;
    place(m_session.visible().count(), true);
    emit changed();
}

void HexCursor::setInserting(bool inserting)
{
    if (m_isInserting != inserting) {
        m_isInserting = inserting;
        m_isSecondDigit = false;
        emit modeChanged();
        emit changed();
    }
}

void HexCursor::setSecondDigit(bool second)
{
    m_isSecondDigit = second;
    emit changed();
}

void HexCursor::setRowLength(qint64 length)
{
    if (length == m_rowLength || length < 1) {
        return;
    }
    // The first cell that is shown stays in sight.
    m_topRow = m_topRow * m_rowLength / length;
    m_rowLength = length;
    setTopRow(m_topRow);
    emit scrolled();
}

qint64 HexCursor::rowCount() const
{
    return (m_session.visible().count() + m_rowLength - 1) / m_rowLength;
}

void HexCursor::setTopRow(qint64 row)
{
    row = std::clamp<qint64>(row, 0, std::max<qint64>(0, rowCount() - m_rowsShown));
    if (row != m_topRow) {
        m_topRow = row;
        emit scrolled();
    }
}

void HexCursor::setRowsShown(qint64 rows)
{
    m_rowsShown = std::max<qint64>(1, rows);
    setTopRow(m_topRow);
}

void HexCursor::makeVisible()
{
    const qint64 row = m_position / m_rowLength;
    if (row < m_topRow) {
        setTopRow(row);
    } else if (row >= m_topRow + m_rowsShown) {
        setTopRow(row - m_rowsShown + 1);
    }
}

// The cursor stays at its byte, wherever that stands now.
void HexCursor::sessionChanged()
{
    const bool selecting = hasSelection();
    m_position = positionOf(m_offset);
    m_anchor = selecting ? positionOf(m_anchorOffset) : m_position;
    m_topRow = std::clamp<qint64>(m_topRow, 0, std::max<qint64>(0, rowCount() - m_rowsShown));
    emit changed();
    emit scrolled();
}

} // namespace chrono_compare
