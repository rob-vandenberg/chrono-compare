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

#include "name_filter.h"

// --- Version ------------------------------------------------------------
// name_filter.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

QString withSlashes(const QString &text)
{
    QString result = text.trimmed();
    return result.replace(QLatin1Char('\\'), QLatin1Char('/'));
}

QString withoutFolderSlash(QString mask)
{
    while (mask.endsWith(QLatin1Char('/')))
        mask.chop(1);
    return mask;
}

bool isEverything(const QString &mask)
{
    return mask == QLatin1String("*.*") || mask == QLatin1String("*");
}

std::vector<FileMask> masks(const QStringList &texts)
{
    std::vector<FileMask> result;
    for (const QString &text : texts) {
        const QString mask = withoutFolderSlash(withSlashes(text));
        if (!mask.isEmpty())
            result.emplace_back(mask);
    }
    return result;
}

bool anyMatches(const std::vector<FileMask> &list, const QStringList &path, bool onlyWithPlace = false)
{
    for (const FileMask &mask : list) {
        if ((!onlyWithPlace || mask.namesItsPlace()) && mask.matches(path))
            return true;
    }
    return false;
}

bool anyMatchesInside(const std::vector<FileMask> &list, const QStringList &folder)
{
    for (const FileMask &mask : list) {
        if (mask.namesItsPlace() && mask.canMatchInside(folder))
            return true;
    }
    return false;
}

} // namespace

FileMask::FileMask(const QString &text)
{
    QStringList parts = withSlashes(text).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    bool anchored = false;
    if (!parts.isEmpty() && parts.first() == QLatin1String(".")) {
        anchored = true;
        parts.removeFirst();
    }
    namesItsPlace_ = anchored || (!parts.isEmpty() && parts.first() == QLatin1String("..."));
    if (!namesItsPlace_)
        parts.prepend(QStringLiteral("..."));
    for (const QString &part : std::as_const(parts)) {
        anyDepth_.push_back(part == QLatin1String("..."));
        patterns_.emplace_back(part);
    }
}

bool FileMask::matchFrom(std::size_t part, const QStringList &path, qsizetype at, bool inside) const
{
    if (part == patterns_.size())
        return !inside && at == path.size();
    if (inside && at == path.size())
        return true;
    if (anyDepth_[part]) {
        for (qsizetype next = at; next <= path.size(); ++next) {
            if (matchFrom(part + 1, path, next, inside))
                return true;
        }
        return inside;
    }
    return at < path.size() && patterns_[part].matches(path.at(at)) && matchFrom(part + 1, path, at + 1, inside);
}

bool FileMask::matches(const QStringList &path) const
{
    return matchFrom(0, path, 0, false);
}

bool FileMask::canMatchInside(const QStringList &folder) const
{
    return matchFrom(0, folder, 0, true);
}

NameFilterLists NameFilterLists::fromText(const QString &text)
{
    NameFilterLists lists;
    const QStringList parts = text.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        QString mask = withSlashes(part);
        const bool exclude = mask.startsWith(QLatin1Char('-'));
        if (exclude)
            mask = mask.mid(1).trimmed();
        const bool folder = mask.endsWith(QLatin1Char('/'));
        mask = withoutFolderSlash(mask);
        if (mask.isEmpty() || (!exclude && isEverything(mask)))
            continue;
        if (folder)
            (exclude ? lists.excludeFolders : lists.includeFolders).append(mask);
        else
            (exclude ? lists.excludeFiles : lists.includeFiles).append(mask);
    }
    return lists;
}

QString NameFilterLists::toText() const
{
    QStringList parts;
    const auto add = [&parts](const QStringList &list, const QString &before, const QString &after) {
        for (const QString &mask : list) {
            const QString text = withoutFolderSlash(withSlashes(mask));
            if (!text.isEmpty() && !(before.isEmpty() && isEverything(text)))
                parts.append(before + text + after);
        }
    };
    add(includeFiles, {}, {});
    add(includeFolders, {}, QStringLiteral("/"));
    add(excludeFiles, QStringLiteral("-"), {});
    add(excludeFolders, QStringLiteral("-"), QStringLiteral("/"));
    return parts.isEmpty() ? QStringLiteral("*.*") : parts.join(QLatin1Char(';'));
}

NameFilter::NameFilter(const NameFilterLists &lists)
    : includeFiles_(masks(lists.includeFiles))
    , excludeFiles_(masks(lists.excludeFiles))
    , includeFolders_(masks(lists.includeFolders))
    , excludeFolders_(masks(lists.excludeFolders))
{
}

FilterState NameFilter::folderState(const QString &path, FilterState parent) const
{
    const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.isEmpty())
        return FilterState::Included;
    if (parent == FilterState::Excluded || anyMatches(excludeFolders_, parts))
        return FilterState::Excluded;
    if (includeFolders_.empty())
        return FilterState::Included;
    // The folders inside an included folder are included; those of the base folder have to match themselves.
    const bool inBaseFolder = parts.size() == 1;
    if (parent == FilterState::Included && !inBaseFolder)
        return FilterState::Included;
    if (anyMatches(includeFolders_, parts, !inBaseFolder))
        return FilterState::Included;
    if (anyMatchesInside(includeFolders_, parts) || anyMatchesInside(includeFiles_, parts))
        return FilterState::Passed;
    return FilterState::Excluded;
}

FilterState NameFilter::fileState(const QString &path, FilterState parent) const
{
    const QStringList parts = path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parent == FilterState::Excluded || anyMatches(excludeFiles_, parts))
        return FilterState::Excluded;
    const bool included = includeFiles_.empty() ? parent == FilterState::Included
                                                : anyMatches(includeFiles_, parts, parent == FilterState::Passed);
    return included ? FilterState::Included : FilterState::Excluded;
}

} // namespace chrono_compare::folders
