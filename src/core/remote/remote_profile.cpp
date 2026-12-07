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

#include "remote/remote_profile.h"

#include "remote/remote_address.h"

#include <QCoreApplication>
#include <QJsonArray>

#include <algorithm>
#include <mutex>
#include <utility>

// --- Version ------------------------------------------------------------
// remote_profile.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Whether a path lies on an FTP server
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

class ProfileText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::remote::Profile)

public:
    static QString unknown(const QString& name) { return tr("There is no profile with the name \"%1\".").arg(name); }
    static QString badAddress() { return tr("The address of the server is not written right."); }
};

// One description of every setting, for reading and writing.
template <typename Visitor, typename AnyProfile>
void visit(AnyProfile& profile, Visitor& visitor)
{
    visitor.choice("type", profile.type, serviceTypeCount);
    visitor.text("name", profile.name);
    visitor.text("description", profile.description);
    visitor.choice("protocol", profile.protocol, 4);
    visitor.text("host", profile.host);
    visitor.number("port", profile.port, 0, 65535);
    visitor.text("user", profile.user);
    visitor.flag("save-password", profile.savePassword);
    visitor.text("encoding", profile.encoding);
    visitor.flag("local-time-zone", profile.usesLocalTimeZone);
    visitor.number("time-offset", profile.timeOffset, -14 * 60, 14 * 60);
    visitor.list("login-commands", profile.loginCommands);
    visitor.number("connections", profile.connections, 1, 10);
    visitor.number("read-timeout", profile.readTimeout, 5, 3600);
    visitor.flag("passive", profile.passive);
    visitor.flag("limits-ports", profile.limitsPorts);
    visitor.number("first-port", profile.firstPort, 1, 65535);
    visitor.number("last-port", profile.lastPort, 1, 65535);
    visitor.flag("clear-control", profile.clearControl);
    visitor.flag("clear-data", profile.clearData);
    visitor.choice("oldest-tls", profile.oldestTls, 5);
    visitor.choice("newest-tls", profile.newestTls, 5);
    visitor.flag("uses-proxy", profile.usesProxy);
    visitor.choice("proxy-type", profile.proxyType, 4);
    visitor.text("proxy-host", profile.proxyHost);
    visitor.number("proxy-port", profile.proxyPort, 0, 65535);
    visitor.text("proxy-user", profile.proxyUser);
    visitor.choice("links", profile.links, 2);
    visitor.flag("mlsd", profile.usesMlsd);
    visitor.flag("shows-hidden", profile.showsHidden);
    visitor.flag("long-format", profile.longFormat);
    visitor.flag("complete-times", profile.completeTimes);
    visitor.flag("resolves-links", profile.resolvesLinks);
    visitor.flag("fetches-times", profile.fetchesTimes);
    visitor.choice("transfer", profile.transfer, 3);
    visitor.flag("copies-times", profile.copiesTimes);
    visitor.flag("copies-permissions", profile.copiesPermissions);
    visitor.number("download-limit", profile.downloadLimit, 0, 10'000'000);
    visitor.number("upload-limit", profile.uploadLimit, 0, 10'000'000);
    visitor.flag("default-server", profile.defaultServer);
    visitor.flag("default-connection", profile.defaultConnection);
    visitor.flag("default-proxy", profile.defaultProxy);
    visitor.flag("default-listing", profile.defaultListing);
    visitor.flag("default-transfer", profile.defaultTransfer);
    visitor.choice("s3-authentication", profile.s3Authentication, 3);
    visitor.text("access-key", profile.accessKey);
    visitor.text("credentials-file", profile.credentialsFile);
    visitor.text("credentials-profile", profile.credentialsProfile);
    visitor.text("bucket", profile.bucket);
    visitor.text("endpoint", profile.endpoint);
    visitor.text("region", profile.region);
    visitor.text("url", profile.url);
    visitor.text("revision", profile.revision);
    visitor.text("message", profile.message);
}

struct Writer
{
    QJsonObject json;

    void text(const char* key, const QString& value) { json.insert(QLatin1String(key), value); }
    void flag(const char* key, bool value) { json.insert(QLatin1String(key), value); }
    void number(const char* key, int value, int, int) { json.insert(QLatin1String(key), value); }
    void list(const char* key, const QStringList& value)
    {
        json.insert(QLatin1String(key), QJsonArray::fromStringList(value));
    }
    template <typename Choice>
    void choice(const char* key, Choice value, int)
    {
        json.insert(QLatin1String(key), int(value));
    }
};

