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

#include "files/backup_options.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "hex/hex_compare_view.h"
#include "hex/hex_side_panel.h"
#include "remote/remote_address.h"

#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QMessageBox>
#include <QMimeData>
#include <QPointer>
#include <QSettings>

// --- Version ------------------------------------------------------------
// hex_compare_view_files.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.15: Tells its result; the files with differences one after the other
// v0.0.14: Asks again about edits made while saving; Discard restores a side that is no file
// v0.0.11: Initial release

// Opening, saving and what a file can be opened with.
namespace chrono_compare {

namespace {

const QString recentKey = QStringLiteral("hex-compare/recent-files");
constexpr qsizetype mostRecent = 20;

// Written out: the file system is not asked.
QString folderOf(const QString& path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash <= 0 ? path.first(slash + 1) : path.first(slash);
}

} // namespace

void HexCompareView::openPath(HexSide side, const QString& given)
{
    const QString path = remote::isRemotePath(given) ? remote::absolutePath(given) : given;
    askToSave({side}, [this, side, path] {
        m_cursor.setPosition(0);
        m_session.open(side, path);
    });
}

// One file for the pane it was dropped on, two for both.
void HexCompareView::openPaths(HexSide side, const QStringList& paths)
{
    if (paths.size() >= 2) {
        askToSave({HexSide::Left, HexSide::Right}, [this, paths] {
            m_cursor.setPosition(0);
            m_session.open(paths.at(0), paths.at(1));
        });
    } else if (!paths.isEmpty()) {
        openPath(side, paths.first());
    }
}

void HexCompareView::browse(HexSide side)
{
    const QString own = m_session.file(side).path;
    const QString start = own.isEmpty() ? folderOf(m_session.file(otherSide(side)).path) : own;
    const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), start);
    if (!path.isEmpty()) {
        openPath(side, path);
    }
}

void HexCompareView::openClipboard(HexSide side)
{
    const QMimeData* data = QApplication::clipboard()->mimeData();
    if (data == nullptr) {
        return;
    }
    const QString bytesType = QStringLiteral("application/octet-stream");
    const QByteArray bytes = data->hasFormat(bytesType) ? data->data(bytesType) : data->text().toUtf8();
    askToSave({side}, [this, side, bytes] {
        m_cursor.setPosition(0);
        m_session.openBytes(side, bytes);
    });
}

void HexCompareView::reload()
{
    askToSave({HexSide::Left, HexSide::Right}, [this] {
        m_rowAfterReload = m_cursor.topRow();
        m_session.reload();
    });
}

