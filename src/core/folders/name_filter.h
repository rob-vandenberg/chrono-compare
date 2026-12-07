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

#include "wildcard_pattern.h"

#include <QString>
#include <QStringList>

#include <vector>

// --- Version ------------------------------------------------------------
// name_filter.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

// What the filters say of an item. Passed: a folder that is not included itself, but may hold an included one.
enum class FilterState : quint8 { Included, Passed, Excluded };

// One file mask, with its place: f, p/f, ./f, .../f. Both / and \ separate.
class FileMask
{
public:
    explicit FileMask(const QString &text);

    bool matches(const QStringList &path) const;

    // Whether something inside this folder could match.
    bool canMatchInside(const QStringList &folder) const;

    // True for a mask that names its place, and so reaches into folders that are not included.
    bool namesItsPlace() const { return namesItsPlace_; }

private:
    bool matchFrom(std::size_t part, const QStringList &path, qsizetype at, bool inside) const;

    std::vector<WildcardPattern> patterns_;
    std::vector<bool> anyDepth_;
    bool namesItsPlace_ = false;
};

// The four lists of the name filter as the person writes them, without a folder slash at the end.
struct NameFilterLists
{
    QStringList includeFiles;
    QStringList excludeFiles;
    QStringList includeFolders;
    QStringList excludeFolders;

    bool operator==(const NameFilterLists &) const = default;

    // The one-line form of the Filters edit: *.cpp;-*.o;-build/
    static NameFilterLists fromText(const QString &text);
    QString toText() const;
};

// The name filter ready for use; safe to use from several threads.
class NameFilter
{
public:
    explicit NameFilter(const NameFilterLists &lists);

    // Paths are relative to the base folder, separated by /.
    FilterState folderState(const QString &path, FilterState parent) const;
    FilterState fileState(const QString &path, FilterState parent) const;

private:
    std::vector<FileMask> includeFiles_;
    std::vector<FileMask> excludeFiles_;
    std::vector<FileMask> includeFolders_;
    std::vector<FileMask> excludeFolders_;
};

} // namespace chrono_compare::folders
