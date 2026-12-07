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

#include "textcompare/text_file_side.h"

#include "files/backup_options.h"
#include "textdocument/text_fragment.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// text_file_side.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Shared with Text Merge
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const QString utf8 = QStringLiteral("UTF-8");

QMessageBox* newBox(QWidget* parent, const QString& title, const QString& text)
{
    auto* box = new QMessageBox(QMessageBox::Warning, title, text, QMessageBox::NoButton, parent);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    return box;
}

} // namespace

TextFileSide::TextFileSide(const QSettings& settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(&m_document, &TextDocument::changed, this, [this] { ++m_revision; });
}

TextFileSide::~TextFileSide()
{
    // A save that runs goes on to its end; only reading is stopped.
    m_stop.request_stop();
}

void TextFileSide::load(const TextSideRequest& request)
{
    cancel();
    const int number = ++m_loads;
    m_file.path = request.path;
    m_file.caption.clear();
    m_file.format = request.format;
    m_file.state = State::Loading;
    m_file.error = {};
    m_stop = std::stop_source();
    auto* watcher = new QFutureWatcher<TextSideFile>(this);
    connect(watcher, &QFutureWatcher<TextSideFile>::progressValueChanged, this, [this, number](int percent) {
        if (number == m_loads) {
            emit loadProgress(percent);
        }
    });
    connect(watcher, &QFutureWatcher<TextSideFile>::finished, this, [this, watcher, number, request] {
        watcher->deleteLater();
        if (number == m_loads && watcher->future().resultCount() > 0) {
            takeLoaded(request, watcher->future().takeResult());
        }
    });
    watcher->setFuture(QtConcurrent::run([request, stop = m_stop.get_token()](QPromise<TextSideFile>& promise) {
        promise.setProgressRange(0, 100);
        promise.addResult(loadTextSide(request, stop, [&promise](qint64 done, qint64 total) {
            promise.setProgressValue(total > 0 ? int(100 * done / total) : 0);
        }));
    }));
    emit changed();
}

void TextFileSide::takeLoaded(const TextSideRequest& request, TextSideFile&& read)
{
    m_file.error = read.error;
    m_file.exists = read.exists;
    m_file.canBeSaved = read.canBeSaved;
    m_file.stamp = read.stamp;
    m_file.checked = read.error.ok();
    m_file.state = read.error.ok() ? State::Ready : State::Failed;
    m_told.reset();
    m_file.encoding = read.text.encoding;
    if (!read.exists && !request.encoding.isEmpty()) {
        m_file.encoding = {normalizedEncodingName(request.encoding), false};
    }
    m_file.encodingWhenRead = m_file.encoding.name;
    m_file.textAfterEnd = read.text.textAfterEnd;
    m_document.setLines(std::move(read.text.lines));
    emit changed();
    emit loaded();
}

void TextFileSide::cancel()
{
    if (m_file.state != State::Loading) {
        return;
    }
    m_stop.request_stop();
    ++m_loads;
    m_file.state = State::Failed;
    m_file.error = makeFileError(FileErrorKind::Cancelled, m_file.path);
    m_file.checked = false;
    m_document.setLines({});
    emit changed();
    emit loaded();
}

void TextFileSide::setText(const QString& text, const QString& caption, const FileFormat& format)
{
    cancel();
    ++m_loads;
    m_file = {};
    m_file.state = State::Ready;
    m_file.caption = caption;
    m_file.format = format;
    m_file.checked = false;
    m_file.encodingWhenRead = m_file.encoding.name;
    LineSplitter splitter(0, false);
    splitter.feed(text);
    splitter.finish();
    m_document.setLines(splitter.takeLines());
    emit changed();
    emit loaded();
}

void TextFileSide::clear()
{
    ++m_loads;
    m_stop.request_stop();
    m_file = {};
    m_file.checked = false;
    m_document.setLines({});
    emit changed();
}

