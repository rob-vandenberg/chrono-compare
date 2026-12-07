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

#include <QString>

// --- Version ------------------------------------------------------------
// startup_options.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QSettings;

namespace chrono_compare {

// What happens when the program starts and ends.
struct StartupOptions
{
    QString loadWorkspace{};       // empty: the Home view
    QString saveWorkspaceOnExit{}; // empty: none
    // A start with two files shows a summary instead of the whole comparison.
    bool showQuickCompare = true;
    bool quickCompareByRules = false;
    bool openViewIfDifferent = true;

    static StartupOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace chrono_compare
