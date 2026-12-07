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

#include "quick_tests.h"

#include <cstdlib>

// --- Version ------------------------------------------------------------
// quick_tests.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

bool timestampsMatch(qint64 first, qint64 second, const ComparisonSettings &settings)
{
    constexpr qint64 hour = 3600 * 1000;
    const qint64 tolerance = qint64(settings.timestampToleranceSeconds) * 1000;
    const qint64 difference = std::llabs(first - second);
    if (difference <= tolerance)
        return true;
    if (settings.ignoreDaylightSaving && std::llabs(difference - hour) <= tolerance)
        return true;
    if (settings.ignoreTimezone) {
        const qint64 rest = difference % hour;
        return rest <= tolerance || hour - rest <= tolerance;
    }
    return false;
}

} // namespace

QuickResult quickTests(const FolderEntry &first, const FolderEntry &second, const ComparisonSettings &settings)
{
    QuickResult result;
    if (first.type != second.type || first.linkTarget != second.linkTarget)
        result.same = false;
    if (settings.compareSize && first.size != second.size)
        result.same = false;
    if (settings.compareTimestamps && !timestampsMatch(first.modified, second.modified, settings)) {
        result.same = false;
        result.timestampsDiffer = true;
        result.newer = first.modified > second.modified ? -1 : 1;
    }
    if (settings.compareNameCase && first.name != second.name
        && first.name.compare(second.name, Qt::CaseInsensitive) == 0)
        result.same = false;
    if (settings.comparePermissions && (first.mode & 07777) != (second.mode & 07777))
        result.same = false;
    if (settings.compareOwner && first.ownerId != second.ownerId)
        result.same = false;
    if (settings.compareGroup && first.groupId != second.groupId)
        result.same = false;
    return result;
}

bool needsContents(const QuickResult &quick, const ComparisonSettings &settings)
{
    if (!settings.compareContents)
        return false;
    const bool testedQuickly = settings.compareSize || settings.compareTimestamps;
    return !(settings.skipContentsIfQuickTestsSame && testedQuickly && quick.same);
}

} // namespace chrono_compare::folders
