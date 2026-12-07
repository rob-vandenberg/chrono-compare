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


#include "places/archive_edit.h"

#include "files/atomic_file_writer.h"
#include "files/block_reader.h"
#include "folders/content_tests.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <optional>
#include <tuple>
#include <utility>

#include <archive.h>
#include <archive_entry.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// archive_edit.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr qint64 pieceSize = 256 * 1024;

class EditText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::places::ArchiveEdit)

public:
    static QString oneFile() { return tr("This is one compressed file; nothing can be added to it or taken out of it."); }
    static QString name() { return tr("An archive cannot hold this name."); }
    static QString hardLink(const QString& path)
    {
        return tr("It cannot be changed, because %1 in the archive is a hard link to it.").arg(path);
    }
    static QString writing(const QString& reason) { return tr("The new archive could not be written (%1).").arg(reason); }
    static QString verification()
    {
        return tr("The new archive does not hold what it should. The old archive was kept.");
    }
};

ArchivePacking packingOf(const QString& typeId)
{
    static const QList<std::pair<QString, ArchivePacking>> packings{
        {QStringLiteral("zip"), {ARCHIVE_FORMAT_ZIP, {}, false}},
        {QStringLiteral("7z"), {ARCHIVE_FORMAT_7ZIP, {}, false}},
        {QStringLiteral("tar"), {ARCHIVE_FORMAT_TAR, {}, false}},
        {QStringLiteral("tar-gzip"), {ARCHIVE_FORMAT_TAR, {ARCHIVE_FILTER_GZIP}, false}},
        {QStringLiteral("tar-bzip2"), {ARCHIVE_FORMAT_TAR, {ARCHIVE_FILTER_BZIP2}, false}},
        {QStringLiteral("tar-xz"), {ARCHIVE_FORMAT_TAR, {ARCHIVE_FILTER_XZ}, false}},
        {QStringLiteral("tar-lzma"), {ARCHIVE_FORMAT_TAR, {ARCHIVE_FILTER_LZMA}, false}},
        {QStringLiteral("tar-z"), {ARCHIVE_FORMAT_TAR, {ARCHIVE_FILTER_COMPRESS}, false}},
        {QStringLiteral("tar-zstd"), {ARCHIVE_FORMAT_TAR, {ARCHIVE_FILTER_ZSTD}, false}},
    };
    for (const auto& [id, packing] : packings) {
        if (id == typeId) {
            return packing;
        }
    }
    return {};
}

struct WriteCloser
{
    void operator()(archive* handle) const { archive_write_free(handle); }
};
struct EntryFreer
{
    void operator()(archive_entry* entry) const { archive_entry_free(entry); }
};
using EntryPointer = std::unique_ptr<archive_entry, EntryFreer>;

void setTime(archive_entry* entry, qint64 modified)
{
    const qint64 seconds = modified >= 0 ? modified / 1000 : (modified - 999) / 1000;
    archive_entry_set_mtime(entry, time_t(seconds), long(modified - seconds * 1000) * 1'000'000);
}

void markChanged(TreeNode& node)
{
    node.isChanged = true;
    for (const auto& [name, child] : node.children) {
        markChanged(*child);
    }
}

// Whether a folder has a line of its own in the archive.
bool isWritten(const TreeNode& node)
{
    return node.number >= 0 || node.isChanged || !node.content.path.isEmpty();
}

} // namespace

struct ArchiveEdit::Expected
{
    QString path;
    qint64 size = 0;
    quint32 crc = 0;

    auto operator<=>(const Expected& other) const
    {
        return std::tie(path, size, crc) <=> std::tie(other.path, other.size, other.crc);
    }
    bool operator==(const Expected&) const = default;
};

// The new archive on its way to its file.
class ArchiveEdit::Output
{
public:
    Output(AtomicFileWriter& file, const ArchivePacking& packing) : m_file(file), m_archive(archive_write_new())
    {
        archive* handle = m_archive.get();
        if (packing.holdsOneFile) {
            archive_write_set_format_raw(handle);
        } else if ((packing.format & ARCHIVE_FORMAT_BASE_MASK) == ARCHIVE_FORMAT_ZIP) {
            archive_write_set_format_zip(handle);
        } else if ((packing.format & ARCHIVE_FORMAT_BASE_MASK) == ARCHIVE_FORMAT_7ZIP) {
            archive_write_set_format_7zip(handle);
        } else if (packing.format == ARCHIVE_FORMAT_TAR_GNUTAR) {
            archive_write_set_format_gnutar(handle);
        } else {
            archive_write_set_format_pax_restricted(handle);
        }
        for (const int filter : packing.filters) {
            archive_write_add_filter(handle, filter);
        }
        if (!packing.filters.isEmpty() || (packing.format & ARCHIVE_FORMAT_BASE_MASK) != ARCHIVE_FORMAT_TAR) {
            archive_write_set_bytes_in_last_block(handle, 1);
        }
        // Not every format has it; those that have not, keep names as they are.
        archive_write_set_options(handle, "hdrcharset=UTF-8");
        archive_clear_error(handle);
    }

