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

#include "remote/svn_client.h"

#include "places/staging.h"
#include "remote/curl_session.h"
#include "remote/remote_address.h"
#include "remote/remote_login.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QXmlStreamReader>

#include <mutex>

// --- Version ------------------------------------------------------------
// svn_client.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qsizetype largestOutput = qsizetype(256) * 1024 * 1024;
constexpr int pollTime = 100; // milliseconds
constexpr int startTime = 10'000;
constexpr int killTime = 3000;

class SvnText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::SvnClient)

public:
    static QString unknownHost()
    {
        return tr("The host key of this server is not known, or has changed. Connect to it once with ssh in a terminal, where "
                  "its key can be checked, and try again.");
    }
    static QString keyOnly()
    {
        return tr("The server refused the login. svn+ssh logs in with a key only: the key file of the global settings, one of "
                  "the SSH agent, or a standard key. A password is not used.");
    }
    static QString notInstalled()
    {
        return tr("Subversion is not installed. Install the package \"subversion\" to use Subversion servers.");
    }
    static QString noChanges()
    {
        return tr("The program \"svnmucc\" is not installed, so the server can only be read.");
    }
    static QString message() { return tr("Changed with Chrono Compare"); }
    static QString fixed() { return tr("An older revision cannot be changed."); }
};

PlaceItem itemOf(const QString& name, bool isFolder)
{
    PlaceItem item;
    item.name = name;
    item.type = isFolder ? ItemType::Folder : ItemType::File;
    item.permissions = isFolder ? 0755 : 0644;
    return item;
}

qint64 timeOf(const QString& text)
{
    // "2026-11-25T10:11:12.123456Z"
    const QDateTime time = QDateTime::fromString(text.left(19) + QLatin1Char('Z'), Qt::ISODate);
    return time.isValid() ? time.toMSecsSinceEpoch() + text.mid(20, 3).toInt() : 0;
}

QString firstError(const QByteArray& text)
{
    const QList<QByteArray> lines = text.split('\n');
    for (const QByteArray& line : lines) {
        if (line.contains("E1") || line.contains("E2")) {
            return plainWords(line);
        }
    }
    return plainWords(text);
}


// What a running program wrote, read while it runs, as a full pipe would hold it.
void addOutput(QByteArray& text, const QByteArray& more)
{
    if (text.size() + more.size() <= largestOutput) {
        text += more;
    }
}

// One entry of the files Subversion keeps its own in.
QByteArray keyed(const QByteArray& key, const QByteArray& value)
{
    return "K " + QByteArray::number(key.size()) + '\n' + key + "\nV " + QByteArray::number(value.size()) + '\n' + value
        + '\n';
}

} // namespace

FileError SvnClient::errorOf(const QByteArray& text)
{
    if (text.contains("Host key verification failed")) {
        return remoteError(SvnText::unknownHost());
    }
    if (text.contains("Permission denied (")) {
        return remoteError(SvnText::keyOnly());
    }
    if (text.contains("E170001") || text.contains("E215004") || text.contains("E170013: Unable to authenticate")) {
        return makeFileError(FileErrorKind::PermissionDenied, {});
    }
    if (text.contains("E200009") || text.contains("E160013") || text.contains("E170000") || text.contains("W160013")
        || text.contains("W170000") || text.contains("E160005")) {
        return makeFileError(FileErrorKind::NotFound, {});
    }
    if (text.contains("E160020") || text.contains("E160024")) {
        return makeFileError(FileErrorKind::AlreadyExists, {});
    }
    return remoteError(RemoteText::serverSaid(firstError(text)));
}

SvnClient::SvnClient(const ClientSetup& setup) : m_setup(setup)
{
    QUrl url(setup.profile.url);
    if (m_setup.profile.user.isEmpty()) {
        m_setup.profile.user = url.userName();
    }
    // With ssh the name is part of the address; otherwise it is said on its own.
    if (url.scheme() != QLatin1String("svn+ssh")) {
        url.setUserInfo(QString());
    } else {
        url.setPassword(QString());
    }
    m_base = QString::fromLatin1(url.toEncoded());
    while (m_base.endsWith(QLatin1Char('/'))) {
        m_base.chop(1);
    }
}

