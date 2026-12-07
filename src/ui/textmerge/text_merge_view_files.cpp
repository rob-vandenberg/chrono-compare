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

#include "textmerge/text_merge_view.h"

#include "formats/file_format_library.h"
#include "frame/frame_services.h"
#include "remote/remote_address.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_side_panel.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>

// --- Version ------------------------------------------------------------
// text_merge_view_files.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.17: Initial release

// How a Text Merge view opens its files and saves its output.
namespace chrono_compare {

namespace {

constexpr int quietMilliseconds = 400;
// The place of each side in the paths of a record.
constexpr std::array<int, mergeSideCount> recordPlaces{0, 2, 1, 3};

} // namespace

QStringList TextMergeView::recordPaths() const
{
    QStringList paths{QString(), QString(), QString(), QString()};
    for (size_t side = 0; side < m_paths.size(); ++side) {
        paths[recordPlaces[side]] = m_paths[side];
    }
    return paths;
}

SessionRecord TextMergeView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = recordPaths();
    record.settings = m_settingsMap;
    return record;
}

void TextMergeView::openRecord(const SessionRecord& record)
{
    m_settingsMap = record.settings;
    m_settings = TextMergeSettings::fromMap(record.settings);
    SessionView::openRecord(record);
    for (int side = 0; side < mergeSideCount; ++side) {
        setPath(side, record.paths.value(recordPlaces[size_t(side)]));
    }
    showTarget();
    m_newFiles = true;
    load({MergeLeft, MergeCenter, MergeRight});
}

void TextMergeView::applyRecord(const SessionRecord& record)
{
    SessionView::applyRecord(record);
    applySettings(record.settings, record.paths);
}

void TextMergeView::setPath(int side, const QString& path)
{
    m_paths[size_t(side)] = path;
    remember(path);
}

void TextMergeView::remember(const QString& path)
{
    addToFileHistory(services().settings(), path);
    const QStringList history = loadFileHistory(services().settings());
    for (int input = 0; input < MergeOutputSide; ++input) {
        m_sides[size_t(input)].panel->setHistory(history);
    }
    m_outputPanel->setHistory(history);
}

void TextMergeView::load(const QList<int>& sides)
{
    if (!FileFormatLibrary::instance().isLoaded()) {
        m_waitingForFormats = true;
        for (const int side : sides) {
            if (!m_sidesToLoad.contains(side)) {
                m_sidesToLoad.append(side);
            }
        }
        return;
    }
    loadNow(sides);
}

void TextMergeView::loadNow(const QList<int>& sides)
{
    stopMerge();
    cancelAlign();
    m_loadTime.start();
    m_loadSeconds = -1;
    if (m_newFiles) {
        m_leftRight = {};
        m_centerLeft = {};
        m_centerRight = {};
        m_ignored = {};
    }
    const QString fallback = m_paths[MergeLeft].isEmpty() ? m_paths[MergeRight] : m_paths[MergeLeft];
    for (const int side : sides) {
        const QString& path = m_paths[size_t(side)];
        if (path.isEmpty()) {
            file(side).clear();
            continue;
        }
        const FileFormat format = textFormatFor(m_settings.text, {path.isEmpty() ? fallback : path}, 0);
        file(side).load({.path = path, .format = format, .encoding = m_settings.encoding(side)});
    }
    onLoaded();
    QTimer::singleShot(quietMilliseconds, this, [this] {
        for (int input = 0; input < MergeOutputSide; ++input) {
            PaneOverlay& overlay = m_sides[size_t(input)].panel->overlay();
            if (file(input).state() == TextFileSide::State::Loading && !overlay.isVisible()) {
                overlay.showProgress(tr("Loading..."), 0);
            }
        }
    });
}

void TextMergeView::onLoaded()
{
    for (int input = 0; input < MergeOutputSide; ++input) {
        showInputState(input);
        if (file(input).state() == TextFileSide::State::Loading) {
            return;
        }
    }
    startMerge();
}