    FileError open()
    {
        const int result = archive_write_open2(m_archive.get(), this, nullptr, &Output::write, nullptr, nullptr);
        return result < ARCHIVE_WARN ? failure() : FileError{};
    }
    FileError header(archive_entry* entry)
    {
        return archive_write_header(m_archive.get(), entry) < ARCHIVE_WARN ? failure() : FileError{};
    }
    FileError data(const char* bytes, qint64 count)
    {
        while (count > 0) {
            const la_ssize_t done = archive_write_data(m_archive.get(), bytes, size_t(count));
            if (done <= 0) {
                return failure();
            }
            bytes += done;
            count -= done;
        }
        return {};
    }
    FileError close() { return archive_write_close(m_archive.get()) < ARCHIVE_WARN ? failure() : FileError{}; }

    std::vector<Expected> expected;
    qint64 done = 0;
    qint64 total = 0;
    FileProgress progress;

private:
    static la_ssize_t write(archive* handle, void* data, const void* bytes, size_t count)
    {
        auto& output = *static_cast<Output*>(data);
        output.m_error = output.m_file.write(QByteArray::fromRawData(static_cast<const char*>(bytes), qsizetype(count)));
        if (output.m_error.ok()) {
            return la_ssize_t(count);
        }
        archive_set_error(handle, EIO, "write error");
        return -1;
    }

    FileError failure()
    {
        if (!m_error.ok()) {
            return m_error;
        }
        const char* reason = archive_error_string(m_archive.get());
        return {FileErrorKind::Other, {}, EditText::writing(QString::fromUtf8(reason ? reason : "?"))};
    }

    AtomicFileWriter& m_file;
    std::unique_ptr<archive, WriteCloser> m_archive;
    FileError m_error;
};

ArchiveEdit::ArchiveEdit(ArchivePlace& place, std::shared_ptr<const ArchiveContents> contents)
    : m_place(&place)
    , m_old(std::move(contents))
    , m_path(place.path())
    , m_packing(m_old->packing)
    , m_tree(m_old->tree.clone())
    , m_isNested(place.isNested())
{
}

bool ArchiveEdit::canMake(const QString& typeId)
{
    return packingOf(typeId).format != 0;
}

std::unique_ptr<ArchiveEdit> ArchiveEdit::ofNew(const QString& path, const QString& typeId)
{
    if (!canMake(typeId)) {
        return nullptr;
    }
    std::unique_ptr<ArchiveEdit> edit(new ArchiveEdit);
    edit->m_path = path;
    edit->m_packing = packingOf(typeId);
    return edit;
}

QString ArchiveEdit::absolute(const QString& inside) const
{
    return inside.isEmpty() ? m_path : m_path + QLatin1Char('/') + inside;
}

FileResult<PlaceItem> ArchiveEdit::look(const QString& inside) const
{
    return m_tree.look(inside);
}

FileResult<std::vector<PlaceItem>> ArchiveEdit::list(const QString& inside) const
{
    return m_tree.list(inside);
}

FileResult<LocalCopy> ArchiveEdit::fetch(const QString& inside, const StopRequested& stop)
{
    const TreeNode* node = m_tree.find(inside);
    if (!node || node->item.type != ItemType::File) {
        return makeFileError(node ? FileErrorKind::NotAFile : FileErrorKind::NotFound, absolute(inside));
    }
    if (!node->content.path.isEmpty()) {
        return node->content;
    }
    // It may have another name by now.
    QString old;
    forEachNode(m_old->tree.root(), [&](const QString& path, const TreeNode& other) {
        if (other.number == node->number) {
            old = path;
        }
    });
    return m_place->fetch(old, stop, {});
}

FileError ArchiveEdit::checkName(const QString& inside) const
{
    if (m_packing.holdsOneFile) {
        return placeError(absolute(inside), EditText::oneFile());
    }
    const std::optional<QString> safe = ItemTree::safePath(inside);
    if (!safe || *safe != inside || inside.isEmpty()) {
        return placeError(absolute(inside), EditText::name());
    }
    return {};
}

