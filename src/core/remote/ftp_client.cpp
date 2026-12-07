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

#include "remote/ftp_client.h"

#include "files/text_decoder.h"
#include "files/text_encoder.h"
#include "remote/remote_address.h"
#include "remote/remote_login.h"

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// ftp_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qsizetype largestListing = qsizetype(128) * 1024 * 1024;

bool isImplicit(const Profile& profile)
{
    return profile.protocol == FtpProtocol::FtpsImplicit;
}

bool isEncrypted(const Profile& profile)
{
    return profile.protocol == FtpProtocol::FtpsExplicit || isImplicit(profile);
}

ConnectionSettings connectionOf(const Profile& profile, const GlobalSettings& global)
{
    ConnectionSettings settings = ConnectionSettings::of(profile, global);
    if (settings.port == 0) {
        settings.port = isImplicit(profile) ? 990 : 21;
    }
    if (settings.usesProxy && settings.proxyType == ProxyType::FtpUserAtHost) {
        // The proxy is spoken to as the server, and told who to go on to.
        settings.host = settings.proxyHost;
        settings.port = proxyPortOf(settings);
    }
    return settings;
}

// Puts \n for \r\n, as text has it here.
class LineEndingFilter : public QIODevice
{
public:
    explicit LineEndingFilter(QIODevice& target) : m_target(target) { open(QIODevice::WriteOnly); }

    bool finish() { return !m_hasReturn || m_target.write("\r", 1) == 1; }

protected:
    qint64 readData(char*, qint64) override { return -1; }
    qint64 writeData(const char* data, qint64 size) override
    {
        QByteArray converted;
        converted.reserve(size + 1);
        for (qint64 i = 0; i < size; ++i) {
            if (m_hasReturn && data[i] != '\n') {
                converted.append('\r');
            }
            m_hasReturn = data[i] == '\r';
            if (!m_hasReturn) {
                converted.append(data[i]);
            }
        }
        if (m_target.write(converted) != converted.size()) {
            setErrorString(m_target.errorString());
            return -1;
        }
        return size;
    }

private:
    QIODevice& m_target;
    bool m_hasReturn = false;
};

} // namespace

FtpClient::FtpClient(const ClientSetup& setup)
    : m_setup(setup)
    , m_session(connectionOf(setup.profile, setup.global))
{
}

ClientAbilities FtpClient::abilities() const
{
    ClientAbilities abilities;
    abilities.setsTimes = m_setsTimes;
    abilities.setsPermissions = m_setsPermissions;
    return abilities;
}

QByteArray FtpClient::encoded(const QString& name) const
{
    TextEncoder encoder(m_setup.profile.encoding.isEmpty() ? QStringLiteral("UTF-8") : m_setup.profile.encoding, true);
    return encoder.valid() ? encoder.encode(name, {}) + encoder.finish() : name.toUtf8();
}

QString FtpClient::decoded(const QByteArray& name) const
{
    TextDecoder decoder(m_setup.profile.encoding.isEmpty() ? QStringLiteral("UTF-8") : m_setup.profile.encoding);
    return decoder.valid() ? decoder.decode(name, true) : QString::fromUtf8(name);
}

bool FtpClient::isAscii(const QString& path) const
{
    switch (m_setup.profile.transfer) {
    case TransferType::Ascii:
        return true;
    case TransferType::Binary:
        return false;
    case TransferType::Automatic:
        break;
    }
    QString name = lastPartOf(path);
    if (name.endsWith(temporaryEnding())) {
        name.chop(temporaryEnding().size());
    }
    const qsizetype dot = name.lastIndexOf(QLatin1Char('.'));
    return dot >= 0 && m_setup.global.asciiTypes.contains(name.mid(dot + 1), Qt::CaseInsensitive);
}

QByteArray FtpClient::absolute(const QString& path) const
{
    QByteArray name = encoded(path);
    while (name.startsWith("//")) {
        name.remove(0, 1);
    }
    if (name.startsWith('/') || !m_entry.startsWith('/')) {
        return name;
    }
    return name.isEmpty() ? m_entry : (m_entry.endsWith('/') ? m_entry : m_entry + '/') + name;
}

