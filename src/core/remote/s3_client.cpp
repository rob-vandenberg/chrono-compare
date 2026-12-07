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

#include "remote/s3_client.h"

#include "remote/remote_address.h"
#include "remote/remote_login.h"
#include "remote/s3_credentials.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QLocale>
#include <QTimeZone>
#include <QXmlStreamReader>

#include <algorithm>

// --- Version ------------------------------------------------------------
// s3_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qint64 partSize = qint64(64) * 1024 * 1024;
constexpr qint64 mostParts = 9000;
constexpr qint64 largestCopy = qint64(5) * 1024 * 1024 * 1024;
constexpr std::size_t mostItems = 2'000'000;
const QByteArray emptyHash = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";

class S3Text
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::S3Client)

public:
    static QString noKeys() { return tr("No access key was found where the profile says."); }
    static QString noBucket() { return tr("Files and folders lie in a bucket; buckets cannot be made or removed here."); }
    static QString tooLargeToRename() { return tr("Files of more than 5 GB cannot be renamed here."); }
};

QUrl endpointOf(const Profile& profile, const QByteArray& region)
{
    if (!profile.endpoint.isEmpty()) {
        return QUrl(profile.endpoint.contains(QLatin1String("://")) ? profile.endpoint
                                                                   : QLatin1String("https://") + profile.endpoint);
    }
    return QUrl(QStringLiteral("https://s3.%1.amazonaws.com").arg(QString::fromLatin1(region)));
}

ConnectionSettings connectionOf(const ClientSetup& setup)
{
    ConnectionSettings settings = ConnectionSettings::of(setup.profile, setup.global);
    const QUrl url = endpointOf(setup.profile, "us-east-1");
    settings.host = url.host();
    settings.port = url.port(url.scheme() == QLatin1String("http") ? 80 : 443);
    return settings;
}

qint64 xmlTime(const QString& text)
{
    // Whole seconds, as everywhere else it says the time.
    const QDateTime time = QDateTime::fromString(text, Qt::ISODateWithMs);
    return time.isValid() ? time.toSecsSinceEpoch() * 1000 : 0;
}

qint64 httpTime(const QByteArray& text)
{
    const QDateTime time = QLocale::c().toDateTime(QString::fromLatin1(text),
                                                   QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'GMT'"));
    return time.isValid() ? QDateTime(time.date(), time.time(), QTimeZone::utc()).toMSecsSinceEpoch() : 0;
}

QString textOf(const QByteArray& xml, const char* element)
{
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        if (reader.readNext() == QXmlStreamReader::StartElement && reader.name() == QLatin1String(element)) {
            return reader.readElementText(QXmlStreamReader::SkipChildElements);
        }
    }
    return {};
}

PlaceItem folderItem(const QString& name)
{
    PlaceItem item;
    item.name = name;
    item.type = ItemType::Folder;
    item.permissions = 0755;
    return item;
}

} // namespace

S3Client::S3Client(const ClientSetup& setup)
    : m_setup(setup)
    , m_http(connectionOf(setup))
    , m_region(setup.profile.region.isEmpty() ? QByteArray("us-east-1") : setup.profile.region.toUtf8())
    , m_hasOwnEndpoint(!setup.profile.endpoint.isEmpty())
{
}

ClientAbilities S3Client::abilities() const
{
    ClientAbilities abilities;
    abilities.uploadsWhole = true;
    abilities.setsTimes = false;
    abilities.setsPermissions = false;
    return abilities;
}

S3Client::Object S3Client::objectOf(const QString& path) const
{
    QString inside = path;
    while (inside.startsWith(QLatin1Char('/'))) {
        inside.remove(0, 1);
    }
    if (!m_setup.profile.bucket.isEmpty()) {
        return {m_setup.profile.bucket, inside};
    }
    const qsizetype slash = inside.indexOf(QLatin1Char('/'));
    return slash < 0 ? Object{inside, {}} : Object{inside.first(slash), inside.mid(slash + 1)};
}

