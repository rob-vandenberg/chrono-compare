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

#include "formats/file_format_list.h"

#include <QObject>

#include <condition_variable>
#include <memory>
#include <mutex>

// --- Version ------------------------------------------------------------
// file_format_library.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: All formats, for every thread
// v0.0.12: Initial release

namespace chrono_compare {

// The file formats the whole program works with: loaded once, shared by every
// view, and followed when the person changes them.
class FileFormatLibrary : public QObject
{
    Q_OBJECT

public:
    // Without load() it holds the formats that come with the program.
    static FileFormatLibrary& instance();

    // Reads the formats of the settings folder; returns at once.
    void load(const QString& settingsFolder);
    const QString& settingsFolder() const { return m_settingsFolder; }

    // For the GUI thread.
    bool isLoaded() const { return m_loaded; }
    const FileFormatList& formats() const { return m_formats; }
    void setFormats(const FileFormatList& formats);

    // For every thread: the formats as they are now.
    std::shared_ptr<const FileFormatFinder> finder() const;
    // For every thread but the GUI's: waits until the formats are read.
    std::shared_ptr<const FileFormatFinder> finderWhenLoaded() const;
    // Also those that are not enabled.
    FileFormatList allFormats() const;

signals:
    void loaded();
    void changed();
    // Why the stored formats could not be read.
    void problem(const QString& text);

private:
    FileFormatLibrary();
    void publish();

    QString m_settingsFolder;
    FileFormatList m_formats;
    bool m_loaded = true;
    int m_loads = 0;
    mutable std::mutex m_mutex;
    mutable std::condition_variable m_published;
    std::shared_ptr<const FileFormatFinder> m_finder;
    FileFormatList m_publishedFormats;
    bool m_finderIsLoaded = true;
};

} // namespace chrono_compare