void HexCompareView::askToSave(const QList<HexSide>& sides, const std::function<void()>& then)
{
    QList<HexSide> edited;
    for (const HexSide side : sides) {
        if (m_session.isModified(side)) {
            edited.append(side);
        }
    }
    if (edited.isEmpty()) {
        then();
        return;
    }
    const QPointer<HexCompareView> guard(this);
    const auto answer = QMessageBox::warning(
        this, tr("Save Changes"), tr("%1 has changes that are not saved. Save them?").arg(title()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (!guard) {
        return;
    }
    if (answer == QMessageBox::Discard) {
        then();
    } else if (answer == QMessageBox::Save) {
        startSaves(edited, [this, sides, then](bool done) {
            if (done) {
                // What was edited while it was saved is asked about as well.
                askToSave(sides, then);
            }
        });
    }
}

void HexCompareView::startSaves(const QList<HexSide>& sides, const std::function<void(bool)>& done)
{
    m_savesLeft = sides;
    m_savesDone = done;
    const QList<HexSide> toSave = sides;
    for (const HexSide side : toSave) {
        if (!save(side, false)) {
            finishSaves(false);
            return;
        }
    }
}

void HexCompareView::finishSaves(bool done)
{
    m_savesLeft.clear();
    if (const auto call = std::exchange(m_savesDone, nullptr)) {
        call(done);
    }
}

bool HexCompareView::save(HexSide side, bool underNewName)
{
    HexSession::SaveOptions options;
    options.path = m_session.file(side).path;
    options.backup = loadBackupSettings(services().settings());
    if (underNewName || options.path.isEmpty()) {
        // It asks itself before an existing file is replaced.
        options.path = QFileDialog::getSaveFileName(this, tr("Save File As"), options.path);
        options.mayReplaceChanged = true;
    }
    if (options.path.isEmpty()) {
        return false;
    }
    m_session.save(side, options);
    return true;
}

// Whether an existing file is replaced was asked before.
void HexCompareView::saveUsingProfile(HexSide side, const QString& path)
{
    HexSession::SaveOptions options;
    options.path = path;
    options.mayReplaceChanged = true;
    options.backup = loadBackupSettings(services().settings());
    m_session.save(side, options);
}

// What is on disk was compared: edits that are not saved do not count.
void HexCompareView::reportResult()
{
    const QStringList paths = sessionRecord().paths;
    const bool areFiles = !paths.value(0).isEmpty() && !paths.value(1).isEmpty();
    if (areFiles && m_session.isCompared() && m_session.hasBothSides() && !m_session.isModified()) {
        emit filesCompared(m_session.alignment().hasDifferences() ? FilesCompared::Different : FilesCompared::Same);
    }
}

void HexCompareView::goToFiles(bool forward)
{
    auto* files = dynamic_cast<DifferenceFiles*>(parentView());
    if (files == nullptr) {
        return;
    }
    const bool onlyThisFolder =
        services().settings().value(QStringLiteral("next-difference/only-current-folder"), false).toBool();
    if (files->hasDifferenceFiles(*this, forward, onlyThisFolder)) {
        files->openDifferenceFiles(*this, forward, onlyThisFolder);
    } else {
        QApplication::beep();
        showMessage(tr("There are no more files with differences."));
    }
}

void HexCompareView::saved(HexSide side, const QString& path, const FileError& error)
{
    const QPointer<HexCompareView> guard(this);
    HexSession::SaveOptions again;
    again.path = path;
    again.backup = loadBackupSettings(services().settings());
    const auto ask = [&](const QString& question) {
        return QMessageBox::warning(this, tr("Save File"), question, QMessageBox::Yes | QMessageBox::No,
                                    QMessageBox::No)
            == QMessageBox::Yes;
    };
    if (error.ok()) {
        m_savesLeft.removeOne(side);
        if (m_savesLeft.isEmpty()) {
            finishSaves(true);
            if (guard) {
                reportResult();
            }
        }
        return;
    }
    bool retry = false;
    if (error.kind == FileErrorKind::ChangedOnDisk) {
        retry = ask(tr("%1 was changed by another program since it was opened. Replace it?").arg(path));
        again.mayReplaceChanged = true;
    } else if (error.kind == FileErrorKind::ReadOnly) {
        retry = ask(tr("%1 is read-only. Replace it?").arg(path));
        again.replaceReadOnly = true;
    } else {
        QMessageBox::critical(this, tr("Save File"), tr("%1 was not saved.\n\n%2").arg(path, error.reason));
    }
    if (!guard) {
        return;
    }
    if (retry) {
        m_session.save(side, again);
    } else {
        finishSaves(false);
    }
}

CloseAnswer HexCompareView::saveBeforeClose()
{
    QList<HexSide> edited;
    for (const HexSide side : {HexSide::Left, HexSide::Right}) {
        if (m_session.isModified(side)) {
            edited.append(side);
        }
    }
    const auto isLater = std::make_shared<bool>(false);
    const auto isStopped = std::make_shared<bool>(false);
    startSaves(edited, [this, isLater, isStopped](bool done) {
        if (!*isLater) {
            *isStopped = true;
            return;
        }
        // What was edited while it was saved is asked about as well; Later answers by itself.
        const CloseAnswer answer = done ? queryClose() : CloseAnswer::Stay;
        if (answer != CloseAnswer::Later) {
            emit closeDecided(answer == CloseAnswer::Close);
        }
    });
    *isLater = true;
    return *isStopped ? CloseAnswer::Stay : CloseAnswer::Later;
}

void HexCompareView::askAboutChange(HexSide side)
{
    const QString path = m_session.file(side).path;
    const QString text = m_session.isModified(side)
        ? tr("%1 was changed on disk. Reload it and lose the changes made here?")
        : tr("%1 was changed on disk. Reload it?");
    auto* question = new QMessageBox(QMessageBox::Question, tr("File Changed"), text.arg(path),
                                     QMessageBox::Yes | QMessageBox::No, this);
    question->setAttribute(Qt::WA_DeleteOnClose);
    connect(question, &QMessageBox::finished, this, [this, side, path](int answer) {
        if (answer == QMessageBox::Yes && m_session.file(side).path == path) {
            m_rowAfterReload = m_cursor.topRow();
            m_session.open(side, path);
        }
    });
    question->open();
}

void HexCompareView::compareUsing(SessionType type)
{
    SessionRecord record;
    record.type = type;
    record.paths = sessionRecord().paths;
    services().openSession(record, SessionOrigin::New, this);
}

void HexCompareView::compareParents()
{
    SessionRecord record;
    record.type = SessionType::FolderCompare;
    record.paths = {folderOf(m_session.file(HexSide::Left).path), folderOf(m_session.file(HexSide::Right).path)};
    services().openSession(record, SessionOrigin::New, this);
}

void HexCompareView::rememberPaths()
{
    QStringList recent = services().settings().value(recentKey).toStringList();
    for (const HexSide side : {HexSide::Right, HexSide::Left}) {
        const QString path = m_session.file(side).path;
        if (!path.isEmpty() && m_session.fileState(side) == HexSession::FileState::Loaded) {
            recent.removeAll(path);
            recent.prepend(path);
        }
    }
    recent = recent.mid(0, mostRecent);
    services().settings().setValue(recentKey, recent);
    m_left->setRecentPaths(recent);
    m_right->setRecentPaths(recent);
}

// Of one side, or of both when none is given.
void HexCompareView::applyFormat(std::optional<HexSide> side, const QString& id)
{
    HexSettings settings = m_session.settings();
    const HexSide first = side.value_or(HexSide::Left);
    if (!side) {
        settings.sameFormat = true;
    } else if (settings.sameFormat) {
        settings.rightFormat = settings.leftFormat;
        settings.sameFormat = false;
    }
    (first == HexSide::Left ? settings.leftFormat : settings.rightFormat) = id;
    const QList<HexSide> sides = side ? QList<HexSide>{*side} : QList<HexSide>{HexSide::Left, HexSide::Right};
    askToSave(sides, [this, settings, sides] {
        m_session.setSettings(settings);
        for (const HexSide changed : sides) {
            if (m_session.isModified(changed)) {
                m_session.reload(changed);
            }
        }
    });
}

} // namespace chrono_compare