void TextMergeView::showInputState(int side)
{
    PaneOverlay& overlay = m_sides[size_t(side)].panel->overlay();
    if (file(side).state() == TextFileSide::State::Failed) {
        overlay.showMessage(file(side).error().kind == FileErrorKind::Cancelled
                                ? tr("The merge was cancelled.")
                                : tr("This file could not be read:\n%1\n\n%2")
                                      .arg(file(side).path(), file(side).error().reason));
        // A center that cannot be read is shown, so that the reason is.
        if (side == MergeCenter) {
            m_sides[MergeCenter].panel->setVisible(true);
        }
    } else if (file(side).state() != TextFileSide::State::Loading) {
        overlay.hide();
    }
}

void TextMergeView::whenOutputMayGo(const std::function<void()>& then)
{
    if (!m_output->hasMerge() || (!m_output->isTouched() && !file(MergeOutputSide).isModified())
        || (m_outputSaved && !file(MergeOutputSide).isModified())) {
        then();
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Warning, tr("Merge Again"),
                                tr("The output has changes of yours. Merging again replaces them. Save the output first?"),
                                QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    box->setDefaultButton(QMessageBox::Save);
    connect(box, &QMessageBox::finished, this, [this, then](int answer) {
        if (answer == QMessageBox::Save) {
            saveOutput([then](bool saved) {
                if (saved) {
                    then();
                }
            });
        } else if (answer == QMessageBox::Discard) {
            then();
        } else {
            for (int input = 0; input < MergeOutputSide; ++input) {
                m_sides[size_t(input)].panel->showFile();
            }
        }
    });
    box->open();
}

void TextMergeView::openPath(int side, const QString& path)
{
    const QString absolute = path.isEmpty() ? path : remote::absolutePath(path);
    whenOutputMayGo([this, side, absolute] {
        setPath(side, absolute);
        m_newFiles = true;
        load({side});
        showTarget();
        emit titleChanged();
    });
}

void TextMergeView::browse(int side)
{
    QString from = m_paths[size_t(side)];
    for (const QString& path : m_paths) {
        from = from.isEmpty() ? path : from;
    }
    auto* dialog = new QFileDialog(this, tr("Open File"), from.isEmpty() ? QString() : QFileInfo(from).absolutePath());
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    connect(dialog, &QFileDialog::fileSelected, this, [this, side](const QString& path) { openPath(side, path); });
    dialog->open();
}

void TextMergeView::onChangedOnDisk(int side, bool deleted)
{
    const QString path = file(side).path();
    if (deleted) {
        m_message->showLasting(tr("Another program deleted or moved this file: %1").arg(path));
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Question, tr("File Changed"),
                                tr("Another program changed this file:\n%1\n\nRead it again and merge anew?").arg(path),
                                QMessageBox::Yes | QMessageBox::No, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    connect(box, &QMessageBox::finished, this, [this, side, path](int answer) {
        if (answer == QMessageBox::Yes && file(side).path() == path) {
            whenOutputMayGo([this, side] {
                m_newFiles = false;
                load({side});
            });
        }
    });
    box->open();
}

// Nothing holds before the question about the output is answered.
void TextMergeView::applySettings(const QVariantMap& map, const QStringList& paths)
{
    const TextMergeSettings settings = TextMergeSettings::fromMap(map);
    QList<int> toRead;
    bool newFiles = false;
    for (int input = 0; input < MergeOutputSide; ++input) {
        const QString wanted = paths.value(recordPlaces[size_t(input)]);
        const FileFormat format = textFormatFor(settings.text, {wanted}, 0);
        const bool otherFile = wanted != m_paths[size_t(input)];
        const bool readAgain = settings.encoding(input) != m_settings.encoding(input)
            || !(format.encoding == file(input).format().encoding)
            || !(format.conversion == file(input).format().conversion);
        newFiles = newFiles || otherFile;
        if (otherFile || (readAgain && !wanted.isEmpty())) {
            toRead.append(input);
        }
    }
    whenOutputMayGo([this, map, settings, paths, toRead, newFiles] {
        m_settingsMap = map;
        m_settings = settings;
        for (int side = 0; side < mergeSideCount; ++side) {
            const QString wanted = paths.value(recordPlaces[size_t(side)]);
            if (wanted != m_paths[size_t(side)]) {
                setPath(side, wanted);
            }
            if (!toRead.contains(side) && side != MergeOutputSide) {
                file(side).setFormat(textFormatFor(m_settings.text, {wanted}, 0));
                m_sides[size_t(side)].panel->showFile();
            }
        }
        showTarget();
        m_newFiles = newFiles;
        load(toRead);
        emit titleChanged();
    });
}

void TextMergeView::chooseTarget(MergeOutputPanel::Target target, const QString& path)
{
    switch (target) {
    case MergeOutputPanel::Target::Left:
        setOutputPath(m_paths[MergeLeft]);
        break;
    case MergeOutputPanel::Target::Right:
        setOutputPath(m_paths[MergeRight]);
        break;
    case MergeOutputPanel::Target::Other:
        setOutputPath(path.isEmpty() ? path : remote::absolutePath(path));
        break;
    }
    showTarget();
}

void TextMergeView::setOutputPath(const QString& path)
{
    if (path == m_paths[MergeOutputSide]) {
        return;
    }
    setPath(MergeOutputSide, path);
    m_outputSaved = false;
    if (m_output->hasMerge()) {
        // What stands there is not looked at, unless it is an input: that one must be as it was read.
        std::optional<FileStamp> expected;
        for (int input = 0; input < MergeOutputSide; ++input) {
            if (!path.isEmpty() && file(input).path() == path) {
                expected = file(input).stamp();
            }
        }
        file(MergeOutputSide).setTarget(path, expected);
    }
    announce();
}

void TextMergeView::showTarget()
{
    const QString& output = m_paths[MergeOutputSide];
    MergeOutputPanel::Target target = MergeOutputPanel::Target::Other;
    if (!output.isEmpty() && output == m_paths[MergeLeft]) {
        target = MergeOutputPanel::Target::Left;
    } else if (!output.isEmpty() && output == m_paths[MergeRight]) {
        target = MergeOutputPanel::Target::Right;
    }
    m_outputPanel->showTarget(target, output);
}

void TextMergeView::saveOutput(const std::function<void(bool)>& done, bool underNewName)
{
    if (!isMerged()) {
        done(false);
        return;
    }
    const auto save = [this, done, underNewName] {
        const auto saved = [this, done](bool ok) {
            if (ok) {
                m_outputSaved = true;
                // The output may take the place of one of the versions.
                for (int input = 0; input < MergeOutputSide; ++input) {
                    if (file(input).path() == file(MergeOutputSide).path()) {
                        file(input).acceptOwnChange(file(MergeOutputSide).stamp());
                    }
                }
                if (m_paths[MergeOutputSide] != file(MergeOutputSide).path()) {
                    setPath(MergeOutputSide, file(MergeOutputSide).path());
                    showTarget();
                }
                emit titleChanged();
                announce();
            }
            done(ok);
        };
        if (underNewName) {
            file(MergeOutputSide).saveAs(this, saved);
        } else {
            file(MergeOutputSide).save(this, m_paths[MergeOutputSide], saved);
        }
    };
    const int conflicts = conflictSections();
    if (conflicts == 0) {
        save();
        return;
    }
    auto* box = new QMessageBox(QMessageBox::Warning, tr("Save Output"),
                                tr("%n conflict section(s) are left in the merge.", nullptr, conflicts),
                                QMessageBox::NoButton, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setTextFormat(Qt::PlainText);
    QPushButton* anyway = box->addButton(tr("&Save Anyway"), QMessageBox::AcceptRole);
    QPushButton* cancel = box->addButton(QMessageBox::Cancel);
    box->setDefaultButton(cancel);
    box->setEscapeButton(cancel);
    connect(box, &QMessageBox::finished, this, [box, anyway, save, done] {
        if (box->clickedButton() == anyway) {
            save();
        } else {
            done(false);
        }
    });
    box->open();
}

bool TextMergeView::isModified() const
{
    if (!m_output->hasMerge()) {
        return false;
    }
    // A merge with somewhere to go is not done before it is saved.
    return file(MergeOutputSide).isModified() || (!m_outputSaved && !m_paths[MergeOutputSide].isEmpty());
}

CloseAnswer TextMergeView::queryClose()
{
    // While a merge runs there is nothing to save yet.
    return m_running ? CloseAnswer::Close : SessionView::queryClose();
}

CloseAnswer TextMergeView::saveBeforeClose()
{
    QMetaObject::invokeMethod(
        this, [this] { saveOutput([this](bool saved) { emit closeDecided(saved); }); }, Qt::QueuedConnection);
    return CloseAnswer::Later;
}

} // namespace chrono_compare
