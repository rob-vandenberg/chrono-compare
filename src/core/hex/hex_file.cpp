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

#include "hex/hex_file.h"

#include "files/atomic_file_writer.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_file.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 chunkSize = 1024 * 1024;

FileResult<HexContent> contentOf(const QString& path, qint64 memoryLimit, FileStamp& stamp, std::stop_token stop)
{
    FileResult<BlockReader> reader = BlockReader::open(path, stop);
    if (!reader.ok()) {
        return reader.error;
    }
    stamp = reader.value->stamp();
    const qint64 size = reader.value->size();
    if (size == 0) {
        return HexContent();
    }
    if (size > memoryLimit) {
        return HexContent({{std::make_shared<HexFileStore>(std::move(*reader.value)), 0, size}});
    }
    FileResult<QByteArray> bytes = reader.value->read(0, size);
    if (!bytes.ok()) {
        return bytes.error;
    }
    return HexContent(piecesOf(*bytes.value));
}

std::optional<FileFormat> formatFor(const HexLoadRequest& request)
{
    const qsizetype chosen = indexOfFileFormat(request.formats, request.formatId);
    if (!request.formatId.isEmpty() && chosen >= 0) {
        return request.formats.at(chosen);
    }
    const QString path = request.path.isEmpty() ? request.formatPath : request.path;
    return FileFormatFinder(request.formats).find(path, FileFormatKind::Hex);
}

FileError writeContent(AtomicFileWriter& writer, const HexContent& content, const QString& path, std::stop_token stop)
{
    QByteArray chunk;
    for (qint64 done = 0; done < content.size(); done += chunk.size()) {
        if (stop.stop_requested()) {
            return makeFileError(FileErrorKind::Cancelled, path);
        }
        chunk.resize(std::min(chunkSize, content.size() - done));
        if (!content.read(done, chunk.data(), chunk.size())) {
            return makeFileError(content.isUnchanged() ? FileErrorKind::InputOutput : FileErrorKind::ChangedOnDisk,
                                 path);
        }
        if (FileError error = writer.write(chunk); !error.ok()) {
            return error;
        }
    }
    // What was written is worth nothing when the file changed below it.
    return content.isUnchanged() ? FileError{} : makeFileError(FileErrorKind::ChangedOnDisk, path);
}

// The bytes as the format wants them in the file.
FileResult<ConvertedFile> convertForSaving(const HexSaveRequest& request, std::stop_token stop)
{
    ConvertedFile raw{{}, std::make_shared<QTemporaryDir>()};
    if (!raw.folder->isValid()) {
        return makeFileError(FileErrorKind::Other, request.path);
    }
    raw.path = raw.folder->filePath(QStringLiteral("edited"));
    AtomicFileWriter writer;
    FileError error = writer.open(raw.path, {});
    if (error.ok()) {
        error = writeContent(writer, request.content, raw.path, stop);
    }
    if (error.ok()) {
        error = writer.commit({});
    }
    if (!error.ok()) {
        return error;
    }
    return runConversion({.commandLine = request.format->conversion.saving,
                          .sourceFile = raw.path,
                          .originalFile = request.path},
                         stop);
}

} // namespace

HexFile loadHexFile(const HexLoadRequest& request, std::stop_token stop)
{
    HexFile file;
    file.path = request.path;
    file.format = formatFor(request);
    if (request.path.isEmpty()) {
        return file;
    }
    QString source = request.path;
    if (file.format && needsConversion(*file.format)) {
        if (const std::optional<FileStamp> stamp = fileStamp(request.path); stamp && !stamp->exists) {
            file.error = makeFileError(FileErrorKind::NotFound, request.path);
            return file;
        }
        FileResult<ConvertedFile> converted = runConversion(
            {.commandLine = file.format->conversion.loading, .sourceFile = request.path, .originalFile = request.path},
            stop);
        if (!converted.ok()) {
            file.error = converted.error;
            return file;
        }
        file.converted = *converted.value;
        source = file.converted.path;
    }
    // Before reading, so that a later change is never taken for the state that was read.
    const std::optional<FileStamp> before = fileStamp(request.path);
    FileResult<HexContent> content = contentOf(source, request.memoryLimit, file.stamp, stop);
    if (!content.ok()) {
        file.error = content.error;
        file.error.path = request.path;
        return file;
    }
    if (!file.converted.path.isEmpty() && before) {
        file.stamp = *before;
    }
    file.content = *content.value;
    return file;
}

HexSaved saveHexFile(const HexSaveRequest& request, std::stop_token stop)
{
    HexSaved saved;
    AtomicFileWriter writer;
    AtomicFileWriter::Options attributes;
    attributes.replaceReadOnly = request.replaceReadOnly;
    saved.error = writer.open(request.path, attributes);
    if (!saved.error.ok()) {
        return saved;
    }
    const bool converts = request.format && needsConversion(*request.format);
    HexContent content = request.content;
    ConvertedFile converted;
    if (converts) {
        FileResult<ConvertedFile> result = convertForSaving(request, stop);
        FileStamp stamp;
        FileResult<HexContent> read =
            result.ok() ? contentOf(result.value->path, 0, stamp, stop) : FileResult<HexContent>(result.error);
        if (!read.ok()) {
            saved.error = read.error;
            return saved;
        }
        converted = *result.value;
        content = *read.value;
    }
    saved.error = writeContent(writer, content, request.path, stop);
    if (!saved.error.ok()) {
        return saved;
    }
    AtomicFileWriter::CommitOptions options;
    options.expected = request.expected;
    options.beforeReplace = [&request, stop](const QString& target) {
        return makeBackup(target, request.backup, BackupOccasion::Save, stop);
    };
    saved.error = writer.commit(options);
    if (!saved.error.ok()) {
        return saved;
    }
    saved.stamp = writer.writtenStamp();
    if (!converts) {
        FileStamp stamp;
        FileResult<HexContent> read = contentOf(request.path, request.memoryLimit, stamp, stop);
        // Only when it is still what was written.
        if (read.ok() && stamp == saved.stamp && read.value->size() == request.content.size()) {
            saved.content = *read.value;
        }
    }
    return saved;
}

} // namespace chrono_compare