QByteArray FtpClient::urlOf(const QString& path, bool isFolder) const
{
    QByteArray url = isImplicit(m_setup.profile) ? "ftps://" : "ftp://";
    url += m_session.settings().host.toUtf8() + ':' + QByteArray::number(m_session.settings().port) + '/';
    QByteArray whole = absolute(path);
    if (whole.startsWith('/')) {
        url += "%2F";
        whole.remove(0, 1);
    }
    if (whole.isEmpty()) {
        return url;
    }
    return url + whole.toPercentEncoding("/") + (isFolder ? "/" : "");
}

FileError FtpClient::checkName(const QString& path) const
{
    // A line break would end the command.
    const bool isBad = std::ranges::any_of(path, [](QChar character) { return character.unicode() < 0x20; });
    return isBad ? makeFileError(FileErrorKind::NotFound, path) : FileError{};
}

void FtpClient::begin(const QString& path, bool isFolder)
{
    const Profile& profile = m_setup.profile;
    m_session.begin(urlOf(path, isFolder), "ftp,ftps");
    CURL* curl = m_session.handle();
    const bool isProxied
        = m_session.settings().usesProxy && m_session.settings().proxyType == ProxyType::FtpUserAtHost;
    QString user = m_user;
    if (isProxied) {
        user = (user.isEmpty() ? QStringLiteral("anonymous") : user) + QLatin1Char('@') + profile.host;
        if (profile.port != 0) {
            user += QLatin1Char(':') + QString::number(profile.port);
        }
    }
    if (!user.isEmpty()) {
        curl_easy_setopt(curl, CURLOPT_USERNAME, user.toUtf8().constData());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, m_password.toUtf8().constData());
    } else {
        curl_easy_setopt(curl, CURLOPT_USERNAME, "anonymous");
        curl_easy_setopt(curl, CURLOPT_PASSWORD,
                         m_setup.global.anonymousEmail.isEmpty() ? "anonymous@"
                                                                 : m_setup.global.anonymousEmail.toUtf8().constData());
    }
    // One change to the whole path of a folder; where the server's paths are of another kind, none at all.
    curl_easy_setopt(curl, CURLOPT_FTP_FILEMETHOD,
                     long(absolute(path).startsWith('/') ? CURLFTPMETHOD_SINGLECWD : CURLFTPMETHOD_NOCWD));
    curl_easy_setopt(curl, CURLOPT_FTP_SKIP_PASV_IP, 1L);
    if (isEncrypted(profile)) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, long(profile.clearData ? CURLUSESSL_CONTROL : CURLUSESSL_ALL));
        curl_easy_setopt(curl, CURLOPT_FTP_SSL_CCC, long(profile.clearControl ? CURLFTPSSL_CCC_PASSIVE
                                                                             : CURLFTPSSL_CCC_NONE));
    }
    if (!profile.passive) {
        QByteArray port = "-";
        if (profile.limitsPorts) {
            port += ':' + QByteArray::number(std::min(profile.firstPort, profile.lastPort)) + '-'
                + QByteArray::number(std::max(profile.firstPort, profile.lastPort));
        }
        curl_easy_setopt(curl, CURLOPT_FTPPORT, port.constData());
    }
    if (m_features.contains("UTF8") && profile.encoding.isEmpty()) {
        m_session.addCommand("*OPTS UTF8 ON");
    }
    for (const QString& line : profile.loginCommands) {
        if (!line.trimmed().isEmpty() && checkName(line).ok()) {
            m_session.addCommand('*' + line.trimmed().toUtf8());
        }
    }
}

FtpClient::Result FtpClient::perform(const FileProgress& progress)
{
    Result result = m_session.perform(stop(), progress);
    // A refusal of the login is told apart from one of a file.
    if (!result.ok() && result.code == CURLE_LOGIN_DENIED) {
        result.error = makeFileError(FileErrorKind::PermissionDenied, {});
    }
    return result;
}

FtpClient::Result FtpClient::command(const QList<QByteArray>& commands)
{
    begin({}, true);
    curl_easy_setopt(m_session.handle(), CURLOPT_NOBODY, 1L);
    // The paths are whole, so no folder is gone to.
    curl_easy_setopt(m_session.handle(), CURLOPT_FTP_FILEMETHOD, long(CURLFTPMETHOD_NOCWD));
    for (const QByteArray& line : commands) {
        m_session.addCommand(line);
    }
    return perform();
}

