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


#include "places/archive_place.h"

#include "files/file_descriptor.h"
#include "places/archive_edit.h"
#include "places/archive_passwords.h"
#include "places/staging.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <utility>

#include <archive.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// archive_place.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr qint64 mostItems = 2'000'000;
constexpr qint64 pieceSize = 256 * 1024;
constexpr int mostWrongPasswords = 20;
// From the third file that is asked for, an archive that can only be read from its beginning is unpacked at once.
constexpr int extractionsOneByOne = 2;

class PlaceText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::places::ArchivePlace)

public:
    static QString kind() { return tr("Archives of this kind can only be read."); }
    static QString encrypted() { return tr("Archives protected by a password can only be read."); }
    static QString parts() { return tr("Archives in several parts can only be read."); }
    static QString readOnly() { return tr("The archive is read-only."); }
    static QString tooMany() { return tr("The archive holds too many files."); }
    static QString brokenHardLink() { return tr("The file it is a hard link to is not in the archive."); }
};

bool lock(std::timed_mutex& mutex, const StopRequested& stop)
{
    while (!mutex.try_lock_for(std::chrono::milliseconds(50))) {
        if (stop && stop()) {
            return false;
        }
    }
    return true;
}

// A file that is being filled.
class StagedWriter
{
public:
    StagedWriter(const PlaceItem& item, qint64 room) : m_item(item), m_room(room) {}

    FileError begin()
    {
        FileResult<LocalCopy> staged = makeStagedFile();
        if (!staged.ok()) {
            return staged.error;
        }
        m_copy = *staged.value;
        m_file = FileDescriptor(::open(QFile::encodeName(m_copy.path).constData(), O_WRONLY | O_CLOEXEC));
        return m_file.valid() ? FileError{} : makeSystemFileError(errno, m_copy.path);
    }
    FileError write(const char* bytes, qint64 count)
    {
        m_written += count;
        if (m_written > m_room) {
            return makeFileError(FileErrorKind::DiskFull, m_copy.path);
        }
        const int failure = writeFully(m_file.get(), bytes, count);
        return failure ? makeSystemFileError(failure, m_copy.path) : FileError{};
    }
    // The time as in the archive, so that the copy passes for the file.
    FileError end()
    {
        const qint64 seconds = m_item.modified >= 0 ? m_item.modified / 1000 : (m_item.modified - 999) / 1000;
        const timespec time{time_t(seconds), long(m_item.modified - seconds * 1000) * 1'000'000};
        const timespec times[2] = {time, time};
        ::futimens(m_file.get(), times);
        const int failure = m_file.close();
        return failure ? makeSystemFileError(failure, m_copy.path) : FileError{};
    }
    const LocalCopy& copy() const { return m_copy; }
    qint64 written() const { return m_written; }

private:
    PlaceItem m_item;
    qint64 m_room;
    LocalCopy m_copy;
    FileDescriptor m_file;
    qint64 m_written = 0;
};

// Reads one file of an archive directly, without a copy of it.
class ArchiveFile : public QIODevice
{
public:
    explicit ArchiveFile(std::unique_ptr<LibarchiveReader> reader) : m_reader(std::move(reader)) {}

    bool isSequential() const override { return true; }

protected:
    qint64 readData(char* bytes, qint64 count) override
    {
        const qint64 got = m_reader->read(bytes, count);
        if (got < 0) {
            setErrorString(m_reader->error().reason);
            return -1;
        }
        return got;
    }
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    std::unique_ptr<LibarchiveReader> m_reader;
};

bool isWritableFilter(int filter)
{
    switch (filter) {
    case ARCHIVE_FILTER_GZIP:
    case ARCHIVE_FILTER_BZIP2:
    case ARCHIVE_FILTER_XZ:
    case ARCHIVE_FILTER_LZMA:
    case ARCHIVE_FILTER_LZIP:
    case ARCHIVE_FILTER_ZSTD:
    case ARCHIVE_FILTER_COMPRESS:
        return true;
    default:
        return false;
    }
}