struct Reader
{
    QJsonObject json;

    void text(const char* key, QString& value) const { value = json.value(QLatin1String(key)).toString(value); }
    void flag(const char* key, bool& value) const { value = json.value(QLatin1String(key)).toBool(value); }
    void number(const char* key, int& value, int least, int most) const
    {
        value = std::clamp(json.value(QLatin1String(key)).toInt(value), least, most);
    }
    void list(const char* key, QStringList& value) const
    {
        const QJsonValue found = json.value(QLatin1String(key));
        if (!found.isArray()) {
            return;
        }
        value.clear();
        const QJsonArray items = found.toArray();
        for (const QJsonValue& item : items) {
            value.append(item.toString());
        }
    }
    template <typename Choice>
    void choice(const char* key, Choice& value, int count) const
    {
        const int number = json.value(QLatin1String(key)).toInt(int(value));
        if (number >= 0 && number < count) {
            value = Choice(number);
        }
    }
};

struct Current
{
    std::mutex mutex;
    std::shared_ptr<const ProfileSet> set = std::make_shared<const ProfileSet>();
};

Current& currentSet()
{
    static Current current;
    return current;
}

void takeServer(Profile& to, const Profile& from)
{
    to.encoding = from.encoding;
    to.usesLocalTimeZone = from.usesLocalTimeZone;
    to.timeOffset = from.timeOffset;
    to.loginCommands = from.loginCommands;
}

void takeConnection(Profile& to, const Profile& from)
{
    to.connections = from.connections;
    to.readTimeout = from.readTimeout;
    to.passive = from.passive;
    to.limitsPorts = from.limitsPorts;
    to.firstPort = from.firstPort;
    to.lastPort = from.lastPort;
    to.clearControl = from.clearControl;
    to.clearData = from.clearData;
    to.oldestTls = from.oldestTls;
    to.newestTls = from.newestTls;
}

void takeProxy(Profile& to, const Profile& from)
{
    to.usesProxy = from.usesProxy;
    to.proxyType = from.proxyType;
    to.proxyHost = from.proxyHost;
    to.proxyPort = from.proxyPort;
    to.proxyUser = from.proxyUser;
}

void takeListing(Profile& to, const Profile& from)
{
    to.links = from.links;
    to.usesMlsd = from.usesMlsd;
    to.showsHidden = from.showsHidden;
    to.longFormat = from.longFormat;
    to.completeTimes = from.completeTimes;
    to.resolvesLinks = from.resolvesLinks;
    to.fetchesTimes = from.fetchesTimes;
}

void takeTransfer(Profile& to, const Profile& from)
{
    to.transfer = from.transfer;
    to.copiesTimes = from.copiesTimes;
    to.copiesPermissions = from.copiesPermissions;
    to.downloadLimit = from.downloadLimit;
    to.uploadLimit = from.uploadLimit;
}

Profile withDefaults(Profile profile, const Profile& defaults)
{
    if (profile.defaultServer) {
        takeServer(profile, defaults);
    }
    if (profile.defaultConnection) {
        takeConnection(profile, defaults);
    }
    if (profile.defaultProxy) {
        takeProxy(profile, defaults);
    }
    if (profile.defaultListing) {
        takeListing(profile, defaults);
    }
    if (profile.defaultTransfer) {
        takeTransfer(profile, defaults);
    }
    return profile;
}

} // namespace

QJsonObject toJson(const Profile& profile)
{
    Writer writer;
    visit(profile, writer);
    return writer.json;
}

Profile profileFromJson(const QJsonObject& json)
{
    Profile profile;
    Reader reader{json};
    visit(profile, reader);
    return profile;
}

QStringList usualAsciiTypes()
{
    return QStringLiteral("asp bat c cfg cgi conf cpp css csv h htm html ini java js log md pas php pl py sh sql txt xml")
        .split(QLatin1Char(' '));
}

