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

#include "formats/file_format_list.h"

#include <QHash>
#include <QTreeWidget>

// --- Version ------------------------------------------------------------
// folder_format_list.h 0.0.21

// --- Version history ----------------------------------------------------
// v0.0.21: Initial release

namespace chrono_compare {

// The file formats, each enabled or not for a session; bold where that differs from the global list.
class FolderFormatList : public QTreeWidget
{
    Q_OBJECT

public:
    explicit FolderFormatList(QWidget* parent = nullptr);

    void setOverrides(const QHash<QString, bool>& overrides);
    QHash<QString, bool> overrides() const { return m_overrides; }

private:
    void fill();
    void takeChange(QTreeWidgetItem* item);
    void showDifference(QTreeWidgetItem* item);

    FileFormatList m_formats;
    QHash<QString, bool> m_overrides;
};

} // namespace chrono_compare
