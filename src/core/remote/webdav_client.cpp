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

#include "remote/webdav_client.h"

#include "remote/remote_address.h"
#include "remote/remote_login.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QLocale>
#include <QTimeZone>
#include <QXmlStreamReader>

// --- Version ------------------------------------------------------------
// webdav_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr QLatin1String davNamespace{"DAV:"};
const QByteArray wantedProperties
    = "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
      "<propfind xmlns=\"DAV:\"><prop><resourcetype/><getcontentlength/><getlastmodified/></prop></propfind>";

ConnectionSettings connectionOf(const ClientSetup& setup)
{
    ConnectionSettings settings = ConnectionSettings::of(setup.profile, setup.global);
    const QUrl url(setup.profile.url);
    settings.host = url.host();
    settings.port = url.port(url.scheme() == QLatin1String("http") ? 80 : 443);
    return settings;
}

qint64 httpTime(const QString& text)
{
    const QDateTime time
        = QLocale::c().toDateTime(text.trimmed(), QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'GMT'"));
    return time.isValid() ? QDateTime(time.date(), time.time(), QTimeZone::utc()).toMSecsSinceEpoch() : 0;
}

QByteArray withoutEnd(QByteArray path)
{
    while (path.endsWith('/')) {
        path.chop(1);
    }
    return path;
}

// The path of an address, so that one can be compared with another.
QByteArray decodedPath(const QByteArray& url)
{
    QByteArray path = url;
    if (const qsizetype scheme = path.indexOf("://"); scheme >= 0) {
        const qsizetype slash = path.indexOf('/', scheme + 3);
        path = slash < 0 ? QByteArray() : path.mid(slash);
    }
    return withoutEnd(QByteArray::fromPercentEncoding(path));
}

} // namespace

FileResult<std::vector<WebDavItem>> parseMultistatus(const QByteArray& xml)
{
    QXmlStreamReader reader(xml);
    std::vector<WebDavItem> items;
    WebDavItem current;
    bool isGood = true; // the properties come with a status, and those that are missing with another
    PlaceItem found;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.namespaceUri() != davNamespace) {
            continue;
        }
        const QStringView name = reader.name();
        if (reader.isStartElement()) {
            if (name == QLatin1String("response")) {
                current = {};
            } else if (name == QLatin1String("propstat")) {
                found = {};
                isGood = true;
            } else if (name == QLatin1String("href") && current.path.isEmpty()) {
                current.path = reader.readElementText(QXmlStreamReader::SkipChildElements).trimmed().toUtf8();
            } else if (name == QLatin1String("collection")) {
                found.type = ItemType::Folder;
            } else if (name == QLatin1String("getcontentlength")) {
                found.size = reader.readElementText(QXmlStreamReader::SkipChildElements).toLongLong();
            } else if (name == QLatin1String("getlastmodified")) {
                found.modified = httpTime(reader.readElementText(QXmlStreamReader::SkipChildElements));
            } else if (name == QLatin1String("status")) {
                isGood = reader.readElementText(QXmlStreamReader::SkipChildElements).contains(QLatin1String(" 200"));
            }
        } else if (reader.isEndElement()) {
            if (name == QLatin1String("propstat") && isGood) {
                current.item = found;
            } else if (name == QLatin1String("response") && !current.path.isEmpty()) {
                if (current.item.isFolder()) {
                    current.item.size = 0;
                }
                current.item.permissions = current.item.isFolder() ? 0755 : 0644;
                items.push_back(current);
            }
        }
    }
    if (reader.hasError() || items.empty()) {
        return remoteError(RemoteText::unreadableAnswer());
    }
    return items;
}

WebDavClient::WebDavClient(const ClientSetup& setup)
    : m_setup(setup)
    , m_http(connectionOf(setup))
{
    QUrl url(setup.profile.url);
    url.setUserInfo(QString());
    url.setQuery(QString());
    url.setFragment(QString());
    m_base = withoutEnd(url.toEncoded());
}

ClientAbilities WebDavClient::abilities() const
{
    ClientAbilities abilities;
    abilities.setsTimes = false;
    abilities.setsPermissions = false;
    return abilities;
}

QByteArray WebDavClient::urlOf(const QString& path, bool isFolder) const
{
    QString inside = path;
    while (inside.startsWith(QLatin1Char('/'))) {
        inside.remove(0, 1);
    }
    QByteArray url = m_base + '/' + encodedPath(inside);
    if (isFolder && !url.endsWith('/')) {
        url += '/';
    }
    return url;
}

HttpAnswer WebDavClient::send(HttpRequest request, const FileProgress& progress)
{
    request.usesLogin = m_hasLogin;
    request.user = m_user;
    request.password = m_password;
    return m_http.send(request, stop(), progress);
}

HttpAnswer WebDavClient::propfind(const QString& path, bool isFolder, const char* depth)
{
    HttpRequest request;
    request.method = "PROPFIND";
    request.url = urlOf(path, isFolder);
    request.headers = {QByteArray("Depth: ") + depth, "Content-Type: application/xml; charset=utf-8"};
    request.body = wantedProperties;
    return send(request);
}

