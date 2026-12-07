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

#include <QPlainTextEdit>

// --- Version ------------------------------------------------------------
// table_cell_edit.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// The field a cell is edited in, over the cell. Enter takes the text over, Escape leaves the cell as it was;
// Alt+Enter starts a new line in the cell.
class TableCellEdit : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit TableCellEdit(QWidget* parent);

    void start(const QRect& place, const QString& text, bool selectAll);
    // The cell stands somewhere else now.
    void moveTo(const QRect& place);
    QString text() const;

signals:
    // What is to be moved on after it: rows down, columns to the right.
    void committed(int down, int right);
    void cancelled();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    bool event(QEvent* event) override;

private:
    void fitHeight();
    void finish(int down, int right);

    QRect m_place;
    QString m_lineEnding;
    bool m_isRunning = false;
};

} // namespace chrono_compare
