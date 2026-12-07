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

#include <QList>
#include <QMap>
#include <QString>

#include <memory>

// --- Version ------------------------------------------------------------
// archive_types.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

// One kind of archive, and the names by which it is recognized. Which format a file really has is decided by what it
// holds when it is opened; the name only says whether it is one at all.
struct ArchiveType
{
    QString id; // for the settings, never translated
    QString name;
    QString mask; // separated by semicolons; empty: this kind is not opened
    bool holdsOneFile = false; // a compressed file, which is not a folder of files
};

class ArchiveTypes
{
public:
    static QList<ArchiveType> standard();

    ArchiveTypes() : ArchiveTypes(standard()) {}
    explicit ArchiveTypes(const QList<ArchiveType>& types);

    const QList<ArchiveType>& types() const { return m_types; }
    // Null when no mask fits the name. The longest fitting mask decides: *.tar.gz before *.gz.
    const ArchiveType* typeOf(const QString& name) const;

    // Those that are not as standard(), by id; and back.
    QMap<QString, QString> changedMasks() const;
    static ArchiveTypes withMasks(const QMap<QString, QString>& masks);

    // Of the whole program; safe from every thread.
    static std::shared_ptr<const ArchiveTypes> current();
    static void setCurrent(const ArchiveTypes& types);

private:
    struct Mask
    {
        QString ending; // *.zip as .zip; empty: it has other wildcards
        QString pattern;
        qsizetype type = 0;
    };

    QList<ArchiveType> m_types;
    QList<Mask> m_masks;
};

bool isArchiveName(const QString& name);

// The extension of our own snapshots, with its period.
QString snapshotExtension();

} // namespace chrono_compare::places