SvnClient::~SvnClient() = default;

ClientAbilities SvnClient::abilities() const
{
    ClientAbilities abilities;
    abilities.uploadsWhole = true;
    abilities.setsTimes = false;
    abilities.setsPermissions = false;
    return abilities;
}

namespace {

// The names with an @ that the servers have, so that they are not taken for revisions.
class ListedNames
{
public:
    static ListedNames& instance()
    {
        static ListedNames names;
        return names;
    }

    void insert(const QString& base, const QString& path)
    {
        const std::lock_guard lock(m_mutex);
        m_names.insert(base + keyOf(path));
    }
    bool contains(const QString& base, const QString& path) const
    {
        const std::lock_guard lock(m_mutex);
        return m_names.contains(base + keyOf(path));
    }

private:
    static QString keyOf(const QString& path) { return path.startsWith(QLatin1Char('/')) ? path : QLatin1Char('/') + path; }

    mutable std::mutex m_mutex;
    QSet<QString> m_names;
};

} // namespace

SvnClient::RevisionPath SvnClient::takeRevision(const QString& path, const std::function<bool(const QString&)>& isName)
{
    static const QRegularExpression revision(QStringLiteral("@(\\d+)(?=/|$)"));
    for (QRegularExpressionMatchIterator it = revision.globalMatch(path); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        if (!isName(path.left(match.capturedEnd()))) {
            return {path.left(match.capturedStart()) + path.mid(match.capturedEnd()), match.captured(1)};
        }
    }
    return {path, {}};
}

SvnClient::Place SvnClient::placeOf(const QString& path) const
{
    RevisionPath taken
        = takeRevision(path, [this](const QString& name) { return ListedNames::instance().contains(m_base, name); });
    QString inside = std::move(taken.path);
    QString wanted = taken.revision.isEmpty() ? m_setup.profile.revision.trimmed() : taken.revision;
    while (inside.startsWith(QLatin1Char('/'))) {
        inside.remove(0, 1);
    }
    Place place;
    place.url = m_base;
    if (!inside.isEmpty()) {
        place.url += QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(inside, "/"));
    }
    const bool isNumber = !wanted.isEmpty() && wanted.toLongLong() > 0;
    place.isFixed = isNumber;
    // An @ at the end keeps one in the name from being taken for a revision.
    place.url += QLatin1Char('@') + (isNumber ? wanted : QString());
    return place;
}

QString SvnClient::writeFiles()
{
    if (m_settings) {
        return m_settings->path();
    }
    m_settings = std::make_unique<QTemporaryDir>(places::makeStagingFolder()->path() + QLatin1String("-svn-XXXXXX"));
    if (!m_settings->isValid()) {
        return {};
    }
    QSaveFile servers(m_settings->filePath(QStringLiteral("servers")));
    if (servers.open(QIODevice::WriteOnly)) {
        servers.write("[global]\nstore-passwords = no\nstore-auth-creds = yes\nhttp-timeout = "
                      + QByteArray::number(m_setup.profile.readTimeout) + '\n');
        if (const QByteArray certificates = systemCertificatesFile(); !certificates.isEmpty()) {
            servers.write("ssl-authority-files = " + certificates + '\n');
        }
        servers.commit();
    }
    QSaveFile config(m_settings->filePath(QStringLiteral("config")));
    if (config.open(QIODevice::WriteOnly)) {
        QByteArray ssh = "ssh -o BatchMode=yes -o ConnectTimeout=30";
        if (const QString key = m_setup.global.sshKeyFile; !key.isEmpty()) {
            QString quoted = key;
            quoted.replace(QLatin1Char('\\'), QLatin1String("\\\\")).replace(QLatin1Char('"'), QLatin1String("\\\""));
            ssh += " -i \"" + QFile::encodeName(quoted) + '"';
        }
        config.write("[auth]\npassword-stores =\nstore-passwords = no\n[tunnels]\nssh = " + ssh + '\n');
        config.commit();
    }
    return m_settings->path();
}

