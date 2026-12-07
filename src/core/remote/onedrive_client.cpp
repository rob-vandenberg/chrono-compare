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

#include "remote/onedrive_client.h"

#include "remote/remote_address.h"

#include <QBuffer>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimeZone>

// --- Version ------------------------------------------------------------
// onedrive_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qint64 pieceSize = qint64(320) * 1024 * 32; // a multiple of 320 KiB, as the service wants it

ConnectionSettings connectionOf(const ClientSetup& setup)
{
    ConnectionSettings settings = ConnectionSettings::of(setup.profile, setup.global);
    const QUrl url(QString::fromLatin1(CloudService::of(ServiceType::OneDrive).api));
    settings.host = url.host();
    settings.port = url.port(443);
    return settings;
}

QString insideOf(const QString& path)
{
    QString inside = path;
    while (inside.startsWith(QLatin1Char('/'))) {
        inside.remove(0, 1);
    }
    return inside;
}

PlaceItem itemOf(const QJsonObject& json)
{
    PlaceItem item;
    item.name = json.value(QLatin1String("name")).toString();
    item.type = json.contains(QLatin1String("folder")) ? ItemType::Folder : ItemType::File;
    item.permissions = item.isFolder() ? 0755 : 0644;
    item.size = item.isFolder() ? 0 : json.value(QLatin1String("size")).toInteger();
    QString time = json.value(QLatin1String("fileSystemInfo"))
                       .toObject()
                       .value(QLatin1String("lastModifiedDateTime"))
                       .toString();
    if (time.isEmpty()) {
        time = json.value(QLatin1String("lastModifiedDateTime")).toString();
    }
    item.modified = QDateTime::fromString(time, Qt::ISODateWithMs).toMSecsSinceEpoch();
    return item;
}

QString timeText(qint64 modified)
{
    return QDateTime::fromMSecsSinceEpoch(modified, QTimeZone::utc())
        .toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss.zzz'Z'"));
}

FileError errorOf(const HttpAnswer& answer)
{
    if (answer.error.ok() && answer.status == 409) {
        return makeFileError(FileErrorKind::AlreadyExists, {});
    }
    return errorOfStatus(answer);
}

} // namespace

OneDriveClient::OneDriveClient(const ClientSetup& setup)
    : m_setup(setup)
    , m_service(CloudService::of(ServiceType::OneDrive))
    , m_http(connectionOf(setup))
    , m_signIn(setup, m_http)
{
}

ClientAbilities OneDriveClient::abilities() const
{
    ClientAbilities abilities;
    abilities.uploadsWhole = true;
    abilities.setsPermissions = false;
    return abilities;
}

// "/me/drive/root" or "/me/drive/root:/folder/file:", and what is wanted of it.
QByteArray OneDriveClient::urlOf(const QString& path, const char* action) const
{
    QByteArray url = m_service.api + "/v1.0/me/drive/root";
    const QString inside = insideOf(path);
    if (!inside.isEmpty()) {
        url += ":/" + encodedPath(inside) + (*action ? ":" : "");
    }
    return url + action;
}

HttpAnswer OneDriveClient::send(HttpRequest request, const FileProgress& progress)
{
    HttpAnswer answer;
    const QList<QByteArray> headers = request.headers;
    for (int attempt = 0; attempt < 2; ++attempt) {
        const FileResult<QByteArray> key = m_signIn.accessKey(stop());
        if (!key.ok()) {
            answer.error = key.error;
            return answer;
        }
        request.headers = headers;
        request.headers.append("Authorization: Bearer " + *key.value);
        answer = m_http.send(request, stop(), progress);
        if (!answer.error.ok() || answer.status != 401) {
            return answer;
        }
        m_signIn.forgetAccessKey();
    }
    return answer;
}

HttpAnswer OneDriveClient::sendJson(const char* method, const QByteArray& url, const QJsonObject& json)
{
    HttpRequest request;
    request.method = method;
    request.url = url;
    request.headers = {"Content-Type: application/json"};
    request.body = QJsonDocument(json).toJson(QJsonDocument::Compact);
    return send(request);
}

FileError OneDriveClient::connect()
{
    const FileResult<QByteArray> key = m_signIn.accessKey(stop());
    return key.ok() ? FileError{} : key.error;
}

FileResult<PlaceItem> OneDriveClient::look(const QString& path, bool followLinks)
{
    Q_UNUSED(followLinks)
    HttpRequest request;
    request.url = urlOf(path);
    const HttpAnswer answer = send(request);
    if (!answer.ok()) {
        return errorOf(answer);
    }
    PlaceItem item = itemOf(QJsonDocument::fromJson(answer.body).object());
    if (insideOf(path).isEmpty()) {
        item.name.clear();
        item.type = ItemType::Folder;
    }
    return item;
}

FileResult<std::vector<PlaceItem>> OneDriveClient::list(const QString& folder)
{
    std::vector<PlaceItem> items;
    HttpRequest request;
    request.url = urlOf(folder, "/children") + "?$top=999";
    for (;;) {
        const HttpAnswer answer = send(request);
        if (!answer.ok()) {
            return errorOf(answer);
        }
        const QJsonObject json = QJsonDocument::fromJson(answer.body).object();
        if (!json.contains(QLatin1String("value"))) {
            return remoteError(RemoteText::unreadableAnswer());
        }
        const QJsonArray entries = json.value(QLatin1String("value")).toArray();
        for (const QJsonValue& entry : entries) {
            const PlaceItem item = itemOf(entry.toObject());
            if (isSafeName(item.name)) {
                items.push_back(item);
            }
        }
        const QByteArray next = json.value(QLatin1String("@odata.nextLink")).toString().toUtf8();
        if (next.isEmpty()) {
            return items;
        }
        // The key goes to no other server.
        if (!next.startsWith(m_service.api + '/')) {
            return remoteError(RemoteText::unreadableAnswer());
        }
        request.url = next;
    }
}

