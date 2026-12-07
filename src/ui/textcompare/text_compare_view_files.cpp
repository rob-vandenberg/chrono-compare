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

#include "textcompare/text_compare_view.h"

#include "formats/file_format_library.h"
#include "frame/frame_services.h"
#include "remote/remote_address.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_side_panel.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSettings>

// --- Version ------------------------------------------------------------
// text_compare_view_files.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.16: Settings hold only when the files may be read again
// v0.0.12: Initial release

// How a Text Compare view opens, reads and saves its files.
namespace chrono_compare {

namespace {

constexpr int quietMilliseconds = 400;

bool sameReading(const FileFormat& one, const FileFormat& other)
{
    return one.encoding == other.encoding && one.conversion == other.conversion
        && one.text.charactersPerLineLimit == other.text.charactersPerLineLimit;
}

} // namespace

QStringList TextCompareView::paths() const
{
    return {side(0).path(), side(1).path()};
}

void TextCompareView::openRecord(const SessionRecord& record)
{
    m_settingsMap = record.settings;
    m_settings = TextSessionSettings::fromMap(record.settings);
    SessionView::openRecord(record);
    m_opened = record;
    for (int index = 0; index < 2; ++index) {
        setPath(index, record.paths.value(index));
    }
    m_newFiles = true;
    load({0, 1});
}

void TextCompareView::setPath(int index, const QString& path)
{
    m_opened.paths.resize(2);
    m_opened.paths[index] = path;
    rememberPath(path);
}

void TextCompareView::rememberPath(const QString& path)
{
    addToFileHistory(services().settings(), path);
    const QStringList history = loadFileHistory(services().settings());
    for (const Side& side : m_sides) {
        side.panel->setHistory(history);
    }
}

void TextCompareView::load(const QList<int>& sides)
{
    if (!FileFormatLibrary::instance().isLoaded()) {
        m_waitingForFormats = true;
        for (const int index : sides) {
            if (!m_sidesToLoad.contains(index)) {
                m_sidesToLoad.append(index);
            }
        }
        return;
    }
    loadNow(sides);
}

void TextCompareView::loadNow(const QList<int>& sides)
{
    m_failed = false;
    m_runner->reset();
    m_whenCurrent.clear();
    if (m_newFiles) {
        m_runner->forgetMarks();
    }
    m_loadTime.start();
    m_loadSeconds = -1;
    cancelAlign();
    for (const int index : sides) {
        const QString path = m_opened.paths.value(index);
        if (path.isEmpty()) {
            side(index).clear();
            continue;
        }
        const FileFormat format = textFormatFor(m_settings, m_opened.paths, index);
        side(index).load({.path = path, .format = format, .encoding = m_settings.sides[size_t(index)].encoding});
    }
    // The format of one side can follow from the path of the other.
    for (int index = 0; index < 2; ++index) {
        if (side(index).state() != TextFileSide::State::Loading) {
            side(index).setFormat(textFormatFor(m_settings, m_opened.paths, index));
            onLoaded(index);
        }
    }
    updateEditing();
    // A conversion tells nothing of how far it is.
    QTimer::singleShot(quietMilliseconds, this, [this] {
        for (const Side& one : m_sides) {
            if (one.file->state() == TextFileSide::State::Loading && !one.panel->overlay().isVisible()) {
                one.panel->overlay().showProgress(tr("Loading..."), 0);
            }
        }
    });
}

void TextCompareView::onLoaded(int index)
{
    showSideState(index);
    if (side(0).state() != TextFileSide::State::Loading && side(1).state() != TextFileSide::State::Loading) {
        compare();
    }
}

void TextCompareView::showSideState(int index)
{
    PaneOverlay& overlay = m_sides[size_t(index)].panel->overlay();
    const TextFileSide& file = side(index);
    switch (file.state()) {
    case TextFileSide::State::Loading:
        break; // after a moment, see loadNow()
    case TextFileSide::State::Failed:
        overlay.showMessage(file.error().kind == FileErrorKind::Cancelled
                                ? tr("The comparison was cancelled.")
                                : tr("This file could not be read:\n%1\n\n%2").arg(file.path(), file.error().reason));
        break;
    case TextFileSide::State::Ready:
    case TextFileSide::State::Empty:
        if (!m_failed) {
            overlay.hide();
        }
        break;
    }
}

void TextCompareView::saveSides(QList<int> sides, const std::function<void(bool)>& done)
{
    if (sides.isEmpty()) {
        done(true);
        return;
    }
    const int index = sides.takeFirst();
    side(index).save(this, side(index).path(), [this, index, sides, done](bool saved) {
        if (!saved) {
            done(false);
            return;
        }
        if (m_opened.paths.value(index) != side(index).path()) {
            setPath(index, side(index).path());
        }
        saveSides(sides, done);
    });
}

void TextCompareView::afterSaving(const QList<int>& sides, const std::function<void()>& then)
{
    QList<int> modified;
    QStringList names;
    for (const int index : sides) {
        if (side(index).isModified()) {
            modified.append(index);
            names.append(side(index).path().isEmpty() ? side(index).caption() : side(index).path());
        }
    }
    if (modified.isEmpty()) {
        then();
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Warning, tr("Save Changes"),
                                tr("These changes are not saved. Save them?\n\n%1").arg(names.join(QLatin1Char('\n'))),
                                QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDefaultButton(QMessageBox::Save);
    connect(box, &QMessageBox::finished, this, [this, modified, then](int answer) {
        if (answer == QMessageBox::Save) {
            saveSides(modified, [then](bool saved) {
                if (saved) {
                    then();
                }
            });
        } else if (answer == QMessageBox::Discard) {
            then();
        } else {
            // The path bars show again what is there.
            for (const Side& one : m_sides) {
                one.panel->showFile();
            }
        }
    });
    box->open();
}

CloseAnswer TextCompareView::saveBeforeClose()
{
    QList<int> modified;
    for (int index = 0; index < 2; ++index) {
        if (side(index).isModified()) {
            modified.append(index);
        }
    }
    // Later, because the answer is the save's, and that runs on another thread.
    QMetaObject::invokeMethod(
        this, [this, modified] { saveSides(modified, [this](bool saved) { emit closeDecided(saved); }); },
        Qt::QueuedConnection);
    return CloseAnswer::Later;
}

bool TextCompareView::isModified() const
{
    return side(0).isModified() || side(1).isModified();
}

void TextCompareView::openPath(int index, const QString& path)
{
    const QString absolute = path.isEmpty() ? path : remote::absolutePath(path);
    afterSaving({index}, [this, index, absolute] {
        setPath(index, absolute);
        m_newFiles = true;
        load({index});
        emit titleChanged();
    });
}

void TextCompareView::dropPaths(int index, const QStringList& paths)
{
    if (paths.size() == 1) {
        openPath(index, paths.first());
        return;
    }
    afterSaving({0, 1}, [this, paths] {
        setPath(0, paths.at(0));
        setPath(1, paths.at(1));
        m_newFiles = true;
        load({0, 1});
        emit titleChanged();
    });
}

void TextCompareView::browse(int index)
{
    const QString other = side(1 - index).path();
    const QString from = side(index).path().isEmpty() ? other : side(index).path();
    auto* dialog = new QFileDialog(this, tr("Open File"), from.isEmpty() ? QString() : QFileInfo(from).absolutePath());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, [this, index](const QString& path) { openPath(index, path); });
    dialog->open();
}

void TextCompareView::openClipboard(int index)
{
    const QString text = clipboardText();
    afterSaving({index}, [this, index, text] {
        setPath(index, {});
        m_newFiles = true;
        m_runner->reset();
        m_runner->forgetMarks();
        m_failed = false;
        m_sidesToLoad.removeAll(index);
        side(index).setText(text, tr("Clipboard"), textFormatFor(m_settings, m_opened.paths, index));
    });
}

void TextCompareView::openTexts(const QString& left, const QString& leftCaption, const QString& right,
                                const QString& rightCaption)
{
    m_runner->reset();
    m_sidesToLoad.clear();
    side(0).setText(left, leftCaption, textFormatFor(m_settings, {}, 0));
    side(1).setText(right, rightCaption, textFormatFor(m_settings, {}, 1));
}

void TextCompareView::reload()
{
    afterSaving({0, 1}, [this] {
        QList<int> sides;
        for (int index = 0; index < 2; ++index) {
            // A text without a file cannot be read again.
            if (!m_opened.paths.value(index).isEmpty()) {
                sides.append(index);
            }
        }
        m_newFiles = false;
        load(sides);
    });
}

void TextCompareView::onChangedOnDisk(int index, bool deleted)
{
    const QString path = side(index).path();
    if (deleted) {
        m_message->showLasting(tr("Another program deleted or moved this file: %1").arg(path));
        return;
    }
    const QString question = side(index).isModified()
        ? tr("Another program changed this file:\n%1\n\nRead it again? Your own changes of it are lost then.").arg(path)
        : tr("Another program changed this file:\n%1\n\nRead it again?").arg(path);
    auto* box = new QMessageBox(QMessageBox::Question, tr("File Changed"), question,
                                QMessageBox::Yes | QMessageBox::No, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDefaultButton(side(index).isModified() ? QMessageBox::No : QMessageBox::Yes);
    connect(box, &QMessageBox::finished, this, [this, index, path](int answer) {
        if (answer == QMessageBox::Yes && side(index).path() == path) {
            m_newFiles = false;
            load({index});
        }
    });
    box->open();
}

void TextCompareView::applyRecord(const SessionRecord& record)
{
    SessionView::applyRecord(record);
    applySettings(record.settings, {record.paths.value(0), record.paths.value(1)});
}

void TextCompareView::applySettings(const TextSessionSettings& settings)
{
    QVariantMap map = m_settingsMap;
    settings.store(map);
    applySettings(map, m_opened.paths);
}

// Also when only the formats changed. Files whose reading is another one now
// are read again, the others are compared again.
void TextCompareView::applySettings(const QVariantMap& map, const QStringList& wantedPaths)
{
    const TextSessionSettings settings = TextSessionSettings::fromMap(map);
    QList<int> toRead;
    bool newFiles = false;
    for (int index = 0; index < 2; ++index) {
        const TextFileSide& file = side(index);
        const bool otherFile = wantedPaths.value(index) != m_opened.paths.value(index);
        newFiles = newFiles || otherFile;
        const FileFormat format = textFormatFor(settings, wantedPaths, index);
        const bool readAgain = !sameReading(format, file.format())
            || settings.sides[size_t(index)].encoding != m_settings.sides[size_t(index)].encoding;
        if (otherFile || (readAgain && !file.path().isEmpty() && file.state() != TextFileSide::State::Empty)) {
            toRead.append(index);
        }
    }
    const auto apply = [this, map, settings, wantedPaths, toRead, newFiles] {
        m_settingsMap = map;
        m_settings = settings;
        for (int index = 0; index < 2; ++index) {
            if (wantedPaths.value(index) != m_opened.paths.value(index)) {
                setPath(index, wantedPaths.value(index));
            }
        }
        for (int index = 0; index < 2; ++index) {
            if (!toRead.contains(index)) {
                side(index).setFormat(textFormatFor(m_settings, wantedPaths, index));
                m_sides[size_t(index)].panel->showFile();
            }
        }
        updateEditing();
        if (!toRead.isEmpty()) {
            m_newFiles = newFiles;
            load(toRead);
        } else if (m_runner->comparison() || m_runner->isRunning()) {
            compare();
        }
        emit titleChanged();
        announce();
    };
    if (toRead.isEmpty()) {
        apply();
    } else {
        afterSaving(toRead, apply);
    }
}

void TextCompareView::fillFormatMenu(int index, QMenu& menu)
{
    fillTextFormatMenu(menu, m_settings.formatId(index), side(index).path(), this, side(index).format().id,
                       [this, index](const QString& id) {
                           TextSessionSettings settings = m_settings;
                           settings.sides[index == 0 || settings.rightFormatSameAsLeft ? 0 : 1].formatId = id;
                           if (index == 0 && settings.rightFormatSameAsLeft) {
                               settings.sides[1].formatId = id;
                           }
                           applySettings(settings);
                       });
}

void TextCompareView::fillEncodingMenu(int index, QMenu& menu)
{
    fillTextEncodingMenu(menu, m_settings.sides[size_t(index)].encoding, [this, index](const QString& encoding) {
        TextSessionSettings settings = m_settings;
        settings.sides[size_t(index)].encoding = encoding;
        applySettings(settings);
    });
}

} // namespace chrono_compare
