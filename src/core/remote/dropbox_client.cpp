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

#include "remote/dropbox_client.h"

#include "remote/remote_address.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimeZone>

// --- Version ------------------------------------------------------------
// dropbox_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qint64 blockSize = qint64(4) * 1024 * 1024; // of the service's checksum
constexpr qint64 pieceSize = blockSize * 4;

ConnectionSettings connectionOf(const ClientSetup& setup)
{
    ConnectionSettings settings = ConnectionSettings::of(setup.profile, setup.global);
    const QUrl url(QString::fromLatin1(CloudService::of(ServiceType::Dropbox).api));
    settings.host = url.host();
    settings.port = url.port(443);
    return settings;
}

QString pathOf(const QString& path)
{
    QString inside = path;
    while (inside.startsWith(QLatin1Char('/'))) {
        inside.remove(0, 1);
    }
    return inside.isEmpty() ? QString() : QLatin1Char('/') + inside;
}

PlaceItem itemOf(const QJsonObject& json)
{
    PlaceItem item;
    item.name = json.value(QLatin1String("name")).toString();
    item.type = json.value(QLatin1String(".tag")).toString() == QLatin1String("folder") ? ItemType::Folder
                                                                                       : ItemType::File;
    item.permissions = item.isFolder() ? 0755 : 0644;
    if (!item.isFolder()) {
        item.size = json.value(QLatin1String("size")).toInteger();
        item.modified = QDateTime::fromString(json.value(QLatin1String("client_modified")).toString(), Qt::ISODate)
                            .toMSecsSinceEpoch();
    }
    return item;
}

// In a header only ASCII may stand.
QByteArray asciiJson(const QJsonObject& json)
{
    QByteArray result;
    const QString text = QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
    for (const QChar character : text) {
        if (character.unicode() < 0x7F) {
            result += char(character.unicode());
        } else {
            result += "\\u" + QByteArray::number(character.unicode(), 16).rightJustified(4, '0');
        }
    }
    return result;
}

FileError errorOf(const HttpAnswer& answer)
{
    if (answer.error.ok() && answer.status == 409) {
        const QByteArray summary
            = QJsonDocument::fromJson(answer.body).object().value(QLatin1String("error_summary")).toString().toUtf8();
        if (summary.contains("not_found")) {
            return makeFileError(FileErrorKind::NotFound, {});
        }
        if (summary.contains("conflict")) {
            return makeFileError(FileErrorKind::AlreadyExists, {});
        }
        if (summary.contains("insufficient_space")) {
            return makeFileError(FileErrorKind::DiskFull, {});
        }
        return remoteError(RemoteText::serverSaid(plainWords(summary)));
    }
    return errorOfStatus(answer);
}

// The checksum of checksums the service shows for each file.
QByteArray contentHash(QFile& file)
{
    QCryptographicHash whole(QCryptographicHash::Sha256);
    while (!file.atEnd()) {
        const QByteArray block = file.read(blockSize);
        if (block.isEmpty()) {
            return {};
        }
        whole.addData(QCryptographicHash::hash(block, QCryptographicHash::Sha256));
    }
    return file.seek(0) ? whole.result().toHex() : QByteArray();
}

} // namespace

DropboxClient::DropboxClient(const ClientSetup& setup)
    : m_setup(setup)
    , m_service(CloudService::of(ServiceType::Dropbox))
    , m_http(connectionOf(setup))
    , m_signIn(setup, m_http)
{
}

ClientAbilities DropboxClient::abilities() const
{
    ClientAbilities abilities;
    abilities.uploadsWhole = true;
    abilities.setsTimes = false;
    abilities.setsPermissions = false;
    return abilities;
}

HttpAnswer DropboxClient::send(HttpRequest request, const FileProgress& progress)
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

HttpAnswer DropboxClient::call(const char* address, const QJsonObject& arguments)
{
    HttpRequest request;
    request.method = "POST";
    request.url = m_service.api + "/2/" + address;
    request.headers = {"Content-Type: application/json"};
    request.body = QJsonDocument(arguments).toJson(QJsonDocument::Compact);
    return send(request);
}

HttpAnswer DropboxClient::sendContent(const char* address, const QJsonObject& arguments, const QByteArray& piece)
{
    HttpRequest request;
    request.method = "POST";
    request.url = m_service.content + "/2/" + address;
    request.headers = {"Content-Type: application/octet-stream", "Dropbox-API-Arg: " + asciiJson(arguments)};
    request.body = piece;
    return send(request);
}

FileError DropboxClient::connect()
{
    const FileResult<QByteArray> key = m_signIn.accessKey(stop());
    return key.ok() ? FileError{} : key.error;
}

FileResult<PlaceItem> DropboxClient::look(const QString& path, bool followLinks)
{
    Q_UNUSED(followLinks)
    if (pathOf(path).isEmpty()) {
        PlaceItem root;
        root.type = ItemType::Folder;
        root.permissions = 0755;
        return root;
    }
    const HttpAnswer answer = call("files/get_metadata", {{QStringLiteral("path"), pathOf(path)}});
    if (!answer.ok()) {
        return errorOf(answer);
    }
    return itemOf(QJsonDocument::fromJson(answer.body).object());
}