void TextFileSide::swapWith(TextFileSide& other)
{
    const auto marksOf = [](const LineBookmarks& bookmarks) {
        std::array<int, LineBookmarks::count> lines{};
        for (int number = 0; number < LineBookmarks::count; ++number) {
            lines[size_t(number)] = bookmarks.line(number);
        }
        return lines;
    };
    const auto own = marksOf(m_bookmarks);
    const auto others = marksOf(other.m_bookmarks);
    m_bookmarks.clear();
    other.m_bookmarks.clear();
    std::swap(m_file, other.m_file);
    std::swap(m_told, other.m_told);
    m_document.swapContents(other.m_document);
    for (int number = 0; number < LineBookmarks::count; ++number) {
        if (others[size_t(number)] >= 0) {
            m_bookmarks.toggle(number, others[size_t(number)]);
        }
        if (own[size_t(number)] >= 0) {
            other.m_bookmarks.toggle(number, own[size_t(number)]);
        }
    }
    emit changed();
    emit other.changed();
}

void TextFileSide::becomeLike(const TextFileSide& other)
{
    ++m_loads;
    m_file = other.m_file;
    m_file.state = State::Ready;
    m_file.error = {};
    m_file.caption.clear();
    m_told.reset();
    emit changed();
}

void TextFileSide::setTarget(const QString& path, const std::optional<FileStamp>& expected)
{
    m_file.path = path;
    m_file.checked = expected.has_value();
    m_file.stamp = expected.value_or(FileStamp());
    m_told.reset();
    emit changed();
}

void TextFileSide::setSaving(bool saving)
{
    m_saving = saving;
    emit changed();
}

void TextFileSide::save(QWidget* parent, const QString& path, std::function<void(bool)> done)
{
    if (m_file.state != State::Ready && m_file.state != State::Empty) {
        done(false);
        return;
    }
    if (m_saveRuns) {
        // Goes on when the running save, with its questions, has ended.
        m_waitingSaves.append({path, {}, parent, std::move(done)});
        return;
    }
    if (path.isEmpty()) {
        saveAs(parent, std::move(done));
        return;
    }
    Save save{path, {}, parent, std::move(done), m_loads, m_revision};
    save.options.encoding = m_file.encoding;
    save.options.encodingWhenRead = m_file.encodingWhenRead;
    save.options.textAfterEnd = m_file.textAfterEnd;
    save.options.trimTrailingWhitespace = m_file.format.text.trimTrailingWhitespace;
    save.options.leadingSpacesToTabStop = m_file.format.text.leadingSpacesToTabs ? m_file.format.text.tabStop : 0;
    save.options.backup = loadBackupSettings(m_settings);
    // Another file is replaced because the person chose it, not because of what it looked like.
    if (path == m_file.path && m_file.checked) {
        save.options.expected = m_file.stamp;
    }
    m_saveRuns = true;
    startSave(save);
}

void TextFileSide::finishSave(const Save& save, bool saved)
{
    m_saveRuns = false;
    const QList<Save> waiting = std::exchange(m_waitingSaves, {});
    save.done(saved);
    for (const Save& next : waiting) {
        if (!saved) {
            next.done(false);
        } else if (!isModified() && (next.path.isEmpty() || next.path == m_file.path)) {
            next.done(true);
        } else {
            this->save(next.parent, next.path, next.done);
        }
    }
}

void TextFileSide::saveAs(QWidget* parent, std::function<void(bool)> done)
{
    auto* dialog = new QFileDialog(parent, tr("Save File As"), QFileInfo(m_file.path).absolutePath());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setAcceptMode(QFileDialog::AcceptSave);
    dialog->selectFile(QFileInfo(m_file.path).fileName());
    connect(dialog, &QFileDialog::finished, this, [this, dialog, done, parent = QPointer(parent)](int result) {
        if (result == QDialog::Accepted && !dialog->selectedFiles().isEmpty()) {
            save(parent, dialog->selectedFiles().first(), done);
        } else {
            done(false);
        }
    });
    dialog->open();
}

void TextFileSide::startSave(const Save& save)
{
    Save running = save;
    running.revision = m_revision;
    setSaving(true);
    auto* watcher = new QFutureWatcher<TextSaveResult>(this);
    connect(watcher, &QFutureWatcher<TextSaveResult>::finished, this, [this, watcher, save = running] {
        watcher->deleteLater();
        const TextSaveResult result = watcher->result();
        setSaving(false);
        takeSaved(save, result);
    });
    watcher->setFuture(QtConcurrent::run([save, format = m_file.format, lines = m_document.fileLines()] {
        return saveTextSide(save.path, format, lines, save.options);
    }));
}

