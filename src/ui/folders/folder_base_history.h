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

#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// folder_base_history.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: The center and the output of a merge
// v0.0.10: Initial release

namespace chrono_compare {

struct BaseFolders
{
    QString left;
    QString right;
    QString center{}; // of a merge
    QString output{};

    bool operator==(const BaseFolders&) const = default;
};

// The pairs of base folders a view has shown, to go back and forward in.
class FolderBaseHistory
{
public:
    void add(const BaseFolders& folders);
    bool canGoBack() const { return m_current > 0; }
    bool canGoForward() const { return m_current + 1 < m_entries.size(); }
    // Moves by steps, back or forward, as far as there is something.
    BaseFolders go(qsizetype steps);

    // Nearest first.
    QList<BaseFolders> earlier() const;
    QList<BaseFolders> later() const;

private:
    QList<BaseFolders> m_entries;
    qsizetype m_current = -1;
};

// The folder a folder lies in; the folder itself when there is none.
QString parentFolder(const QString& folder);
// Without a slash at the end, the person's folder for ~, and absolute.
QString cleanFolder(const QString& folder);

} // namespace chrono_compare