HttpAnswer S3Client::sendOnce(const Call& call, const FileProgress& progress)
{
    const QUrl endpoint = endpointOf(m_setup.profile, m_region);
    S3Request request;
    request.method = call.method;
    request.host = endpoint.host().toUtf8();
    const int port = endpoint.port(-1);
    if (port > 0) {
        request.host += ':' + QByteArray::number(port);
    }
    request.path = "/";
    if (!call.object.bucket.isEmpty()) {
        request.path += encodedPath(call.object.bucket);
        request.path += call.object.key.isEmpty() ? QByteArray() : '/' + encodedPath(call.object.key);
    }
    request.query = call.query;
    request.headers = call.headers;
    request.bodyHash = !call.bodyHash.isEmpty() ? call.bodyHash
        : call.body.isEmpty()
        ? emptyHash
        : QCryptographicHash::hash(call.body, QCryptographicHash::Sha256).toHex();
    HttpRequest http;
    http.method = call.method;
    http.url = endpoint.scheme().toLatin1() + "://" + request.host + request.path;
    if (!call.query.isEmpty()) {
        http.url += '?' + s3Query(request);
    }
    http.headers = signedS3Headers(request, m_keys, m_region, QDateTime::currentDateTimeUtc());
    http.headers.append("Content-Type:"); // none, as it is not signed
    http.body = call.body;
    http.source = call.source;
    http.sourceSize = call.sourceSize;
    http.sink = call.sink;
    return m_http.send(http, stop(), progress);
}

HttpAnswer S3Client::send(const Call& call, const FileProgress& progress)
{
    HttpAnswer answer = sendOnce(call, progress);
    if (!answer.error.ok() || answer.status < 300) {
        return answer;
    }
    // A bucket of another region says so.
    QByteArray region = answer.header("x-amz-bucket-region");
    if (region.isEmpty() && (answer.status == 301 || answer.status == 400)) {
        region = textOf(answer.body, "Region").toUtf8();
    }
    const bool isRegion = !region.isEmpty()
        && std::ranges::all_of(region, [](char letter) { return letter == '-' || std::isalnum(uchar(letter)); });
    if (!isRegion || region == m_region || (call.source && !call.source->seek(0))) {
        return answer;
    }
    m_region = region;
    return sendOnce(call, progress);
}

FileError S3Client::errorOf(const HttpAnswer& answer)
{
    if (!answer.error.ok()) {
        return answer.error;
    }
    const QString code = textOf(answer.body, "Code");
    if (code == QLatin1String("InvalidAccessKeyId") || code == QLatin1String("SignatureDoesNotMatch")
        || code == QLatin1String("ExpiredToken") || code == QLatin1String("InvalidToken")) {
        return remoteError(RemoteText::loginRefused());
    }
    if (!code.isEmpty() && answer.status != 403 && answer.status != 404) {
        return remoteError(RemoteText::serverSaid(plainWords(textOf(answer.body, "Message").toUtf8())));
    }
    return errorOfStatus(answer);
}

FileError S3Client::connect()
{
    const Profile& profile = m_setup.profile;
    const auto attempt = [this, &profile]() -> FileError {
        const FileError error = profile.bucket.isEmpty() ? listBuckets().error
                                                         : listKeys({profile.bucket, {}}, false, {}, 1).error;
        return error;
    };
    if (profile.s3Authentication != S3Authentication::Saved) {
        const std::optional<FoundS3Keys> found = s3KeysOf(profile);
        if (!found) {
            return remoteError(S3Text::noKeys());
        }
        m_keys = found->keys;
        if (profile.region.isEmpty() && !found->region.isEmpty()) {
            m_region = found->region.toUtf8();
        }
        return attempt();
    }
    ClientSetup login = m_setup;
    login.profile.user = profile.accessKey;
    return logIn(login, stop(), true, [this, &attempt](const QString& user, const QString& password) {
        m_keys = {user.toUtf8(), password.toUtf8(), {}};
        FileError error = attempt();
        // Only the keys are asked again, not what they may not do.
        if (error.reason == RemoteText::loginRefused()) {
            return makeFileError(FileErrorKind::PermissionDenied, {});
        }
        if (error.kind == FileErrorKind::PermissionDenied) {
            error.kind = FileErrorKind::Other;
        }
        return error;
    });
}

FileResult<std::vector<PlaceItem>> S3Client::listBuckets()
{
    const HttpAnswer answer = send(Call{});
    if (!answer.ok()) {
        return errorOf(answer);
    }
    std::vector<PlaceItem> items;
    QXmlStreamReader reader(answer.body);
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement()) {
            continue;
        }
        if (reader.name() == QLatin1String("Bucket")) {
            items.push_back(folderItem({}));
        } else if (reader.name() == QLatin1String("Name") && !items.empty()) {
            items.back().name = reader.readElementText(QXmlStreamReader::SkipChildElements);
        } else if (reader.name() == QLatin1String("CreationDate") && !items.empty()) {
            items.back().modified = xmlTime(reader.readElementText(QXmlStreamReader::SkipChildElements));
        }
    }
    if (reader.hasError()) {
        return remoteError(RemoteText::unreadableAnswer());
    }
    std::erase_if(items, [](const PlaceItem& item) { return !isSafeName(item.name); });
    return items;
}

