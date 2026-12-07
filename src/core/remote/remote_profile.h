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

#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include <memory>
#include <optional>

// --- Version ------------------------------------------------------------
// remote_profile.h 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Whether a path lies on an FTP server
// v0.2.32: Initial release

namespace chrono_compare::remote {

enum class ServiceType : quint8 { Ftp, AmazonS3, Dropbox, OneDrive, Subversion, WebDav };
inline constexpr int serviceTypeCount = 6;

enum class FtpProtocol : quint8 { Ftp, FtpsExplicit, FtpsImplicit, Sftp };
enum class ProxyType : quint8 { Http, Socks4, Socks5, FtpUserAtHost };
enum class LinkResolution : quint8 { Fast, Simple };
enum class TransferType : quint8 { Automatic, Ascii, Binary };
enum class TlsVersion : quint8 { Any, Tls10, Tls11, Tls12, Tls13 };
enum class S3Authentication : quint8 { Saved, CredentialsFile, Environment };

// The settings of one service. Passwords, keys and tokens are never in it.
struct Profile
{
    ServiceType type = ServiceType::Ftp;
    QString name;
    QString description;

    // Login
    FtpProtocol protocol = FtpProtocol::Ftp;
    QString host;
    int port = 0; // 0: the usual one of the protocol
    QString user; // also of WebDAV and Subversion
    bool savePassword = false; // in the password store of the desktop

    // Server
    QString encoding; // of names; empty: UTF-8
    bool usesLocalTimeZone = false;
    int timeOffset = 0; // of the server's listings, in minutes from UTC
    QStringList loginCommands;

    // Connection
    int connections = 2;
    int readTimeout = 60; // seconds
    bool passive = true;
    bool limitsPorts = false;
    int firstPort = 50000;
    int lastPort = 50100;
    bool clearControl = false;
    bool clearData = false;
    TlsVersion oldestTls = TlsVersion::Any;
    TlsVersion newestTls = TlsVersion::Any;

    // Proxy
    bool usesProxy = false;
    ProxyType proxyType = ProxyType::Http;
    QString proxyHost;
    int proxyPort = 0;
    QString proxyUser;

    // Listing
    LinkResolution links = LinkResolution::Fast;
    bool usesMlsd = true;
    bool showsHidden = true;
    bool longFormat = false;
    bool completeTimes = false;
    bool resolvesLinks = false;
    bool fetchesTimes = false;

    // Transfer
    TransferType transfer = TransferType::Binary;
    bool copiesTimes = true;
    bool copiesPermissions = true;
    int downloadLimit = 0; // kilobits per second; 0: none
    int uploadLimit = 0;

    // Which pages of an FTP profile are those of the <default> profile.
    bool defaultServer = true;
    bool defaultConnection = true;
    bool defaultProxy = true;
    bool defaultListing = true;
    bool defaultTransfer = true;

    // Amazon S3 and compatible services
    S3Authentication s3Authentication = S3Authentication::Saved;
    QString accessKey;
    QString credentialsFile;
    QString credentialsProfile;
    QString bucket;
    QString endpoint; // empty: Amazon
    QString region; // empty: us-east-1

    // WebDAV and Subversion
    QString url;
    QString revision; // empty: the newest, which can be changed
    QString message; // of what is changed in Subversion; empty: the program's own

    bool operator==(const Profile& other) const = default;
};

QJsonObject toJson(const Profile& profile);
Profile profileFromJson(const QJsonObject& json);

// What all FTP profiles share.
struct GlobalSettings
{
    QString anonymousEmail;
    QString sshKeyFile;
    QString tlsCertificateFile; // with its key, as PEM
    QStringList asciiTypes; // endings, without the dot

    bool operator==(const GlobalSettings& other) const = default;
};

QStringList usualAsciiTypes();

// All profiles; a set in use is never changed, only replaced by another.
struct ProfileSet
{
    Profile defaults; // the <default> FTP profile
    GlobalSettings global;
    QList<Profile> profiles;

    const Profile* find(const QString& name) const;

    static std::shared_ptr<const ProfileSet> current();
    static void setCurrent(ProfileSet set);

    QJsonObject toJson() const;
    static ProfileSet fromJson(const QJsonObject& json);
};

// The profile of a container, such as ftp://me@host or profile:Name, with the pages of the <default> profile where it
// uses them; or the reason why there is none.
struct ResolvedProfile
{
    std::optional<Profile> profile;
    GlobalSettings global;
    QString problem;
};
ResolvedProfile profileOfContainer(const QString& container);

// Whether a path lies on an FTP or FTPS server (not SFTP), where a link may be shown as a folder. Only the profiles in
// memory are read; nothing is reached over the network.
bool isFtpPlace(const QString& path);

// Whether a name can be a profile's: it stands in paths.
bool isUsableProfileName(const QString& name);

} // namespace chrono_compare::remote
