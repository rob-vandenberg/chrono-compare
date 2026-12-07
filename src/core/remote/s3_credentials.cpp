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

#include "remote/s3_credentials.h"

#include <QDir>
#include <QFile>
#include <QProcessEnvironment>

// --- Version ------------------------------------------------------------
// s3_credentials.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

namespace {

constexpr qint64 largestFile = 1024 * 1024;

QString fromEnvironment(const char* name)
{
    return qEnvironmentVariable(name);
}

std::optional<FoundS3Keys> keysOfFiles(const QString& file, const QString& profile)
{
    QStringList files;
    if (!file.isEmpty()) {
        files.append(file);
    } else {
        const QString own = fromEnvironment("AWS_SHARED_CREDENTIALS_FILE");
        files.append(own.isEmpty() ? QDir::homePath() + QLatin1String("/.aws/credentials") : own);
        const QString config = fromEnvironment("AWS_CONFIG_FILE");
        files.append(config.isEmpty() ? QDir::homePath() + QLatin1String("/.aws/config") : config);
    }
    for (const QString& path : std::as_const(files)) {
        if (std::optional<FoundS3Keys> found = s3KeysOfFile(path, profile)) {
            return found;
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<FoundS3Keys> s3KeysOfFile(const QString& file, const QString& profile)
{
    QFile opened(file);
    if (!opened.open(QIODevice::ReadOnly) || opened.size() > largestFile) {
        return std::nullopt;
    }
    const QString wanted = profile.isEmpty() ? QStringLiteral("default") : profile;
    FoundS3Keys found;
    bool isWanted = false;
    const QStringList lines = QString::fromUtf8(opened.readAll()).split(QLatin1Char('\n'));
    for (const QString& written : lines) {
        const QString line = written.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            QString name = line.mid(1, line.indexOf(QLatin1Char(']')) - 1).trimmed();
            if (name.startsWith(QLatin1String("profile "))) {
                name = name.mid(8).trimmed();
            }
            isWanted = name == wanted;
            continue;
        }
        const qsizetype equals = line.indexOf(QLatin1Char('='));
        if (!isWanted || equals <= 0 || line.startsWith(QLatin1Char('#')) || line.startsWith(QLatin1Char(';'))) {
            continue;
        }
        const QString key = line.first(equals).trimmed().toLower();
        const QByteArray value = line.mid(equals + 1).trimmed().toUtf8();
        if (key == QLatin1String("aws_access_key_id")) {
            found.keys.accessKey = value;
        } else if (key == QLatin1String("aws_secret_access_key")) {
            found.keys.secretKey = value;
        } else if (key == QLatin1String("aws_session_token")) {
            found.keys.token = value;
        } else if (key == QLatin1String("region")) {
            found.region = QString::fromUtf8(value);
        }
    }
    return found.keys.accessKey.isEmpty() || found.keys.secretKey.isEmpty() ? std::nullopt : std::optional(found);
}

std::optional<FoundS3Keys> s3KeysOf(const Profile& profile)
{
    if (profile.s3Authentication == S3Authentication::CredentialsFile) {
        return keysOfFiles(profile.credentialsFile, profile.credentialsProfile);
    }
    FoundS3Keys found;
    found.keys.accessKey = fromEnvironment("AWS_ACCESS_KEY_ID").toUtf8();
    found.keys.secretKey = fromEnvironment("AWS_SECRET_ACCESS_KEY").toUtf8();
    found.keys.token = fromEnvironment("AWS_SESSION_TOKEN").toUtf8();
    found.region = fromEnvironment("AWS_REGION");
    if (!found.keys.accessKey.isEmpty() && !found.keys.secretKey.isEmpty()) {
        return found;
    }
    return keysOfFiles({}, fromEnvironment("AWS_PROFILE"));
}

} // namespace chrono_compare::remote
