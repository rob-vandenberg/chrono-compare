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

#include <QWidget>

// --- Version ------------------------------------------------------------
// folder_item_list.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QListWidget;
class QToolButton;

namespace chrono_compare {

// A list with the buttons New, Delete, Edit and Duplicate below it.
class FolderItemList : public QWidget
{
    Q_OBJECT

public:
    explicit FolderItemList(QWidget* parent = nullptr);

    void show(const QStringList& texts, int current);

signals:
    void newRequested();
    void deleteRequested(int row);
    void editRequested(int row);
    void duplicateRequested(int row);

private:
    int current() const;

    QListWidget* m_list;
    QList<QToolButton*> m_needItem;
};

} // namespace chrono_compare
