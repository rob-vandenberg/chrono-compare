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


#include "places/libarchive_reader.h"

#include "files/file_descriptor.h"

#include <QCoreApplication>
#include <QFile>

#include <algorithm>
#include <cerrno>
#include <vector>

#include <archive.h>
#include <archive_entry.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

// --- Version ------------------------------------------------------------
// libarchive_reader.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr qint64 blockSize = 256 * 1024;
// What an archive of any use does not reach: so much more inside than it is large itself.
constexpr qint64 suspiciousSize = qint64(16) * 1024 * 1024 * 1024;
constexpr qint64 suspiciousRatio = 20'000;
constexpr int mostRetries = 10;

class ReaderText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::places::ArchiveReader)

public:
    static QString password() { return tr("The archive is protected by a password."); }
    static QString damaged() { return tr("The archive is damaged, or not of a kind that can be opened."); }
    static QString damagedBecause(const QString& reason)
    {
        return tr("The archive is damaged, or not of a kind that can be opened (%1).").arg(reason);
    }
    static QString tooLarge() { return tr("The archive holds more than can be unpacked on this computer."); }
};

// Names in an archive are UTF-8, or in a set of characters the archive does not tell.
QString decoded(const char* utf8, const char* raw)
{
    if (utf8 && *utf8) {
        return QString::fromUtf8(utf8);
    }
    if (!raw) {
        return {};
    }
    const QByteArray bytes(raw);
    const QString text = QString::fromUtf8(bytes);
    return text.toUtf8() == bytes ? text : QString::fromLatin1(bytes);
}

} // namespace

FileError passwordError(const QString& path)
{
    return {FileErrorKind::PermissionDenied, path, ReaderText::password()};
}

FileError damagedArchiveError(const QString& path, const QString& reason)
{
    return placeError(path, reason.isEmpty() ? ReaderText::damaged() : ReaderText::damagedBecause(reason));
}

FileError archiveTooLargeError(const QString& path)
{
    return {FileErrorKind::TooLarge, path, ReaderText::tooLarge()};
}

// The parts one after the other, as one file.
struct LibarchiveReader::Input
{
    struct Part
    {
        FileDescriptor descriptor;
        qint64 begin = 0;
        qint64 size = 0;
    };

    std::vector<Part> parts;
    qint64 size = 0;
    qint64 at = 0;
    QByteArray block;
    StopRequested stop;
    bool isStopped = false;

    static la_ssize_t read(archive* handle, void* data, const void** bytes)
    {
        auto& input = *static_cast<Input*>(data);
        if (input.stop && input.stop()) {
            input.isStopped = true;
            archive_set_error(handle, ECANCELED, "cancelled");
            return ARCHIVE_FATAL;
        }
        for (const Part& part : input.parts) {
            if (input.at < part.begin || input.at >= part.begin + part.size) {
                continue;
            }
            if (const int failure = readFullyAt(part.descriptor.get(), input.at - part.begin, blockSize, input.block)) {
                archive_set_error(handle, failure, "read error");
                return ARCHIVE_FATAL;
            }
            *bytes = input.block.constData();
            input.at += input.block.size();
            return input.block.size();
        }
        return 0;
    }

    static la_int64_t skip(archive*, void* data, la_int64_t count)
    {
        auto& input = *static_cast<Input*>(data);
        const qint64 skipped = std::clamp<qint64>(count, 0, input.size - input.at);
        input.at += skipped;
        return skipped;
    }

    static la_int64_t seek(archive*, void* data, la_int64_t offset, int whence)
    {
        auto& input = *static_cast<Input*>(data);
        const qint64 from = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? input.at : input.size;
        if (offset < -from || offset > input.size - from) {
            return ARCHIVE_FATAL;
        }
        input.at = from + offset;
        return input.at;
    }
};

LibarchiveReader::LibarchiveReader(const Source& source, const std::optional<QString>& password, StopRequested stop)
    : m_source(source)
    , m_stop(std::move(stop))
    , m_input(std::make_unique<Input>())
{
    begin(password);
}