void TextFileSide::takeSaved(const Save& save, const TextSaveResult& result)
{
    if (!result.ok()) {
        askAboutSave(save, result);
        return;
    }
    if (save.loads != m_loads) {
        // Something else was opened in the meantime.
        finishSave(save, true);
        return;
    }
    // Edits made while it was saved are not saved yet.
    if (save.revision == m_revision) {
        if (!result.linesUnchanged && int(result.savedLines.size()) == m_document.fileLineCount()) {
            m_document.rewriteLines(0, result.savedLines);
        }
        m_document.setSaved();
    }
    m_file.state = State::Ready;
    m_file.path = save.path;
    m_file.caption.clear();
    m_file.stamp = result.stamp;
    m_file.exists = true;
    m_file.checked = true;
    m_file.encoding = save.options.encoding;
    m_told.reset();
    emit changed();
    finishSave(save, true);
}

void TextFileSide::askAboutSave(const Save& save, const TextSaveResult& result)
{
    const QString title = tr("Save File");
    Save again = save;
    QMessageBox* box = nullptr;
    QPushButton* proceed = nullptr;
    QPushButton* asUtf8 = nullptr;
    switch (result.error.kind) {
    case FileErrorKind::UnrepresentableCharacters:
        box = newBox(save.parent, title,
                     tr("%n character(s) cannot be saved in %1:\n%2", nullptr, int(result.unrepresentableCount))
                         .arg(save.options.encoding.name, save.path));
        asUtf8 = box->addButton(tr("Save as &UTF-8"), QMessageBox::AcceptRole);
        proceed = box->addButton(tr("Replace by \"?\""), QMessageBox::DestructiveRole);
        again.options.replaceUnrepresentable = true;
        break;
    case FileErrorKind::ChangedOnDisk:
        box = newBox(save.parent, title,
                     tr("Another program changed this file after it was read:\n%1\n\nReplace it?").arg(save.path));
        proceed = box->addButton(tr("&Replace"), QMessageBox::DestructiveRole);
        again.options.expected.reset();
        break;
    case FileErrorKind::ReadOnly:
        box = newBox(save.parent, title, tr("This file is read-only:\n%1\n\nReplace it?").arg(save.path));
        proceed = box->addButton(tr("&Replace"), QMessageBox::DestructiveRole);
        again.options.replaceReadOnly = true;
        break;
    case FileErrorKind::BackupFailed:
        box = newBox(save.parent, title,
                     tr("No backup could be made: %1\n%2\n\nSave without a backup?").arg(result.error.reason, save.path));
        proceed = box->addButton(tr("&Save Without Backup"), QMessageBox::DestructiveRole);
        again.options.backup = {};
        break;
    default:
        box = newBox(save.parent, title,
                     tr("The file could not be saved: %1\n%2").arg(result.error.reason, save.path));
        break;
    }
    QPushButton* cancel = box->addButton(proceed != nullptr ? QMessageBox::Cancel : QMessageBox::Ok);
    box->setEscapeButton(cancel);
    box->setDefaultButton(asUtf8 != nullptr ? asUtf8 : cancel);
    connect(box, &QMessageBox::finished, this, [this, box, proceed, asUtf8, again] {
        if (asUtf8 != nullptr && box->clickedButton() == asUtf8) {
            Save utf8Save = again;
            utf8Save.options.replaceUnrepresentable = false;
            utf8Save.options.encoding = {utf8, false};
            startSave(utf8Save);
        } else if (proceed != nullptr && box->clickedButton() == proceed) {
            startSave(again);
        } else {
            finishSave(again, false);
        }
    });
    box->open();
}

void TextFileSide::checkDisk()
{
    if (m_checking || m_saving || m_file.path.isEmpty() || !m_file.checked || m_file.state != State::Ready) {
        return;
    }
    m_checking = true;
    auto* watcher = new QFutureWatcher<std::optional<FileStamp>>(this);
    connect(watcher, &QFutureWatcher<std::optional<FileStamp>>::finished, this,
            [this, watcher, path = m_file.path, known = m_file.stamp] {
                watcher->deleteLater();
                m_checking = false;
                const std::optional<FileStamp> now = watcher->result();
                // Saved, read again or exchanged in the meantime.
                if (path != m_file.path || known != m_file.stamp || m_saving || m_file.state != State::Ready) {
                    return;
                }
                if (now && *now != known && now != m_told) {
                    m_told = now;
                    emit changedOnDisk(!now->exists);
                }
            });
    watcher->setFuture(QtConcurrent::run([path = m_file.path] { return fileStamp(path); }));
}

} // namespace chrono_compare
