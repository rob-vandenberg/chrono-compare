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

#include "remote/remote_address.h"

#include "remote/credentials.h"

#include <QDir>
#include <QStringList>
#include <QUrl>

#include <utility>

// --- Version ------------------------------------------------------------
// remote_address.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr QLatin1String profileScheme{"profile"};
constexpr QLatin1String profileStart{"profile:"};

bool isKnownScheme(const QString& scheme)
{
    static const QStringList known
        = {QStringLiteral("ftp"),      QStringLiteral("ftps"),      QStringLiteral("sftp"),   QStringLiteral("svn"),
           QStringLiteral("svn+http"), QStringLiteral("svn+https"), QStringLiteral("svn+ssh")};
    return known.contains(scheme);
}

QString encoded(const QString& text)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(text));
}

QString decoded(const QString& text)
{
    return QUrl::fromPercentEncoding(text.toUtf8());
}

// Without empty parts, . and .., and never out of the server.
QString cleanInside(const QString& inside)
{
    QStringList parts;
    const QStringList written = inside.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString& part : written) {
        if (part == QLatin1String("..")) {
            if (!parts.isEmpty()) {
                parts.removeLast();
            }
        } else if (part != QLatin1String(".")) {
            parts.append(part);
        }
    }
    const QString clean = parts.join(QLatin1Char('/'));
    return inside.startsWith(QLatin1Char('/')) ? QLatin1Char('/') + clean : clean;
}

QString whole(const RemotePath& path, const QString& inside)
{
    if (inside.isEmpty()) {
        return path.scheme == profileScheme ? path.container + QLatin1Char('?') : path.container;
    }
    return path.container + (path.scheme == profileScheme ? QLatin1String("?/") : QLatin1String("/")) + inside;
}

} // namespace

std::optional<RemotePath> splitRemotePath(const QString& path)
{
    if (path.startsWith(QLatin1Char('/'))) {
        return std::nullopt;
    }
    if (path.startsWith(profileStart, Qt::CaseInsensitive)) {
        qsizetype end = profileStart.size();
        while (end < path.size() && path.at(end) != QLatin1Char('?') && path.at(end) != QLatin1Char('/')) {
            ++end;
        }
        const QString name = path.mid(profileStart.size(), end - profileStart.size());
        if (name.trimmed().isEmpty()) {
            return std::nullopt;
        }
        const bool hasSlash = path.mid(end, 2) == QLatin1String("?/");
        return RemotePath{profileScheme, profileStart + name, path.mid(end + (hasSlash ? 2 : 1))};
    }
    const qsizetype colon = path.indexOf(QLatin1String("://"));
    if (colon <= 0) {
        return std::nullopt;
    }
    const QString scheme = path.first(colon).toLower();
    if (!isKnownScheme(scheme)) {
        return std::nullopt;
    }
    const qsizetype start = colon + 3;
    const qsizetype slash = path.indexOf(QLatin1Char('/'), start);
    const QString server = slash < 0 ? path.mid(start) : path.mid(start, slash - start);
    if (server.isEmpty()) {
        return std::nullopt;
    }
    return RemotePath{scheme, scheme + QLatin1String("://") + server, slash < 0 ? QString() : path.mid(slash + 1)};
}

bool isRemotePath(const QString& path)
{
    return splitRemotePath(path).has_value();
}

std::optional<RemoteHost> remoteHostOf(const QString& container)
{
    const qsizetype colon = container.indexOf(QLatin1String("://"));
    if (colon <= 0) {
        return std::nullopt;
    }
    RemoteHost result;
    result.scheme = container.first(colon).toLower();
    QString server = container.mid(colon + 3);
    if (const qsizetype at = server.lastIndexOf(QLatin1Char('@')); at >= 0) {
        const QString login = server.first(at);
        server = server.mid(at + 1);
        const qsizetype split = login.indexOf(QLatin1Char(':'));
        result.user = decoded(split < 0 ? login : login.first(split));
        result.password = split < 0 ? QString() : decoded(login.mid(split + 1));
    }
    // The port; an address of IPv6 stands in [].
    const qsizetype bracket = server.lastIndexOf(QLatin1Char(']'));
    const qsizetype portColon = server.lastIndexOf(QLatin1Char(':'));
    if (portColon > bracket) {
        bool isNumber = false;
        result.port = server.mid(portColon + 1).toInt(&isNumber);
        if (!isNumber || result.port < 1 || result.port > 65535) {
            return std::nullopt;
        }
        server.truncate(portColon);
    }
    result.host = server.toLower();
    for (const QChar character : std::as_const(result.host)) {
        if (character.isSpace() || character.unicode() < 0x20
            || QStringLiteral("/?#@\\\"'<>%").contains(character)) {
            return std::nullopt;
        }
    }
    return result.host.isEmpty() || result.host.startsWith(QLatin1Char('-')) ? std::nullopt : std::optional(result);
}

QString containerOf(const RemoteHost& host)
{
    QString text = host.scheme + QLatin1String("://");
    if (!host.user.isEmpty()) {
        text += encoded(host.user) + QLatin1Char('@');
    }
    text += host.host;
    if (host.port != 0) {
        text += QLatin1Char(':') + QString::number(host.port);
    }
    return text;
}

QString profileContainer(const QString& profile)
{
    return profileStart + profile;
}

QString absolutePath(const QString& path, const QString& fromFolder)
{
    std::optional<RemotePath> remote = splitRemotePath(path);
    if (!remote) {
        const QDir folder = fromFolder.isEmpty() ? QDir::current() : QDir(fromFolder);
        return QDir::cleanPath(folder.absoluteFilePath(path));
    }
    if (const std::optional<RemoteHost> host = remoteHostOf(remote->container)) {
        remote->container = containerOf(*host);
        if (!host->password.isEmpty()) {
            credentials::remember(remote->container, host->user, host->password);
        }
    }
    return whole(*remote, cleanInside(remote->inside));
}

QString parentOf(const QString& path)
{
    const std::optional<RemotePath> remote = splitRemotePath(path);
    if (!remote) {
        const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
        return slash <= 0 ? QStringLiteral("/") : path.first(slash);
    }
    const QString inside = cleanInside(remote->inside);
    const qsizetype slash = inside.lastIndexOf(QLatin1Char('/'));
    // "/folder" lies in "/", the root of the server.
    return whole(*remote, slash < 0 ? QString() : slash == 0 ? QStringLiteral("/") : inside.first(slash));
}

QString joined(const QString& folder, const QString& name)
{
    if (folder.isEmpty() || folder.endsWith(QLatin1Char('/'))) {
        return folder + name;
    }
    return folder + QLatin1Char('/') + name;
}

QString lastPartOf(const QString& path)
{
    return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
}

} // namespace chrono_compare::remote
