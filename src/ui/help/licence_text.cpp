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

#include "help/licence_text.h"

#include <QFile>
#include <QStringList>

// --- Version ------------------------------------------------------------
// licence_text.cpp 0.4.47

// --- Version history ----------------------------------------------------
// v0.4.47: Initial release: the licence file the package installs, with its paragraphs flowing

namespace chrono_compare {

namespace {

QString& pathForTests()
{
    static QString path;
    return path;
}

// The licence is a text of about 34 KB; a file far larger is not it.
constexpr qint64 largestLicence = 1024 * 1024;

} // namespace

QString licenceFilePath()
{
    if (!pathForTests().isEmpty()) {
        return pathForTests();
    }
    // Where the package puts it (packaging/nfpm.yaml); the program itself lives in /opt/chrono-compare.
    const QString installed = QStringLiteral("/usr/share/doc/chrono-compare/LICENSE");
    if (QFile::exists(installed)) {
        return installed;
    }
    return QStringLiteral(CHRONO_COMPARE_SOURCE_LICENSE);
}

void setLicenceFileForTests(const QString& path)
{
    pathForTests() = path;
}

QString readFlowingLicence(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > largestLicence) {
        return {};
    }
    const QString text = QString::fromUtf8(file.read(largestLicence));
    // The file breaks every line; each paragraph flows here (the owner, 2 December 2026).
    QStringList paragraphs;
    QStringList lines;
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        if (line.trimmed().isEmpty()) {
            if (!lines.isEmpty()) {
                paragraphs.append(lines.join(QLatin1Char(' ')));
                lines.clear();
            }
            continue;
        }
        lines.append(line.trimmed());
    }
    if (!lines.isEmpty()) {
        paragraphs.append(lines.join(QLatin1Char(' ')));
    }
    return paragraphs.join(QStringLiteral("\n\n"));
}

} // namespace chrono_compare
