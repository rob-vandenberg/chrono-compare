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

#include "sessions/first_selection.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

// --- Version ------------------------------------------------------------
// first_selection.cpp 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Network places
// v0.0.19: Initial release
namespace chrono_compare {

namespace {

constexpr QLatin1StringView menuFileName("chrono-compare-first.desktop");
constexpr QByteArrayView pathKey("X-Chrono-Compare-Path=");
constexpr QByteArrayView kindKey("X-Chrono-Compare-Kind=");
constexpr QByteArrayView folderKind("folder");
constexpr QByteArrayView fileKind("file");
constexpr qint64 largestMenuFile = 1 << 20;

QByteArray nameOfKind(FirstSelection::Kind kind)
{
    return (kind == FirstSelection::Kind::Folder ? folderKind : fileKind).toByteArray();
}

QByteArray menuFileContent(const FirstSelection& selection, const QString& itemText)
{
    const bool folder = selection.kind == FirstSelection::Kind::Folder;
    QString text = itemText;
    text.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    // The path never stands in the command: nothing in a name can become part of it.
    return QByteArrayLiteral("[Desktop Entry]\nType=Service\nX-KDE-ServiceTypes=KonqPopupMenu/Plugin\nMimeType=")
           + (folder ? "inode/directory;" : "application/octet-stream;")
           + "\nX-KDE-Protocols=file,net,map,smb,sftp,fish,ftp,nfs,webdav,webdavs\nX-KDE-RequiredNumberOfUrls=1\nX-KDE-Priority=TopLevel\n"
             "Actions=compareToFirst;\n" + kindKey.toByteArray() + nameOfKind(selection.kind) + '\n'
           + pathKey.toByteArray() + QUrl::toPercentEncoding(selection.address, "/:")
           + "\n\n[Desktop Action compareToFirst]\nName=" + text.toUtf8()
           + "\nIcon=chrono-compare\nTryExec=chrono-compare\nExec=chrono-compare --compare-to-first-"
           + nameOfKind(selection.kind) + " %u\n";
}

} // namespace

FirstSelectionStore::FirstSelectionStore(const QString& loginFolder, const QString& menuFolder)
    : m_menuFile(loginFolder.isEmpty() ? QString() : loginFolder + QLatin1Char('/') + menuFileName)
    , m_menuLink(menuFolder + QLatin1Char('/') + menuFileName)
{
}

FirstSelectionStore FirstSelectionStore::standard(const QString& loginFolder)
{
    return {loginFolder, QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                             + QStringLiteral("/kio/servicemenus")};
}

QString FirstSelectionStore::select(const FirstSelection& selection, const QString& itemText) const
{
    if (m_menuFile.isEmpty()) {
        return QStringLiteral("XDG_RUNTIME_DIR");
    }
    QSaveFile file(m_menuFile);
    if (!file.open(QIODevice::WriteOnly)) {
        return m_menuFile + QLatin1String(": ") + file.errorString();
    }
    file.write(menuFileContent(selection, itemText));
    // The file manager starts nothing from a menu file that is not executable.
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    if (!file.commit()) {
        return m_menuFile + QLatin1String(": ") + file.errorString();
    }
    const QFileInfo link(m_menuLink);
    if (link.isSymLink()) {
        if (link.symLinkTarget() == QDir::cleanPath(m_menuFile)) {
            return {};
        }
        QFile::remove(m_menuLink);
    }
    QDir().mkpath(link.path());
    QFile target(m_menuFile);
    if (!target.link(m_menuLink)) {
        return m_menuLink + QLatin1String(": ") + target.errorString();
    }
    return {};
}

std::optional<FirstSelection> FirstSelectionStore::take(FirstSelection::Kind kind) const
{
    QFile file(m_menuFile);
    if (m_menuFile.isEmpty() || !file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    FirstSelection selection{.kind = kind};
    bool sameKind = false;
    const QList<QByteArray> lines = file.read(largestMenuFile).split('\n');
    for (const QByteArray& line : lines) {
        if (line.startsWith(kindKey)) {
            sameKind = line.mid(kindKey.size()) == nameOfKind(kind);
        } else if (line.startsWith(pathKey)) {
            selection.address = QUrl::fromPercentEncoding(line.mid(pathKey.size()));
        }
    }
    if (!sameKind || selection.address.isEmpty()) {
        return std::nullopt;
    }
    file.remove();
    return selection;
}

} // namespace chrono_compare
