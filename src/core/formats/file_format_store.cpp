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

#include "formats/file_format_store.h"

#include "files/atomic_file_writer.h"
#include "files/block_reader.h"
#include "files/file_copy.h"
#include "formats/file_format_json.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

// --- Version ------------------------------------------------------------
// file_format_store.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

namespace {

// No one's file formats are this large; a larger file is not ours.
constexpr qint64 largestFile = 64 * 1024 * 1024;

class FileFormatStoreText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::FileFormatStoreText)

public:
    static QString damaged() { return tr("The file with the file formats is damaged."); }
    static QString noFolder() { return tr("The settings folder could not be made."); }
};

FileResult<QJsonObject> readObject(const QString& path)
{
    const FileResult<BlockReader> reader = BlockReader::open(path);
    if (!reader.ok()) {
        return reader.error;
    }
    if (reader.value->size() > largestFile) {
        return FileError{FileErrorKind::Other, path, FileFormatStoreText::damaged()};
    }
    const FileResult<QByteArray> bytes = reader.value->read(0, reader.value->size());
    if (!bytes.ok()) {
        return bytes.error;
    }
    const QJsonDocument document = QJsonDocument::fromJson(*bytes.value);
    if (!document.isObject() || !document[QStringLiteral("formats")].isArray()) {
        return FileError{FileErrorKind::Other, path, FileFormatStoreText::damaged()};
    }
    return document.object();
}

FileFormatList formatsOf(const QJsonObject& object)
{
    const FileFormatList defaults = defaultFileFormats();
    FileFormatList formats;
    const QJsonArray stored = object[QStringLiteral("formats")].toArray();
    for (const QJsonValue& value : stored) {
        const QJsonObject source = value.toObject();
        const qsizetype builtIn = indexOfFileFormat(defaults, source[QStringLiteral("id")].toString());
        if (source[QStringLiteral("unchanged")].toBool()) {
            if (builtIn >= 0) {
                formats.append(defaults[builtIn]);
                formats.last().enabled = source[QStringLiteral("enabled")].toBool(true);
            }
        } else if (!source.isEmpty()) {
            formats.append(fileFormatFromJson(source));
        }
    }
    // Built-in formats the file does not know came with a newer program. The
    // fallbacks are always there.
    QSet<QString> known;
    const QJsonArray knownArray = object[QStringLiteral("knownBuiltIn")].toArray();
    for (const QJsonValue& id : knownArray) {
        known.insert(id.toString());
    }
    for (const FileFormat& format : defaults) {
        if (indexOfFileFormat(formats, format.id) < 0 && (format.isFallback || !known.contains(format.id))) {
            formats.append(format);
        }
    }
    putFileFormatsInOrder(formats);
    return formats;
}

} // namespace

QString fileFormatsPath(const QString& settingsFolder)
{
    return QDir(settingsFolder).filePath(QStringLiteral("file-formats.json"));
}

StoredFileFormats loadFileFormats(const QString& settingsFolder)
{
    const FileResult<QJsonObject> object = readObject(fileFormatsPath(settingsFolder));
    if (object.ok()) {
        return {formatsOf(*object.value), {}};
    }
    const bool firstTime = object.error.kind == FileErrorKind::NotFound;
    return {defaultFileFormats(), firstTime ? FileError() : object.error};
}

FileError saveFileFormats(const QString& settingsFolder, const FileFormatList& formats)
{
    const QString path = fileFormatsPath(settingsFolder);
    if (!QDir().mkpath(settingsFolder)) {
        return {FileErrorKind::Other, settingsFolder, FileFormatStoreText::noFolder()};
    }
    const FileFormatList defaults = defaultFileFormats();
    QJsonArray stored;
    for (const FileFormat& format : formats) {
        if (const qsizetype builtIn = indexOfFileFormat(defaults, format.id); builtIn >= 0) {
            FileFormat unchanged = defaults[builtIn];
            unchanged.enabled = format.enabled;
            if (unchanged == format) {
                stored.append(QJsonObject{{QStringLiteral("id"), format.id},
                                          {QStringLiteral("unchanged"), true},
                                          {QStringLiteral("enabled"), format.enabled}});
                continue;
            }
        }
        stored.append(fileFormatToJson(format));
    }
    QJsonArray known;
    for (const FileFormat& format : defaults) {
        known.append(format.id);
    }
    const QByteArray bytes = QJsonDocument(QJsonObject{{QStringLiteral("version"), 1},
                                                       {QStringLiteral("formats"), stored},
                                                       {QStringLiteral("knownBuiltIn"), known}})
                                 .toJson();

    AtomicFileWriter writer;
    FileError error = writer.open(path, {});
    if (error.ok()) {
        error = writer.write(bytes);
    }
    if (error.ok()) {
        AtomicFileWriter::CommitOptions options;
        options.beforeReplace = [](const QString& target) {
            if (readObject(target).ok()) {
                return FileError();
            }
            return copyFile(target, target + QStringLiteral(".damaged"), {});
        };
        error = writer.commit(options);
    }
    return error;
}

} // namespace chrono_compare