FileError ArchiveEdit::makeFolder(const QString& inside)
{
    if (FileError error = checkName(inside); !error.ok()) {
        return error;
    }
    if (m_tree.find(inside)) {
        return makeFileError(FileErrorKind::AlreadyExists, absolute(inside));
    }
    PlaceItem folder;
    folder.type = ItemType::Folder;
    folder.permissions = 0755;
    folder.modified = QDateTime::currentMSecsSinceEpoch();
    TreeNode* node = m_tree.add(inside, folder);
    if (!node) {
        return makeFileError(FileErrorKind::NotFound, absolute(inside));
    }
    node->isChanged = true;
    return {};
}

FileError ArchiveEdit::replaceNode(const QString& inside, const LocalCopy& content, const PlaceItem& item)
{
    TreeNode* old = m_tree.find(inside);
    if (!old) {
        if (FileError error = checkName(inside); !error.ok()) {
            return error;
        }
    } else if (old->item.isFolder()) {
        return makeFileError(FileErrorKind::IsAFolder, absolute(inside));
    }
    TreeNode* node = m_tree.add(inside, item);
    if (!node) {
        return makeFileError(FileErrorKind::NotFound, absolute(inside));
    }
    node->content = content;
    node->isChanged = true;
    node->hardLink.clear();
    return {};
}

FileError ArchiveEdit::put(const QString& inside, const LocalCopy& content, const PlaceItem& item)
{
    PlaceItem file = item;
    file.type = ItemType::File;
    file.size = QFileInfo(content.path).size();
    return replaceNode(inside, content, file);
}

FileError ArchiveEdit::putLink(const QString& inside, const PlaceItem& link)
{
    if (m_packing.holdsOneFile) {
        return placeError(absolute(inside), EditText::oneFile());
    }
    PlaceItem item = link;
    item.type = ItemType::Link;
    return replaceNode(inside, {}, item);
}

FileError ArchiveEdit::remove(const QString& inside)
{
    if (m_packing.holdsOneFile) {
        return placeError(absolute(inside), EditText::oneFile());
    }
    const TreeNode* node = inside.isEmpty() ? nullptr : m_tree.find(inside);
    if (!node) {
        return makeFileError(FileErrorKind::NotFound, absolute(inside));
    }
    if (!node->children.empty()) {
        return makeFileError(FileErrorKind::FolderNotEmpty, absolute(inside));
    }
    m_tree.take(inside);
    // A folder that was only there because of what was in it stays, as it would on a disk.
    const qsizetype slash = inside.lastIndexOf(QLatin1Char('/'));
    if (slash > 0) {
        TreeNode* folder = m_tree.find(inside.first(slash));
        folder->isChanged = folder->isChanged || folder->number < 0;
    }
    return {};
}

FileError ArchiveEdit::rename(const QString& from, const QString& to, bool mayReplace)
{
    if (from == to) {
        return {};
    }
    if (FileError error = checkName(to); !error.ok()) {
        return error;
    }
    const TreeNode* node = from.isEmpty() ? nullptr : m_tree.find(from);
    if (!node) {
        return makeFileError(FileErrorKind::NotFound, absolute(from));
    }
    const TreeNode* old = m_tree.find(to);
    if (old && (!mayReplace || old->item.isFolder())) {
        return makeFileError(FileErrorKind::AlreadyExists, absolute(to));
    }
    const TreeNode* folder = m_tree.find(to.first(std::max<qsizetype>(to.lastIndexOf(QLatin1Char('/')), 0)));
    if (to.startsWith(from + QLatin1Char('/')) || !folder || !folder->item.isFolder()) {
        return makeFileError(FileErrorKind::NotFound, absolute(to));
    }
    std::unique_ptr<TreeNode> taken = m_tree.take(from);
    markChanged(*taken);
    m_tree.put(to, std::move(taken));
    return {};
}

TreeNode* ArchiveEdit::changeable(const QString& inside, FileError& error)
{
    TreeNode* node = inside.isEmpty() ? nullptr : m_tree.find(inside);
    if (!node) {
        error = makeFileError(FileErrorKind::NotFound, absolute(inside));
    } else if (m_packing.holdsOneFile) {
        error = placeError(absolute(inside), EditText::oneFile());
        node = nullptr;
    }
    return node;
}

FileError ArchiveEdit::setModified(const QString& inside, qint64 modified)
{
    FileError error;
    if (TreeNode* node = changeable(inside, error)) {
        node->item.modified = modified;
        node->isChanged = true;
    }
    return error;
}

FileError ArchiveEdit::setPermissions(const QString& inside, quint32 permissions)
{
    FileError error;
    if (TreeNode* node = changeable(inside, error)) {
        node->item.permissions = permissions & 07777;
        node->isChanged = true;
    }
    return error;
}

