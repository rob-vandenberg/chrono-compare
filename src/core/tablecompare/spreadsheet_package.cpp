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

#include "tablecompare/spreadsheet_package.h"

#include <QCoreApplication>

#include <archive.h>
#include <archive_entry.h>

#include <algorithm>
#include <memory>

// --- Version ------------------------------------------------------------
// spreadsheet_package.cpp 0.2.29

// --- Version history ----------------------------------------------------
// v0.2.29: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 blockSize = 256 * 1024;
constexpr int mostParts = 100'000;
constexpr int mostDepth = 256;
// What a spreadsheet may become: a real one seldom is 50 times its size, and a small one with a long column of
// the same value may be more.
constexpr qint64 alwaysUnpacked = qint64(64) * 1024 * 1024;
constexpr qint64 neverUnpacked = qint64(4) * 1024 * 1024 * 1024;
constexpr qint64 mostTimesUnpacked = 200;

class SpreadsheetText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::SpreadsheetSource)

public:
    static QString damaged() { return tr("This spreadsheet is damaged and cannot be read."); }
    static QString tooLarge() { return tr("This spreadsheet is too large to be read."); }
    static QString encrypted() { return tr("This spreadsheet is protected with a password and cannot be read."); }
    static QString other() { return tr("This is not a spreadsheet that can be read."); }
};

[[noreturn]] void fail(const QString& reason)
{
    throw SpreadsheetProblem{{FileErrorKind::Other, {}, reason}};
}

} // namespace

void damagedSpreadsheet()
{
    fail(SpreadsheetText::damaged());
}

void tooLargeSpreadsheet()
{
    fail(SpreadsheetText::tooLarge());
}

void encryptedSpreadsheet()
{
    fail(SpreadsheetText::encrypted());
}

void notASpreadsheet()
{
    fail(SpreadsheetText::other());
}

// What libarchive reads from. Nothing is thrown through it.
struct SpreadsheetPackage::Source
{
    const BlockReader& file;
    const std::stop_token& stop;
    qint64 place = 0;
    QByteArray block{};
    FileError error{};

    static la_ssize_t read(archive*, void* data, const void** bytes)
    {
        auto& source = *static_cast<Source*>(data);
        if (source.stop.stop_requested()) {
            source.error = makeFileError(FileErrorKind::Cancelled, source.file.path());
            return ARCHIVE_FATAL;
        }
        FileResult<QByteArray> block = source.file.read(source.place, blockSize);
        if (!block.ok()) {
            source.error = block.error;
            return ARCHIVE_FATAL;
        }
        source.block = std::move(*block.value);
        source.place += source.block.size();
        *bytes = source.block.constData();
        return source.block.size();
    }
    static la_int64_t skip(archive*, void* data, la_int64_t length)
    {
        auto& source = *static_cast<Source*>(data);
        const qint64 skipped = std::clamp<qint64>(length, 0, std::max<qint64>(0, source.file.size() - source.place));
        source.place += skipped;
        return skipped;
    }
    static la_int64_t seek(archive*, void* data, la_int64_t offset, int whence)
    {
        auto& source = *static_cast<Source*>(data);
        const qint64 from = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? source.place : source.file.size();
        if (offset < -from || offset > source.file.size() - from) {
            return ARCHIVE_FATAL;
        }
        source.place = from + offset;
        return source.place;
    }
};

SpreadsheetPackage::SpreadsheetPackage(const BlockReader& file, std::stop_token stop, Progress progress)
    : m_file(file)
    , m_stop(std::move(stop))
    , m_progress(std::move(progress))
    , m_mostUnpacked(std::clamp(file.size() * mostTimesUnpacked, alwaysUnpacked, neverUnpacked))
{
}

void SpreadsheetPackage::throwWhenStopped() const
{
    if (m_stop.stop_requested()) {
        throw SpreadsheetProblem{makeFileError(FileErrorKind::Cancelled, m_file.path())};
    }
}