const Profile* ProfileSet::find(const QString& name) const
{
    const auto found = std::ranges::find_if(profiles, [&name](const Profile& profile) {
        return profile.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    return found == profiles.end() ? nullptr : &*found;
}

std::shared_ptr<const ProfileSet> ProfileSet::current()
{
    const std::lock_guard lock(currentSet().mutex);
    return currentSet().set;
}

void ProfileSet::setCurrent(ProfileSet set)
{
    auto next = std::make_shared<const ProfileSet>(std::move(set));
    const std::lock_guard lock(currentSet().mutex);
    currentSet().set = std::move(next);
}

QJsonObject ProfileSet::toJson() const
{
    QJsonArray all;
    for (const Profile& profile : profiles) {
        all.append(remote::toJson(profile));
    }
    return {{QStringLiteral("default"), remote::toJson(defaults)},
            {QStringLiteral("global"),
             QJsonObject{{QStringLiteral("anonymous-email"), global.anonymousEmail},
                         {QStringLiteral("ssh-key-file"), global.sshKeyFile},
                         {QStringLiteral("tls-certificate-file"), global.tlsCertificateFile},
                         {QStringLiteral("ascii-types"), QJsonArray::fromStringList(global.asciiTypes)}}},
            {QStringLiteral("profiles"), all}};
}

ProfileSet ProfileSet::fromJson(const QJsonObject& json)
{
    ProfileSet set;
    set.defaults = profileFromJson(json.value(QLatin1String("default")).toObject());
    set.defaults.type = ServiceType::Ftp;
    const QJsonObject global = json.value(QLatin1String("global")).toObject();
    set.global.anonymousEmail = global.value(QLatin1String("anonymous-email")).toString();
    set.global.sshKeyFile = global.value(QLatin1String("ssh-key-file")).toString();
    set.global.tlsCertificateFile = global.value(QLatin1String("tls-certificate-file")).toString();
    set.global.asciiTypes = usualAsciiTypes();
    if (const QJsonValue types = global.value(QLatin1String("ascii-types")); types.isArray()) {
        set.global.asciiTypes.clear();
        const QJsonArray items = types.toArray();
        for (const QJsonValue& item : items) {
            set.global.asciiTypes.append(item.toString());
        }
    }
    const QJsonArray all = json.value(QLatin1String("profiles")).toArray();
    for (const QJsonValue& item : all) {
        const Profile profile = profileFromJson(item.toObject());
        if (isUsableProfileName(profile.name) && set.find(profile.name) == nullptr) {
            set.profiles.append(profile);
        }
    }
    return set;
}

ResolvedProfile profileOfContainer(const QString& container)
{
    const std::shared_ptr<const ProfileSet> set = ProfileSet::current();
    ResolvedProfile result;
    result.global = set->global;
    const std::optional<RemotePath> path = splitRemotePath(container);
    if (path && path->scheme == QLatin1String("profile")) {
        const QString name = path->container.mid(path->container.indexOf(QLatin1Char(':')) + 1);
        if (const Profile* profile = set->find(name)) {
            result.profile
                = profile->type == ServiceType::Ftp ? withDefaults(*profile, set->defaults) : *profile;
        } else {
            result.problem = ProfileText::unknown(name);
        }
        return result;
    }
    const std::optional<RemoteHost> host = remoteHostOf(container);
    if (!host) {
        result.problem = ProfileText::badAddress();
        return result;
    }
    Profile profile;
    if (host->scheme.startsWith(QLatin1String("svn"))) {
        profile.type = ServiceType::Subversion;
        profile.user = host->user;
        profile.url = host->scheme.startsWith(QLatin1String("svn+http")) ? container.mid(4) : container;
        result.profile = profile;
        return result;
    }
    profile = set->defaults;
    profile.type = ServiceType::Ftp;
    profile.host = host->host;
    profile.port = host->port;
    profile.user = host->user;
    profile.savePassword = false;
    profile.protocol = host->scheme == QLatin1String("sftp") ? FtpProtocol::Sftp
        : host->scheme == QLatin1String("ftps")
        ? (host->port == 990 ? FtpProtocol::FtpsImplicit : FtpProtocol::FtpsExplicit)
        : FtpProtocol::Ftp;
    result.profile = profile;
    return result;
}

bool isFtpPlace(const QString& path)
{
    const std::optional<RemotePath> remote = splitRemotePath(path);
    if (!remote) {
        return false;
    }
    const ResolvedProfile resolved = profileOfContainer(remote->container);
    return resolved.profile && resolved.profile->type == ServiceType::Ftp
        && resolved.profile->protocol != FtpProtocol::Sftp;
}

bool isUsableProfileName(const QString& name)
{
    return !name.trimmed().isEmpty() && name == name.trimmed() && !name.contains(QLatin1Char('/'))
        && !name.contains(QLatin1Char('?')) && !name.startsWith(QLatin1Char('<'));
}

} // namespace chrono_compare::remote
