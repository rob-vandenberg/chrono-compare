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

#include "folder_entry.h"
#include "item_status.h"
#include "name_filter.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// folder_settings.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: File formats enabled for a session
// v0.0.3: Initial release

namespace chrono_compare::folders {

enum class ContentMethod { Crc, Binary, Rules };

struct ComparisonSettings
{
    bool compareSize = true;
    bool compareTimestamps = true;
    int timestampToleranceSeconds = 2;
    bool ignoreDaylightSaving = false;
    bool ignoreTimezone = false;
    bool compareNameCase = false;
    bool comparePermissions = false;
    bool compareOwner = false;
    bool compareGroup = false;
    bool alignDifferentExtensions = false;
    bool alignDifferentNormalization = true;

    bool compareContents = false;
    ContentMethod contentMethod = ContentMethod::Rules;
    bool skipContentsIfQuickTestsSame = false;
    bool overrideQuickTests = true;

    bool operator==(const ComparisonSettings &) const = default;
};

enum class ArchiveHandling { AsFiles, AsFoldersOnceOpened, AsFolders };
enum class RefreshUnit { Seconds, Minutes, Hours };

struct HandlingSettings
{
    bool scanInBackground = true;
    bool scanTopLevelOrphans = false;
    bool expandWhenLoading = false;
    bool expandOnlyWithDifferences = false;
    ArchiveHandling archives = ArchiveHandling::AsFoldersOnceOpened;
    bool touchLocalFilesAfterUpload = false;
    bool followLinks = false;
    int refreshInterval = 0; // 0: no automatic refresh
    RefreshUnit refreshUnit = RefreshUnit::Minutes;

    bool operator==(const HandlingSettings &) const = default;
};

// One other filter: files it applies to are excluded.
struct OtherFilter
{
    enum class Kind { OlderThan, NewerThan, SmallerThan, LargerThan, Containing, NotContaining, IsType, IsNotType };

    Kind kind = Kind::OlderThan;
    bool daysAgo = false; // dates: whole days before the midnight that began the day of the comparison
    int days = 0;
    QDateTime date;
    qint64 bytes = 0;
    QString text;
    bool matchCase = false;
    bool regularExpression = false;
    bool wholeWords = false;
    EntryType type = EntryType::File;

    bool operator==(const OtherFilter &) const = default;
};

// Lines up names that differ.
struct AlignmentOverride
{
    QString left;
    QString right;
    bool regularExpression = false;
    QString onlyInFolder; // relative to the base folder; "." is the base folder, empty is everywhere

    bool operator==(const AlignmentOverride &) const = default;

    // The override behind Align With: exactly these two, in the folder they are in.
    static AlignmentOverride between(const QString &left, const QString &right, const QString &folder);
};

enum class FolderStructure {
    AlwaysShowFolders,
    FilesAndStructure,
    OnlyFiles,
    IgnoreStructure
};

enum class Column { Name, Extension, Size, Crc, Modified, Attributes, Owner, Group };

struct SortOrder
{
    Column column = Column::Name;
    Side side = Side::Left;
    bool descending = false;

    bool operator==(const SortOrder &) const = default;
};

// What is shown of a comparison; changing it reads nothing again, except to or from IgnoreStructure.
struct ViewSettings
{
    StatusSet statuses = StatusSet::all();
    FolderStructure structure = FolderStructure::FilesAndStructure;
    bool ignoreUnimportant = false;
    bool ignoreSameChanges = false; // merge
    bool suppressFilters = false;
    SortOrder sort;

    bool operator==(const ViewSettings &) const = default;
};

struct SideSettings
{
    QString folder;
    bool disableEditing = false;

    bool operator==(const SideSettings &) const = default;
};

// Everything a folder session remembers.
struct FolderSettings
{
    PerSide<SideSettings> sides;
    SideSettings output; // Folder Merge
    QString description;
    ComparisonSettings comparison;
    HandlingSettings handling;
    NameFilterLists nameFilter{{QStringLiteral("*.*")}, {}, {QStringLiteral("*")}, {}};
    QList<OtherFilter> otherFilters;
    QList<AlignmentOverride> alignmentOverrides;
    QHash<QString, bool> formatOverrides; // file formats that are enabled or disabled for this session, by id
    ViewSettings view;

    bool operator==(const FolderSettings &) const = default;

    QJsonObject toJson() const;

    // A value that is missing or makes no sense keeps its default.
    static FolderSettings fromJson(const QJsonObject &json);
};

} // namespace chrono_compare::folders
