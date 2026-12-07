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

#pragma once

#include "files/block_reader.h"

#include <QByteArray>
#include <QCache>
#include <QSet>

#include <memory>
#include <mutex>

// --- Version ------------------------------------------------------------
// hex_byte_store.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// Bytes that never change: those of a file as it was read, or typed ones.
// Safe from several threads at once.
class HexByteStore
{
public:
    virtual ~HexByteStore() = default;
    virtual qint64 size() const = 0;
    // Exactly these bytes; false when they could not be read. Not for the GUI thread.
    virtual bool read(qint64 offset, char* buffer, qint64 length) const = 0;
    // The same from memory only; false when they are not there (yet).
    virtual bool tryRead(qint64 offset, char* buffer, qint64 length) const = 0;
    // Brings the bytes into memory for tryRead(). Not for the GUI thread.
    virtual void fetch(qint64 offset, qint64 length) = 0;
    // False when the bytes can never be shown: reading them failed.
    virtual bool isReadable(qint64 offset) const = 0;
    // False when another program wrote into the file since it was read. Not for the GUI thread.
    virtual bool isUnchanged() const = 0;
};

class HexMemoryStore : public HexByteStore
{
public:
    explicit HexMemoryStore(const QByteArray& bytes) : m_bytes(bytes) {}

    qint64 size() const override { return m_bytes.size(); }
    bool read(qint64 offset, char* buffer, qint64 length) const override;
    bool tryRead(qint64 offset, char* buffer, qint64 length) const override { return read(offset, buffer, length); }
    void fetch(qint64, qint64) override {}
    bool isReadable(qint64) const override { return true; }
    bool isUnchanged() const override { return true; }

private:
    const QByteArray m_bytes;
};

// A file larger than memory: only the blocks that were looked at last are kept.
class HexFileStore : public HexByteStore
{
public:
    explicit HexFileStore(BlockReader reader);

    qint64 size() const override { return m_reader.size(); }
    bool read(qint64 offset, char* buffer, qint64 length) const override;
    bool tryRead(qint64 offset, char* buffer, qint64 length) const override;
    void fetch(qint64 offset, qint64 length) override;
    bool isReadable(qint64 offset) const override;
    bool isUnchanged() const override { return m_reader.isUnchanged(); }

private:
    const BlockReader m_reader;
    mutable std::mutex m_mutex;
    mutable QCache<qint64, QByteArray> m_blocks;
    QSet<qint64> m_failed;
};

} // namespace chrono_compare