bool isWritable(const ArchivePacking& packing)
{
    const bool filtersOk = std::all_of(packing.filters.begin(), packing.filters.end(), &isWritableFilter);
    if (packing.holdsOneFile) {
        return filtersOk && packing.filters.size() == 1;
    }
    switch (packing.format & ARCHIVE_FORMAT_BASE_MASK) {
    case ARCHIVE_FORMAT_ZIP:
    case ARCHIVE_FORMAT_7ZIP:
        return packing.filters.isEmpty();
    case ARCHIVE_FORMAT_TAR:
        return filtersOk && packing.filters.size() <= 1;
    default:
        return false;
    }
}

bool holdsEncrypted(const TreeNode& node)
{
    return node.isEncrypted
        || std::any_of(node.children.begin(), node.children.end(),
                       [](const auto& child) { return holdsEncrypted(*child.second); });
}

QByteArray beginningOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly | QIODevice::Unbuffered) ? file.read(8) : QByteArray();
}

// Puts an item in the tree as far as its name allows.
TreeNode* addTo(ArchiveContents& contents, const QString& path, const PlaceItem& item, qint64 number)
{
    const std::optional<QString> safe = ItemTree::safePath(path);
    TreeNode* node = safe ? contents.tree.add(*safe, item) : nullptr;
    if (!node) {
        contents.outside.insert(number);
        return nullptr;
    }
    // The last of several with one name holds. The root has no line of its own, and stays as it is.
    if (safe->isEmpty()) {
        contents.outside.insert(number);
        return nullptr;
    }
    node->number = number;
    // A folder the archive does not name is as new as what is in it.
    for (qsizetype slash = safe->indexOf(QLatin1Char('/')); slash >= 0;
         slash = safe->indexOf(QLatin1Char('/'), slash + 1)) {
        if (TreeNode* folder = contents.tree.find(safe->first(slash)); folder && folder->number < 0) {
            folder->item.modified = std::max(folder->item.modified, item.modified);
        }
    }
    return node;
}

} // namespace

ArchivePlace::ArchivePlace(const QString& path, const LocalCopy& file, const QString& typeId, bool holdsOneFile)
    : m_path(path)
    , m_file(file)
    , m_typeId(typeId)
    , m_holdsOneFile(holdsOneFile)
{
}

// abc.7z.001, abc.7z.002, and so on, are one.
QStringList ArchivePlace::parts() const
{
    QStringList files{m_file.path};
    if (!m_file.path.endsWith(QLatin1String(".001"))) {
        return files;
    }
    for (int number = 2; number < 1000; ++number) {
        const QString next = m_file.path.chopped(3) + QStringLiteral("%1").arg(number, 3, 10, QLatin1Char('0'));
        if (!QFileInfo::exists(next)) {
            break;
        }
        files.append(next);
    }
    return files;
}

LibarchiveReader::Source ArchivePlace::source() const
{
    LibarchiveReader::Source source;
    source.files = parts();
    source.path = m_path;
    source.holdsOneFile = m_holdsOneFile;
    source.oneName = QFileInfo(m_path).completeBaseName();
    if (const std::optional<FileStamp> stamp = fileStamp(m_file.path)) {
        source.modified = stamp->modifiedNanoseconds / 1'000'000;
    }
    return source;
}

ArchiveChildJob ArchivePlace::childJob(const std::optional<QString>& password, const StopRequested& stop) const
{
    const ArchiveChildKind kind = m_reader == Reader::Chm ? ArchiveChildKind::Chm
        : m_reader == Reader::Wim                         ? ArchiveChildKind::Wim
                                                          : ArchiveChildKind::SevenZip;
    return {kind, m_file.path, password, stop};
}

ArchivePlace::Attempt ArchivePlace::afterTrouble(LibarchiveReader::Trouble trouble, const FileError& error) const
{
    const bool wantsPassword = trouble == LibarchiveReader::Trouble::NeedsPassword
        || trouble == LibarchiveReader::Trouble::WrongPassword;
    return {!wantsPassword, error};
}