FileError FtpClient::errorOf(const Result& result)
{
    if (result.ok()) {
        return {};
    }
    const bool isRefused = result.code == CURLE_QUOTE_ERROR || result.code == CURLE_REMOTE_ACCESS_DENIED
        || result.code == CURLE_UPLOAD_FAILED || result.code == CURLE_FTP_COULDNT_RETR_FILE
        || result.code == CURLE_REMOTE_FILE_NOT_FOUND;
    if (!isRefused) {
        return result.error;
    }
    if (result.response == 552 || result.response == 452) {
        return makeFileError(FileErrorKind::DiskFull, {});
    }
    const QByteArray said = result.lastLine.toLower();
    if (said.contains("no such") || said.contains("not found") || said.contains("not exist")
        || said.contains("cannot find")) {
        return makeFileError(FileErrorKind::NotFound, {});
    }
    if (said.contains("denied") || said.contains("not permitted") || said.contains("permission")) {
        return makeFileError(FileErrorKind::PermissionDenied, {});
    }
    if (said.contains("not empty")) {
        return makeFileError(FileErrorKind::FolderNotEmpty, {});
    }
    if (said.contains("exists")) {
        return makeFileError(FileErrorKind::AlreadyExists, {});
    }
    return remoteError(RemoteText::serverSaid(plainWords(result.lastLine)));
}

FileError FtpClient::connect()
{
    if (m_session.settings().usesProxy) {
        if (const std::optional<QString> password = proxyPassword(m_setup, stop())) {
            m_session.setProxyPassword(*password);
        }
    }
    const FileError error = logIn(m_setup, stop(), false, [this](const QString& user, const QString& password) {
        m_user = user;
        m_password = password;
        const Result result = command({"*FEAT"});
        if (!result.ok()) {
            return result.error;
        }
        for (const QByteArray& line : result.lines) {
            if (line.startsWith(' ')) {
                m_features.append(line.trimmed().toUpper());
            }
        }
        return FileError{};
    });
    if (!error.ok()) {
        return error;
    }
    char* entry = nullptr;
    if (curl_easy_getinfo(m_session.handle(), CURLINFO_FTP_ENTRY_PATH, &entry) == CURLE_OK && entry) {
        m_entry = entry;
    }
    const auto has = [this](const char* feature) {
        return std::ranges::any_of(m_features, [feature](const QByteArray& line) {
            return line == feature || line.startsWith(QByteArray(feature) + ' ');
        });
    };
    m_usesMlsd = m_setup.profile.usesMlsd && (has("MLSD") || has("MLST"));
    m_usesMlst = m_usesMlsd && has("MLST");
    return {};
}

FtpListingClock FtpClient::clock() const
{
    FtpListingClock clock;
    clock.usesLocalTimeZone = m_setup.profile.usesLocalTimeZone;
    clock.offset = m_setup.profile.timeOffset;
    return clock;
}

FileResult<std::vector<FtpEntry>> FtpClient::readListing(const QString& folder)
{
    const Profile& profile = m_setup.profile;
    QByteArray listing;
    for (bool usesMlsd = m_usesMlsd;; usesMlsd = false) {
        begin(folder, true);
        QByteArray request = "MLSD";
        if (!usesMlsd) {
            QByteArray flags;
            flags += profile.showsHidden ? "a" : "";
            flags += profile.longFormat ? "l" : "";
            flags += profile.completeTimes ? "T" : "";
            flags += profile.resolvesLinks ? "L" : "";
            request = flags.isEmpty() ? QByteArray("LIST") : "LIST -" + flags;
        }
        curl_easy_setopt(m_session.handle(), CURLOPT_CUSTOMREQUEST, request.constData());
        m_session.writeTo(listing, largestListing);
        const Result result = perform();
        if (result.ok()) {
            break;
        }
        // 5yz: the server does not know the command after all.
        if (usesMlsd && (result.response == 500 || result.response == 502 || result.response == 501)) {
            m_usesMlsd = false;
            m_usesMlst = false;
            continue;
        }
        return errorOf(result);
    }
    const NameDecoder decode = [this](const QByteArray& name) { return decoded(name); };
    const FtpListingClock now = clock();
    std::vector<FtpEntry> entries;
    const QList<QByteArray> lines = listing.split('\n');
    for (QByteArray line : lines) {
        if (line.endsWith('\r')) {
            line.chop(1);
        }
        std::optional<FtpEntry> entry = m_usesMlsd ? parseFacts(line, decode) : parseListLine(line, decode, now);
        if (entry) {
            entries.push_back(std::move(*entry));
        }
    }
    return entries;
}

