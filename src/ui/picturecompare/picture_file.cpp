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

#include "picturecompare/picture_file.h"

#include "files/block_reader.h"
#include "formats/external_conversion.h"

#include <QBuffer>
#include <QCoreApplication>
#include <QImage>
#include <QImageReader>

#include <mutex>

// --- Version ------------------------------------------------------------
// picture_file.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

FileError problem(const QString& path, FileErrorKind kind, const QString& reason)
{
    return {kind, path, reason};
}

FileError tooLarge(const QString& path, QSize size)
{
    return problem(path, FileErrorKind::TooLarge,
                   QCoreApplication::translate("PictureFile", "The picture is too large to be shown (%1 x %2 pixels).")
                       .arg(size.width())
                       .arg(size.height()));
}

FileError tooLargeFile(const QString& path)
{
    return problem(path, FileErrorKind::TooLarge,
                   QCoreApplication::translate("PictureFile", "The file is too large to be shown as a picture."));
}

std::optional<FileFormat> formatFor(const PictureLoadRequest& request)
{
    const qsizetype chosen = indexOfFileFormat(request.formats, request.formatId);
    if (!request.formatId.isEmpty() && chosen >= 0) {
        return request.formats.at(chosen);
    }
    const QString path = request.path.isEmpty() ? request.formatPath : request.path;
    return FileFormatFinder(request.formats).find(path, FileFormatKind::Picture);
}

// The whole file: what is decoded does not change while another program writes.
FileResult<QByteArray> bytesOf(const QString& path, FileStamp& stamp, std::stop_token stop)
{
    FileResult<BlockReader> reader = BlockReader::open(path, stop);
    if (!reader.ok()) {
        return reader.error;
    }
    stamp = reader.value->stamp();
    if (reader.value->size() > largestPictureBytes) {
        return tooLargeFile(path);
    }
    return reader.value->read(0, reader.value->size());
}

// Of the pictures of an icon the largest one; of other files the first.
void chooseInFile(QImageReader& reader)
{
    if (reader.format() != "ico") {
        return;
    }
    int best = 0;
    int bestArea = 0;
    for (int i = 0; i < reader.imageCount() && reader.jumpToImage(i); ++i) {
        const int area = reader.size().width() * reader.size().height();
        if (area > bestArea) {
            best = i;
            bestArea = area;
        }
    }
    reader.jumpToImage(best);
}

void takePixels(PictureFile& file, const QImage& image)
{
    file.depth = image.bitPlaneCount();
    file.hasAlpha = image.hasAlphaChannel();
    // Every row of this format is as long as its pixels.
    const auto kept = std::make_shared<const QImage>(
        image.convertToFormat(file.hasAlpha ? QImage::Format_ARGB32 : QImage::Format_RGB32));
    if (!kept->isNull()) {
        const auto* pixels = reinterpret_cast<const PicturePixel*>(kept->constBits());
        file.pixels = PicturePixels(kept->size(), std::shared_ptr<const PicturePixel>(kept, pixels));
    }
}

void decode(PictureFile& file, QByteArray bytes)
{
    // For all of Qt's readers; those of the program's own pictures stay far below it.
    static std::once_flag once;
    std::call_once(once, [] { QImageReader::setAllocationLimit(int(largestPictureBytes / (1024 * 1024))); });
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(false);
    file.typeName = QString::fromLatin1(reader.format());
    file.pictureCount = std::max(1, reader.imageCount());
    if (!reader.canRead()) {
        file.error = problem(file.path, FileErrorKind::Other,
                             QCoreApplication::translate("PictureFile", "The file is not a picture that can be read."));
        return;
    }
    chooseInFile(reader);
    const QSize size = reader.size();
    const QImage::Format stored = reader.imageFormat();
    const int bits = stored == QImage::Format_Invalid ? 32 : QImage::toPixelFormat(stored).bitsPerPixel();
    if (size.isValid() && !isPictureSizeAllowed(size.width(), size.height(), std::max(4, bits / 8))) {
        file.error = tooLarge(file.path, size);
        return;
    }
    const QImage image = reader.read();
    if (image.isNull()) {
        file.error = problem(file.path, FileErrorKind::Other,
                             QCoreApplication::translate("PictureFile", "The picture is damaged: %1")
                                 .arg(reader.errorString()));
        return;
    }
    if (!isPictureSizeAllowed(image.width(), image.height())) {
        file.error = tooLarge(file.path, image.size());
        return;
    }
    takePixels(file, image);
    if (file.pixels.isEmpty()) {
        file.error = problem(file.path, FileErrorKind::TooLarge,
                             QCoreApplication::translate("PictureFile", "There is not enough memory for the picture."));
    }
}

} // namespace

PictureFile loadPictureFile(const PictureLoadRequest& request, std::stop_token stop)
{
    PictureFile file;
    file.path = request.path;
    file.format = formatFor(request);
    if (request.path.isEmpty()) {
        return file;
    }
    const std::optional<FileStamp> before = fileStamp(request.path);
    ConvertedFile converted;
    QString source = request.path;
    if (file.format && needsConversion(*file.format) && before && before->exists) {
        FileResult<ConvertedFile> result = runConversion({.commandLine = file.format->conversion.loading,
                                                          .sourceFile = request.path,
                                                          .originalFile = request.path},
                                                         stop);
        if (!result.ok()) {
            file.error = result.error;
            return file;
        }
        converted = *result.value;
        source = converted.path;
    }
    FileResult<QByteArray> bytes = bytesOf(source, file.stamp, stop);
    if (!bytes.ok()) {
        file.error = bytes.error;
        file.error.path = request.path;
        return file;
    }
    if (!converted.path.isEmpty() && before) {
        file.stamp = *before;
    }
    file.metadata = readPictureMetadata(*bytes.value);
    if (!stop.stop_requested()) {
        decode(file, std::move(*bytes.value));
    }
    return file;
}

PictureFile pictureFileOf(const QImage& image)
{
    PictureFile file;
    if (isPictureSizeAllowed(image.width(), image.height())) {
        takePixels(file, image);
    } else if (!image.isNull()) {
        file.error = tooLarge({}, image.size());
    }
    return file;
}

} // namespace chrono_compare
