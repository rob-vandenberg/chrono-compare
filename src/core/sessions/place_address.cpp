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

#include "sessions/place_address.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <QUrl>

#include <unistd.h>

// --- Version ------------------------------------------------------------
// place_address.cpp 0.1.20

// --- Version history ----------------------------------------------------
// v0.1.20: Initial release
namespace chrono_compare {

namespace {

// Chrono Share mounts every share of a server here, for each person apart.
const QString shareMounts = QStringLiteral("/run/cifs/");

bool isChronoShare(const QUrl& url)
{
    return url.scheme() == QLatin1String("net") || url.scheme() == QLatin1String("map");
}

bool isNetworkPlace(const QUrl& url)
{
    static const QStringList schemes = {QStringLiteral("smb"),    QStringLiteral("sftp"), QStringLiteral("fish"),
                                        QStringLiteral("ftp"),    QStringLiteral("nfs"),  QStringLiteral("webdav"),
                                        QStringLiteral("webdavs")};
    return schemes.contains(url.scheme());
}

QStringList partsOf(const QUrl& url)
{
    QStringList parts;
    const QStringList written = url.path(QUrl::FullyDecoded).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString& part : written) {
        // Never out of the server.
        if (part == QLatin1String("..")) {
            if (!parts.isEmpty()) {
                parts.removeLast();
            }
        } else if (part != QLatin1String(".")) {
            parts.append(part);
        }
    }
    return parts;
}

} // namespace

PlaceAddress PlaceAddress::fromArgument(const QString& argument)
{
    PlaceAddress address;
    QUrl url(argument);
    if (!argument.startsWith(QLatin1Char('/')) && argument.contains(QLatin1String(":/"))) {
        if (url.isLocalFile()) {
            address.m_text = QDir::cleanPath(url.toLocalFile());
            return address;
        }
        if (isChronoShare(url) || isNetworkPlace(url)) {
            const QStringList parts = partsOf(url);
            const bool shared = isChronoShare(url) || url.scheme() == QLatin1String("smb");
            url.setPassword(QString());
            if (url.host().isEmpty() || (shared && parts.isEmpty())) {
                address.m_kind = Kind::Server;
                address.m_text = url.toString(QUrl::FullyEncoded);
            } else if (isChronoShare(url)) {
                address.m_text = shareMounts + QString::number(::getuid()) + QLatin1Char('/') + url.host().toLower()
                                 + QLatin1Char('/') + parts.first().toLower();
                for (const QString& part : parts.mid(1)) {
                    address.m_text += QLatin1Char('/') + part;
                }
            } else {
                address.m_kind = Kind::Network;
                address.m_text = url.toString(QUrl::FullyEncoded);
            }
            return address;
        }
    }
    address.m_text = QDir::cleanPath(QDir().absoluteFilePath(argument));
    return address;
}

QString PlaceAddress::name() const
{
    QString name = QFileInfo(m_text).fileName();
    if (m_kind != Kind::Local) {
        const QUrl url(m_text);
        const QStringList parts = partsOf(url);
        name = parts.isEmpty() ? url.host() : parts.last();
    }
    if (name.isEmpty()) {
        name = m_text;
    }
    for (QChar& character : name) {
        // A menu item is one line.
        if (character.category() == QChar::Other_Control || character.category() == QChar::Separator_Line
            || character.category() == QChar::Separator_Paragraph) {
            character = QLatin1Char(' ');
        }
    }
    return name;
}

} // namespace chrono_compare
