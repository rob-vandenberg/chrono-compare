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

#include "foldermerge/merge_rules.h"

#include <QWidget>

class QButtonGroup;
class QSettings;

// --- Version ------------------------------------------------------------
// merge_target_bar.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.15: Initial release

namespace chrono_compare {

class FolderPathBar;

// Where a merge goes to: the left, the right, or another folder.
class MergeTargetBar : public QWidget
{
    Q_OBJECT

public:
    explicit MergeTargetBar(QSettings& settings, QWidget* parent = nullptr);

    void show(foldermerge::MergeTarget target, const QString& output);
    foldermerge::MergeTarget target() const;
    QString output() const;

signals:
    void targetChosen();
    void browseRequested();
    void browseUsingProfileRequested();

private:
    QButtonGroup* m_targets;
    FolderPathBar* m_output;
};

} // namespace chrono_compare
