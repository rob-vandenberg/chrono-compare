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
#include <QStringList>

// --- Version ------------------------------------------------------------
// patch_parser.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

struct PatchLine
{
    enum class Kind { Same, Removed, Added };

    Kind kind = Kind::Same;
    QString text{};

    bool operator==(const PatchLine&) const = default;
};

// A piece of a file with changes. Lines are counted from 1, as in the patch.
struct PatchHunk
{
    int oldStart = 1;
    int newStart = 1;
    QList<PatchLine> lines{};
};

// What a patch says about one file. A name is empty when the patch has none.
struct PatchFile
{
    QString oldName{};
    QString newName{};
    QList<PatchHunk> hunks{};
};

// Reads a patch in the unified, the context or the normal format, or a mix of
// files in them. What is not understood is passed over; a damaged hunk ends
// where it stops making sense.
QList<PatchFile> parsePatch(const QStringList& lines);

// The two sides of one file as far as the patch knows them.
struct PatchSides
{
    QStringList left{};
    QStringList right{};
    QList<int> leftNumbers{};  // in the file, per line
    QList<int> rightNumbers{};
    // The lines that are the same on both sides.
    QList<std::pair<int, int>> sameLines{};
    // Where a hunk starts in left and right, and how many lines before it the patch does not show.
    struct Gap
    {
        int left = 0;
        int right = 0;
        int hidden = 0;
    };
    QList<Gap> gaps{};
};

PatchSides patchSides(const PatchFile& file);

} // namespace chrono_compare