SvnClient::Output SvnClient::run(const QString& program, const QStringList& arguments, QFile* target,
                                 const FileProgress& progress)
{
    Output output;
    const QString path = QStandardPaths::findExecutable(program);
    if (path.isEmpty()) {
        output.error = remoteError(program == QLatin1String("svn") ? SvnText::notInstalled() : SvnText::noChanges());
        return output;
    }
    const QString settings = writeFiles();
    if (settings.isEmpty()) {
        output.error = remoteError(SvnText::notInstalled());
        return output;
    }
    QStringList all = arguments;
    all << QStringLiteral("--config-option")
        << QStringLiteral("servers:global:http-timeout=%1").arg(m_setup.profile.readTimeout);
    all << QStringLiteral("--non-interactive") << QStringLiteral("--config-dir") << settings;
    const bool hasLogin = !m_user.isEmpty();
    if (hasLogin) {
        // A certificate that is trusted is kept in the folder; the password is not.
        all << QStringLiteral("--no-auth-cache") << QStringLiteral("--username") << m_user
            << QStringLiteral("--password-from-stdin");
    }
    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C.UTF-8"));
    environment.remove(QStringLiteral("SVN_SSH"));
    process.setProcessEnvironment(environment);
    process.setProgram(path);
    process.setArguments(all);
    process.start();
    if (!process.waitForStarted(startTime)) {
        output.error = remoteError(process.errorString());
        return output;
    }
    if (hasLogin) {
        process.write(m_password.toUtf8() + '\n');
    }
    process.closeWriteChannel();
    // While it sends a change it says nothing until the server has taken all of it, however long that lasts.
    const bool isSilent = program == QLatin1String("svnmucc");
    QByteArray errors;
    qint64 bytes = 0;
    int silence = 0;
    const auto take = [&] {
        const QByteArray text = process.readAllStandardOutput();
        const QByteArray said = process.readAllStandardError();
        silence = text.isEmpty() && said.isEmpty() ? silence + pollTime : 0;
        addOutput(errors, said);
        bytes += text.size();
        if (!target) {
            addOutput(output.text, text);
        } else if (target->write(text) != text.size()) {
            return remoteError(target->errorString());
        }
        if (progress && !text.isEmpty()) {
            progress(bytes, 0);
        }
        return FileError{};
    };
    while (process.state() != QProcess::NotRunning) {
        process.waitForReadyRead(pollTime);
        FileError error = take();
        if (shouldStop(stop())) {
            error = cancelled();
        } else if (!isSilent && silence > m_setup.profile.readTimeout * 1000) {
            error = remoteError(RemoteText::noAnswer(QUrl(m_base).host()));
        }
        if (!error.ok()) {
            process.terminate();
            if (!process.waitForFinished(killTime)) {
                process.kill();
                process.waitForFinished(killTime);
            }
            output.error = error;
            return output;
        }
    }
    if (FileError error = take(); !error.ok()) {
        output.error = error;
        return output;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        output.error = errorOf(errors);
    }
    return output;
}

