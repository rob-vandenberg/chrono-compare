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

#include <QTimer>
#include <QWidget>

class QLabel;

// --- Version ------------------------------------------------------------
// message_strip.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// A line of text at the bottom of a view that goes away by itself.
class MessageStrip : public QWidget
{
    Q_OBJECT

public:
    explicit MessageStrip(QWidget* parent = nullptr);

    void showText(const QString& text);
    // Stays until hidden.
    void showLasting(const QString& text);
    QString text() const;

private:
    QLabel* m_label;
    QTimer m_timer;
};

} // namespace chrono_compare
