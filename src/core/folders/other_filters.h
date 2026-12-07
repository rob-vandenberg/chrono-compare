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

#include "folder_settings.h"
#include "folder_source.h"

#include <QList>
#include <QRegularExpression>

#include <vector>

// --- Version ------------------------------------------------------------
// other_filters.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// The other filters ready for use; safe to use from several threads.
class OtherFilters
{
public:
    // now: the moment of the comparison, for the filters that count in days.
    OtherFilters(const QList<OtherFilter> &filters, const QDateTime &now);

    // Reads the file when a filter looks at its text; a file that cannot be read is not excluded by that filter.
    bool excludes(const FolderEntry &file, const FolderSource &source, const QByteArray &path,
                  const JobToken &token) const;

private:
    struct Prepared
    {
        OtherFilter filter;
        qint64 moment = 0;
        QRegularExpression expression;
    };

    std::vector<Prepared> filters_;
};

} // namespace chrono_compare::folders