FileResult<S3Client::Listing> S3Client::listKeys(const Object& folder, bool deep, const QString& from, int most)
{
    Call call;
    call.object.bucket = folder.bucket;
    call.query = {{"list-type", "2"}, {"max-keys", QByteArray::number(most)}};
    if (!folder.key.isEmpty()) {
        call.query.append({"prefix", folder.key.toUtf8()});
    }
    if (!deep) {
        call.query.append(QPair<QByteArray, QByteArray>("delimiter", "/"));
    }
    if (!from.isEmpty()) {
        call.query.append({"continuation-token", from.toUtf8()});
    }
    const HttpAnswer answer = send(call);
    if (!answer.ok()) {
        return errorOf(answer);
    }
    Listing listing;
    QXmlStreamReader reader(answer.body);
    bool isPrefix = false;
    while (!reader.atEnd()) {
        reader.readNext();
        const QStringView name = reader.name();
        if (reader.isEndElement() && name == QLatin1String("CommonPrefixes")) {
            isPrefix = false;
        }
        if (!reader.isStartElement()) {
            continue;
        }
        if (name == QLatin1String("Contents")) {
            PlaceItem item;
            item.permissions = 0644;
            listing.items.push_back(item);
        } else if (name == QLatin1String("CommonPrefixes")) {
            isPrefix = true;
        } else if (name == QLatin1String("Prefix") && isPrefix) {
            listing.items.push_back(folderItem(reader.readElementText(QXmlStreamReader::SkipChildElements)));
        } else if (name == QLatin1String("Key") && !listing.items.empty()) {
            listing.items.back().name = reader.readElementText(QXmlStreamReader::SkipChildElements);
        } else if (name == QLatin1String("Size") && !listing.items.empty()) {
            listing.items.back().size = reader.readElementText(QXmlStreamReader::SkipChildElements).toLongLong();
        } else if (name == QLatin1String("LastModified") && !listing.items.empty()) {
            listing.items.back().modified = xmlTime(reader.readElementText(QXmlStreamReader::SkipChildElements));
        } else if (name == QLatin1String("NextContinuationToken")) {
            listing.next = reader.readElementText(QXmlStreamReader::SkipChildElements);
        }
    }
    if (reader.hasError()) {
        return remoteError(RemoteText::unreadableAnswer());
    }
    return listing;
}

FileResult<std::vector<PlaceItem>> S3Client::list(const QString& folder)
{
    Object object = objectOf(folder);
    if (object.bucket.isEmpty()) {
        return listBuckets();
    }
    if (!object.key.isEmpty() && !object.key.endsWith(QLatin1Char('/'))) {
        object.key += QLatin1Char('/');
    }
    std::vector<PlaceItem> items;
    QString from;
    bool isThere = object.key.isEmpty();
    do {
        FileResult<Listing> listing = listKeys(object, false, from, 1000);
        if (!listing.ok()) {
            return listing.error;
        }
        for (PlaceItem& item : listing.value->items) {
            isThere = true;
            item.name = item.name.mid(object.key.size());
            if (item.isFolder() && item.name.endsWith(QLatin1Char('/'))) {
                item.name.chop(1);
            }
            // The empty object that stands for the folder itself has no name left.
            if (isSafeName(item.name)) {
                items.push_back(std::move(item));
            }
        }
        from = listing.value->next;
        if (items.size() > mostItems) {
            return remoteError(RemoteText::tooManyItems());
        }
    } while (!from.isEmpty());
    if (!isThere) {
        return makeFileError(FileErrorKind::NotFound, folder);
    }
    return items;
}

FileResult<PlaceItem> S3Client::look(const QString& path, bool followLinks)
{
    Q_UNUSED(followLinks)
    const Object object = objectOf(path);
    if (object.bucket.isEmpty()) {
        return folderItem({});
    }
    if (object.key.isEmpty()) {
        const FileResult<Listing> listing = listKeys(object, false, {}, 1);
        return listing.ok() ? FileResult<PlaceItem>(folderItem(lastPartOf(path))) : listing.error;
    }
    Call call;
    call.method = "HEAD";
    call.object = object;
    const HttpAnswer answer = send(call);
    if (answer.ok()) {
        PlaceItem item;
        item.name = lastPartOf(path);
        item.permissions = 0644;
        item.size = answer.header("content-length").toLongLong();
        item.modified = httpTime(answer.header("last-modified"));
        return item;
    }
    if (!answer.error.ok() || answer.status != 404) {
        return errorOf(answer);
    }
    const FileResult<Listing> inside = listKeys({object.bucket, object.key + QLatin1Char('/')}, true, {}, 1);
    if (!inside.ok()) {
        return inside.error;
    }
    return inside.value->items.empty() ? makeFileError(FileErrorKind::NotFound, path)
                                       : FileResult<PlaceItem>(folderItem(lastPartOf(path)));
}

