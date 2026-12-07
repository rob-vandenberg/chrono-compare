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

#include "frame/tab_options.h"

#include <QSettings>

// --- Version ------------------------------------------------------------
// tab_options.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr const char* newSessionsKey = "tabs/new-sessions-in-new-window";
constexpr const char* childSessionsKey = "tabs/child-sessions-in-new-window";
constexpr const char* nextToActiveKey = "tabs/open-next-to-active-tab";
constexpr const char* warnTabsKey = "tabs/warn-when-closing-multiple-tabs";
constexpr const char* warnWindowsKey = "tabs/warn-when-closing-multiple-windows";
constexpr const char* lastTabKey = "tabs/closing-last-tab-closes-window";
constexpr const char* hideKey = "tabs/hide-tab-bar-if-single-tab";

} // namespace

TabOptions TabOptions::load(const QSettings& settings)
{
    TabOptions options;
    const auto read = [&settings](const char* key, bool standard) {
        return settings.value(QLatin1String(key), standard).toBool();
    };
    options.newSessionsInNewWindow = read(newSessionsKey, options.newSessionsInNewWindow);
    options.childSessionsInNewWindow = read(childSessionsKey, options.childSessionsInNewWindow);
    options.openNextToActiveTab = read(nextToActiveKey, options.openNextToActiveTab);
    options.warnWhenClosingMultipleTabs = read(warnTabsKey, options.warnWhenClosingMultipleTabs);
    options.warnWhenClosingMultipleWindows = read(warnWindowsKey, options.warnWhenClosingMultipleWindows);
    options.closingLastTabClosesWindow = read(lastTabKey, options.closingLastTabClosesWindow);
    options.hideTabBarIfSingleTab = read(hideKey, options.hideTabBarIfSingleTab);
    return options;
}

void TabOptions::save(QSettings& settings) const
{
    settings.setValue(QLatin1String(newSessionsKey), newSessionsInNewWindow);
    settings.setValue(QLatin1String(childSessionsKey), childSessionsInNewWindow);
    settings.setValue(QLatin1String(nextToActiveKey), openNextToActiveTab);
    settings.setValue(QLatin1String(warnTabsKey), warnWhenClosingMultipleTabs);
    settings.setValue(QLatin1String(warnWindowsKey), warnWhenClosingMultipleWindows);
    settings.setValue(QLatin1String(lastTabKey), closingLastTabClosesWindow);
    settings.setValue(QLatin1String(hideKey), hideTabBarIfSingleTab);
}

} // namespace chrono_compare