ArchivePlace::Attempt ArchivePlace::afterTrouble(ChildTrouble trouble) const
{
    switch (trouble) {
    case ChildTrouble::None:
        return {};
    case ChildTrouble::NeedsPassword:
    case ChildTrouble::WrongPassword:
        return {false, passwordError(m_path)};
    case ChildTrouble::Cancelled:
        return {true, makeFileError(FileErrorKind::Cancelled, m_path)};
    case ChildTrouble::TooLarge:
        return {true, archiveTooLargeError(m_path)};
    case ChildTrouble::Damaged:
        break;
    }
    return {true, damagedArchiveError(m_path)};
}

// Again and again with what the person says, until it is right.
FileError ArchivePlace::withPassword(const StopRequested& stop, const Extract& attempt)
{
    std::optional<QString> password;
    {
        const std::lock_guard guard(m_state);
        password = m_password;
    }
    for (int tries = 0;; ++tries) {
        const Attempt result = attempt(password);
        if (result.isOver || tries >= mostWrongPasswords) {
            if (result.error.ok() && password) {
                const std::lock_guard guard(m_state);
                m_password = password;
            }
            return result.error;
        }
        password = passwords::passwordOf(m_path, password, stop);
        if (!password) {
            return stop && stop() ? makeFileError(FileErrorKind::Cancelled, m_path) : result.error;
        }
    }
}

FileError ArchivePlace::load(const StopRequested& stop)
{
    if (!lock(m_loading, stop)) {
        return makeFileError(FileErrorKind::Cancelled, m_path);
    }
    const std::lock_guard guard(m_loading, std::adopt_lock);
    {
        const std::lock_guard state(m_state);
        if (m_contents) {
            return {};
        }
    }
    return read(stop);
}

FileError ArchivePlace::read(const StopRequested& stop)
{
    const QByteArray begin = beginningOf(m_file.path);
    if (begin.startsWith("ITSF")) {
        m_reader = Reader::Chm;
    } else if (begin.startsWith("MSWIM")) {
        m_reader = Reader::Wim;
    }
    auto contents = std::make_shared<ArchiveContents>();
    const std::optional<FileStamp> stamp = fileStamp(m_file.path);
    if (!stamp || !stamp->exists) {
        return makeFileError(FileErrorKind::NotFound, m_path);
    }
    contents->stamp = *stamp;
    FileError error = withPassword(stop, [&](const std::optional<QString>& password) {
        *contents = ArchiveContents{};
        contents->stamp = *stamp;
        Attempt attempt;
        if (m_reader == Reader::Libarchive) {
            attempt = readByLibarchive(password, stop, *contents);
            // What libarchive cannot decrypt, 7-Zip's own library can.
            if (begin.startsWith("7z\xBC\xAF\x27\x1C") && (!attempt.isOver || holdsEncrypted(contents->tree.root()))) {
                m_reader = Reader::SevenZip;
                *contents = ArchiveContents{};
                contents->stamp = *stamp;
            }
        }
        if (m_reader != Reader::Libarchive) {
            attempt = readByChild(password, stop, *contents);
        }
        return attempt;
    });
    if (!error.ok()) {
        return error;
    }
    const std::lock_guard state(m_state);
    m_contents = std::move(contents);
    return {};
}

