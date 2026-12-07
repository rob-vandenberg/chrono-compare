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

#include "textcompare/text_side_file.h"

#include "places/places.h"

#include "files/atomic_file_writer.h"
#include "files/encoding_detector.h"
#include "files/text_decoder.h"
#include "formats/external_conversion.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

// --- Version ------------------------------------------------------------
// text_side_file.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Converts files in archives
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 blockSize = 1024 * 1024;

// Puts the bytes of a file in the place of another one in one step.
FileError replaceFile(const QString& source, const QString& target, const TextSaveOptions& options,
                      const std::stop_token& stop, FileStamp& stamp)
{
    QFile file(source);
    if (!file.open(QIODevice::ReadOnly)) {
        return {FileErrorKind::InputOutput, source, file.errorString()};
    }
    AtomicFileWriter writer;
    AtomicFileWriter::Options writing;
    writing.replaceReadOnly = options.replaceReadOnly;
    FileError error = writer.open(target, writing);
    while (error.ok() && !file.atEnd()) {
        const QByteArray block = file.read(blockSize);
        if (block.isEmpty()) {
            return {FileErrorKind::InputOutput, source, file.errorString()};
        }
        error = stop.stop_requested() ? makeFileError(FileErrorKind::Cancelled, target) : writer.write(block);
    }
    if (!error.ok()) {
        return error;
    }
    AtomicFileWriter::CommitOptions committing;
    committing.expected = options.expected;
    committing.beforeReplace = [&](const QString& replaced) {
        return makeBackup(replaced, options.backup, BackupOccasion::Save, stop);
    };
    error = writer.commit(committing);
    stamp = writer.writtenStamp();
    return error;
}

TextSaveResult saveConverted(const QString& path, const FileFormat& format, const TextLines& lines,
                             const TextSaveOptions& options, const std::stop_token& stop)
{
    TextSaveResult result;
    const QTemporaryDir folder;
    if (!folder.isValid()) {
        result.error = {FileErrorKind::InputOutput, path, folder.errorString()};
        return result;
    }
    // What was edited is the converted text: the file itself is only replaced by what it is converted back to.
    TextSaveOptions converted = options;
    converted.expected.reset();
    converted.backup = {};
    const QString text = folder.filePath(QFileInfo(path).fileName());
    result = saveTextFile(text, lines, converted, stop);
    if (!result.ok()) {
        result.error.path = path;
        return result;
    }
    const FileResult<ConvertedFile> made
        = runConversion({.commandLine = format.conversion.saving, .sourceFile = text, .originalFile = path}, stop);
    result.error = made.ok() ? replaceFile(made.value->path, path, options, stop, result.stamp) : made.error;
    return result;
}

} // namespace

TextReadOptions textReadOptions(const FileFormat& format, const QString& encoding)
{
    TextReadOptions options;
    options.encoding = encoding.isEmpty() ? format.encoding.encoding : encoding;
    options.controlZIsEndOfFile = format.encoding.controlZIsEndOfFile;
    options.charactersPerLineLimit = format.text.charactersPerLineLimit;
    return options;
}

TextSideFile loadTextSide(const TextSideRequest& request, std::stop_token stop,
                          const std::function<void(qint64, qint64)>& progress)
{
    TextSideFile side;
    const TextReadOptions options = textReadOptions(request.format, request.encoding);
    side.isConverted = needsConversion(request.format);
    side.canBeSaved = canSaveConverted(request.format);
    const std::optional<FileStamp> stamp = fileStamp(request.path);
    if (stamp && !stamp->exists) {
        return side;
    }
    side.exists = true;
    QString path = request.path;
    std::optional<ConvertedFile> converted;
    if (side.isConverted) {
        const FileResult<places::LocalCopy> source
            = places::namedCopy(path, [&stop] { return stop.stop_requested(); });
        if (!source.ok()) {
            side.error = source.error;
            return side;
        }
        FileResult<ConvertedFile> made = runConversion({.commandLine = request.format.conversion.loading,
                                                        .sourceFile = source.value->path,
                                                        .originalFile = path},
                                                       stop);
        if (!made.ok()) {
            side.error = made.error;
            return side;
        }
        converted = std::move(made.value);
        path = converted->path;
    }
    FileResult<TextFile> read = readTextFile(path, options, stop, progress);
    if (!read.ok()) {
        side.error = read.error;
        side.error.path = request.path;
        return side;
    }
    side.text = std::move(*read.value);
    // Taken before the conversion, so that a change during it is noticed.
    side.stamp = side.isConverted && stamp ? *stamp : side.text.stamp;
    return side;
}

TextSaveResult saveTextSide(const QString& path, const FileFormat& format, const TextLines& lines,
                            const TextSaveOptions& options, std::stop_token stop)
{
    return needsConversion(format) ? saveConverted(path, format, lines, options, stop)
                                   : saveTextFile(path, lines, options, stop);
}

FileResult<TextFile> decodeText(const QByteArray& bytes, const TextReadOptions& options)
{
    TextFile file;
    EncodingDetector detector;
    detector.feed(bytes);
    const EncodingDetector::Result detected = detector.result(
        options.fallbackEncoding.isEmpty() ? systemFallbackEncoding() : options.fallbackEncoding);
    file.looksBinary = detected.looksBinary;
    file.encoding = detected.encoding;
    if (!options.encoding.isEmpty()) {
        const QString name = normalizedEncodingName(options.encoding);
        file.encoding = {name, detected.encoding.byteOrderMark && detected.encoding.name == name};
    }
    if (!isKnownEncoding(file.encoding.name)) {
        return makeFileError(FileErrorKind::UnknownEncoding, {});
    }
    TextDecoder decoder(file.encoding.name);
    LineSplitter splitter(options.charactersPerLineLimit, options.controlZIsEndOfFile);
    const qsizetype mark = file.encoding.byteOrderMark ? byteOrderMarkOf(file.encoding.name).size() : 0;
    splitter.feed(decoder.decode(mark > 0 ? bytes.sliced(mark) : bytes, true));
    splitter.finish();
    file.lines = splitter.takeLines();
    file.textAfterEnd = splitter.textAfterEnd();
    file.keptByteCount = decoder.keptByteCount();
    return file;
}

} // namespace chrono_compare