LibarchiveReader::~LibarchiveReader()
{
    if (m_archive) {
        archive_read_free(m_archive);
    }
}

void LibarchiveReader::begin(const std::optional<QString>& password)
{
    m_input->stop = m_stop;
    for (const QString& file : std::as_const(m_source.files)) {
        Input::Part part;
        part.descriptor = FileDescriptor(::open(QFile::encodeName(file).constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
        struct stat status;
        if (!part.descriptor.valid() || ::fstat(part.descriptor.get(), &status) != 0) {
            m_error = makeSystemFileError(errno, m_source.path);
            m_trouble = Trouble::Damaged;
            return;
        }
        part.begin = m_input->size;
        part.size = S_ISREG(status.st_mode) ? status.st_size : 0;
        m_input->size += part.size;
        m_input->parts.push_back(std::move(part));
    }
    m_archive = archive_read_new();
    // Not all the library has: some of it runs other programs, or takes any text for an archive.
    archive_read_support_filter_bzip2(m_archive);
    archive_read_support_filter_compress(m_archive);
    archive_read_support_filter_gzip(m_archive);
    archive_read_support_filter_lzip(m_archive);
    archive_read_support_filter_lzma(m_archive);
    archive_read_support_filter_xz(m_archive);
    archive_read_support_filter_zstd(m_archive);
    archive_read_support_filter_rpm(m_archive);
    if (m_source.holdsOneFile) {
        archive_read_support_format_raw(m_archive);
    } else {
        archive_read_support_format_7zip(m_archive);
        archive_read_support_format_ar(m_archive);
        archive_read_support_format_cab(m_archive);
        archive_read_support_format_cpio(m_archive);
        archive_read_support_format_iso9660(m_archive);
        archive_read_support_format_lha(m_archive);
        archive_read_support_format_rar(m_archive);
        archive_read_support_format_rar5(m_archive);
        archive_read_support_format_tar(m_archive);
        archive_read_support_format_zip(m_archive);
    }
    if (password) {
        archive_read_add_passphrase(m_archive, password->toUtf8().constData());
    }
    archive_read_set_read_callback(m_archive, &Input::read);
    archive_read_set_skip_callback(m_archive, &Input::skip);
    archive_read_set_seek_callback(m_archive, &Input::seek);
    archive_read_set_callback_data(m_archive, m_input.get());
    if (archive_read_open1(m_archive) < ARCHIVE_WARN) {
        fail();
    }
}

void LibarchiveReader::fail()
{
    const QByteArray reason = archive_error_string(m_archive) ? archive_error_string(m_archive) : "";
    if (m_input->isStopped) {
        m_trouble = Trouble::Cancelled;
        m_error = makeFileError(FileErrorKind::Cancelled, m_source.path);
        return;
    }
    // The library tells it in words only.
    const QByteArray lower = reason.toLower();
    if (lower.contains("passphrase")) {
        m_trouble = lower.contains("incorrect") ? Trouble::WrongPassword : Trouble::NeedsPassword;
        m_error = passwordError(m_source.path);
        return;
    }
    if (lower.contains("encrypted")) {
        m_trouble = Trouble::NeedsPassword;
        m_error = passwordError(m_source.path);
        return;
    }
    m_trouble = Trouble::Damaged;
    m_error = damagedArchiveError(m_source.path, QString::fromUtf8(reason));
}

LibarchiveReader::Next LibarchiveReader::next()
{
    if (m_trouble != Trouble::None) {
        return Next::Failed;
    }
    for (int tries = 0;; ++tries) {
        if (m_stop && m_stop()) {
            m_trouble = Trouble::Cancelled;
            m_error = makeFileError(FileErrorKind::Cancelled, m_source.path);
            return Next::Failed;
        }
        const int result = archive_read_next_header(m_archive, &m_entry);
        if (result == ARCHIVE_EOF) {
            return Next::End;
        }
        if (result == ARCHIVE_RETRY && tries < mostRetries) {
            continue;
        }
        if (result < ARCHIVE_WARN) {
            fail();
            return Next::Failed;
        }
        break;
    }
    // Any text passes for one compressed file when nothing is compressed.
    if (m_source.holdsOneFile && archive_filter_count(m_archive) < 2) {
        m_trouble = Trouble::Damaged;
        m_error = damagedArchiveError(m_source.path);
        return Next::Failed;
    }
    const qint64 unpacked = archive_filter_bytes(m_archive, 0);
    if (unpacked > suspiciousSize && unpacked / suspiciousRatio > m_input->size) {
        m_trouble = Trouble::TooLarge;
        m_error = archiveTooLargeError(m_source.path);
        return Next::Failed;
    }
    ++m_number;
    return Next::Item;
}

qint64 LibarchiveReader::read(char* bytes, qint64 count)
{
    if (m_stop && m_stop()) {
        m_trouble = Trouble::Cancelled;
        m_error = makeFileError(FileErrorKind::Cancelled, m_source.path);
        return -1;
    }
    for (int tries = 0;; ++tries) {
        const la_ssize_t got = archive_read_data(m_archive, bytes, size_t(count));
        if (got == ARCHIVE_RETRY && tries < mostRetries) {
            continue;
        }
        if (got < 0) {
            fail();
            return -1;
        }
        return got;
    }
}

QString LibarchiveReader::path() const
{
    if (m_source.holdsOneFile) {
        return m_source.oneName;
    }
    return decoded(archive_entry_pathname_utf8(m_entry), archive_entry_pathname(m_entry));
}

PlaceItem LibarchiveReader::item() const
{
    PlaceItem item;
    item.size = std::max<qint64>(0, archive_entry_size(m_entry));
    item.modified = archive_entry_mtime_is_set(m_entry)
        ? qint64(archive_entry_mtime(m_entry)) * 1000 + archive_entry_mtime_nsec(m_entry) / 1'000'000
        : m_source.modified;
    item.permissions = archive_entry_perm(m_entry) & 07777;
    item.owner = decoded(archive_entry_uname_utf8(m_entry), archive_entry_uname(m_entry));
    item.group = decoded(archive_entry_gname_utf8(m_entry), archive_entry_gname(m_entry));
    const auto type = archive_entry_filetype(m_entry);
    if (type == AE_IFDIR) {
        item.type = ItemType::Folder;
        item.size = 0;
    } else if (type == AE_IFLNK) {
        item.type = ItemType::Link;
        item.linkTarget = decoded(archive_entry_symlink_utf8(m_entry), archive_entry_symlink(m_entry)).toUtf8();
        item.size = item.linkTarget.size();
    } else if (type != AE_IFREG && type != 0) {
        item.type = ItemType::Other;
    }
    if (m_source.holdsOneFile) {
        item.permissions = 0644;
    }
    return item;
}

QString LibarchiveReader::hardLink() const
{
    return decoded(archive_entry_hardlink_utf8(m_entry), archive_entry_hardlink(m_entry));
}

bool LibarchiveReader::isEncrypted() const
{
    return archive_entry_is_encrypted(m_entry) != 0;
}

bool LibarchiveReader::knowsSize() const
{
    return archive_entry_size_is_set(m_entry) != 0;
}

FileError LibarchiveReader::error() const
{
    return m_error;
}

bool LibarchiveReader::mayHoldEncrypted() const
{
    return m_archive && archive_read_has_encrypted_entries(m_archive) == 1;
}

int LibarchiveReader::format() const
{
    return m_archive ? archive_format(m_archive) : 0;
}

QList<int> LibarchiveReader::filters() const
{
    QList<int> codes;
    for (int i = 0; m_archive && i < archive_filter_count(m_archive); ++i) {
        if (const int code = archive_filter_code(m_archive, i); code != ARCHIVE_FILTER_NONE) {
            codes.append(code);
        }
    }
    return codes;
}

} // namespace chrono_compare::places
