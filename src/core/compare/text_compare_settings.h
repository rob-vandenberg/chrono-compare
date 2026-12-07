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

#include "compared_text.h"

#include <QHash>
#include <QList>
#include <QString>

// --- Version ------------------------------------------------------------
// text_compare_settings.h 0.0.4

// --- Version history ----------------------------------------------------
// v0.0.4: Initial release

namespace chrono_compare {

enum class AlignmentMethod { Unaligned, Standard, Myers, Patience };

struct AlignmentSettings
{
    AlignmentMethod method = AlignmentMethod::Standard;
    bool neverAlignDifferences = false;
    int skewTolerance = 2000;
    bool closenessMatching = true;
};

// The importance of one grammar element. An element without an entry is
// important and case-sensitive.
struct ElementImportance
{
    bool important = true;
    bool caseSensitive = true;
};

struct ImportanceSettings
{
    bool leadingWhitespace = false;
    bool embeddedWhitespace = true;
    bool trailingWhitespace = false;
    bool everythingElse = true;
    bool characterCase = true;
    bool orphanLinesAlwaysImportant = false;
    bool compareLineEndings = false;
    bool columnBasedData = false; // a setting of the file format
    QHash<int, ElementImportance> elements;
};

// Where the text to find of a replacement is looked for.
enum class ReplacementSide { Left, Right, Either };

struct TextReplacement
{
    QString find;
    QString replaceWith;
    bool matchCase = false;
    bool wholeWords = false;
    bool regularExpression = false;
    ReplacementSide side = ReplacementSide::Left;
};

struct ManualAlignment
{
    int left = 0;
    int right = 0;
};

struct IsolatedLines
{
    CompareSide side = CompareSide::Left;
    int firstLine = 0;
    int count = 0;
};

// What the person forced with Align With and Isolate. When two manual
// alignments cross, the one later in the list, the newer one, holds.
struct AlignmentConstraints
{
    QList<ManualAlignment> alignments;
    QList<IsolatedLines> isolated;
};

struct TextCompareSettings
{
    AlignmentSettings alignment;
    ImportanceSettings importance;
    QList<TextReplacement> replacements;
    AlignmentConstraints constraints;
};

} // namespace chrono_compare