FileError WebDavClient::connect()
{
    const QUrl url(m_setup.profile.url);
    if (!url.isValid() || url.host().isEmpty()
        || (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https"))) {
        return remoteError(RemoteText::cannotFindServer(m_setup.profile.url));
    }
    return logIn(m_setup, stop(), false, [this](const QString& user, const QString& password) {
        m_user = user;
        m_password = password;
        m_hasLogin = !user.isEmpty();
        const HttpAnswer answer = propfind({}, true, "0");
        if (answer.error.ok() && answer.status == 401) {
            return makeFileError(FileErrorKind::PermissionDenied, {});
        }
        return answer.ok() ? FileError{} : errorOfStatus(answer);
    });
}

FileResult<PlaceItem> WebDavClient::look(const QString& path, bool followLinks)
{
    Q_UNUSED(followLinks)
    HttpAnswer answer = propfind(path, path.isEmpty(), "0");
    if (answer.error.ok() && answer.status >= 300 && answer.status < 400) {
        answer = propfind(path, true, "0"); // a folder, whose name ends with /
    }
    if (!answer.ok()) {
        return errorOfStatus(answer);
    }
    FileResult<std::vector<WebDavItem>> items = parseMultistatus(answer.body);
    if (!items.ok()) {
        return items.error;
    }
    PlaceItem item = items.value->front().item;
    item.name = lastPartOf(path);
    return item;
}

FileResult<std::vector<PlaceItem>> WebDavClient::list(const QString& folder)
{
    const HttpAnswer answer = propfind(folder, true, "1");
    if (!answer.ok()) {
        return errorOfStatus(answer);
    }
    FileResult<std::vector<WebDavItem>> found = parseMultistatus(answer.body);
    if (!found.ok()) {
        return found.error;
    }
    const QByteArray own = decodedPath(urlOf(folder, true));
    std::vector<PlaceItem> items;
    items.reserve(found.value->size());
    for (WebDavItem& entry : *found.value) {
        const QByteArray path = decodedPath(entry.path);
        if (path == own) {
            continue;
        }
        entry.item.name = QString::fromUtf8(path.mid(path.lastIndexOf('/') + 1));
        if (isSafeName(entry.item.name)) {
            items.push_back(std::move(entry.item));
        }
    }
    return items;
}

FileError WebDavClient::download(const QString& path, QFile& target, const FileProgress& progress)
{
    HttpRequest request;
    request.url = urlOf(path, false);
    request.sink = &target;
    const HttpAnswer answer = send(request, progress);
    return answer.ok() ? FileError{} : errorOfStatus(answer);
}

FileError WebDavClient::upload(const QString& path, const QString& file, const PlaceItem& item,
                               const FileProgress& progress)
{
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        return remoteError(source.errorString());
    }
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!hash.addData(&source) || !source.seek(0)) {
        return remoteError(source.errorString());
    }
    HttpRequest request;
    request.method = "PUT";
    request.url = urlOf(path, false);
    // Some servers check the first and keep the second; the others take no notice.
    request.headers = {"OC-Checksum: SHA1:" + hash.result().toHex()};
    if (m_setup.profile.copiesTimes && item.modified > 0) {
        request.headers.append("X-OC-Mtime: " + QByteArray::number(item.modified / 1000));
    }
    request.source = &source;
    request.sourceSize = source.size();
    const HttpAnswer answer = send(request, progress);
    if (!answer.ok()) {
        return errorOfStatus(answer);
    }
    const FileResult<PlaceItem> there = look(path, false);
    if (!there.ok()) {
        return there.error;
    }
    return there.value->size == source.size() ? FileError{} : remoteError(RemoteText::notWhole());
}

FileError WebDavClient::makeFolder(const QString& path)
{
    HttpRequest request;
    request.method = "MKCOL";
    request.url = urlOf(path, true);
    const HttpAnswer answer = send(request);
    if (answer.error.ok() && answer.status == 405) {
        return makeFileError(FileErrorKind::AlreadyExists, path);
    }
    if (answer.error.ok() && answer.status == 409) {
        return makeFileError(FileErrorKind::NotFound, path);
    }
    return answer.ok() ? FileError{} : errorOfStatus(answer);
}

FileError WebDavClient::removeFile(const QString& path)
{
    HttpRequest request;
    request.method = "DELETE";
    request.url = urlOf(path, false);
    const HttpAnswer answer = send(request);
    return answer.ok() ? FileError{} : errorOfStatus(answer);
}

FileError WebDavClient::removeFolder(const QString& path)
{
    // The server would delete what is in it too.
    const FileResult<std::vector<PlaceItem>> items = list(path);
    if (!items.ok()) {
        return items.error;
    }
    if (!items.value->empty()) {
        return makeFileError(FileErrorKind::FolderNotEmpty, path);
    }
    HttpRequest request;
    request.method = "DELETE";
    request.url = urlOf(path, true);
    const HttpAnswer answer = send(request);
    return answer.ok() ? FileError{} : errorOfStatus(answer);
}

FileError WebDavClient::rename(const QString& from, const QString& to, bool mayReplace)
{
    const FileResult<PlaceItem> item = look(from, false);
    if (!item.ok()) {
        return item.error;
    }
    HttpRequest request;
    request.method = "MOVE";
    request.url = urlOf(from, item.value->isFolder());
    request.headers = {"Destination: " + urlOf(to, item.value->isFolder()),
                       mayReplace ? "Overwrite: T" : "Overwrite: F"};
    const HttpAnswer answer = send(request);
    // 207: something of it could not be moved.
    if (answer.ok() && answer.status == 207) {
        return remoteError(RemoteText::unreadableAnswer());
    }
    return answer.ok() ? FileError{} : errorOfStatus(answer);
}

} // namespace chrono_compare::remote
