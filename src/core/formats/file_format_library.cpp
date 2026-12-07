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

#include "formats/file_format_library.h"

#include "formats/file_format_store.h"

#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// file_format_library.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: All formats, for every thread
// v0.0.12: Initial release

namespace chrono_compare {

FileFormatLibrary& FileFormatLibrary::instance()
{
    // Never destroyed: a job on another thread can still ask when the program ends.
    static auto* library = new FileFormatLibrary;
    return *library;
}

FileFormatLibrary::FileFormatLibrary()
    : m_formats(defaultFileFormats())
{
    publish();
}

void FileFormatLibrary::load(const QString& settingsFolder)
{
    m_settingsFolder = settingsFolder;
    m_loaded = false;
    {
        const std::lock_guard lock(m_mutex);
        m_finderIsLoaded = false;
    }
    const int number = ++m_loads;
    auto* watcher = new QFutureWatcher<StoredFileFormats>(this);
    connect(watcher, &QFutureWatcher<StoredFileFormats>::finished, this, [this, watcher, number] {
        const StoredFileFormats stored = watcher->result();
        watcher->deleteLater();
        if (number != m_loads) {
            return;
        }
        m_formats = stored.formats;
        m_loaded = true;
        publish();
        emit loaded();
        emit changed();
        if (!stored.error.ok()) {
            emit problem(stored.error.path + QStringLiteral(": ") + stored.error.reason);
        }
    });
    // Published from the thread that reads them, so that who waits never waits for the GUI thread.
    watcher->setFuture(QtConcurrent::run([this, settingsFolder] {
        StoredFileFormats stored = loadFileFormats(settingsFolder);
        auto finder = std::make_shared<const FileFormatFinder>(stored.formats);
        const std::lock_guard lock(m_mutex);
        m_finder = std::move(finder);
    m_publishedFormats = m_formats;
        m_finderIsLoaded = true;
        m_published.notify_all();
        return stored;
    }));
}

void FileFormatLibrary::setFormats(const FileFormatList& formats)
{
    if (formats == m_formats) {
        return;
    }
    m_formats = formats;
    publish();
    emit changed();
}

void FileFormatLibrary::publish()
{
    auto finder = std::make_shared<const FileFormatFinder>(m_formats);
    const std::lock_guard lock(m_mutex);
    m_finder = std::move(finder);
    m_publishedFormats = m_formats;
    m_finderIsLoaded = true;
    m_published.notify_all();
}

std::shared_ptr<const FileFormatFinder> FileFormatLibrary::finder() const
{
    const std::lock_guard lock(m_mutex);
    return m_finder;
}

FileFormatList FileFormatLibrary::allFormats() const
{
    const std::lock_guard lock(m_mutex);
    return m_publishedFormats;
}

std::shared_ptr<const FileFormatFinder> FileFormatLibrary::finderWhenLoaded() const
{
    std::unique_lock lock(m_mutex);
    m_published.wait(lock, [this] { return m_finderIsLoaded; });
    return m_finder;
}

} // namespace chrono_compare
