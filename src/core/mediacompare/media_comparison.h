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

#include "compare/compare_control.h"
#include "compare/line_detail.h"
#include "mediacompare/media_file.h"
#include "mediacompare/media_settings.h"
#include "mediacompare/media_side.h"

#include <optional>

// --- Version ------------------------------------------------------------
// media_comparison.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

enum class MediaGroup { Metadata, Audio };

// A field of both files, or of one of them.
struct MediaRow
{
    MediaGroup group = MediaGroup::Metadata;
    std::optional<MediaField> left{};
    std::optional<MediaField> right{};
    DifferenceKind kind = DifferenceKind::Same;

    bool isOrphan() const { return !left || !right; }
    const MediaField& field() const { return left ? *left : *right; }
    const std::optional<MediaField>& field(MediaSide side) const { return side == MediaSide::Left ? left : right; }
    // Unimportant differences count as same when they are ignored.
    DifferenceKind effectiveKind(bool ignoreUnimportant) const
    {
        return ignoreUnimportant && kind == DifferenceKind::Unimportant ? DifferenceKind::Same : kind;
    }
};

struct MediaComparison
{
    QList<MediaRow> rows{};

    // The most important one of the rows.
    DifferenceKind kind() const;
};

enum class SoundVerdict { Unknown, Same, Different };

// `sound`: whether the sound itself is the same, when that is known.
MediaComparison compareMedia(const MediaFile& left, const MediaFile& right, const MediaSettings& settings,
                             SoundVerdict sound = SoundVerdict::Unknown);

// Whether the sound has to be read to know.
bool needsSoundComparison(const MediaFile& left, const MediaFile& right);
// Reads both files. Throws CompareCancelled; Unknown when a file cannot be read or is another one by now.
SoundVerdict compareSound(const MediaFile& left, const MediaFile& right, const CompareControl& control);

// Where the two values differ; long ones differ as a whole behind what they start with in common.
QList<LineDifference> mediaValueDifferences(const QString& left, const QString& right);

} // namespace chrono_compare
