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

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

// --- Version ------------------------------------------------------------
// release_check.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the update check

// What the update check decides (the update function), with no network of its own: GitHub's list of
// releases is read, and the newest release above this version that carries this install's package is found.
namespace chrono_compare {

// The program's page on GitHub.
inline const QUrl repositoryPage(QStringLiteral("https://github.com/rob-vandenberg/chrono-compare"));
// Where GitHub lists the releases.
inline const QUrl releasesQuestion(
    QStringLiteral("https://api.github.com/repos/rob-vandenberg/chrono-compare/releases?per_page=30"));
// Where the release pages start; a page anywhere else is never offered as the release notes.
inline const QString releasePagesStart(QStringLiteral("https://github.com/rob-vandenberg/chrono-compare/releases/"));

using Version = QList<int>;

// "1.2.3" (a leading "v" allowed); nothing when it is not three numbers.
[[nodiscard]] std::optional<Version> parseVersion(const QString& text);
[[nodiscard]] QString versionText(const Version& version);

// How this copy was installed; it is updated by that package only.
enum class InstallKind { None, Deb, Rpm };

// The ending of this install's package file in a release.
[[nodiscard]] QString packageEnding(InstallKind kind);

struct ReleaseFile
{
    QString name{};
    QString address{}; // where it is downloaded from
    QString sha256{};  // GitHub's fingerprint, 64 lower-case hexadecimal characters
    qint64 size = 0;
};

struct Release
{
    Version version{};
    QString page{}; // the release's page on GitHub
    QList<ReleaseFile> files{};
};

inline constexpr qint64 largestPackageBytes = 1024LL * 1024 * 1024;

// GitHub's list of releases. Anything of the wrong shape is left out, never guessed at; a file without a SHA-256
// fingerprint is left out too.
[[nodiscard]] QList<Release> parseReleases(const QByteArray& json);

struct Offer
{
    Release release{};
    ReleaseFile file{};
};

// The newest release above the running version and above the skipped version that carries this install's package.
[[nodiscard]] std::optional<Offer> newestUpdate(const QList<Release>& releases, InstallKind kind, const Version& running,
                                                const Version& skipped);

// Settings > General, "Check for updates"; the numbers are what the settings file keeps.
enum class CheckFrequency { Daily = 0, Weekly = 1, Monthly = 2, Never = 3 };

// Whether an automatic check is due: never when it is off, always when no check was ever answered.
[[nodiscard]] bool isCheckDue(CheckFrequency frequency, const QDateTime& lastAnswered, const QDateTime& now);

} // namespace chrono_compare