// What a hard link leads to has to be there, under the name the link knows, with the contents it had.
FileError ArchiveEdit::checkHardLinks() const
{
    FileError error;
    forEachNode(m_tree.root(), [&](const QString& path, const TreeNode& node) {
        if (node.hardLink.isEmpty() || !error.ok()) {
            return;
        }
        const TreeNode* before = m_old->tree.find(node.hardLink);
        const TreeNode* now = m_tree.find(node.hardLink);
        if (before && (!now || now->number != before->number || !now->content.path.isEmpty())) {
            error = placeError(absolute(node.hardLink), EditText::hardLink(path));
        }
    });
    return error;
}

FileError ArchiveEdit::writeAll(Output& output, const StopRequested& stop)
{
    struct Place
    {
        QString path;
        const TreeNode* node;
    };
    QHash<qint64, Place> kept;
    std::vector<Place> added;
    forEachNode(m_tree.root(), [&](const QString& path, const TreeNode& node) {
        output.total += node.item.size;
        if (node.number >= 0) {
            kept.insert(node.number, {path, &node});
        } else if (isWritten(node)) {
            added.push_back({path, &node});
        }
    });
    QByteArray piece(pieceSize, Qt::Uninitialized);
    const auto report = [&output](qint64 count) {
        output.done += count;
        if (output.progress) {
            output.progress(std::min(output.done, output.total), output.total);
        }
    };
    const auto describe = [this](archive_entry* entry, const Place& place) {
        const PlaceItem& item = place.node->item;
        if (!m_packing.holdsOneFile) {
            archive_entry_set_pathname_utf8(
                entry, (item.isFolder() ? place.path + QLatin1Char('/') : place.path).toUtf8().constData());
        }
        setTime(entry, item.modified);
        archive_entry_set_perm(entry, item.permissions);
    };
    // A file of the person's own, or a folder or a link.
    const auto writeNew = [&](archive_entry* entry, const Place& place) -> FileError {
        const PlaceItem& item = place.node->item;
        describe(entry, place);
        archive_entry_set_hardlink(entry, nullptr);
        archive_entry_sparse_clear(entry);
        if (m_packing.holdsOneFile) {
            archive_entry_set_pathname(entry, "data");
        }
        std::optional<BlockReader> reader;
        if (item.isFolder()) {
            archive_entry_set_filetype(entry, AE_IFDIR);
            archive_entry_set_size(entry, 0);
        } else if (item.type == ItemType::Link) {
            archive_entry_set_filetype(entry, AE_IFLNK);
            archive_entry_set_symlink_utf8(entry, item.linkTarget.constData());
            archive_entry_set_size(entry, 0);
        } else {
            FileResult<BlockReader> opened = BlockReader::open(place.node->content.path);
            if (!opened.ok()) {
                return opened.error;
            }
            reader = std::move(*opened.value);
            archive_entry_set_filetype(entry, AE_IFREG);
            archive_entry_set_size(entry, reader->size());
        }
        if (FileError error = output.header(entry); !error.ok()) {
            return error;
        }
        Expected expected{m_packing.holdsOneFile ? QString() : place.path, 0, 0};
        while (reader && expected.size < reader->size()) {
            if (stop && stop()) {
                return makeFileError(FileErrorKind::Cancelled, m_path);
            }
            FileResult<QByteArray> block = reader->read(expected.size, pieceSize);
            if (!block.ok()) {
                return block.error;
            }
            if (block.value->isEmpty()) {
                return makeFileError(FileErrorKind::ChangedOnDisk, place.node->content.path);
            }
            if (FileError error = output.data(block.value->constData(), block.value->size()); !error.ok()) {
                return error;
            }
            expected.crc = folders::updatedCrc(expected.crc, block.value->constData(), block.value->size());
            expected.size += block.value->size();
            report(block.value->size());
        }
        output.expected.push_back(expected);
        return {};
    };

    if (m_place) {
        LibarchiveReader reader(m_place->source(), std::nullopt, stop);
        for (;;) {
            const LibarchiveReader::Next next = reader.next();
            if (next == LibarchiveReader::Next::End) {
                break;
            }
            if (next == LibarchiveReader::Next::Failed) {
                return reader.error();
            }
            const auto place = kept.constFind(reader.number());
            const bool isOutside = m_old->outside.contains(reader.number());
            if (place == kept.cend() && !isOutside) {
                continue;
            }
            const EntryPointer entry(archive_entry_clone(reader.entry()));
            if (place != kept.cend()
                && (!place->node->content.path.isEmpty()
                    || (place->node->item.type == ItemType::Link && place->node->isChanged))) {
                if (FileError error = writeNew(entry.get(), *place); !error.ok()) {
                    return error;
                }
                continue;
            }
            const bool isLink = archive_entry_hardlink(entry.get()) != nullptr;
            archive_entry_sparse_clear(entry.get());
            if (place != kept.cend() && place->node->isChanged) {
                describe(entry.get(), *place);
            }
            if (FileError error = output.header(entry.get()); !error.ok()) {
                return error;
            }
            Expected expected{place == kept.cend()       ? reader.path()
                                  : m_packing.holdsOneFile ? QString()
                                                           : place->path,
                              0, 0};
            const bool hasData = archive_entry_filetype(entry.get()) == AE_IFREG && !isLink;
            while (hasData) {
                const qint64 got = reader.read(piece.data(), piece.size());
                if (got < 0) {
                    return reader.error();
                }
                if (got == 0) {
                    break;
                }
                if (FileError error = output.data(piece.constData(), got); !error.ok()) {
                    return error;
                }
                expected.crc = folders::updatedCrc(expected.crc, piece.constData(), got);
                expected.size += got;
                report(got);
            }
            output.expected.push_back(expected);
        }
    }
    for (const Place& place : added) {
        const EntryPointer entry(archive_entry_new());
        archive_entry_set_uid(entry.get(), ::getuid());
        archive_entry_set_gid(entry.get(), ::getgid());
        if (FileError error = writeNew(entry.get(), place); !error.ok()) {
            return error;
        }
    }
    return output.close();
}