FileResult<std::vector<PlaceItem>> FtpClient::list(const QString& folder)
{
    if (FileError error = checkName(folder); !error.ok()) {
        return error;
    }
    FileResult<std::vector<FtpEntry>> entries = readListing(folder);
    if (!entries.ok()) {
        return entries.error;
    }
    std::vector<PlaceItem> items;
    items.reserve(entries.value->size());
    for (FtpEntry& entry : *entries.value) {
        if (!entry.hasWholeTime && m_setup.profile.fetchesTimes && entry.item.type == ItemType::File) {
            fetchTime(joined(folder, entry.item.name), entry.item);
        }
        items.push_back(std::move(entry.item));
    }
    return items;
}

// The time a listing only gave the day of.
void FtpClient::fetchTime(const QString& path, PlaceItem& item)
{
    begin(path, false);
    CURL* curl = m_session.handle();
    curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(curl, CURLOPT_FILETIME, 1L);
    curl_off_t time = -1;
    if (perform().ok() && curl_easy_getinfo(curl, CURLINFO_FILETIME_T, &time) == CURLE_OK && time > 0) {
        item.modified = qint64(time) * 1000;
    }
}

FileResult<PlaceItem> FtpClient::look(const QString& path, bool followLinks)
{
    if (FileError error = checkName(path); !error.ok()) {
        return error;
    }
    if (path.isEmpty() || path == QLatin1String("/")) {
        PlaceItem root;
        root.type = ItemType::Folder;
        root.permissions = 0755;
        return root;
    }
    if (m_usesMlst) {
        const Result result = command({"MLST " + absolute(path)});
        if (result.ok()) {
            for (const QByteArray& line : result.lines) {
                if (std::optional<FtpEntry> entry
                    = parseFacts(line, [this](const QByteArray& name) { return decoded(name); })) {
                    entry->item.name = lastPartOf(path);
                    return entry->item.type == ItemType::Link && followLinks ? follow(path, entry->item)
                                                                             : FileResult<PlaceItem>(entry->item);
                }
            }
        } else if (result.code != CURLE_QUOTE_ERROR) {
            return result.error;
        } else if (result.response == 550 || result.response == 553) {
            return errorOf(result).kind == FileErrorKind::PermissionDenied ? errorOf(result)
                                                                          : makeFileError(FileErrorKind::NotFound, path);
        }
        m_usesMlst = false;
    }
    const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
    const QString folder = slash < 0 ? QString() : slash == 0 ? QStringLiteral("/") : path.first(slash);
    FileResult<std::vector<FtpEntry>> entries = readListing(folder);
    if (!entries.ok()) {
        return entries.error;
    }
    const QString name = lastPartOf(path);
    for (FtpEntry& entry : *entries.value) {
        if (entry.item.name == name) {
            if (!entry.hasWholeTime && m_setup.profile.fetchesTimes && entry.item.type == ItemType::File) {
                fetchTime(path, entry.item);
            }
            return entry.item.type == ItemType::Link && followLinks ? follow(path, entry.item)
                                                                    : FileResult<PlaceItem>(entry.item);
        }
    }
    return makeFileError(FileErrorKind::NotFound, path);
}

FileResult<PlaceItem> FtpClient::follow(const QString& path, PlaceItem link)
{
    bool isFolder = !link.name.contains(QLatin1Char('.'));
    if (m_setup.profile.links == LinkResolution::Simple) {
        begin(path, true);
        curl_easy_setopt(m_session.handle(), CURLOPT_NOBODY, 1L);
        isFolder = perform().ok();
    }
    link.type = isFolder ? ItemType::Folder : ItemType::File;
    link.linkTarget.clear();
    link.permissions = isFolder ? 0755 : 0644;
    if (!isFolder) {
        begin(path, false);
        CURL* curl = m_session.handle();
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        curl_easy_setopt(curl, CURLOPT_FILETIME, 1L);
        curl_off_t size = -1;
        curl_off_t time = -1;
        if (const Result result = perform(); !result.ok()) {
            return errorOf(result);
        }
        curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &size);
        curl_easy_getinfo(curl, CURLINFO_FILETIME_T, &time);
        link.size = std::max<qint64>(size, 0);
        link.modified = time > 0 ? qint64(time) * 1000 : link.modified;
    } else {
        link.size = 0;
    }
    return link;
}

