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

#include "textsearch/find_in_files.h"

#include "files/text_file_reader.h"
#include "formats/format_mask.h"

#include <QDir>
#include <QDirIterator>
#include <QPromise>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// find_in_files.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

namespace {

constexpr int longestShown = 500; // characters of a line that are kept for the list

} // namespace

FindInFiles::~FindInFiles()
{
    stop();
}

void FindInFiles::stop()
{
    m_stop.request_stop();
}

void FindInFiles::start(const FindInFilesRequest& request)
{
    stop();
    if (m_watcher != nullptr) {
        m_watcher->disconnect(this);
        m_watcher->deleteLater();
    }
    m_stop = std::stop_source();
    auto summary = std::make_shared<Summary>();
    auto* watcher = new QFutureWatcher<QList<FoundLine>>(this);
    m_watcher = watcher;
    connect(watcher, &QFutureWatcher<QList<FoundLine>>::resultReadyAt, this,
            [this, watcher](int index) { emit found(watcher->resultAt(index)); });
    connect(watcher, &QFutureWatcher<QList<FoundLine>>::progressTextChanged, this, &FindInFiles::fileEntered);
    connect(watcher, &QFutureWatcher<QList<FoundLine>>::finished, this, [this, watcher, summary] {
        m_watcher = nullptr;
        watcher->deleteLater();
        if (!summary->folderReadable) {
            emit folderNotReadable();
        }
        emit finished(summary->searched, summary->unreadable, summary->limitReached);
    });
    watcher->setFuture(QtConcurrent::run(
        [request, summary, token = m_stop.get_token()](QPromise<QList<FoundLine>>& promise) {
            int number = 0;
            promise.setProgressRange(0, 0);
            *summary = search(
                request, token,
                [&promise, &number](const QString& path) { promise.setProgressValueAndText(++number, path); },
                [&promise](const QList<FoundLine>& lines) { promise.addResult(lines); });
        }));
}

FindInFiles::Summary FindInFiles::search(const FindInFilesRequest& request, const std::stop_token& stop,
                                         const std::function<void(const QString&)>& entered,
                                         const std::function<void(const QList<FoundLine>&)>& found)
{
    Summary summary;
    const QDir folder(request.folder);
    if (!folder.exists() || !folder.isReadable()) {
        summary.folderReadable = false;
        return summary;
    }
    const TextSearch search(request.search);
    const FormatMask mask(request.mask.trimmed().isEmpty() ? QStringLiteral("*.*") : request.mask);
    // Links to folders are not followed: they can lead in a circle.
    QDirIterator files(request.folder, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot,
                       request.subfolders ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    int lineCount = 0;
    while (search.isValid() && files.hasNext() && !stop.stop_requested()) {
        const QString path = files.next();
        if (!mask.matches(path) || !files.fileInfo().isFile()) {
            continue;
        }
        entered(path);
        const FileResult<TextFile> read = readTextFile(path, {}, stop);
        if (!read.ok()) {
            summary.unreadable += read.error.kind == FileErrorKind::Cancelled ? 0 : 1;
            continue;
        }
        ++summary.searched;
        if (read.value->looksBinary) {
            continue;
        }
        QList<FoundLine> lines;
        for (size_t line = 0; line < read.value->lines.size() && !stop.stop_requested(); ++line) {
            const QString& text = read.value->lines[line].text;
            if (!search.matches(text)) {
                continue;
            }
            lines.append({path, int(line), search.firstMatch(text), text.left(longestShown)});
            if (++lineCount >= mostLines) {
                summary.limitReached = true;
                break;
            }
        }
        if (!lines.isEmpty()) {
            found(lines);
        }
        if (summary.limitReached) {
            break;
        }
    }
    return summary;
}

} // namespace chrono_compare
