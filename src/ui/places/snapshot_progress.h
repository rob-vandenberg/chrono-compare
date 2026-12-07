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

#include <memory>

// --- Version ------------------------------------------------------------
// snapshot_progress.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

class QDialogButtonBox;
class QLabel;

namespace chrono_compare {

// Saves a snapshot on a thread of its own and shows how far it is; it closes by itself when all went well.
class SnapshotProgress : public QDialog
{
    Q_OBJECT

public:
    SnapshotProgress(const SnapshotRequest& request, QWidget* parent);
    ~SnapshotProgress() override;

    void start();

protected:
    void reject() override;

private:
    struct State;

    void show(qint64 items, const QString& current);
    void finish(const SnapshotResult& result);

    std::shared_ptr<State> m_state;
    QLabel* m_current;
    QLabel* m_count;
    QDialogButtonBox* m_buttons;
    bool m_isRunning = false;
};

} // namespace chrono_compare
