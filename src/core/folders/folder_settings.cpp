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

#include "folder_settings.h"

#include "wildcard_pattern.h"

#include <QJsonArray>

#include <cmath>
#include <limits>
#include <span>

// --- Version ------------------------------------------------------------
// folder_settings.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: File formats enabled for a session
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

using Names = std::span<const char *const>;

// The names of enum values in their own order; they are part of saved sessions.
constexpr const char *methodNames[] = {"crc", "binary", "rules"};
constexpr const char *archiveNames[] = {"files", "folders-once-opened", "folders"};
constexpr const char *unitNames[] = {"seconds", "minutes", "hours"};
constexpr const char *filterNames[] = {"older-than", "newer-than", "smaller-than", "larger-than",
                                       "containing", "not-containing", "is-type", "is-not-type"};
constexpr const char *typeNames[] = {"file", "folder", "link", "fifo", "socket", "block-device", "character-device"};
constexpr const char *structureNames[] = {"always-show-folders", "files-and-structure", "only-files",
                                          "ignore-structure"};
constexpr const char *columnNames[] = {"name", "extension", "size", "crc", "modified", "attributes", "owner",
                                       "group"};
constexpr const char *sideNames[] = {"left", "right", "center"};
constexpr const char *statusNames[] = {
    "unknown",   "error",       "same",         "left-newer",  "right-newer",  "different",
    "left-orphan", "right-orphan", "unchanged", "left-add",    "right-add",    "left-delete",
    "right-delete", "left-change", "right-change", "same-change", "mergeable", "conflict"};
static_assert(std::size(statusNames) == itemStatusCount);

template<typename Enum>
QString nameOf(Enum value, Names names)
{
    return QLatin1String(names[static_cast<std::size_t>(value)]);
}

void read(const QJsonObject &json, const char *key, bool *value)
{
    *value = json[QLatin1String(key)].toBool(*value);
}

void read(const QJsonObject &json, const char *key, QString *value)
{
    *value = json[QLatin1String(key)].toString(*value);
}

void read(const QJsonObject &json, const char *key, QStringList *value)
{
    const QJsonValue found = json[QLatin1String(key)];
    if (!found.isArray())
        return;
    value->clear();
    const QJsonArray array = found.toArray();
    for (const QJsonValue &item : array) {
        if (item.isString())
            value->append(item.toString());
    }
}

template<typename Number>
void readNumber(const QJsonObject &json, const char *key, Number *value)
{
    const qint64 number = json[QLatin1String(key)].toInteger(-1);
    if (number >= 0 && number <= std::numeric_limits<Number>::max())
        *value = static_cast<Number>(number);
}

template<typename Enum>
bool enumOf(const QString &name, Names names, Enum *value)
{
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (name == QLatin1String(names[i])) {
            *value = static_cast<Enum>(i);
            return true;
        }
    }
    return false;
}

template<typename Enum>
void read(const QJsonObject &json, const char *key, Names names, Enum *value)
{
    enumOf(json[QLatin1String(key)].toString(), names, value);
}

QJsonObject object(const QJsonObject &json, const char *key)
{
    return json[QLatin1String(key)].toObject();
}

QJsonObject toJson(const SideSettings &side)
{
    return {{QStringLiteral("folder"), side.folder}, {QStringLiteral("disableEditing"), side.disableEditing}};
}

void read(const QJsonObject &json, const char *key, SideSettings *side)
{
    const QJsonObject from = object(json, key);
    read(from, "folder", &side->folder);
    read(from, "disableEditing", &side->disableEditing);
}

QJsonObject toJson(const ComparisonSettings &settings)
{
    return {{QStringLiteral("size"), settings.compareSize},
            {QStringLiteral("timestamps"), settings.compareTimestamps},
            {QStringLiteral("toleranceSeconds"), settings.timestampToleranceSeconds},
            {QStringLiteral("ignoreDaylightSaving"), settings.ignoreDaylightSaving},
            {QStringLiteral("ignoreTimezone"), settings.ignoreTimezone},
            {QStringLiteral("nameCase"), settings.compareNameCase},
            {QStringLiteral("permissions"), settings.comparePermissions},
            {QStringLiteral("owner"), settings.compareOwner},
            {QStringLiteral("group"), settings.compareGroup},
            {QStringLiteral("alignExtensions"), settings.alignDifferentExtensions},
            {QStringLiteral("alignNormalization"), settings.alignDifferentNormalization},
            {QStringLiteral("contents"), settings.compareContents},
            {QStringLiteral("method"), nameOf(settings.contentMethod, methodNames)},
            {QStringLiteral("skipIfQuickSame"), settings.skipContentsIfQuickTestsSame},
            {QStringLiteral("overrideQuickTests"), settings.overrideQuickTests}};
}

