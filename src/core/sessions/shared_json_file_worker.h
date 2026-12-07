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

#include "sessions/shared_json_file.h"

#include <QByteArray>

#include <deque>

// --- Version ------------------------------------------------------------
// shared_json_file_worker.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

// The part of a shared JSON file that runs on the other thread.
class SharedJsonFileWorker : public QObject
{
    Q_OBJECT

public:
    explicit SharedJsonFileWorker(const QString& path);

    void start();
    void add(const SharedJsonFile::Change& change);
    void writePending();

signals:
    // madeCount: how many changes are in the file now that were not in the last contents.
    void contentsRead(const QJsonObject& contents, int madeCount);
    void problemChanged(const QString& problem);

private:
    enum class Reading { Good, Missing, Damaged, Failed };

    Reading read(QJsonObject& contents);
    bool putAsideDamaged();
    bool write(const QJsonObject& contents);
    bool tryWritePending();
    void readIfChanged();
    QByteArray stamp() const;
    void report(const QString& problem);

    const QString m_path;
    QByteArray m_stamp;     // of the file as it was last read or written
    QJsonObject m_contents; // the last good ones
    std::deque<SharedJsonFile::Change> m_pending;
    QString m_problem;
    bool m_retryComes = false;
};

} // namespace chrono_compare
