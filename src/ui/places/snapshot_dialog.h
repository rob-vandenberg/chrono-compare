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

#include "snapshots/save_snapshot.h"

#include <QDialog>

#include <optional>

// --- Version ------------------------------------------------------------
// snapshot_dialog.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

class QCheckBox;
class QSettings;

namespace chrono_compare {

class PathEdit;

// Which folder to save a snapshot of, and what goes into it.
class SnapshotDialog : public QDialog
{
    Q_OBJECT

public:
    struct Setup
    {
        // Of the folder view, when there is one.
        QString leftFolder{};
        QString rightFolder{};
        std::optional<folders::FolderSettings> session{};
    };

    SnapshotDialog(const Setup& setup, QSettings& settings, QWidget* parent);

    SnapshotRequest request() const;

private:
    void store();

    const Setup m_setup;
    QSettings& m_settings;
    PathEdit* m_folder;
    QCheckBox* m_crcs;
    QCheckBox* m_archives;
    QCheckBox* m_empty;
    QCheckBox* m_links;
    QCheckBox* m_excluded; // only with a folder view
};

} // namespace chrono_compare