void read(const QJsonObject &json, ComparisonSettings *settings)
{
    read(json, "size", &settings->compareSize);
    read(json, "timestamps", &settings->compareTimestamps);
    readNumber(json, "toleranceSeconds", &settings->timestampToleranceSeconds);
    read(json, "ignoreDaylightSaving", &settings->ignoreDaylightSaving);
    read(json, "ignoreTimezone", &settings->ignoreTimezone);
    read(json, "nameCase", &settings->compareNameCase);
    read(json, "permissions", &settings->comparePermissions);
    read(json, "owner", &settings->compareOwner);
    read(json, "group", &settings->compareGroup);
    read(json, "alignExtensions", &settings->alignDifferentExtensions);
    read(json, "alignNormalization", &settings->alignDifferentNormalization);
    read(json, "contents", &settings->compareContents);
    read(json, "method", methodNames, &settings->contentMethod);
    read(json, "skipIfQuickSame", &settings->skipContentsIfQuickTestsSame);
    read(json, "overrideQuickTests", &settings->overrideQuickTests);
}

QJsonObject toJson(const HandlingSettings &settings)
{
    return {{QStringLiteral("scanInBackground"), settings.scanInBackground},
            {QStringLiteral("scanTopLevelOrphans"), settings.scanTopLevelOrphans},
            {QStringLiteral("expandWhenLoading"), settings.expandWhenLoading},
            {QStringLiteral("expandOnlyWithDifferences"), settings.expandOnlyWithDifferences},
            {QStringLiteral("archives"), nameOf(settings.archives, archiveNames)},
            {QStringLiteral("touchAfterUpload"), settings.touchLocalFilesAfterUpload},
            {QStringLiteral("followLinks"), settings.followLinks},
            {QStringLiteral("refreshInterval"), settings.refreshInterval},
            {QStringLiteral("refreshUnit"), nameOf(settings.refreshUnit, unitNames)}};
}

void read(const QJsonObject &json, HandlingSettings *settings)
{
    read(json, "scanInBackground", &settings->scanInBackground);
    read(json, "scanTopLevelOrphans", &settings->scanTopLevelOrphans);
    read(json, "expandWhenLoading", &settings->expandWhenLoading);
    read(json, "expandOnlyWithDifferences", &settings->expandOnlyWithDifferences);
    read(json, "archives", archiveNames, &settings->archives);
    read(json, "touchAfterUpload", &settings->touchLocalFilesAfterUpload);
    read(json, "followLinks", &settings->followLinks);
    readNumber(json, "refreshInterval", &settings->refreshInterval);
    read(json, "refreshUnit", unitNames, &settings->refreshUnit);
}

QJsonObject toJson(const NameFilterLists &lists)
{
    return {{QStringLiteral("includeFiles"), QJsonArray::fromStringList(lists.includeFiles)},
            {QStringLiteral("excludeFiles"), QJsonArray::fromStringList(lists.excludeFiles)},
            {QStringLiteral("includeFolders"), QJsonArray::fromStringList(lists.includeFolders)},
            {QStringLiteral("excludeFolders"), QJsonArray::fromStringList(lists.excludeFolders)}};
}

void read(const QJsonObject &json, NameFilterLists *lists)
{
    read(json, "includeFiles", &lists->includeFiles);
    read(json, "excludeFiles", &lists->excludeFiles);
    read(json, "includeFolders", &lists->includeFolders);
    read(json, "excludeFolders", &lists->excludeFolders);
}

QJsonArray toJson(const QList<OtherFilter> &filters)
{
    QJsonArray result;
    for (const OtherFilter &filter : filters) {
        QJsonObject json{{QStringLiteral("kind"), nameOf(filter.kind, filterNames)},
                         {QStringLiteral("daysAgo"), filter.daysAgo},
                         {QStringLiteral("days"), filter.days},
                         {QStringLiteral("bytes"), filter.bytes},
                         {QStringLiteral("text"), filter.text},
                         {QStringLiteral("matchCase"), filter.matchCase},
                         {QStringLiteral("regularExpression"), filter.regularExpression},
                         {QStringLiteral("wholeWords"), filter.wholeWords},
                         {QStringLiteral("type"), nameOf(filter.type, typeNames)}};
        if (filter.date.isValid())
            json[QStringLiteral("date")] = filter.date.toUTC().toString(Qt::ISODateWithMs);
        result.append(json);
    }
    return result;
}

QList<OtherFilter> otherFiltersOf(const QJsonArray &array)
{
    QList<OtherFilter> result;
    for (const QJsonValue &value : array) {
        const QJsonObject json = value.toObject();
        OtherFilter filter;
        // A filter of an unknown kind would exclude something nobody asked for.
        if (!enumOf(json[QStringLiteral("kind")].toString(), filterNames, &filter.kind))
            continue;
        read(json, "daysAgo", &filter.daysAgo);
        readNumber(json, "days", &filter.days);
        filter.date = QDateTime::fromString(json[QStringLiteral("date")].toString(), Qt::ISODateWithMs);
        readNumber(json, "bytes", &filter.bytes);
        read(json, "text", &filter.text);
        read(json, "matchCase", &filter.matchCase);
        read(json, "regularExpression", &filter.regularExpression);
        read(json, "wholeWords", &filter.wholeWords);
        read(json, "type", typeNames, &filter.type);
        result.append(filter);
    }
    return result;
}