ArchivePlace::Attempt ArchivePlace::readByLibarchive(const std::optional<QString>& password,
                                                     const StopRequested& stop, ArchiveContents& contents)
{
    LibarchiveReader reader(source(), password, stop);
    QByteArray piece;
    for (;;) {
        const LibarchiveReader::Next next = reader.next();
        if (next == LibarchiveReader::Next::End) {
            break;
        }
        if (next == LibarchiveReader::Next::Failed) {
            return afterTrouble(reader.trouble(), reader.error());
        }
        if (reader.number() >= mostItems) {
            return {true, placeError(m_path, PlaceText::tooMany())};
        }
        PlaceItem item = reader.item();
        const QString hardLink = reader.hardLink();
        if (item.type == ItemType::File && !reader.knowsSize() && hardLink.isEmpty()) {
            // Only its end tells how large it is.
            piece.resize(pieceSize);
            item.size = 0;
            for (;;) {
                const qint64 got = reader.read(piece.data(), piece.size());
                if (got < 0) {
                    return afterTrouble(reader.trouble(), reader.error());
                }
                if (got == 0) {
                    break;
                }
                item.size += got;
                if (item.size > stagingRoom() && item.size / 20'000 > contents.stamp.size) {
                    return {true, archiveTooLargeError(m_path)};
                }
            }
        }
        if (TreeNode* node = addTo(contents, reader.path(), item, reader.number())) {
            node->isEncrypted = reader.isEncrypted();
            node->hardLink = hardLink.isEmpty() ? QString() : ItemTree::safePath(hardLink).value_or(QString());
        }
    }
    contents.packing = {reader.format(), reader.filters(), m_holdsOneFile};
    // A hard link is as large as what it leads to.
    std::vector<std::pair<QString, qint64>> sizes;
    forEachNode(contents.tree.root(), [&](const QString& path, const TreeNode& node) {
        if (!node.hardLink.isEmpty()) {
            if (const TreeNode* target = contents.tree.find(node.hardLink); target && target != &node) {
                sizes.emplace_back(path, target->item.size);
            }
        }
    });
    for (const auto& [path, size] : sizes) {
        contents.tree.find(path)->item.size = size;
    }
    return {};
}

ArchivePlace::Attempt ArchivePlace::readByChild(const std::optional<QString>& password, const StopRequested& stop,
                                                ArchiveContents& contents)
{
    std::vector<ChildItem> items;
    if (const ChildTrouble trouble = childJob(password, stop).list(items); trouble != ChildTrouble::None) {
        return afterTrouble(trouble);
    }
    if (qint64(items.size()) > mostItems) {
        return {true, placeError(m_path, PlaceText::tooMany())};
    }
    for (const ChildItem& from : items) {
        PlaceItem item;
        item.type = from.isFolder ? ItemType::Folder : from.isLink ? ItemType::Link : ItemType::File;
        item.size = std::max<qint64>(0, from.size);
        item.modified = from.modified;
        item.permissions = from.permissions & 07777;
        if (from.hasCrc) {
            item.crc = from.crc;
        }
        if (TreeNode* node = addTo(contents, from.path, item, from.number)) {
            node->isEncrypted = from.isEncrypted;
        }
    }
    return {};
}

PlaceAbilities ArchivePlace::abilities() const
{
    const std::lock_guard state(m_state);
    PlaceAbilities result;
    if (!m_contents || m_reader == Reader::Chm || m_reader == Reader::Wim) {
        result.whyNotWritable = PlaceText::kind();
    } else if (m_reader == Reader::SevenZip || holdsEncrypted(m_contents->tree.root())) {
        result.whyNotWritable = PlaceText::encrypted();
    } else if (parts().size() > 1 || m_file.path.endsWith(QLatin1String(".001"))) {
        result.whyNotWritable = PlaceText::parts();
    } else if (!isWritable(m_contents->packing)) {
        result.whyNotWritable = PlaceText::kind();
    } else if (!m_file.keptBy
               && ::faccessat(AT_FDCWD, QFile::encodeName(m_file.path).constData(), W_OK, AT_EACCESS) != 0) {
        result.whyNotWritable = PlaceText::readOnly();
    } else {
        result.isWritable = true;
    }
    return result;
}

FileResult<PlaceItem> ArchivePlace::look(const QString& inside, const StopRequested& stop)
{
    if (FileError error = load(stop); !error.ok()) {
        return error;
    }
    return m_contents->tree.look(inside);
}

FileResult<std::vector<PlaceItem>> ArchivePlace::list(const QString& inside, const StopRequested& stop)
{
    if (FileError error = load(stop); !error.ok()) {
        return error;
    }
    return m_contents->tree.list(inside);
}

