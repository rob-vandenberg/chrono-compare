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


#include "places/archive_types.h"

#include "folders/wildcard_pattern.h"

#include <QCoreApplication>

#include <algorithm>
#include <mutex>

// --- Version ------------------------------------------------------------
// archive_types.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

class TypeText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::places::ArchiveTypes)

public:
    static QList<ArchiveType> all()
    {
        // In the order of the names.
        return {
            {QStringLiteral("7z"), tr("7-zip archive"), QStringLiteral("*.7z;*.7z.001"), false},
            {QStringLiteral("bzip2"), tr("BZip"), QStringLiteral("*.bz;*.bz2"), true},
            {QStringLiteral("tar-bzip2"), tr("BZipped Tar"), QStringLiteral("*.tbz;*.tbz2;*.tar.bz2"), false},
            {QStringLiteral("snapshot"), tr("Chrono Compare Snapshot"), QStringLiteral("*.ccss"), false},
            {QStringLiteral("chm"), tr("Compiled HTML Help"), QStringLiteral("*.chm"), false},
            {QStringLiteral("cpio"), tr("Cpio archive"), QStringLiteral("*.cpio"), false},
            {QStringLiteral("deb"), tr("Debian package"), QStringLiteral("*.deb"), false},
            {QStringLiteral("iso"), tr("Disk Image"), QStringLiteral("*.img;*.iso"), false},
            {QStringLiteral("gzip"), tr("GZip"), QStringLiteral("*.gz"), true},
            {QStringLiteral("tar-gzip"), tr("GZipped Tar"), QStringLiteral("*.tgz;*.tar.gz"), false},
            {QStringLiteral("lha"), tr("LZH archive"), QStringLiteral("*.lzh;*.lha"), false},
            {QStringLiteral("lzma"), tr("Lzma"), QStringLiteral("*.lzma"), true},
            {QStringLiteral("tar-lzma"), tr("Lzma Tar"), QStringLiteral("*.tlz;*.tar.lzma"), false},
            {QStringLiteral("cab"), tr("Microsoft Cabinet"), QStringLiteral("*.cab"), false},
            {QStringLiteral("rar"), tr("RAR archive"), QStringLiteral("*.rar"), false},
            {QStringLiteral("rpm"), tr("Red Hat package"), QStringLiteral("*.rpm"), false},
            {QStringLiteral("tar"), tr("Tar"), QStringLiteral("*.tar"), false},
            {QStringLiteral("wim"), tr("Windows Imaging Format"), QStringLiteral("*.wim;*.swm"), false},
            {QStringLiteral("xz"), tr("Xz"), QStringLiteral("*.xz"), true},
            {QStringLiteral("tar-xz"), tr("Xz Tar"), QStringLiteral("*.txz;*.tar.xz"), false},
            {QStringLiteral("z"), tr("Z"), QStringLiteral("*.z"), true},
            {QStringLiteral("tar-z"), tr("Z Tar"), QStringLiteral("*.taz;*.tar.z"), false},
            {QStringLiteral("zip"), tr("Zip"), QStringLiteral("*.zip;*.zipx;*.jar;*.ear;*.war"), false},
            {QStringLiteral("zstd"), tr("Zstandard"), QStringLiteral("*.zst"), true},
            {QStringLiteral("tar-zstd"), tr("Zstandard Tar"), QStringLiteral("*.tzst;*.tar.zst"), false},
        };
    }
};

std::mutex currentMutex;

std::shared_ptr<const ArchiveTypes>& currentTypes()
{
    static std::shared_ptr<const ArchiveTypes> types = std::make_shared<ArchiveTypes>();
    return types;
}

bool hasWildcard(const QString& text)
{
    return text.contains(QLatin1Char('*')) || text.contains(QLatin1Char('?')) || text.contains(QLatin1Char('['));
}

} // namespace

QList<ArchiveType> ArchiveTypes::standard()
{
    return TypeText::all();
}

ArchiveTypes::ArchiveTypes(const QList<ArchiveType>& types) : m_types(types)
{
    for (qsizetype i = 0; i < m_types.size(); ++i) {
        for (const QString& part : m_types.at(i).mask.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
            const QString pattern = part.trimmed();
            if (pattern.isEmpty()) {
                continue;
            }
            const bool isEnding = pattern.startsWith(QLatin1String("*.")) && !hasWildcard(pattern.mid(1));
            m_masks.append({isEnding ? pattern.mid(1) : QString(), pattern, i});
        }
    }
    std::stable_sort(m_masks.begin(), m_masks.end(),
                     [](const Mask& a, const Mask& b) { return a.pattern.size() > b.pattern.size(); });
}

const ArchiveType* ArchiveTypes::typeOf(const QString& name) const
{
    for (const Mask& mask : m_masks) {
        const bool fits = mask.ending.isEmpty() ? folders::WildcardPattern(mask.pattern).matches(name)
                                                : name.endsWith(mask.ending, Qt::CaseInsensitive);
        if (fits) {
            return &m_types.at(mask.type);
        }
    }
    return nullptr;
}

QMap<QString, QString> ArchiveTypes::changedMasks() const
{
    QMap<QString, QString> changed;
    const QList<ArchiveType> first = standard();
    for (qsizetype i = 0; i < m_types.size() && i < first.size(); ++i) {
        if (m_types.at(i).mask != first.at(i).mask) {
            changed.insert(m_types.at(i).id, m_types.at(i).mask);
        }
    }
    return changed;
}

ArchiveTypes ArchiveTypes::withMasks(const QMap<QString, QString>& masks)
{
    QList<ArchiveType> types = standard();
    for (ArchiveType& type : types) {
        type.mask = masks.value(type.id, type.mask);
    }
    return ArchiveTypes(types);
}

std::shared_ptr<const ArchiveTypes> ArchiveTypes::current()
{
    const std::lock_guard lock(currentMutex);
    return currentTypes();
}

void ArchiveTypes::setCurrent(const ArchiveTypes& types)
{
    const std::lock_guard lock(currentMutex);
    currentTypes() = std::make_shared<ArchiveTypes>(types);
}

bool isArchiveName(const QString& name)
{
    return ArchiveTypes::current()->typeOf(name) != nullptr;
}

QString snapshotExtension()
{
    return QStringLiteral(".ccss");
}

} // namespace chrono_compare::places
