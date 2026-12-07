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

#include "files/text_file_writer.h"

#include "files/atomic_file_writer.h"
#include "files/text_encoder.h"

// --- Version ------------------------------------------------------------
// text_file_writer.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr size_t mostReported = 1000;
constexpr qsizetype bufferSize = 1024 * 1024;

// Encodes all lines into the new file; the target is not touched here.
FileError writeLines(AtomicFileWriter& writer, const QString& path, const TextLines& lines,
                     const TextSaveOptions& options, const std::stop_token& stop, TextSaveResult& result)
{
    const QString encoding = normalizedEncodingName(options.encoding.name);
    TextEncoder encoder(encoding, encoding == normalizedEncodingName(options.encodingWhenRead));
    QByteArray buffer;
    if (options.encoding.byteOrderMark)
        buffer = byteOrderMarkOf(encoding);

    qsizetype lineNumber = 0;
    const auto report = [&](qsizetype position, char32_t character) {
        ++result.unrepresentableCount;
        if (result.unrepresentable.size() < mostReported)
            result.unrepresentable.push_back({lineNumber, position, character});
    };
    for (const TextLine& line : lines) {
        buffer += encoder.encode(line.text + lineEndingText(line.ending), report);
        ++lineNumber;
        if (buffer.size() >= bufferSize) {
            if (stop.stop_requested())
                return makeFileError(FileErrorKind::Cancelled, path);
            if (FileError error = writer.write(buffer); !error.ok())
                return error;
            buffer.clear();
        }
    }
    buffer += encoder.encode(options.textAfterEnd, report);
    buffer += encoder.finish();
    if (FileError error = writer.write(buffer); !error.ok())
        return error;
    if (stop.stop_requested())
        return makeFileError(FileErrorKind::Cancelled, path);
    if (result.unrepresentableCount > 0 && !options.replaceUnrepresentable)
        return makeFileError(FileErrorKind::UnrepresentableCharacters, path);
    return {};
}

} // namespace

TextSaveResult saveTextFile(const QString& path, const TextLines& lines, const TextSaveOptions& options,
                            std::stop_token stop)
{
    TextSaveResult result;
    if (!isKnownEncoding(options.encoding.name)) {
        result.error = makeFileError(FileErrorKind::UnknownEncoding, path);
        return result;
    }
    const TextLines* saved = &lines;
    if (options.trimTrailingWhitespace || options.leadingSpacesToTabStop > 0) {
        result.savedLines = lines;
        if (options.trimTrailingWhitespace)
            trimTrailingWhitespace(result.savedLines);
        convertLeadingSpacesToTabs(result.savedLines, options.leadingSpacesToTabStop);
        result.linesUnchanged = result.savedLines == lines;
        saved = &result.savedLines;
    }

    AtomicFileWriter writer;
    AtomicFileWriter::Options writing;
    writing.replaceReadOnly = options.replaceReadOnly;
    result.error = writer.open(path, writing);
    if (result.ok())
        result.error = writeLines(writer, path, *saved, options, stop, result);
    if (!result.ok())
        return result;

    AtomicFileWriter::CommitOptions committing;
    committing.expected = options.expected;
    committing.beforeReplace = [&](const QString& replaced) {
        return makeBackup(replaced, options.backup, BackupOccasion::Save, stop);
    };
    result.error = writer.commit(committing);
    result.stamp = writer.writtenStamp();
    return result;
}

} // namespace chrono_compare