FileError OneDriveClient::download(const QString& path, QFile& target, const FileProgress& progress)
{
    HttpRequest request;
    request.url = urlOf(path, "/content");
    request.sink = &target;
    request.followsRedirects = true;
    const HttpAnswer answer = send(request, progress);
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError OneDriveClient::upload(const QString& path, const QString& file, const PlaceItem& item,
                                 const FileProgress& progress)
{
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        return remoteError(source.errorString());
    }
    const qint64 total = source.size();
    HttpAnswer answer;
    if (total == 0) {
        HttpRequest request;
        request.method = "PUT";
        request.url = urlOf(path, "/content");
        request.headers = {"Content-Type: application/octet-stream"};
        answer = send(request);
    } else {
        // Nothing is seen of it before the last piece has come.
        QJsonObject about{{QStringLiteral("@microsoft.graph.conflictBehavior"), QStringLiteral("replace")}};
        if (m_setup.profile.copiesTimes && item.modified > 0) {
            about.insert(QStringLiteral("fileSystemInfo"),
                         QJsonObject{{QStringLiteral("lastModifiedDateTime"), timeText(item.modified)}});
        }
        answer = sendJson("POST", urlOf(path, "/createUploadSession"), {{QStringLiteral("item"), about}});
        const QByteArray url
            = QJsonDocument::fromJson(answer.body).object().value(QLatin1String("uploadUrl")).toString().toUtf8();
        if (answer.ok() && url.isEmpty()) {
            return remoteError(RemoteText::unreadableAnswer());
        }
        for (qint64 done = 0; answer.ok() && done < total;) {
            QBuffer piece;
            piece.setData(source.read(pieceSize));
            if (piece.data().isEmpty() || !piece.open(QIODevice::ReadOnly)) {
                return remoteError(source.errorString());
            }
            HttpRequest request;
            request.method = "PUT";
            request.url = url; // which is a key itself, so none goes with it
            request.headers = {"Content-Range: bytes " + QByteArray::number(done) + '-'
                               + QByteArray::number(done + piece.size() - 1) + '/' + QByteArray::number(total)};
            request.source = &piece;
            request.sourceSize = piece.size();
            answer = m_http.send(request, stop(), [&progress, done, total](qint64 now, qint64) {
                if (progress) {
                    progress(done + now, total);
                }
            });
            done += piece.size();
        }
    }
    if (!answer.ok()) {
        return errorOf(answer);
    }
    const qint64 there = QJsonDocument::fromJson(answer.body).object().value(QLatin1String("size")).toInteger(-1);
    return there == total ? FileError{} : remoteError(RemoteText::notWhole());
}

FileError OneDriveClient::makeFolder(const QString& path)
{
    const QString inside = insideOf(path);
    const qsizetype slash = inside.lastIndexOf(QLatin1Char('/'));
    const HttpAnswer answer
        = sendJson("POST", urlOf(slash < 0 ? QString() : inside.first(slash), "/children"),
                   {{QStringLiteral("name"), lastPartOf(inside)},
                    {QStringLiteral("folder"), QJsonObject()},
                    {QStringLiteral("@microsoft.graph.conflictBehavior"), QStringLiteral("fail")}});
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError OneDriveClient::removeFile(const QString& path)
{
    HttpRequest request;
    request.method = "DELETE";
    request.url = urlOf(path);
    const HttpAnswer answer = send(request);
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError OneDriveClient::removeFolder(const QString& path)
{
    const FileResult<std::vector<PlaceItem>> items = list(path);
    if (!items.ok()) {
        return items.error;
    }
    return items.value->empty() ? removeFile(path) : makeFileError(FileErrorKind::FolderNotEmpty, path);
}

FileError OneDriveClient::rename(const QString& from, const QString& to, bool mayReplace)
{
    Q_UNUSED(mayReplace) // the service never replaces by this
    const QString inside = insideOf(to);
    const qsizetype slash = inside.lastIndexOf(QLatin1Char('/'));
    const QString parent = slash < 0 ? QStringLiteral("/drive/root")
                                     : QStringLiteral("/drive/root:/") + inside.first(slash);
    const HttpAnswer answer
        = sendJson("PATCH", urlOf(from),
                   {{QStringLiteral("name"), lastPartOf(inside)},
                    {QStringLiteral("parentReference"), QJsonObject{{QStringLiteral("path"), parent}}}});
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError OneDriveClient::setModified(const QString& path, qint64 modified)
{
    const HttpAnswer answer
        = sendJson("PATCH", urlOf(path),
                   {{QStringLiteral("fileSystemInfo"),
                     QJsonObject{{QStringLiteral("lastModifiedDateTime"), timeText(modified)}}}});
    return answer.ok() ? FileError{} : errorOf(answer);
}

} // namespace chrono_compare::remote