const TreeNode* ArchivePlace::contentsOf(const QString& inside, FileError& error) const
{
    const TreeNode* node = m_contents->tree.find(inside);
    if (!node) {
        error = makeFileError(FileErrorKind::NotFound, inside);
        return nullptr;
    }
    // A hard link to a hard link, at most as often as there can be.
    for (int steps = 0; !node->hardLink.isEmpty(); ++steps) {
        node = m_contents->tree.find(node->hardLink);
        if (!node || steps > 100) {
            error = placeError(inside, PlaceText::brokenHardLink());
            return nullptr;
        }
    }
    if (node->item.isFolder()) {
        error = makeFileError(FileErrorKind::IsAFolder, inside);
        return nullptr;
    }
    if (node->item.type != ItemType::File) {
        error = makeFileError(FileErrorKind::NotAFile, inside);
        return nullptr;
    }
    return node;
}

bool ArchivePlace::isRandomAccess() const
{
    if (m_reader != Reader::Libarchive || !m_contents->packing.filters.isEmpty()) {
        return false;
    }
    switch (m_contents->packing.format & ARCHIVE_FORMAT_BASE_MASK) {
    case ARCHIVE_FORMAT_ZIP:
    case ARCHIVE_FORMAT_TAR:
    case ARCHIVE_FORMAT_ISO9660:
    case ARCHIVE_FORMAT_AR:
    case ARCHIVE_FORMAT_CPIO:
        return true;
    default:
        return false;
    }
}

ArchivePlace::Attempt ArchivePlace::extract(const QHash<qint64, PlaceItem>& wanted,
                                            const std::optional<QString>& password, const StopRequested& stop,
                                            const FileProgress& progress, QHash<qint64, LocalCopy>& copies) const
{
    if (m_reader != Reader::Libarchive) {
        return extractByChild(wanted, password, stop, copies);
    }
    LibarchiveReader reader(source(), password, stop);
    QByteArray piece(pieceSize, Qt::Uninitialized);
    qint64 room = stagingRoom();
    while (copies.size() < wanted.size()) {
        const LibarchiveReader::Next next = reader.next();
        if (next == LibarchiveReader::Next::End) {
            return {true, makeFileError(FileErrorKind::ChangedOnDisk, m_path)};
        }
        if (next == LibarchiveReader::Next::Failed) {
            return afterTrouble(reader.trouble(), reader.error());
        }
        const auto item = wanted.constFind(reader.number());
        if (item == wanted.cend()) {
            continue;
        }
        StagedWriter writer(*item, room);
        if (FileError error = writer.begin(); !error.ok()) {
            return {true, error};
        }
        for (;;) {
            const qint64 got = reader.read(piece.data(), piece.size());
            if (got < 0) {
                return afterTrouble(reader.trouble(), reader.error());
            }
            if (got == 0) {
                break;
            }
            if (FileError error = writer.write(piece.constData(), got); !error.ok()) {
                return {true, error};
            }
            if (progress) {
                progress(writer.written(), std::max(item->size, writer.written()));
            }
        }
        if (FileError error = writer.end(); !error.ok()) {
            return {true, error};
        }
        room -= writer.written();
        copies.insert(reader.number(), writer.copy());
    }
    return {};
}

ArchivePlace::Attempt ArchivePlace::extractByChild(const QHash<qint64, PlaceItem>& wanted,
                                                   const std::optional<QString>& password, const StopRequested& stop,
                                                   QHash<qint64, LocalCopy>& copies) const
{
    QList<quint32> numbers;
    for (auto it = wanted.cbegin(); it != wanted.cend(); ++it) {
        numbers.append(quint32(it.key()));
    }
    std::sort(numbers.begin(), numbers.end());
    qint64 room = stagingRoom();
    std::unique_ptr<StagedWriter> writer;
    qint64 current = -1;
    FileError error;
    ArchiveChildJob::Sink sink;
    sink.begin = [&](quint32 number, qint64 size) {
        const auto item = wanted.constFind(number);
        if (item == wanted.cend() || size > room) {
            error = item == wanted.cend() ? damagedArchiveError(m_path) : archiveTooLargeError(m_path);
            return false;
        }
        current = number;
        writer = std::make_unique<StagedWriter>(*item, room);
        error = writer->begin();
        return error.ok();
    };
    sink.bytes = [&](const QByteArray& bytes) {
        error = writer->write(bytes.constData(), bytes.size());
        return error.ok();
    };
    sink.end = [&] {
        error = writer->end();
        if (error.ok()) {
            room -= writer->written();
            copies.insert(current, writer->copy());
        }
        return error.ok();
    };
    const ChildTrouble trouble = childJob(password, stop).extract(numbers, sink);
    if (!error.ok()) {
        return {true, error};
    }
    if (trouble != ChildTrouble::None) {
        return afterTrouble(trouble);
    }
    return copies.size() == wanted.size() ? Attempt{} : Attempt{true, damagedArchiveError(m_path)};
}