void SpreadsheetPackage::visit(const std::function<bool(const QString&)>& wanted,
                               const std::function<void(Part&)>& give, int from, int to)
{
    const std::unique_ptr<archive, decltype(&archive_read_free)> zip(archive_read_new(), &archive_read_free);
    if (!zip) {
        tooLargeSpreadsheet();
    }
    Source source{m_file, m_stop};
    const auto check = [&](int result) {
        if (!source.error.ok()) {
            throw SpreadsheetProblem{source.error};
        }
        if (result == ARCHIVE_FATAL || result == ARCHIVE_FAILED) {
            damagedSpreadsheet();
        }
    };
    archive_read_support_format_zip_seekable(zip.get());
    archive_read_set_read_callback(zip.get(), &Source::read);
    archive_read_set_skip_callback(zip.get(), &Source::skip);
    archive_read_set_seek_callback(zip.get(), &Source::seek);
    archive_read_set_callback_data(zip.get(), &source);
    check(archive_read_open1(zip.get()));
    for (int parts = 0;; ++parts) {
        throwWhenStopped();
        archive_entry* entry = nullptr;
        const int result = archive_read_next_header(zip.get(), &entry);
        if (result == ARCHIVE_EOF) {
            return;
        }
        check(result);
        if (parts >= mostParts) {
            tooLargeSpreadsheet();
        }
        const char* rawName = archive_entry_pathname(entry);
        const QString name = QString::fromUtf8(rawName).replace(u'\\', u'/').toLower();
        if (name.isEmpty() || !wanted(name)) {
            continue;
        }
        if (archive_entry_is_encrypted(entry)) {
            encryptedSpreadsheet();
        }
        if (archive_entry_size_is_set(entry) && archive_entry_size(entry) > m_mostUnpacked - m_unpacked) {
            tooLargeSpreadsheet();
        }
        Part part(*this, zip.get(), name);
        give(part);
        if (m_progress && to > from) {
            const qint64 done = archive_filter_bytes(zip.get(), -1);
            const qint64 size = std::max<qint64>(1, m_file.size());
            m_progress(from + (to - from) * std::min(done, size) / size, 100);
        }
        check(ARCHIVE_OK);
    }
}

QByteArray SpreadsheetPackage::Part::read()
{
    m_package.throwWhenStopped();
    QByteArray bytes(blockSize, Qt::Uninitialized);
    const la_ssize_t count = archive_read_data(m_from, bytes.data(), size_t(bytes.size()));
    m_package.throwWhenStopped();
    if (count < 0) {
        damagedSpreadsheet();
    }
    m_package.m_unpacked += count;
    if (m_package.m_unpacked > m_package.m_mostUnpacked) {
        tooLargeSpreadsheet();
    }
    bytes.truncate(count);
    return bytes;
}

QByteArray SpreadsheetPackage::Part::readAll(qint64 most)
{
    QByteArray all;
    for (QByteArray bytes = read(); !bytes.isEmpty(); bytes = read()) {
        all += bytes;
        if (all.size() > most) {
            tooLargeSpreadsheet();
        }
    }
    return all;
}

SpreadsheetXml::SpreadsheetXml(SpreadsheetPackage::Part& part) : m_part(part)
{
    m_xml.setNamespaceProcessing(true);
}

bool SpreadsheetXml::next()
{
    if (m_xml.isEndElement()) {
        --m_depth;
    }
    while (m_xml.readNext() == QXmlStreamReader::Invalid) {
        if (m_xml.error() != QXmlStreamReader::PrematureEndOfDocumentError) {
            damagedSpreadsheet();
        }
        const QByteArray more = m_part.read();
        if (more.isEmpty()) {
            damagedSpreadsheet();
        }
        m_xml.addData(more);
    }
    if (m_xml.isDTD()) {
        damagedSpreadsheet(); // no spreadsheet has one
    }
    if (m_xml.isStartElement() && ++m_depth > mostDepth) {
        damagedSpreadsheet();
    }
    return !m_xml.isEndDocument();
}

QString SpreadsheetXml::attribute(QLatin1StringView name) const
{
    for (const QXmlStreamAttribute& attribute : m_xml.attributes()) {
        if (attribute.name() == name) {
            return attribute.value().toString();
        }
    }
    return {};
}

void SpreadsheetXml::skipElement()
{
    const int own = m_depth;
    while (next()) {
        if (m_xml.isEndElement() && m_depth == own) {
            return;
        }
    }
}

} // namespace chrono_compare