FileError FtpClient::download(const QString& path, QFile& target, const FileProgress& progress)
{
    if (FileError error = checkName(path); !error.ok()) {
        return error;
    }
    begin(path, false);
    LineEndingFilter filter(target);
    const bool ascii = isAscii(path);
    if (ascii) {
        curl_easy_setopt(m_session.handle(), CURLOPT_TRANSFERTEXT, 1L);
        m_session.writeTo(filter);
    } else {
        m_session.writeTo(target);
    }
    const Result result = perform(progress);
    if (result.ok() && ascii && !filter.finish()) {
        return remoteError(target.errorString());
    }
    return errorOf(result);
}

FileError FtpClient::upload(const QString& path, const QString& file, const PlaceItem& item,
                            const FileProgress& progress)
{
    Q_UNUSED(item)
    if (FileError error = checkName(path); !error.ok()) {
        return error;
    }
    QFile source(file);
    if (!source.open(QIODevice::ReadOnly)) {
        return remoteError(source.errorString());
    }
    const qint64 size = source.size();
    const bool ascii = isAscii(path);
    begin(path, false);
    m_session.readFrom(source, ascii ? -1 : size);
    if (ascii) {
        curl_easy_setopt(m_session.handle(), CURLOPT_TRANSFERTEXT, 1L);
        curl_easy_setopt(m_session.handle(), CURLOPT_CRLF, 1L);
    }
    if (const Result result = perform(progress); !result.ok()) {
        return errorOf(result);
    }
    if (ascii) {
        return {}; // the server counts other line endings
    }
    begin(path, false);
    curl_easy_setopt(m_session.handle(), CURLOPT_NOBODY, 1L);
    curl_off_t there = -1;
    if (perform().ok()) {
        curl_easy_getinfo(m_session.handle(), CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &there);
    }
    if (there < 0) {
        const FileResult<PlaceItem> found = look(path, false);
        if (!found.ok()) {
            return found.error;
        }
        there = found.value->size;
    }
    return there == size ? FileError{} : remoteError(RemoteText::notWhole());
}

FileError FtpClient::makeFolder(const QString& path)
{
    const FileError error = checkName(path);
    return error.ok() ? errorOf(command({"MKD " + absolute(path)})) : error;
}

FileError FtpClient::removeFile(const QString& path)
{
    const FileError error = checkName(path);
    return error.ok() ? errorOf(command({"DELE " + absolute(path)})) : error;
}

FileError FtpClient::removeFolder(const QString& path)
{
    const FileError error = checkName(path);
    return error.ok() ? errorOf(command({"RMD " + absolute(path)})) : error;
}

FileError FtpClient::rename(const QString& from, const QString& to, bool mayReplace)
{
    Q_UNUSED(mayReplace) // RNTO does as the server likes
    for (const QString& path : {from, to}) {
        if (FileError error = checkName(path); !error.ok()) {
            return error;
        }
    }
    return errorOf(command({"RNFR " + absolute(from), "RNTO " + absolute(to)}));
}

FileError FtpClient::setModified(const QString& path, qint64 modified)
{
    if (FileError error = checkName(path); !error.ok()) {
        return error;
    }
    if (!m_setsTimes) {
        return remoteError(RemoteText::cannotSetTime());
    }
    const Result result = command({"MFMT " + toFtpTime(modified) + ' ' + absolute(path)});
    if (result.code == CURLE_QUOTE_ERROR && result.response >= 500 && result.response <= 504) {
        m_setsTimes = false;
        return remoteError(RemoteText::cannotSetTime());
    }
    return errorOf(result);
}

FileError FtpClient::setPermissions(const QString& path, quint32 permissions)
{
    if (FileError error = checkName(path); !error.ok()) {
        return error;
    }
    if (!m_setsPermissions) {
        return remoteError(RemoteText::cannotSetPermissions());
    }
    const Result result
        = command({"SITE CHMOD " + QByteArray::number(permissions & 0777, 8) + ' ' + absolute(path)});
    if (result.code == CURLE_QUOTE_ERROR && result.response >= 500 && result.response <= 504) {
        m_setsPermissions = false;
        return remoteError(RemoteText::cannotSetPermissions());
    }
    return errorOf(result);
}

} // namespace chrono_compare::remote
