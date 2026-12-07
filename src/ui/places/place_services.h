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

#include <QObject>

#include <memory>

// --- Version ------------------------------------------------------------
// place_services.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

class QSettings;

namespace chrono_compare {

class MainWindow;
class WindowManager;

// What archives and snapshots need of the whole program: the kinds of archives as the settings say, the question for a
// password, and the Save Snapshot command.
class PlaceServices : public QObject
{
    Q_OBJECT

public:
    explicit PlaceServices(WindowManager& windows, QObject* parent = nullptr);
    ~PlaceServices() override;

    // The masks of the Archive Types section.
    static void loadArchiveTypes(QSettings& settings);
    static void saveArchiveTypes(QSettings& settings);

private:
    struct Asking;

    void askPassword(const std::shared_ptr<Asking>& asking);
    void saveSnapshot(MainWindow* window);
    void startSaving(MainWindow* window, const SnapshotRequest& request);

    WindowManager& m_windows;
};

} // namespace chrono_compare