FileResult<LocalCopy> ArchivePlace::fetch(const QString& inside, const StopRequested& stop,
                                          const FileProgress& progress)
{
    if (FileError error = load(stop); !error.ok()) {
        return error;
    }
    FileError error;
    const TreeNode* node = contentsOf(inside, error);
    if (!node) {
        return error;
    }
    if (!lock(m_extracting, stop)) {
        return makeFileError(FileErrorKind::Cancelled, inside);
    }
    const std::lock_guard guard(m_extracting, std::adopt_lock);
    if (const auto copy = m_copies.constFind(node->number); copy != m_copies.cend()) {
        return *copy;
    }
    if (const auto held = m_held.constFind(node->number); held != m_held.cend()) {
        if (std::shared_ptr<const void> keptBy = held->keptBy.lock()) {
            return LocalCopy{held->path, keptBy};
        }
    }
    QHash<qint64, PlaceItem> wanted{{node->number, node->item}};
    if (!isRandomAccess() && ++m_extractions > extractionsOneByOne) {
        qint64 total = 0;
        QHash<qint64, PlaceItem> all;
        forEachNode(m_contents->tree.root(), [&](const QString&, const TreeNode& other) {
            if (other.item.type == ItemType::File && other.hardLink.isEmpty() && other.number >= 0) {
                total += other.item.size;
                all.insert(other.number, other.item);
            }
        });
        if (total < stagingRoom() / 2) {
            wanted = all;
        }
    }
    QHash<qint64, LocalCopy> copies;
    error = withPassword(stop, [&](const std::optional<QString>& password) {
        copies.clear();
        return extract(wanted, password, stop, progress, copies);
    });
    if (!error.ok()) {
        if (error.path.isEmpty() || error.path == m_path) {
            error.path = m_path + QLatin1Char('/') + inside;
        }
        return error;
    }
    if (wanted.size() > 1) {
        m_copies = copies;
    } else {
        // Those nobody uses any more are forgotten.
        m_held.removeIf([](const auto& held) { return held.value().keptBy.expired(); });
        const LocalCopy copy = copies.value(node->number);
        m_held.insert(node->number, {copy.path, copy.keptBy});
    }
    return copies.value(node->number);
}

std::unique_ptr<QIODevice> ArchivePlace::open(const QString& inside, const StopRequested& stop, FileError* error)
{
    *error = load(stop);
    if (!error->ok()) {
        return nullptr;
    }
    const TreeNode* node = contentsOf(inside, *error);
    if (!node) {
        return nullptr;
    }
    if (!isRandomAccess() || node->isEncrypted) {
        return Place::open(inside, stop, error);
    }
    auto reader = std::make_unique<LibarchiveReader>(source(), std::nullopt, stop);
    while (reader->next() == LibarchiveReader::Next::Item) {
        if (reader->number() == node->number) {
            auto file = std::make_unique<ArchiveFile>(std::move(reader));
            file->open(QIODevice::ReadOnly | QIODevice::Unbuffered);
            return file;
        }
    }
    *error = reader->error().ok() ? makeFileError(FileErrorKind::ChangedOnDisk, m_path) : reader->error();
    return nullptr;
}

std::unique_ptr<PlaceEdit> ArchivePlace::edit(const StopRequested& stop, FileError* error)
{
    *error = load(stop);
    if (!error->ok()) {
        return nullptr;
    }
    const PlaceAbilities able = abilities();
    if (!able.isWritable) {
        *error = placeError(m_path, able.whyNotWritable);
        return nullptr;
    }
    return std::make_unique<ArchiveEdit>(*this, m_contents);
}

} // namespace chrono_compare::places
