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

#include "content_tests.h"

#include <QCoreApplication>

#include <array>
#include <cstring>

// --- Version ------------------------------------------------------------
// content_tests.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: What is only listed has no contents to compare
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

constexpr qint64 chunkSize = 256 * 1024;

constexpr std::array<std::array<quint32, 256>, 8> crcTables()
{
    std::array<std::array<quint32, 256>, 8> tables{};
    for (quint32 i = 0; i < 256; ++i) {
        quint32 value = i;
        for (int bit = 0; bit < 8; ++bit)
            value = (value & 1) ? (value >> 1) ^ 0xEDB88320U : value >> 1;
        tables[0][i] = value;
    }
    for (std::size_t table = 1; table < tables.size(); ++table) {
        for (std::size_t i = 0; i < 256; ++i) {
            const quint32 before = tables[table - 1][i];
            tables[table][i] = (before >> 8) ^ tables[0][before & 0xFF];
        }
    }
    return tables;
}

QString fileError(const ContentFile &file, const QString &why)
{
    return QCoreApplication::translate("chrono_compare::folders", "%1: %2")
        .arg(file.source->displayName() + QLatin1Char('/') + QString::fromUtf8(file.path), why);
}

// Reads a file piece by piece; every piece is full except the last.
class Reader
{
public:
    explicit Reader(const ContentFile &file)
        : file_(file)
        , buffer_(static_cast<std::size_t>(chunkSize))
    {
        device_ = file.source->open(file.path, &error_);
    }

    // False when there is nothing more or the file cannot be read.
    bool next()
    {
        count_ = 0;
        while (device_ && count_ < chunkSize) {
            const qint64 read = device_->read(buffer_.data() + count_, chunkSize - count_);
            if (read < 0)
                error_ = device_->errorString();
            if (read <= 0)
                break;
            count_ += read;
        }
        return failed() ? false : count_ > 0;
    }

    bool failed() const { return !device_ || !error_.isEmpty(); }
    QString error() const { return fileError(file_, error_); }
    const char *bytes() const { return buffer_.data(); }
    qint64 count() const { return count_; }
    bool hasKnownSize() const { return device_ && !device_->isSequential(); }
    qint64 size() const { return device_->size(); }

private:
    const ContentFile &file_;
    std::unique_ptr<QIODevice> device_;
    std::vector<char> buffer_;
    QString error_;
    qint64 count_ = 0;
};

ContentOutcome failure(const QString &error)
{
    return {ContentResult::Error, error, {}, {}};
}

ContentOutcome compareBytes(const ContentFile &first, const ContentFile &second, const JobToken &token)
{
    Reader left(first);
    Reader right(second);
    if (left.failed())
        return failure(left.error());
    if (right.failed())
        return failure(right.error());
    if (left.hasKnownSize() && right.hasKnownSize() && left.size() != right.size())
        return {ContentResult::BinaryDifferent, {}, {}, {}};
    quint32 crc = 0;
    while (token.mayContinue()) {
        const bool moreLeft = left.next();
        const bool moreRight = right.next();
        if (left.failed())
            return failure(left.error());
        if (right.failed())
            return failure(right.error());
        if (!moreLeft && !moreRight)
            return {ContentResult::BinarySame, {}, crc, crc};
        if (left.count() != right.count()
            || std::memcmp(left.bytes(), right.bytes(), static_cast<std::size_t>(left.count())) != 0)
            return {ContentResult::BinaryDifferent, {}, {}, {}};
        crc = updatedCrc(crc, left.bytes(), left.count());
    }
    return {ContentResult::Cancelled, {}, {}, {}};
}

ContentOutcome compareCrcs(const ContentFile &first, const ContentFile &second, const JobToken &token)
{
    ContentOutcome outcome;
    outcome.firstCrc = fileCrc(first, token, &outcome.error);
    if (outcome.firstCrc)
        outcome.secondCrc = fileCrc(second, token, &outcome.error);
    if (token.isCancelled())
        outcome.result = ContentResult::Cancelled;
    else if (!outcome.firstCrc || !outcome.secondCrc)
        outcome.result = ContentResult::Error;
    else
        outcome.result = *outcome.firstCrc == *outcome.secondCrc ? ContentResult::BinarySame
                                                                 : ContentResult::BinaryDifferent;
    return outcome;
}

} // namespace

quint32 updatedCrc(quint32 crc, const char *bytes, qint64 count)
{
    static constexpr auto tables = crcTables();
    const auto *at = reinterpret_cast<const quint8 *>(bytes);
    crc = ~crc;
    for (; count >= 8; count -= 8, at += 8) {
        crc ^= quint32(at[0]) | quint32(at[1]) << 8 | quint32(at[2]) << 16 | quint32(at[3]) << 24;
        crc = tables[7][crc & 0xFF] ^ tables[6][(crc >> 8) & 0xFF] ^ tables[5][(crc >> 16) & 0xFF]
              ^ tables[4][crc >> 24] ^ tables[3][at[4]] ^ tables[2][at[5]] ^ tables[1][at[6]] ^ tables[0][at[7]];
    }
    for (; count > 0; --count, ++at)
        crc = (crc >> 8) ^ tables[0][(crc ^ *at) & 0xFF];
    return ~crc;
}

std::optional<quint32> fileCrc(const ContentFile &file, const JobToken &token, QString *error)
{
    if (file.entry.crc)
        return file.entry.crc;
    Reader reader(file);
    quint32 crc = 0;
    while (token.mayContinue()) {
        if (!reader.next()) {
            if (!reader.failed())
                return crc;
            *error = reader.error();
            return std::nullopt;
        }
        crc = updatedCrc(crc, reader.bytes(), reader.count());
    }
    return std::nullopt;
}

ContentOutcome compareContents(const ContentFile &first, const ContentFile &second, ContentMethod method,
                               const RulesComparer *rules, const JobToken &token)
{
    // A symbolic link that is not followed has its target for contents.
    if (first.entry.type == EntryType::SymbolicLink && second.entry.type == EntryType::SymbolicLink) {
        const bool same = first.entry.linkTarget == second.entry.linkTarget;
        return {same ? ContentResult::BinarySame : ContentResult::BinaryDifferent, {}, {}, {}};
    }
    if (first.entry.type != EntryType::File || second.entry.type != EntryType::File) {
        const bool sameType = first.entry.type == second.entry.type;
        return {sameType ? ContentResult::NotCompared : ContentResult::BinaryDifferent, {}, {}, {}};
    }
    for (const ContentFile *file : {&first, &second}) {
        if (!file->entry.hasContents && (method != ContentMethod::Crc || !file->entry.crc))
            return failure(fileError(*file, QCoreApplication::translate("chrono_compare::folders",
                                                                        "A snapshot holds no contents of files")));
    }
    if (method == ContentMethod::Crc)
        return compareCrcs(first, second, token);
    const ContentOutcome bytes = compareBytes(first, second, token);
    if (method == ContentMethod::Binary || !rules || bytes.result != ContentResult::BinaryDifferent)
        return bytes;
    const ContentOutcome byRules = rules->compare(first, second, token);
    return byRules.result == ContentResult::NotCompared ? bytes : byRules;
}

} // namespace chrono_compare::folders
