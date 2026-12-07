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
#include "picturecompare/picture_compare_view.h"
#include "picturecompare/picture_side_panel.h"
#include "remote/remote_address.h"
#include "textcompare/message_strip.h"

#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QMessageBox>
#include <QMimeData>
#include <QSettings>

// --- Version ------------------------------------------------------------
// picture_compare_view_files.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.26: Initial release

// Opening, and what a file can be opened with.
namespace chrono_compare {

namespace {

const QString recentKey = QStringLiteral("picture-compare/recent-files");
constexpr qsizetype mostRecent = 20;

// Written out: the file system is not asked.
QString folderOf(const QString& path)
{
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    return slash <= 0 ? path.first(slash + 1) : path.first(slash);
}

} // namespace

void PictureCompareView::openPath(PictureSide side, const QString& given)
{
    const QString path = remote::isRemotePath(given) ? remote::absolutePath(given) : given;
    m_session.open(side, path);
}

// One file for the pane it was dropped on, two for both.
void PictureCompareView::openPaths(PictureSide side, const QStringList& paths)
{
    if (paths.size() >= 2) {
        m_session.open(paths.at(0), paths.at(1));
    } else if (!paths.isEmpty()) {
        openPath(side, paths.first());
    }
}

void PictureCompareView::browse(PictureSide side)
{
    const QString own = m_session.file(side).path;
    const QString start = own.isEmpty() ? folderOf(m_session.file(otherSide(side)).path) : own;
    const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), start);
    if (!path.isEmpty()) {
        openPath(side, path);
    }
}

void PictureCompareView::openClipboard(PictureSide side)
{
    const QMimeData* data = QApplication::clipboard()->mimeData();
    if (data != nullptr && data->hasImage()) {
        m_session.openImage(side, qvariant_cast<QImage>(data->imageData()));
    } else {
        m_message->showText(tr("There is no picture in the Clipboard."));
    }
}

void PictureCompareView::reportResult()
{
    const std::optional<PictureSession::Result> result = m_session.result();
    const QStringList paths = sessionRecord().paths;
    if (result && !paths.value(0).isEmpty() && !paths.value(1).isEmpty()) {
        emit filesCompared(*result == PictureSession::Result::Same            ? FilesCompared::Same
                               : *result == PictureSession::Result::Important ? FilesCompared::Different
                                                                              : FilesCompared::OnlyUnimportantDifferences);
    }
}

void PictureCompareView::goToFiles(bool forward)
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
        m_message->showText(tr("There are no more files with differences."));
    }
}

void PictureCompareView::askAboutChange(PictureSide side)
{
    const QString path = m_session.file(side).path;
    auto* question = new QMessageBox(QMessageBox::Question, tr("File Changed"),
                                     tr("%1 was changed on disk. Reload it?").arg(path),
                                     QMessageBox::Yes | QMessageBox::No, this);
    question->setAttribute(Qt::WA_DeleteOnClose);
    connect(question, &QMessageBox::finished, this, [this, side, path](int answer) {
        if (answer == QMessageBox::Yes && m_session.file(side).path == path) {
            m_session.reload(side);
        }
    });
    question->open();
}

void PictureCompareView::compareUsing(SessionType type)
{
    SessionRecord record;
    record.type = type;
    record.paths = sessionRecord().paths;
    services().openSession(record, SessionOrigin::New, this);
}

void PictureCompareView::compareParents()
{
    SessionRecord record;
    record.type = SessionType::FolderCompare;
    record.paths = {folderOf(m_session.file(PictureSide::Left).path),
                    folderOf(m_session.file(PictureSide::Right).path)};
    services().openSession(record, SessionOrigin::New, this);
}

void PictureCompareView::rememberPaths()
{
    QStringList recent = services().settings().value(recentKey).toStringList();
    for (const PictureSide side : {PictureSide::Right, PictureSide::Left}) {
        const QString path = m_session.file(side).path;
        if (!path.isEmpty() && m_session.fileState(side) == PictureSession::FileState::Loaded) {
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
void PictureCompareView::applyFormat(std::optional<PictureSide> side, const QString& id)
{
    change([side, &id](PictureSettings& settings) {
        if (!side) {
            settings.sameFormat = true;
        } else if (settings.sameFormat) {
            settings.rightFormat = settings.leftFormat;
            settings.sameFormat = false;
        }
        (side == PictureSide::Right ? settings.rightFormat : settings.leftFormat) = id;
    });
}

} // namespace chrono_compare
