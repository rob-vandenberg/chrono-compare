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


#include "sessions/shared_json_file.h"

#include "sessions/shared_json_file_worker.h"

// --- Version ------------------------------------------------------------
// shared_json_file.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

SharedJsonFile::SharedJsonFile(const QString& path, QObject* parent)
    : QObject(parent)
    , m_worker(new SharedJsonFileWorker(path))
{
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &SharedJsonFileWorker::contentsRead, this, [this](const QJsonObject& contents, int madeCount) {
        m_pendingCount -= madeCount;
        emit contentsRead(contents);
    });
    connect(m_worker, &SharedJsonFileWorker::problemChanged, this, &SharedJsonFile::problemChanged);
    m_thread.start();
    QMetaObject::invokeMethod(m_worker, &SharedJsonFileWorker::start);
}

SharedJsonFile::~SharedJsonFile()
{
    // Behind every change already queued.
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, thread = &m_thread] {
        worker->writePending();
        thread->quit();
    });
    m_thread.wait();
}

void SharedJsonFile::change(const Change& change)
{
    ++m_pendingCount;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, change] { worker->add(change); });
}

} // namespace chrono_compare