FileError S3Client::download(const QString& path, QFile& target, const FileProgress& progress)
{
    Call call;
    call.object = objectOf(path);
    call.sink = &target;
    const HttpAnswer answer = send(call, progress);
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError S3Client::upload(const QString& path, const QString& file, const PlaceItem& item,
                           const FileProgress& progress)
{
    Q_UNUSED(item)
    const Object object = objectOf(path);
    if (object.key.isEmpty()) {
        return remoteError(S3Text::noBucket());
    }
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        return remoteError(source.errorString());
    }
    if (source.size() > partSize) {
        if (FileError error = uploadInParts(object, source, progress); !error.ok()) {
            return error;
        }
    } else {
        // The service refuses what does not have this checksum, and shows an object whole or not at all.
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!hash.addData(&source) || !source.seek(0)) {
            return remoteError(source.errorString());
        }
        Call call;
        call.method = "PUT";
        call.object = object;
        call.bodyHash = hash.result().toHex();
        if (source.size() > 0) {
            call.source = &source;
            call.sourceSize = source.size();
        }
        if (const HttpAnswer answer = send(call, progress); !answer.ok()) {
            return errorOf(answer);
        }
    }
    const FileResult<PlaceItem> there = look(path, false);
    if (!there.ok()) {
        return there.error;
    }
    return there.value->size == source.size() ? FileError{} : remoteError(RemoteText::notWhole());
}

FileError S3Client::uploadInParts(const Object& object, QFile& source, const FileProgress& progress)
{
    Call begin;
    begin.method = "POST";
    begin.object = object;
    begin.query = {{"uploads", {}}};
    const HttpAnswer begun = send(begin);
    const QByteArray id = begun.ok() ? textOf(begun.body, "UploadId").toUtf8() : QByteArray();
    if (id.isEmpty()) {
        return begun.ok() ? remoteError(RemoteText::unreadableAnswer()) : errorOf(begun);
    }
    const qint64 total = source.size();
    const qint64 size = std::max(partSize, total / mostParts + 1);
    QByteArray parts = "<CompleteMultipartUpload>";
    FileError error;
    qint64 done = 0;
    for (int number = 1; done < total && error.ok(); ++number) {
        QBuffer piece;
        piece.setData(source.read(size));
        if (piece.data().isEmpty() || !piece.open(QIODevice::ReadOnly)) {
            error = remoteError(source.errorString());
            break;
        }
        Call call;
        call.method = "PUT";
        call.object = object;
        call.query = {{"partNumber", QByteArray::number(number)}, {"uploadId", id}};
        call.source = &piece;
        call.sourceSize = piece.size();
        call.bodyHash = QCryptographicHash::hash(piece.data(), QCryptographicHash::Sha256).toHex();
        const HttpAnswer answer = send(call, [&progress, done, total](qint64 now, qint64) {
            if (progress) {
                progress(done + now, total);
            }
        });
        error = answer.ok() ? FileError{} : errorOf(answer);
        parts += "<Part><PartNumber>" + QByteArray::number(number) + "</PartNumber><ETag>"
            + QString::fromUtf8(answer.header("etag")).toHtmlEscaped().toUtf8() + "</ETag></Part>";
        done += piece.size();
    }
    if (error.ok()) {
        Call finish;
        finish.method = "POST";
        finish.object = object;
        finish.query = {{"uploadId", id}};
        finish.body = parts + "</CompleteMultipartUpload>";
        const HttpAnswer answer = send(finish);
        // An error may come with a good status here.
        if (answer.ok() && textOf(answer.body, "Code").isEmpty()) {
            return {};
        }
        error = errorOf(answer);
    }
    // What arrived of it is thrown away, also after a cancel.
    const StopRequested cancelledBy = stop();
    setStop({});
    Call abort;
    abort.method = "DELETE";
    abort.object = object;
    abort.query = {{"uploadId", id}};
    send(abort);
    setStop(cancelledBy);
    return error;
}

FileError S3Client::makeFolder(const QString& path)
{
    Object object = objectOf(path);
    if (object.key.isEmpty()) {
        return remoteError(S3Text::noBucket());
    }
    object.key += QLatin1Char('/');
    Call call;
    call.method = "PUT";
    call.object = object;
    const HttpAnswer answer = send(call);
    return answer.ok() ? FileError{} : errorOf(answer);
}

