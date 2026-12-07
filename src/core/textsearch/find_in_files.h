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

#include "textdocument/text_search.h"

#include <QFutureWatcher>
#include <QObject>

#include <stop_token>

// --- Version ------------------------------------------------------------
// find_in_files.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

struct FindInFilesRequest
{
    SearchOptions search{};
    QString folder{};
    QString mask{}; // separated by semicolons; empty: every file
    bool subfolders = true;
};

struct FoundLine
{
    QString path{};
    int line = 0;   // counted from 0
    int column = 0; // of the first match
    QString text{};
};

// Searches the text files of a folder on another thread. Binary files are
// passed over, and one that cannot be read is only counted.
class FindInFiles : public QObject
{
    Q_OBJECT

public:
    // The search stops by itself after this many lines.
    static constexpr int mostLines = 20000;

    using QObject::QObject;
    ~FindInFiles() override;

    // What ran before is stopped.
    void start(const FindInFilesRequest& request);
    void stop();
    bool isRunning() const { return m_watcher != nullptr; }

signals:
    // The folder is not there or cannot be read; finished() follows.
    void folderNotReadable();
    void found(const QList<chrono_compare::FoundLine>& lines);
    void fileEntered(const QString& path);
    // Also when it was stopped.
    void finished(int filesSearched, int filesUnreadable, bool limitReached);

private:
    struct Summary
    {
        int searched = 0;
        int unreadable = 0;
        bool limitReached = false;
        bool folderReadable = true;
    };

    static Summary search(const FindInFilesRequest& request, const std::stop_token& stop,
                          const std::function<void(const QString&)>& entered,
                          const std::function<void(const QList<FoundLine>&)>& found);

    std::stop_source m_stop;
    QFutureWatcher<QList<FoundLine>>* m_watcher = nullptr;
};

} // namespace chrono_compare
