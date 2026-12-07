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


#include "places/snapshot_format.h"

#include <QCoreApplication>
#include <QDataStream>
#include <QtEndian>

#include <utility>

// --- Version ------------------------------------------------------------
// snapshot_format.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare::places {

namespace {

constexpr const char* mark = "CCSS";
constexpr quint32 formatVersion = 1;
constexpr qsizetype blockSize = 1024 * 1024;
constexpr quint32 largestPacked = 64 * 1024 * 1024;
constexpr quint32 largestUnpacked = 128 * 1024 * 1024;
constexpr qint64 mostItems = 20'000'000;
constexpr quint8 crcFlag = 1;
constexpr quint8 linksFlag = 2;

class SnapshotText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::places::Snapshot)

public:
    static QString damaged() { return tr("The snapshot is damaged, or not a snapshot of this program."); }
    static QString newer() { return tr("The snapshot was made by a newer version of this program."); }
    static QString noContents() { return tr("A snapshot holds no contents of files."); }
    static QString readOnly() { return tr("A snapshot cannot be changed."); }
};

QByteArray bigEndian(quint32 number)
{
    QByteArray bytes(sizeof number, Qt::Uninitialized);
    qToBigEndian(number, bytes.data());
    return bytes;
}

// The unpacked blocks, one after the other.
class BlockDevice : public QIODevice
{
public:
    explicit BlockDevice(QFile& file) : m_file(file) {}

    bool isSequential() const override { return true; }
    bool isDamaged() const { return m_isDamaged; }
    bool isAtLastBlock() const { return m_isOver; }

protected:
    qint64 readData(char* bytes, qint64 count) override
    {
        qint64 done = 0;
        while (done < count) {
            if (m_at == m_block.size() && !nextBlock()) {
                break;
            }
            const qint64 taken = std::min<qint64>(count - done, m_block.size() - m_at);
            std::memcpy(bytes + done, m_block.constData() + m_at, size_t(taken));
            m_at += taken;
            done += taken;
        }
        return done;
    }
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    bool nextBlock()
    {
        const QByteArray head = m_file.read(sizeof(quint32));
        if (m_isOver || head.size() != qsizetype(sizeof(quint32))) {
            m_isDamaged = m_isDamaged || !m_isOver;
            return false;
        }
        const quint32 length = qFromBigEndian<quint32>(head.constData());
        if (length == 0) {
            m_isOver = true;
            return false;
        }
        // What it says it unpacks to stands in front.
        const QByteArray packed = length <= largestPacked ? m_file.read(length) : QByteArray();
        if (packed.size() != qsizetype(length) || length < sizeof(quint32)
            || qFromBigEndian<quint32>(packed.constData()) > largestUnpacked) {
            m_isDamaged = true;
            return false;
        }
        m_block = qUncompress(packed);
        m_at = 0;
        m_isDamaged = m_block.isEmpty();
        return !m_isDamaged;
    }

    QFile& m_file;
    QByteArray m_block;
    qsizetype m_at = 0;
    bool m_isOver = false;
    bool m_isDamaged = false;
};

struct Opened
{
    QFile file;
    BlockDevice blocks{file};
    QDataStream in;
    SnapshotHeader header;
    FileError error;

    explicit Opened(const QString& path) : file(path)
    {
        if (!file.open(QIODevice::ReadOnly)) {
            error = placeError(path, file.errorString());
            return;
        }
        const QByteArray head = file.read(8);
        if (head.size() != 8 || !head.startsWith(mark)) {
            error = placeError(path, SnapshotText::damaged());
            return;
        }
        if (qFromBigEndian<quint32>(head.constData() + 4) > formatVersion) {
            error = placeError(path, SnapshotText::newer());
            return;
        }
        blocks.open(QIODevice::ReadOnly);
        in.setDevice(&blocks);
        in.setVersion(QDataStream::Qt_6_8);
        qint64 when = 0;
        quint8 flags = 0;
        in >> header.folder >> when >> flags;
        header.when = QDateTime::fromMSecsSinceEpoch(when);
        header.hasCrcs = (flags & crcFlag) != 0;
        header.followsLinks = (flags & linksFlag) != 0;
        if (in.status() != QDataStream::Ok) {
            error = placeError(path, SnapshotText::damaged());
        }
    }
};

} // namespace

SnapshotWriter::SnapshotWriter(const SnapshotHeader& header, Write write) : m_write(std::move(write))
{
    put(QByteArray(mark) + bigEndian(formatVersion));
    QDataStream out(&m_block, QIODevice::Append);
    out.setVersion(QDataStream::Qt_6_8);
    out << header.folder << header.when.toMSecsSinceEpoch()
        << quint8((header.hasCrcs ? crcFlag : 0) | (header.followsLinks ? linksFlag : 0));
}

void SnapshotWriter::put(const QByteArray& bytes)
{
    if (m_error.ok()) {
        m_error = m_write(bytes);
    }
}

