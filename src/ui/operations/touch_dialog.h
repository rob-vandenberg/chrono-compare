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

#include "operations/operation_dialog.h"

#include <QDateTime>

#include <optional>

class QCalendarWidget;
class QRadioButton;
class QTimeEdit;

// --- Version ------------------------------------------------------------
// touch_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

class TouchDialog : public OperationDialog
{
    Q_OBJECT

public:
    struct Setup
    {
        SelectionSummary selection;
        bool hasOtherSide = true; // some selected item has one on the other side
        bool copyFromOtherSide = false;
        bool startWithLastTouch = false;
        QDateTime lastTouch; // invalid: nothing was touched yet
    };

    explicit TouchDialog(const Setup& setup, QWidget* parent = nullptr);

    // Nothing: the timestamps of the other side.
    std::optional<QDateTime> time() const;
    // The default selection, to be remembered.
    bool startsWithLastTouch() const;

private:
    void show(const QDateTime& time);

    QRadioButton* m_fromOtherSide;
    QRadioButton* m_setTo;
    QRadioButton* m_currentTime;
    QRadioButton* m_lastTouch;
    QCalendarWidget* m_calendar;
    QTimeEdit* m_time;
};

} // namespace chrono_compare::operations
