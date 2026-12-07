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

#include "tablecompare/table_cell_edit.h"

#include "settings/program_scale.h"

#include <QKeyEvent>
#include <QScrollBar>

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_cell_edit.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

TableCellEdit::TableCellEdit(QWidget* parent)
    : QPlainTextEdit(parent)
{
    setFrameShape(QFrame::NoFrame);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setTabChangesFocus(false);
    document()->setDocumentMargin(scaledSize(2));
    connect(this, &QPlainTextEdit::textChanged, this, &TableCellEdit::fitHeight);
    hide();
}

void TableCellEdit::start(const QRect& place, const QString& text, bool selectAll)
{
    m_place = place;
    // The line breaks of the cell go back in as they came out.
    m_lineEnding = text.contains(QLatin1String("\r\n")) ? QStringLiteral("\r\n")
        : text.contains(QLatin1Char('\n'))              ? QStringLiteral("\n")
                                                        : QStringLiteral("\n");
    document()->setDocumentMargin(scaledSize(2));
    setPlainText(text);
    selectAll ? this->selectAll() : moveCursor(QTextCursor::End);
    m_isRunning = true;
    fitHeight();
    show();
    raise();
    setFocus();
}

void TableCellEdit::moveTo(const QRect& place)
{
    m_place = place;
    fitHeight();
}

QString TableCellEdit::text() const
{
    QString text = toPlainText();
    return m_lineEnding == QLatin1String("\n") ? text : text.replace(QLatin1Char('\n'), m_lineEnding);
}

void TableCellEdit::fitHeight()
{
    const int lines = std::clamp(blockCount(), 1, 8);
    const int height = lines * QFontMetrics(font()).lineSpacing() + 2 * scaledSize(2);
    setGeometry(QRect(m_place.topLeft(), QSize(m_place.width(), std::max(m_place.height(), height))));
}

void TableCellEdit::finish(int down, int right)
{
    if (m_isRunning) {
        m_isRunning = false;
        hide();
        emit committed(down, right);
    }
}

bool TableCellEdit::event(QEvent* event)
{
    // The keys are the field's own while it is open.
    if (event->type() == QEvent::ShortcutOverride) {
        const auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            event->accept();
            return true;
        }
    }
    return QPlainTextEdit::event(event);
}

void TableCellEdit::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        m_isRunning = false;
        hide();
        emit cancelled();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (event->modifiers() & Qt::AltModifier) {
            insertPlainText(QStringLiteral("\n"));
        } else {
            finish(event->modifiers() & Qt::ShiftModifier ? -1 : 1, 0);
        }
        return;
    case Qt::Key_Tab:
        finish(0, 1);
        return;
    case Qt::Key_Backtab:
        finish(0, -1);
        return;
    default:
        QPlainTextEdit::keyPressEvent(event);
    }
}

void TableCellEdit::focusOutEvent(QFocusEvent* event)
{
    QPlainTextEdit::focusOutEvent(event);
    if (event->reason() != Qt::PopupFocusReason) {
        finish(0, 0);
    }
}

} // namespace chrono_compare