FileError ArchiveEdit::verify(const QString& file, std::vector<Expected> expected, const StopRequested& stop) const
{
    LibarchiveReader::Source source;
    source.files = {file};
    source.path = m_path;
    source.holdsOneFile = m_packing.holdsOneFile;
    LibarchiveReader reader(source, std::nullopt, stop);
    const FileError differs{FileErrorKind::Other, m_path, EditText::verification()};
    std::vector<Expected> found;
    QByteArray piece(pieceSize, Qt::Uninitialized);
    for (;;) {
        const LibarchiveReader::Next next = reader.next();
        if (next == LibarchiveReader::Next::End) {
            break;
        }
        if (next == LibarchiveReader::Next::Failed) {
            return reader.trouble() == LibarchiveReader::Trouble::Cancelled ? reader.error() : differs;
        }
        Expected item{m_packing.holdsOneFile ? QString() : reader.path(), 0, 0};
        const bool hasData = reader.item().type == ItemType::File && reader.hardLink().isEmpty();
        while (hasData) {
            const qint64 got = reader.read(piece.data(), piece.size());
            if (got < 0) {
                return reader.trouble() == LibarchiveReader::Trouble::Cancelled ? reader.error() : differs;
            }
            if (got == 0) {
                break;
            }
            item.crc = folders::updatedCrc(item.crc, piece.constData(), got);
            item.size += got;
        }
        found.push_back(item);
    }
    const auto normalize = [](std::vector<Expected>& items) {
        for (Expected& item : items) {
            item.path = ItemTree::safePath(item.path).value_or(item.path);
        }
        std::sort(items.begin(), items.end());
    };
    normalize(expected);
    normalize(found);
    return expected == found ? FileError{} : differs;
}

FileError ArchiveEdit::commit(const StopRequested& stop, const FileProgress& progress)
{
    if (m_old) {
        if (FileError error = checkHardLinks(); !error.ok()) {
            return error;
        }
    }
    // Gone or changed since it was read: what is there now is not written over, and nothing is made out of nothing.
    if (m_old && !m_isNested && fileStamp(m_path) != std::optional(m_old->stamp)) {
        return makeFileError(FileErrorKind::ChangedOnDisk, m_path);
    }
    AtomicFileWriter writer;
    if (FileError error = writer.open(m_path, {}); !error.ok()) {
        return error;
    }
    Output output(writer, m_packing);
    output.progress = progress;
    FileError error = output.open();
    if (error.ok()) {
        error = writeAll(output, stop);
    }
    if (error.ok()) {
        error = verify(writer.temporaryFile(), std::move(output.expected), stop);
    }
    if (!error.ok()) {
        if (error.path.isEmpty()) {
            error.path = m_path;
        }
        return error;
    }
    AtomicFileWriter::CommitOptions options;
    options.mayReplace = m_old != nullptr;
    // An archive inside another is only a copy on this disk.
    if (m_old && !writer.isInPlace()) {
        options.expected = m_old->stamp;
    }
    return writer.commit(options);
}

} // namespace chrono_compare::places