void SnapshotWriter::add(SnapshotKind kind, const PlaceItem& item)
{
    {
        QDataStream out(&m_block, QIODevice::Append);
        out.setVersion(QDataStream::Qt_6_8);
        out << quint8(kind) << item.name << item.size << item.modified << item.permissions << item.owner << item.group
            << item.linkTarget << item.crc.has_value() << item.crc.value_or(0);
    }
    if (m_block.size() >= blockSize) {
        flushBlock();
    }
}

void SnapshotWriter::end()
{
    m_block.append(char(SnapshotKind::End));
}

void SnapshotWriter::flushBlock()
{
    const QByteArray packed = qCompress(m_block);
    put(bigEndian(quint32(packed.size())) + packed);
    m_block.clear();
}

FileError SnapshotWriter::finish()
{
    end();
    flushBlock();
    put(bigEndian(0));
    return m_error;
}

FileResult<SnapshotHeader> readSnapshotHeader(const QString& path)
{
    const Opened opened(path);
    return opened.error.ok() ? FileResult<SnapshotHeader>(opened.header) : FileResult<SnapshotHeader>(opened.error);
}

FileResult<SnapshotHeader> readSnapshot(const QString& path, ItemTree& tree, const StopRequested& stop)
{
    Opened opened(path);
    if (!opened.error.ok()) {
        return opened.error;
    }
    const FileError damaged = placeError(path, SnapshotText::damaged());
    QDataStream& in = opened.in;
    QStringList folders;
    for (qint64 count = 0;; ++count) {
        if (count % 1024 == 0 && stop && stop()) {
            return makeFileError(FileErrorKind::Cancelled, path);
        }
        quint8 kind = 0;
        in >> kind;
        if (in.status() != QDataStream::Ok || kind > quint8(SnapshotKind::Archive) || count > mostItems) {
            return damaged;
        }
        if (SnapshotKind(kind) == SnapshotKind::End) {
            if (folders.isEmpty()) {
                break;
            }
            folders.removeLast();
            continue;
        }
        PlaceItem item;
        bool hasCrc = false;
        quint32 crc = 0;
        in >> item.name >> item.size >> item.modified >> item.permissions >> item.owner >> item.group
            >> item.linkTarget >> hasCrc >> crc;
        if (hasCrc) {
            item.crc = crc;
        }
        const QString inside = joinedInside(folders.isEmpty() ? QString() : folders.last(), item.name);
        const bool hasChildren = SnapshotKind(kind) == SnapshotKind::Folder || SnapshotKind(kind) == SnapshotKind::Archive;
        item.type = hasChildren                              ? ItemType::Folder
            : SnapshotKind(kind) == SnapshotKind::Link ? ItemType::Link
            : SnapshotKind(kind) == SnapshotKind::File ? ItemType::File
                                                             : ItemType::Other;
        TreeNode* node = in.status() == QDataStream::Ok && !item.name.contains(QLatin1Char('/'))
                && ItemTree::safePath(inside) == inside
            ? tree.add(inside, item)
            : nullptr;
        if (!node) {
            return damaged;
        }
        if (hasChildren) {
            folders.append(inside);
        }
        // Only now: while its children are added, it is a folder.
        if (SnapshotKind(kind) == SnapshotKind::Archive) {
            node->number = 0;
        }
    }
    return opened.header;
}

namespace {

void makeArchivesFiles(TreeNode& folder)
{
    for (const auto& [name, child] : folder.children) {
        makeArchivesFiles(*child);
        if (child->number == 0) {
            child->item.type = ItemType::File;
        }
    }
}

} // namespace

FileResult<std::shared_ptr<Place>> SnapshotPlace::make(const QString& path, const StopRequested& stop)
{
    auto place = std::make_shared<SnapshotPlace>();
    place->m_path = path;
    FileResult<SnapshotHeader> header = readSnapshot(path, place->m_tree, stop);
    if (!header.ok()) {
        return header.error;
    }
    makeArchivesFiles(place->m_tree.root());
    return std::shared_ptr<Place>(std::move(place));
}

PlaceAbilities SnapshotPlace::abilities() const
{
    PlaceAbilities result;
    result.whyNotWritable = SnapshotText::readOnly();
    result.hasContents = false;
    return result;
}

FileResult<PlaceItem> SnapshotPlace::look(const QString& inside, const StopRequested&)
{
    return m_tree.look(inside);
}

// The contents of an archive too, when they were saved.
FileResult<std::vector<PlaceItem>> SnapshotPlace::list(const QString& inside, const StopRequested&)
{
    const TreeNode* node = m_tree.find(inside);
    if (node && node->item.type == ItemType::File) {
        if (node->children.empty()) {
            return placeError(inside, SnapshotText::noContents());
        }
        std::vector<PlaceItem> items;
        for (const auto& [name, child] : node->children) {
            items.push_back(child->item);
        }
        return items;
    }
    return m_tree.list(inside);
}

FileResult<LocalCopy> SnapshotPlace::fetch(const QString& inside, const StopRequested&, const FileProgress&)
{
    return placeError(m_path + QLatin1Char('/') + inside, SnapshotText::noContents());
}

std::unique_ptr<PlaceEdit> SnapshotPlace::edit(const StopRequested&, FileError* error)
{
    *error = placeError(m_path, SnapshotText::readOnly());
    return nullptr;
}

} // namespace chrono_compare::places