QJsonArray toJson(const QList<AlignmentOverride> &overrides)
{
    QJsonArray result;
    for (const AlignmentOverride &item : overrides) {
        result.append(QJsonObject{{QStringLiteral("left"), item.left},
                                  {QStringLiteral("right"), item.right},
                                  {QStringLiteral("regularExpression"), item.regularExpression},
                                  {QStringLiteral("onlyInFolder"), item.onlyInFolder}});
    }
    return result;
}

QList<AlignmentOverride> overridesOf(const QJsonArray &array)
{
    QList<AlignmentOverride> result;
    for (const QJsonValue &value : array) {
        const QJsonObject json = value.toObject();
        AlignmentOverride item;
        read(json, "left", &item.left);
        read(json, "right", &item.right);
        read(json, "regularExpression", &item.regularExpression);
        read(json, "onlyInFolder", &item.onlyInFolder);
        if (!item.left.isEmpty() && !item.right.isEmpty())
            result.append(item);
    }
    return result;
}

QJsonObject toJson(const ViewSettings &view)
{
    QJsonArray statuses;
    for (std::size_t i = 0; i < itemStatusCount; ++i) {
        if (view.statuses.contains(static_cast<ItemStatus>(i)))
            statuses.append(QLatin1String(statusNames[i]));
    }
    return {{QStringLiteral("statuses"), statuses},
            {QStringLiteral("structure"), nameOf(view.structure, structureNames)},
            {QStringLiteral("ignoreUnimportant"), view.ignoreUnimportant},
            {QStringLiteral("ignoreSameChanges"), view.ignoreSameChanges},
            {QStringLiteral("suppressFilters"), view.suppressFilters},
            {QStringLiteral("sortColumn"), nameOf(view.sort.column, columnNames)},
            {QStringLiteral("sortSide"), nameOf(view.sort.side, sideNames)},
            {QStringLiteral("sortDescending"), view.sort.descending}};
}

void read(const QJsonObject &json, ViewSettings *view)
{
    const QJsonValue statuses = json[QStringLiteral("statuses")];
    if (statuses.isArray()) {
        view->statuses = {};
        const QJsonArray array = statuses.toArray();
        for (const QJsonValue &name : array) {
            ItemStatus status{};
            if (enumOf(name.toString(), statusNames, &status))
                view->statuses.insert(status);
        }
    }
    read(json, "structure", structureNames, &view->structure);
    read(json, "ignoreUnimportant", &view->ignoreUnimportant);
    read(json, "ignoreSameChanges", &view->ignoreSameChanges);
    read(json, "suppressFilters", &view->suppressFilters);
    read(json, "sortColumn", columnNames, &view->sort.column);
    read(json, "sortSide", sideNames, &view->sort.side);
    read(json, "sortDescending", &view->sort.descending);
}

} // namespace

AlignmentOverride AlignmentOverride::between(const QString &left, const QString &right, const QString &folder)
{
    return {WildcardPattern::escaped(left), WildcardPattern::escaped(right), false,
            folder.isEmpty() ? QStringLiteral(".") : folder};
}

QJsonObject FolderSettings::toJson() const
{
    QJsonObject json;
    for (const Side side : allSides)
        json[QLatin1String(sideNames[index(side)])] = folders::toJson(sides[index(side)]);
    json[QStringLiteral("output")] = folders::toJson(output);
    json[QStringLiteral("description")] = description;
    json[QStringLiteral("comparison")] = folders::toJson(comparison);
    json[QStringLiteral("handling")] = folders::toJson(handling);
    json[QStringLiteral("nameFilter")] = folders::toJson(nameFilter);
    json[QStringLiteral("otherFilters")] = folders::toJson(otherFilters);
    json[QStringLiteral("alignmentOverrides")] = folders::toJson(alignmentOverrides);
    QJsonObject formats;
    for (auto format = formatOverrides.cbegin(); format != formatOverrides.cend(); ++format)
        formats.insert(format.key(), format.value());
    json[QStringLiteral("formats")] = formats;
    json[QStringLiteral("view")] = folders::toJson(view);
    return json;
}

FolderSettings FolderSettings::fromJson(const QJsonObject &json)
{
    FolderSettings settings;
    for (const Side side : allSides)
        read(json, sideNames[index(side)], &settings.sides[index(side)]);
    read(json, "output", &settings.output);
    read(json, "description", &settings.description);
    read(object(json, "comparison"), &settings.comparison);
    read(object(json, "handling"), &settings.handling);
    read(object(json, "nameFilter"), &settings.nameFilter);
    settings.otherFilters = otherFiltersOf(json[QStringLiteral("otherFilters")].toArray());
    settings.alignmentOverrides = overridesOf(json[QStringLiteral("alignmentOverrides")].toArray());
    const QJsonObject formats = object(json, "formats");
    for (auto format = formats.begin(); format != formats.end(); ++format) {
        if (format.value().isBool())
            settings.formatOverrides.insert(format.key(), format.value().toBool());
    }
    read(object(json, "view"), &settings.view);
    return settings;
}

} // namespace chrono_compare::folders
