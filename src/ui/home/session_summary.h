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

#include "frame/session_record.h"

#include <QWidget>

#include <optional>

// --- Version ------------------------------------------------------------
// session_summary.h 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: The picture follows the theme
// v0.0.5: Initial release

class QLabel;
class QPushButton;

namespace chrono_compare {

class IconLabel;

// The selected session at the top of the Home view, with Open and Edit.
class SessionSummary : public QWidget
{
    Q_OBJECT

public:
    explicit SessionSummary(QWidget* parent = nullptr);

    void show(const std::optional<SessionRecord>& record);
    QPushButton* openButton() const { return m_open; }

signals:
    void openRequested();
    void editRequested();

private:
    IconLabel* m_icon;
    QLabel* m_title;
    QLabel* m_paths;
    QPushButton* m_open;
    QPushButton* m_edit;
};

} // namespace chrono_compare
