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

#include "folders/name_filter.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// folder_exclude_dialog.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QRadioButton;

namespace chrono_compare {

// Asks what of the selected files is excluded: only they, every file of that name, or every file of their type.
class FolderExcludeDialog : public QDialog
{
    Q_OBJECT

public:
    // paths: relative to the base folder.
    explicit FolderExcludeDialog(const QStringList& paths, QWidget* parent = nullptr);

    QStringList masks() const;

private:
    QStringList m_exact;
    QStringList m_names;
    QStringList m_types;
    QRadioButton* m_onlyThese;
    QRadioButton* m_byName;
    QRadioButton* m_byType;
};

// The mask that matches only this path below the base folder.
QString exactFolderMask(const QString& relativePath);

} // namespace chrono_compare