FileError S3Client::removeObject(const Object& object)
{
    Call call;
    call.method = "DELETE";
    call.object = object;
    const HttpAnswer answer = send(call);
    return answer.ok() ? FileError{} : errorOf(answer);
}

// A folder that no name is in any more would be gone; it stays until it is removed itself.
void S3Client::keepFolderOf(const Object& object)
{
    const qsizetype slash = object.key.lastIndexOf(QLatin1Char('/'), -2);
    if (slash <= 0) {
        return;
    }
    const Object folder{object.bucket, object.key.first(slash + 1)};
    const FileResult<Listing> inside = listKeys(folder, true, {}, 1);
    if (inside.ok() && inside.value->items.empty()) {
        Call call;
        call.method = "PUT";
        call.object = folder;
        send(call);
    }
}

FileError S3Client::removeFile(const QString& path)
{
    const Object object = objectOf(path);
    if (object.key.isEmpty()) {
        return remoteError(S3Text::noBucket());
    }
    const FileError error = removeObject(object);
    if (error.ok()) {
        keepFolderOf(object);
    }
    return error;
}

FileError S3Client::removeFolder(const QString& path)
{
    Object object = objectOf(path);
    if (object.key.isEmpty()) {
        return remoteError(S3Text::noBucket());
    }
    object.key += QLatin1Char('/');
    const FileResult<Listing> inside = listKeys(object, true, {}, 2);
    if (!inside.ok()) {
        return inside.error;
    }
    for (const PlaceItem& item : inside.value->items) {
        if (item.name != object.key) {
            return makeFileError(FileErrorKind::FolderNotEmpty, path);
        }
    }
    const FileError error = inside.value->items.empty() ? FileError{} : removeObject(object);
    if (error.ok()) {
        keepFolderOf(object);
    }
    return error;
}

FileError S3Client::copyObject(const Object& from, const Object& to, qint64 size)
{
    if (size > largestCopy) {
        return remoteError(S3Text::tooLargeToRename());
    }
    Call call;
    call.method = "PUT";
    call.object = to;
    call.headers = {{"x-amz-copy-source", '/' + encodedPath(from.bucket) + '/' + encodedPath(from.key)}};
    const HttpAnswer answer = send(call);
    if (!answer.ok() || !textOf(answer.body, "Code").isEmpty()) {
        return errorOf(answer);
    }
    Call check;
    check.method = "HEAD";
    check.object = to;
    const HttpAnswer there = send(check);
    if (!there.ok()) {
        return errorOf(there);
    }
    return there.header("content-length").toLongLong() == size ? FileError{} : remoteError(RemoteText::notWhole());
}

// The service cannot rename: everything is copied and looked at, and only then the old goes.
FileError S3Client::rename(const QString& from, const QString& to, bool mayReplace)
{
    const FileResult<PlaceItem> item = look(from, false);
    if (!item.ok()) {
        return item.error;
    }
    const Object source = objectOf(from);
    const Object target = objectOf(to);
    if (source.key.isEmpty() || target.key.isEmpty()) {
        return remoteError(S3Text::noBucket());
    }
    const FileResult<PlaceItem> old = look(to, false);
    if (old.ok() && (!mayReplace || old.value->isFolder())) {
        return makeFileError(FileErrorKind::AlreadyExists, to);
    }
    if (!old.ok() && old.error.kind != FileErrorKind::NotFound) {
        return old.error;
    }
    if (!item.value->isFolder()) {
        FileError error = copyObject(source, target, item.value->size);
        error = error.ok() ? removeObject(source) : error;
        if (error.ok()) {
            keepFolderOf(source);
        }
        return error;
    }
    const Object folder{source.bucket, source.key + QLatin1Char('/')};
    QStringList keys;
    QString next;
    do {
        const FileResult<Listing> listing = listKeys(folder, true, next, 1000);
        if (!listing.ok()) {
            return listing.error;
        }
        for (const PlaceItem& inside : listing.value->items) {
            const Object copy{target.bucket, target.key + QLatin1Char('/') + inside.name.mid(folder.key.size())};
            if (FileError error = copyObject({source.bucket, inside.name}, copy, inside.size); !error.ok()) {
                return error;
            }
            keys.append(inside.name);
        }
        next = listing.value->next;
    } while (!next.isEmpty());
    for (const QString& key : std::as_const(keys)) {
        if (FileError error = removeObject({source.bucket, key}); !error.ok()) {
            return error;
        }
    }
    keepFolderOf(folder);
    return {};
}

} // namespace chrono_compare::remote
