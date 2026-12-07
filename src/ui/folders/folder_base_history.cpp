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

#include "folders/folder_base_history.h"

#include "remote/remote_address.h"

#include <QDir>

#include <algorithm>

// --- Version ------------------------------------------------------------
// folder_base_history.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

constexpr qsizetype mostEntries = 50;

} // namespace

void FolderBaseHistory::add(const BaseFolders& folders)
{
    if (m_current >= 0 && m_entries.at(m_current) == folders) {
        return;
    }
    m_entries.resize(m_current + 1);
    m_entries.append(folders);
    if (m_entries.size() > mostEntries) {
        m_entries.removeFirst();
    }
    m_current = m_entries.size() - 1;
}

BaseFolders FolderBaseHistory::go(qsizetype steps)
{
    m_current = std::clamp<qsizetype>(m_current + steps, 0, m_entries.size() - 1);
    return m_entries.at(m_current);
}

QList<BaseFolders> FolderBaseHistory::earlier() const
{
    QList<BaseFolders> result = m_entries.mid(0, std::max<qsizetype>(0, m_current));
    std::ranges::reverse(result);
    return result;
}

QList<BaseFolders> FolderBaseHistory::later() const
{
    return m_entries.mid(m_current + 1);
}

QString parentFolder(const QString& folder)
{
    if (remote::isRemotePath(folder)) {
        return remote::parentOf(folder);
    }
    if (folder.isEmpty() || folder == QLatin1String("/")) {
        return folder;
    }
    const QString parent = folder.section(QLatin1Char('/'), 0, -2);
    return parent.isEmpty() ? QStringLiteral("/") : parent;
}

QString cleanFolder(const QString& folder)
{
    QString path = folder.trimmed();
    if (path.isEmpty()) {
        return path;
    }
    if (remote::isRemotePath(path)) {
        return remote::absolutePath(path);
    }
    if (path.startsWith(QLatin1String("file://"))) {
        path = path.mid(7);
    }
    if (path == QLatin1String("~") || path.startsWith(QLatin1String("~/"))) {
        path = QDir::homePath() + path.mid(1);
    }
    return QDir::cleanPath(QDir(QDir::currentPath()).absoluteFilePath(path));
}

} // namespace chrono_compare
