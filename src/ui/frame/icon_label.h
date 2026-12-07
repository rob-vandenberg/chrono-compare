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

#include <QIcon>
#include <QLabel>

// --- Version ------------------------------------------------------------
// icon_label.h 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: Initial release
namespace chrono_compare {

// A label that shows an icon, and shows it anew when the theme changes.
class IconLabel : public QLabel
{
    Q_OBJECT

public:
    explicit IconLabel(QWidget* parent = nullptr);

    void setIcon(const QIcon& icon, int size);

protected:
    void changeEvent(QEvent* event) override;

private:
    void showIcon();

    QIcon m_icon;
    int m_size = 0;
};

} // namespace chrono_compare