// The certificate of a server the system does not know: asked about as everywhere, and then written where Subversion
// looks, so that it takes this one and no other.
FileError SvnClient::trustCertificate()
{
    const QUrl url(m_base);
    const int port = url.port(443);
    ConnectionSettings settings = ConnectionSettings::of(m_setup.profile, m_setup.global);
    settings.host = url.host();
    settings.port = port;
    CurlSession session(settings);
    session.begin("https://" + url.host().toUtf8() + ':' + QByteArray::number(port) + '/', "https");
    curl_easy_setopt(session.handle(), CURLOPT_CONNECT_ONLY, 1L);
    if (const CurlSession::Result result = session.perform(stop()); !result.ok()) {
        return result.error;
    }
    const QString folder = writeFiles() + QLatin1String("/auth/svn.ssl.server");
    const QByteArray realm
        = "https://" + url.host().toUtf8() + ':' + QByteArray::number(port);
    QDir().mkpath(folder);
    QSaveFile file(folder + QLatin1Char('/')
                   + QString::fromLatin1(QCryptographicHash::hash(realm, QCryptographicHash::Md5).toHex()));
    if (!file.open(QIODevice::WriteOnly)) {
        return remoteError(file.errorString());
    }
    // All that may be wrong with it: unknown, another name, out of its time.
    file.write(keyed("ascii_cert", session.tls().lastCertificate().toBase64()) + keyed("failures", "1073741839")
               + keyed("svn:realmstring", realm) + "END\n");
    return file.commit() ? FileError{} : remoteError(file.errorString());
}

FileError SvnClient::connect()
{
    if (QStandardPaths::findExecutable(QStringLiteral("svn")).isEmpty()) {
        return remoteError(SvnText::notInstalled());
    }
    if (QUrl(m_base).scheme() == QLatin1String("https")) {
        if (FileError error = trustCertificate(); !error.ok()) {
            return error;
        }
    }
    const auto attempt = [this](const QString& user, const QString& password) {
        m_user = user;
        m_password = password;
        FileError error = svn({QStringLiteral("info"), QStringLiteral("--xml"), placeOf({}).url}).error;
        // The address may be that of a server with several repositories.
        if (error.kind == FileErrorKind::NotFound || error.reason.contains(QLatin1String("E210005"))) {
            return FileError{};
        }
        return error;
    };
    // With ssh the keys log in, without a word to us.
    if (QUrl(m_base).scheme() == QLatin1String("svn+ssh")) {
        return attempt({}, {});
    }
    return logIn(m_setup, stop(), false, attempt);
}

FileResult<std::vector<PlaceItem>> SvnClient::parseList(const QByteArray& xml)
{
    std::vector<PlaceItem> items;
    QXmlStreamReader reader(xml);
    PlaceItem item;
    while (!reader.atEnd()) {
        reader.readNext();
        const QStringView name = reader.name();
        if (reader.isStartElement()) {
            if (name == QLatin1String("entry")) {
                item = itemOf({}, reader.attributes().value(QLatin1String("kind")) == QLatin1String("dir"));
            } else if (name == QLatin1String("name")) {
                item.name = reader.readElementText();
            } else if (name == QLatin1String("size")) {
                item.size = reader.readElementText().toLongLong();
            } else if (name == QLatin1String("author")) {
                item.owner = reader.readElementText();
            } else if (name == QLatin1String("date")) {
                item.modified = timeOf(reader.readElementText());
            }
        } else if (reader.isEndElement() && name == QLatin1String("entry") && isSafeName(item.name)) {
            items.push_back(item);
        }
    }
    if (reader.hasError()) {
        return remoteError(RemoteText::unreadableAnswer());
    }
    return items;
}

FileResult<std::vector<PlaceItem>> SvnClient::list(const QString& folder)
{
    const Output output
        = svn({QStringLiteral("list"), QStringLiteral("--xml"), placeOf(folder).url});
    if (!output.error.ok()) {
        return output.error;
    }
    FileResult<std::vector<PlaceItem>> items = parseList(output.text);
    if (items.ok()) {
        for (const PlaceItem& item : *items.value) {
            if (item.name.contains(QLatin1Char('@'))) {
                ListedNames::instance().insert(m_base, folder + (folder.endsWith(QLatin1Char('/')) ? "" : "/") + item.name);
            }
        }
    }
    return items;
}

