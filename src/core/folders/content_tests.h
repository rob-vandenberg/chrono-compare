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

#include "folder_settings.h"
#include "folder_source.h"

#include <QString>

#include <memory>
#include <optional>

// --- Version ------------------------------------------------------------
// content_tests.h 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

enum class ContentResult : quint8 {
    NotCompared,
    BinarySame,
    RulesSame,       // differs in bytes only in what the rules ignore
    Unimportant,     // only unimportant differences
    Important,       // important differences
    BinaryDifferent, // at least one byte differs
    Error,
    Cancelled
};

inline constexpr bool isSame(ContentResult result)
{
    return result == ContentResult::BinarySame || result == ContentResult::RulesSame;
}

struct ContentOutcome
{
    ContentResult result = ContentResult::NotCompared;
    QString error;
    std::optional<quint32> firstCrc;
    std::optional<quint32> secondCrc;
};

// A file to be compared; kept apart from the tree, so that a job can use it on its own thread.
struct ContentFile
{
    std::shared_ptr<const FolderSource> source;
    QByteArray path;
    FolderEntry entry;
};

// Compares by the rules of the file formats; made by the text and format code. Called on several threads at once, and
// only for files already known to differ in bytes. Answers RulesSame, Unimportant, Important, Error or Cancelled;
// NotCompared when no file format has rules for these files.
class RulesComparer
{
public:
    virtual ~RulesComparer() = default;
    virtual ContentOutcome compare(const ContentFile &first, const ContentFile &second,
                                   const JobToken &token) const = 0;

    // Whether two changed versions can be put together without a conflict; nothing when that is not known.
    virtual std::optional<bool> canMerge(const ContentFile &left, const ContentFile &center, const ContentFile &right,
                                         const JobToken &token) const
    {
        Q_UNUSED(left)
        Q_UNUSED(center)
        Q_UNUSED(right)
        Q_UNUSED(token)
        return std::nullopt;
    }
};

ContentOutcome compareContents(const ContentFile &first, const ContentFile &second, ContentMethod method,
                               const RulesComparer *rules, const JobToken &token);

// The CRC-32 of a file; nothing, and the reason, when it cannot be read or the job was stopped.
std::optional<quint32> fileCrc(const ContentFile &file, const JobToken &token, QString *error);

// Adds bytes to a CRC-32 that begins as 0.
quint32 updatedCrc(quint32 crc, const char *bytes, qint64 count);

} // namespace chrono_compare::folders
