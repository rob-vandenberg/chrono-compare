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

#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "mediacompare/media_compare_view.h"
#include "remote/remote_address.h"
#include "text/text_view_options.h"
#include "textcompare/message_strip.h"

#include <QApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>

// --- Version ------------------------------------------------------------
// media_compare_view_files.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.25: Initial release

// Opening files and what they can be opened with.
namespace chrono_compare {

namespace {

const QString recentKey = QStringLiteral("media-compare/recent-files");
constexpr qsizetype mostRecent = 20;

// Written out: the file system is not asked.
QString folderOf(const QString& path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash <= 0 ? path.first(slash + 1) : path.first(slash);
}

} // namespace

// One file for the pane it was dropped on, two for both.
void MediaCompareView::openPaths(MediaSide side, const QStringList& paths)
{
    if (paths.size() >= 2) {
        m_session.open(paths.at(0), paths.at(1));
    } else if (!paths.isEmpty()) {
        const QString& path = paths.first();
        m_session.open(side, remote::isRemotePath(path) ? remote::absolutePath(path) : path);
    }
}

void MediaCompareView::browse(MediaSide side)
{
    const QString own = m_session.file(side).path;
    const QString start = own.isEmpty() ? folderOf(m_session.file(otherSide(side)).path) : own;
    const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), start);
    if (!path.isEmpty()) {
        m_session.open(side, path);
    }
}

void MediaCompareView::reportResult()
{
    const DifferenceKind kind = m_session.comparison().kind();
    emit filesCompared(kind == DifferenceKind::Important   ? FilesCompared::Different
                       : kind == DifferenceKind::Unimportant ? FilesCompared::OnlyUnimportantDifferences
                                                           : FilesCompared::Same);
}

void MediaCompareView::goToFiles(bool forward)
{
    auto* files = dynamic_cast<DifferenceFiles*>(parentView());
    if (files == nullptr) {
        return;
    }
    const bool onlyThisFolder = NextDifferenceOptions::load(services().settings()).onlyCurrentFolder;
    if (files->hasDifferenceFiles(*this, forward, onlyThisFolder)) {
        files->openDifferenceFiles(*this, forward, onlyThisFolder);
    } else {
        QApplication::beep();
        m_message->showText(tr("There are no more files with differences."));
    }
}

void MediaCompareView::askAboutChange(MediaSide side)
{
    const QString path = m_session.file(side).path;
    auto* question =
        new QMessageBox(QMessageBox::Question, tr("File Changed"), tr("%1 was changed on disk. Reload it?").arg(path),
                        QMessageBox::Yes | QMessageBox::No, this);
    question->setAttribute(Qt::WA_DeleteOnClose);
    connect(question, &QMessageBox::finished, this, [this, side, path](int answer) {
        if (answer == QMessageBox::Yes && m_session.file(side).path == path) {
            m_session.open(side, path);
        }
    });
    question->open();
}

void MediaCompareView::compareUsing(SessionType type)
{
    SessionRecord record;
    record.type = type;
    record.paths = sessionRecord().paths;
    services().openSession(record, SessionOrigin::New, this);
}

void MediaCompareView::compareParents()
{
    SessionRecord record;
    record.type = SessionType::FolderCompare;
    record.paths = {folderOf(m_session.file(MediaSide::Left).path), folderOf(m_session.file(MediaSide::Right).path)};
    services().openSession(record, SessionOrigin::New, this);
}

void MediaCompareView::rememberPaths()
{
    QStringList recent = services().settings().value(recentKey).toStringList();
    for (const MediaSide side : {MediaSide::Right, MediaSide::Left}) {
        const QString path = m_session.file(side).path;
        if (!path.isEmpty() && m_session.fileState(side) == MediaSession::FileState::Loaded) {
            recent.removeAll(path);
            recent.prepend(path);
        }
    }
    recent = recent.mid(0, mostRecent);
    services().settings().setValue(recentKey, recent);
    m_left->setRecentPaths(recent);
    m_right->setRecentPaths(recent);
}

} // namespace chrono_compare