FileResult<PlaceItem> SvnClient::look(const QString& path, bool followLinks)
{
    Q_UNUSED(followLinks)
    const Output output = svn({QStringLiteral("info"), QStringLiteral("--xml"), placeOf(path).url});
    if (!output.error.ok()) {
        return output.error;
    }
    QXmlStreamReader reader(output.text);
    PlaceItem item;
    while (!reader.atEnd()) {
        if (reader.readNext() == QXmlStreamReader::StartElement) {
            if (reader.name() == QLatin1String("entry")) {
                item = itemOf(lastPartOf(path),
                              reader.attributes().value(QLatin1String("kind")) == QLatin1String("dir"));
            } else if (reader.name() == QLatin1String("author")) {
                item.owner = reader.readElementText();
            } else if (reader.name() == QLatin1String("date")) {
                item.modified = timeOf(reader.readElementText());
            }
        }
    }
    if (reader.hasError()) {
        return remoteError(RemoteText::unreadableAnswer());
    }
    if (item.isFolder()) {
        return item;
    }
    // Only a listing tells the size.
    const FileResult<std::vector<PlaceItem>> listed = list(path);
    if (!listed.ok()) {
        return listed.error;
    }
    if (!listed.value->empty()) {
        item.size = listed.value->front().size;
    }
    return item;
}

FileError SvnClient::download(const QString& path, QFile& target, const FileProgress& progress)
{
    return run(QStringLiteral("svn"), {QStringLiteral("cat"), QStringLiteral("--ignore-keywords"), placeOf(path).url},
               &target, progress)
        .error;
}

FileError SvnClient::change(const QStringList& actions)
{
    if (QStandardPaths::findExecutable(QStringLiteral("svnmucc")).isEmpty()) {
        return remoteError(SvnText::noChanges());
    }
    const QString message
        = m_setup.profile.message.isEmpty() ? SvnText::message() : m_setup.profile.message;
    return run(QStringLiteral("svnmucc"), QStringList{QStringLiteral("-m"), message} + actions).error;
}

FileError SvnClient::upload(const QString& path, const QString& file, const PlaceItem& item,
                            const FileProgress& progress)
{
    Q_UNUSED(item)
    Q_UNUSED(progress)
    const Place place = placeOf(path);
    if (place.isFixed) {
        return remoteError(SvnText::fixed());
    }
    if (FileError error = change({QStringLiteral("put"), QDir::cleanPath(file), place.url.chopped(1)}); !error.ok()) {
        return error;
    }
    const FileResult<PlaceItem> there = look(path, false);
    if (!there.ok()) {
        return there.error;
    }
    return there.value->size == QFile(file).size() ? FileError{} : remoteError(RemoteText::notWhole());
}

FileError SvnClient::makeFolder(const QString& path)
{
    const Place place = placeOf(path);
    return place.isFixed ? remoteError(SvnText::fixed()) : change({QStringLiteral("mkdir"), place.url.chopped(1)});
}

FileError SvnClient::removeFile(const QString& path)
{
    const Place place = placeOf(path);
    return place.isFixed ? remoteError(SvnText::fixed()) : change({QStringLiteral("rm"), place.url.chopped(1)});
}

FileError SvnClient::removeFolder(const QString& path)
{
    const FileResult<std::vector<PlaceItem>> items = list(path);
    if (!items.ok()) {
        return items.error;
    }
    return items.value->empty() ? removeFile(path) : makeFileError(FileErrorKind::FolderNotEmpty, path);
}

FileError SvnClient::rename(const QString& from, const QString& to, bool mayReplace)
{
    const Place source = placeOf(from);
    const Place target = placeOf(to);
    if (source.isFixed || target.isFixed) {
        return remoteError(SvnText::fixed());
    }
    QStringList actions;
    if (mayReplace && look(to, false).ok()) {
        actions << QStringLiteral("rm") << target.url.chopped(1);
    }
    // All of it is one revision.
    actions << QStringLiteral("mv") << source.url.chopped(1) << target.url.chopped(1);
    return change(actions);
}

} // namespace chrono_compare::remote
