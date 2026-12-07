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

#include "textcompare/text_side_file.h"
#include "textdocument/line_bookmarks.h"
#include "textdocument/text_document.h"

#include <QFutureWatcher>
#include <QPointer>

#include <functional>

class QSettings;
class QWidget;

// --- Version ------------------------------------------------------------
// text_file_side.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Shared with Text Merge
// v0.0.12: Initial release

namespace chrono_compare {

// One side of a text session: its document, where it comes from, and reading
// and saving it on another thread. The questions of saving are asked here.
class TextFileSide : public QObject
{
    Q_OBJECT

public:
    enum class State { Empty, Loading, Ready, Failed };

    // The settings (for the backups) outlive the side.
    explicit TextFileSide(const QSettings& settings, QObject* parent = nullptr);
    ~TextFileSide() override;

    TextDocument& document() { return m_document; }
    const TextDocument& document() const { return m_document; }
    LineBookmarks& bookmarks() { return m_bookmarks; }

    State state() const { return m_file.state; }
    const QString& path() const { return m_file.path; }
    // What the side shows when it has no path, such as the clipboard.
    const QString& caption() const { return m_file.caption; }
    const FileFormat& format() const { return m_file.format; }
    const TextEncoding& encoding() const { return m_file.encoding; }
    const FileStamp& stamp() const { return m_file.stamp; }
    const FileError& error() const { return m_file.error; }
    bool exists() const { return m_file.exists; }
    bool isModified() const { return m_document.isModified(); }
    bool isSaving() const { return m_saving; }
    // Whether the text can be changed: it was read, and what is edited can be saved.
    bool canBeEdited() const { return m_file.state == State::Ready && m_file.canBeSaved && !m_saving; }

    // Reads the file; loaded() follows, also when that failed. What was read before stays until then.
    void load(const TextSideRequest& request);
    // Stops reading.
    void cancel();
    // A text without a file.
    void setText(const QString& text, const QString& caption, const FileFormat& format);
    // Nothing on this side.
    void clear();
    // The format another session setting gives, without reading again.
    void setFormat(const FileFormat& format) { m_file.format = format; }
    void swapWith(TextFileSide& other);
    // For a text that is made here, such as the output of a merge: it is written
    // as the other file was read, and to this path. Without an expected stamp
    // what stands there is replaced, whatever it is.
    void becomeLike(const TextFileSide& other);
    void setTarget(const QString& path, const std::optional<FileStamp>& expected);

    // Saves to the path, or asks for one when it is empty, and tells whether it was saved.
    void save(QWidget* parent, const QString& path, std::function<void(bool saved)> done);
    void saveAs(QWidget* parent, std::function<void(bool saved)> done);

    // Looks whether another program changed the file; changedOnDisk() follows when it did.
    void checkDisk();
    // The program itself wrote this file: what is on the disk now is no change by another one.
    void acceptOwnChange(const FileStamp& stamp) { m_file.stamp = stamp; }

signals:
    void loadProgress(int percent);
    void loaded();
    // The path, the state or what is told about the file changed.
    void changed();
    void changedOnDisk(bool deleted);

private:
    struct File
    {
        State state = State::Empty;
        QString path{};
        QString caption{};
        FileFormat format{};
        TextEncoding encoding{};
        QString encodingWhenRead{};
        QString textAfterEnd{};
        FileStamp stamp{};
        FileError error{};
        bool exists = false;
        bool canBeSaved = true;
        bool checked = true; // whether the stamp says something about a file
    };
    // What a save is asked to do, and what the person agreed to.
    struct Save
    {
        QString path{};
        TextSaveOptions options{};
        QPointer<QWidget> parent{};
        std::function<void(bool)> done{};
        int loads = 0;
        int revision = 0; // of the document that is saved
    };

    void takeLoaded(const TextSideRequest& request, TextSideFile&& read);
    void finishSave(const Save& save, bool saved);
    void startSave(const Save& save);
    void takeSaved(const Save& save, const TextSaveResult& result);
    void askAboutSave(const Save& save, const TextSaveResult& result);
    void setSaving(bool saving);

    const QSettings& m_settings;
    TextDocument m_document;
    LineBookmarks m_bookmarks{m_document};
    File m_file;
    std::stop_source m_stop;
    int m_loads = 0;
    bool m_saving = false;
    bool m_saveRuns = false; // with its questions
    QList<Save> m_waitingSaves;
    int m_revision = 0;
    bool m_checking = false;
    std::optional<FileStamp> m_told; // on the disk, told about already
};

} // namespace chrono_compare
