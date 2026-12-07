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

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QThread>

#include <functional>

// --- Version ------------------------------------------------------------
// shared_json_file.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

class SharedJsonFileWorker;

// A JSON file that several running copies of the program may change. A change
// is a function from the contents to new contents: it is made, under a lock,
// to the file as it is then, so nothing another copy wrote is lost. All of it
// happens on a thread of its own, and a file is only ever replaced by a whole
// one. A file that cannot be read is never written over, and a damaged one is
// put aside under another name first.
class SharedJsonFile : public QObject
{
    Q_OBJECT

public:
    using Change = std::function<QJsonObject(const QJsonObject&)>;

    explicit SharedJsonFile(const QString& path, QObject* parent = nullptr);
    // Waits until every change is written, or cannot be.
    ~SharedJsonFile() override;

    // Returns at once. Changes are written in order; one that could not be is tried again.
    void change(const Change& change);
    // How many changes are not in the contents last read.
    int pendingCount() const { return m_pendingCount; }

signals:
    // What the file holds, at the first reading and whenever it has changed. Every change asked for is in it
    // except the last pendingCount() ones.
    void contentsRead(const QJsonObject& contents);
    // In words for the person; empty when it works again.
    void problemChanged(const QString& problem);

private:
    QThread m_thread;
    SharedJsonFileWorker* m_worker;
    int m_pendingCount = 0;
};

} // namespace chrono_compare