FileResult<std::vector<PlaceItem>> DropboxClient::list(const QString& folder)
{
    std::vector<PlaceItem> items;
    HttpAnswer answer = call("files/list_folder", {{QStringLiteral("path"), pathOf(folder)}});
    for (;;) {
        if (!answer.ok()) {
            return errorOf(answer);
        }
        const QJsonObject json = QJsonDocument::fromJson(answer.body).object();
        if (!json.contains(QLatin1String("entries"))) {
            return remoteError(RemoteText::unreadableAnswer());
        }
        const QJsonArray entries = json.value(QLatin1String("entries")).toArray();
        for (const QJsonValue& entry : entries) {
            const PlaceItem item = itemOf(entry.toObject());
            if (isSafeName(item.name)) {
                items.push_back(item);
            }
        }
        if (!json.value(QLatin1String("has_more")).toBool()) {
            return items;
        }
        answer = call("files/list_folder/continue",
                      {{QStringLiteral("cursor"), json.value(QLatin1String("cursor")).toString()}});
    }
}

FileError DropboxClient::download(const QString& path, QFile& target, const FileProgress& progress)
{
    HttpRequest request;
    request.method = "POST";
    request.url = m_service.content + "/2/files/download";
    // Without a content type, as there is no content.
    request.headers = {"Content-Type:", "Dropbox-API-Arg: " + asciiJson({{QStringLiteral("path"), pathOf(path)}})};
    request.sink = &target;
    const HttpAnswer answer = send(request, progress);
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError DropboxClient::upload(const QString& path, const QString& file, const PlaceItem& item,
                                const FileProgress& progress)
{
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        return remoteError(source.errorString());
    }
    const QByteArray hash = contentHash(source);
    if (hash.isEmpty()) {
        return remoteError(source.errorString());
    }
    QJsonObject commit{{QStringLiteral("path"), pathOf(path)},
                       {QStringLiteral("mode"), QStringLiteral("overwrite")},
                       {QStringLiteral("mute"), true}};
    if (m_setup.profile.copiesTimes && item.modified > 0) {
        commit.insert(QStringLiteral("client_modified"),
                      QDateTime::fromMSecsSinceEpoch(item.modified, QTimeZone::utc())
                          .toString(QStringLiteral("yyyy-MM-dd'T'HH:mm:ss'Z'")));
    }
    const qint64 total = source.size();
    HttpAnswer answer;
    if (total <= pieceSize) {
        answer = sendContent("files/upload", commit, source.readAll());
    } else {
        // Nothing is seen of it before it is finished.
        answer = sendContent("files/upload_session/start", {}, {});
        const QString session
            = QJsonDocument::fromJson(answer.body).object().value(QLatin1String("session_id")).toString();
        for (qint64 done = 0; answer.ok() && done < total;) {
            const QByteArray piece = source.read(pieceSize);
            if (piece.isEmpty()) {
                return remoteError(source.errorString());
            }
            const QJsonObject cursor{{QStringLiteral("session_id"), session}, {QStringLiteral("offset"), done}};
            const bool isLast = done + piece.size() == total;
            answer = isLast ? sendContent("files/upload_session/finish",
                                          {{QStringLiteral("cursor"), cursor}, {QStringLiteral("commit"), commit}},
                                          piece)
                            : sendContent("files/upload_session/append_v2", {{QStringLiteral("cursor"), cursor}},
                                          piece);
            done += piece.size();
            if (progress) {
                progress(done, total);
            }
        }
    }
    if (!answer.ok()) {
        return errorOf(answer);
    }
    const QJsonObject json = QJsonDocument::fromJson(answer.body).object();
    return json.value(QLatin1String("size")).toInteger(-1) == total
            && json.value(QLatin1String("content_hash")).toString().toLatin1() == hash
        ? FileError{}
        : remoteError(RemoteText::notWhole());
}

FileError DropboxClient::makeFolder(const QString& path)
{
    const HttpAnswer answer = call("files/create_folder_v2", {{QStringLiteral("path"), pathOf(path)}});
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError DropboxClient::removeFile(const QString& path)
{
    const HttpAnswer answer = call("files/delete_v2", {{QStringLiteral("path"), pathOf(path)}});
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError DropboxClient::removeFolder(const QString& path)
{
    const FileResult<std::vector<PlaceItem>> items = list(path);
    if (!items.ok()) {
        return items.error;
    }
    return items.value->empty() ? removeFile(path) : makeFileError(FileErrorKind::FolderNotEmpty, path);
}

FileError DropboxClient::rename(const QString& from, const QString& to, bool mayReplace)
{
    Q_UNUSED(mayReplace) // the service never replaces by this
    const HttpAnswer answer
        = call("files/move_v2", {{QStringLiteral("from_path"), pathOf(from)}, {QStringLiteral("to_path"), pathOf(to)}});
    return answer.ok() ? FileError{} : errorOf(answer);
}

} // namespace chrono_compare::remote
