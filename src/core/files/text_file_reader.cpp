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

#include "files/text_file_reader.h"

#include "files/encoding_detector.h"
#include "files/file_descriptor.h"
#include "files/text_decoder.h"

#include <algorithm>
#include <cerrno>
#include <new>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// text_file_reader.cpp 0.0.2

// --- Version history ----------------------------------------------------
// v0.0.2: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 blockSize = 1024 * 1024;

// A text takes about twice its size in memory. When there is less,
// the system would stop the program, so it is refused.
bool fitsInMemory(qint64 size)
{
    const qint64 memory = qint64(::sysconf(_SC_PHYS_PAGES)) * ::sysconf(_SC_PAGESIZE);
    return memory <= 0 || size <= memory / 3;
}

// Hands the whole file to use(), piece by piece; the last piece may be empty.
template <typename Use>
FileError forEachBlock(int descriptor, qint64 size, const QString& path, const std::stop_token& stop, Use use)
{
    QByteArray block;
    for (qint64 offset = 0;;) {
        if (stop.stop_requested())
            return makeFileError(FileErrorKind::Cancelled, path);
        // A file that keeps growing is read as far as it went when it was opened;
        // the files in /proc only say that they have no size.
        const qint64 wanted = size > 0 ? std::min(blockSize, size - offset) : blockSize;
        if (const int failure = readFullyAt(descriptor, offset, wanted, block))
            return makeSystemFileError(failure, path);
        offset += block.size();
        if (size == 0 && !fitsInMemory(offset))
            return makeFileError(FileErrorKind::TooLarge, path);
        const bool isLast = block.size() < wanted || (size > 0 && offset >= size);
        use(block, isLast);
        if (isLast)
            return {};
    }
}

FileResult<TextFile> read(const QString& path, const TextReadOptions& options, const std::stop_token& stop,
                          const std::function<void(qint64, qint64)>& progress)
{
    FileResult<FileDescriptor> opened = openForReading(path, stop);
    if (!opened.ok())
        return opened.error;
    const int descriptor = opened.value->get();
    struct stat status;
    if (::fstat(descriptor, &status) != 0)
        return makeSystemFileError(errno, path);
    const qint64 size = status.st_size;
    if (!fitsInMemory(size))
        return makeFileError(FileErrorKind::TooLarge, path);

    qint64 done = 0;
    const auto report = [&](qint64 count) {
        done += count;
        if (progress)
            progress(done, 2 * size);
    };

    TextFile file;
    file.stamp = fileStampOf(status);
    EncodingDetector detector;
    FileError error = forEachBlock(descriptor, size, path, stop, [&](const QByteArray& block, bool) {
        detector.feed(block);
        report(block.size());
    });
    if (!error.ok())
        return error;
    const EncodingDetector::Result detected = detector.result(
        options.fallbackEncoding.isEmpty() ? systemFallbackEncoding() : options.fallbackEncoding);
    file.looksBinary = detected.looksBinary;
    file.encoding = detected.encoding;
    if (!options.encoding.isEmpty()) {
        const QString name = normalizedEncodingName(options.encoding);
        file.encoding = {name, detected.encoding.byteOrderMark && detected.encoding.name == name};
    }

    if (!isKnownEncoding(file.encoding.name))
        return makeFileError(FileErrorKind::UnknownEncoding, path);
    TextDecoder decoder(file.encoding.name);
    LineSplitter splitter(options.charactersPerLineLimit, options.controlZIsEndOfFile);
    qsizetype markLeft = file.encoding.byteOrderMark ? byteOrderMarkOf(file.encoding.name).size() : 0;
    error = forEachBlock(descriptor, size, path, stop, [&](const QByteArray& block, bool isLast) {
        const qsizetype skipped = std::min(markLeft, block.size());
        markLeft -= skipped;
        splitter.feed(decoder.decode(skipped > 0 ? block.sliced(skipped) : block, isLast));
        report(block.size());
    });
    if (!error.ok())
        return error;
    splitter.finish();
    file.lines = splitter.takeLines();
    file.textAfterEnd = splitter.textAfterEnd();
    file.keptByteCount = decoder.keptByteCount();
    return file;
}

} // namespace

FileResult<TextFile> readTextFile(const QString& path, const TextReadOptions& options, std::stop_token stop,
                                  const std::function<void(qint64, qint64)>& progress)
{
    try {
        return read(path, options, stop, progress);
    } catch (const std::bad_alloc&) {
        return makeFileError(FileErrorKind::TooLarge, path);
    }
}

} // namespace chrono_compare
