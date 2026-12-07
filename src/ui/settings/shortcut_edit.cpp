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


#include "settings/shortcut_edit.h"

#include <QKeyEvent>

// --- Version ------------------------------------------------------------
// shortcut_edit.cpp 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: pressedShortcut, for the Keyboard shortcuts page too
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

bool isModifier(int key)
{
    return key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt || key == Qt::Key_Meta
        || key == Qt::Key_AltGr || key == Qt::Key_Super_L || key == Qt::Key_Super_R || key == Qt::Key_CapsLock
        || key == Qt::Key_NumLock || key == Qt::Key_unknown;
}

// A key that writes something is no shortcut by itself, but a function key or Ins is.
bool isPlainText(const QKeyEvent& event)
{
    return (event.modifiers() & ~(Qt::ShiftModifier | Qt::KeypadModifier)) == Qt::NoModifier
        && !event.text().isEmpty() && event.text().at(0).isPrint();
}

} // namespace

QString pressedShortcut(const QKeyEvent& event)
{
    if (isModifier(event.key()) || isPlainText(event)) {
        return {};
    }
    const Qt::KeyboardModifiers modifiers = event.modifiers() & ~Qt::KeypadModifier;
    const int key = event.key() == Qt::Key_Backtab ? static_cast<int>(Qt::Key_Tab) : event.key();
    return QKeySequence(QKeyCombination(modifiers, static_cast<Qt::Key>(key))).toString(QKeySequence::PortableText);
}

ShortcutEdit::ShortcutEdit(QWidget* parent)
    : QLineEdit(parent)
{
    setContextMenuPolicy(Qt::NoContextMenu);
    setReadOnly(true);
}

bool ShortcutEdit::event(QEvent* event)
{
    // A key that is a shortcut now must come here, not do what it does.
    if (event->type() == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::KeyPress) {
        auto* press = static_cast<QKeyEvent*>(event);
        // Ctrl+Tab is a shortcut, Tab is not.
        if ((press->key() == Qt::Key_Tab || press->key() == Qt::Key_Backtab)
            && (press->modifiers() & ~Qt::ShiftModifier) == Qt::NoModifier) {
            return QLineEdit::event(event);
        }
        keyPressEvent(press);
        return true;
    }
    return QLineEdit::event(event);
}

void ShortcutEdit::keyPressEvent(QKeyEvent* event)
{
    event->accept();
    if (isModifier(event->key()) || isPlainText(*event)) {
        return;
    }
    const bool plain = event->modifiers() == Qt::NoModifier;
    if (plain && (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        event->ignore();
        return;
    }
    emit shortcutPressed(pressedShortcut(*event));
}

QString shortcutText(const QString& portable)
{
    return QKeySequence::fromString(portable, QKeySequence::PortableText).toString(QKeySequence::NativeText);
}

} // namespace chrono_compare
