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


#include "sessions/startup_options.h"

#include <QSettings>

// --- Version ------------------------------------------------------------
// startup_options.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr QLatin1StringView loadKey("startup/load-workspace");
constexpr QLatin1StringView saveKey("startup/save-workspace-on-exit");
constexpr QLatin1StringView quickCompareKey("startup/show-quick-compare");
constexpr QLatin1StringView byRulesKey("startup/quick-compare-by-rules");
constexpr QLatin1StringView openViewKey("startup/open-view-if-different");

} // namespace

StartupOptions StartupOptions::load(const QSettings& settings)
{
    StartupOptions options;
    options.loadWorkspace = settings.value(loadKey).toString();
    options.saveWorkspaceOnExit = settings.value(saveKey).toString();
    options.showQuickCompare = settings.value(quickCompareKey, options.showQuickCompare).toBool();
    options.quickCompareByRules = settings.value(byRulesKey, options.quickCompareByRules).toBool();
    options.openViewIfDifferent = settings.value(openViewKey, options.openViewIfDifferent).toBool();
    return options;
}

void StartupOptions::save(QSettings& settings) const
{
    settings.setValue(loadKey, loadWorkspace);
    settings.setValue(saveKey, saveWorkspaceOnExit);
    settings.setValue(quickCompareKey, showQuickCompare);
    settings.setValue(byRulesKey, quickCompareByRules);
    settings.setValue(openViewKey, openViewIfDifferent);
}

} // namespace chrono_compare
