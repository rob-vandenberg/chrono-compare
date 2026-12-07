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

#include "mediacompare/media_comparison.h"

#include "files/block_reader.h"
#include "mediacompare/media_names.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_comparison.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 chunkSize = 1024 * 1024;
constexpr qsizetype longestDetail = 2000;
const QString dataKey = QStringLiteral("audio-data");

bool isSameValue(const MediaField& left, const MediaField& right)
{
    return left.value == right.value && left.bytes == right.bytes;
}

MediaRow rowOf(MediaGroup group, const std::optional<MediaField>& left, const std::optional<MediaField>& right,
               const MediaSettings& settings)
{
    MediaRow row{group, left, right};
    if (row.isOrphan() || !isSameValue(*row.left, *row.right)) {
        row.kind = settings.isImportant(row.field().key) ? DifferenceKind::Important : DifferenceKind::Unimportant;
    }
    return row;
}

// The fields with the same key, in the order of the file: equal ones belong together, what stands between them is
// paired one by one.
void addRows(MediaGroup group, const QList<MediaField>& left, const QList<MediaField>& right,
             const MediaSettings& settings, QList<MediaRow>& rows)
{
    qsizetype nextLeft = 0;
    qsizetype nextRight = 0;
    const auto addUpTo = [&](qsizetype endLeft, qsizetype endRight) {
        while (nextLeft < endLeft || nextRight < endRight) {
            std::optional<MediaField> one;
            std::optional<MediaField> other;
            if (nextLeft < endLeft) {
                one = left.at(nextLeft++);
            }
            if (nextRight < endRight) {
                other = right.at(nextRight++);
            }
            rows.append(rowOf(group, one, other, settings));
        }
    };
    for (qsizetype i = 0; i < left.size(); ++i) {
        qsizetype j = nextRight;
        while (j < right.size() && !isSameValue(left.at(i), right.at(j))) {
            ++j;
        }
        if (j < right.size()) {
            addUpTo(i, j);
            addUpTo(i + 1, j + 1);
        }
    }
    addUpTo(left.size(), right.size());
}

// Both lists are sorted.
void addGroup(MediaGroup group, const QList<MediaField>& left, const QList<MediaField>& right,
              const MediaSettings& settings, QList<MediaRow>& rows)
{
    const auto takeKey = [](const QList<MediaField>& fields, qsizetype& place, const QString& key) {
        QList<MediaField> taken;
        while (place < fields.size() && fields.at(place).key == key) {
            taken.append(fields.at(place++));
        }
        return taken;
    };
    qsizetype i = 0;
    qsizetype j = 0;
    while (i < left.size() || j < right.size()) {
        const bool takesLeft =
            j >= right.size() || (i < left.size() && !isMediaFieldBefore(right.at(j), left.at(i)));
        const QString key = takesLeft ? left.at(i).key : right.at(j).key;
        const QList<MediaField> one = takeKey(left, i, key);
        const QList<MediaField> other = takeKey(right, j, key);
        addRows(group, one, other, settings, rows);
    }
}

// A place in the sound of a file.
struct SoundPlace
{
    const MediaFile& file;
    qsizetype range = 0;
    qint64 done = 0;

    // The bytes from here on that stand behind each other.
    qint64 room()
    {
        while (range < file.sound.size() && done >= file.sound.at(range).length) {
            ++range;
            done = 0;
        }
        return range < file.sound.size() ? file.sound.at(range).length - done : 0;
    }
    QByteArray read(const BlockReader& reader, qint64 length)
    {
        const FileResult<QByteArray> bytes = reader.read(file.sound.at(range).offset + done, length);
        done += length;
        return bytes.ok() ? *bytes.value : QByteArray();
    }
};

} // namespace

DifferenceKind MediaComparison::kind() const
{
    DifferenceKind kind = DifferenceKind::Same;
    for (const MediaRow& row : rows) {
        kind = std::max(kind, row.kind);
    }
    return kind;
}

MediaComparison compareMedia(const MediaFile& left, const MediaFile& right, const MediaSettings& settings,
                             SoundVerdict sound)
{
    MediaComparison comparison;
    addGroup(MediaGroup::Metadata, left.metadata, right.metadata, settings, comparison.rows);
    addGroup(MediaGroup::Audio, left.audio, right.audio, settings, comparison.rows);
    for (MediaRow& row : comparison.rows) {
        if (sound == SoundVerdict::Different && !row.isOrphan() && row.field().key == dataKey) {
            row.kind = settings.isImportant(dataKey) ? DifferenceKind::Important : DifferenceKind::Unimportant;
        }
    }
    return comparison;
}

bool needsSoundComparison(const MediaFile& left, const MediaFile& right)
{
    return left.soundLength() > 0 && left.soundLength() == right.soundLength();
}

SoundVerdict compareSound(const MediaFile& left, const MediaFile& right, const CompareControl& control)
{
    if (left.soundLength() != right.soundLength()) {
        return SoundVerdict::Different;
    }
    const FileResult<BlockReader> leftReader = BlockReader::open(left.path);
    const FileResult<BlockReader> rightReader = BlockReader::open(right.path);
    if (!leftReader.ok() || !rightReader.ok() || leftReader.value->stamp() != left.stamp
        || rightReader.value->stamp() != right.stamp) {
        return SoundVerdict::Unknown;
    }
    const qint64 length = left.soundLength();
    SoundPlace one{left};
    SoundPlace other{right};
    for (qint64 done = 0; done < length;) {
        reportProgress(control, int(double(done) * 100 / double(length)));
        const qint64 size = std::min({chunkSize, one.room(), other.room()});
        const QByteArray leftBytes = one.read(*leftReader.value, size);
        const QByteArray rightBytes = other.read(*rightReader.value, size);
        if (leftBytes.size() != size || rightBytes.size() != size) {
            return SoundVerdict::Unknown;
        }
        if (leftBytes != rightBytes) {
            return SoundVerdict::Different;
        }
        done += size;
    }
    return SoundVerdict::Same;
}

QList<LineDifference> mediaValueDifferences(const QString& left, const QString& right)
{
    if (left == right) {
        return {};
    }
    if (left.size() <= longestDetail && right.size() <= longestDetail) {
        // Blanks count everywhere.
        ImportanceSettings everything;
        everything.leadingWhitespace = true;
        everything.trailingWhitespace = true;
        return lineDifferences(LineClassifier(everything, {}), {left, {}}, {right, {}});
    }
    const qsizetype shorter = std::min(left.size(), right.size());
    qsizetype start = 0;
    while (start < shorter && left.at(start) == right.at(start)) {
        ++start;
    }
    return {{int(start), int(left.size() - start), int(start), int(right.size() - start)}};
}

} // namespace chrono_compare
