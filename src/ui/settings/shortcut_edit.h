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

#include <QKeySequence>
#include <QLineEdit>

// --- Version ------------------------------------------------------------
// shortcut_edit.h 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: The shortcut a key press gives, for the Keyboard shortcuts page too
// v0.0.9: Initial release

class QKeyEvent;

namespace chrono_compare {

// The shortcut a key press gives, in Qt's portable text; empty for a key that is no shortcut by itself (a modifier
// alone, or a key that writes something).
QString pressedShortcut(const QKeyEvent& event);

// A field that takes the keys pressed in it as a shortcut. Tab still moves on.
class ShortcutEdit : public QLineEdit
{
    Q_OBJECT

public:
    explicit ShortcutEdit(QWidget* parent = nullptr);

signals:
    // In Qt's portable text.
    void shortcutPressed(const QString& shortcut);

protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
};

// For the person to read.
QString shortcutText(const QString& portable);

} // namespace chrono_compare
