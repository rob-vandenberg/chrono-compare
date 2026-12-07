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

#include "hex/hex_byte_store.h"

#include <algorithm>
#include <cstring>

// --- Version ------------------------------------------------------------
// hex_byte_store.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr qint64 blockSize = 64 * 1024;
constexpr int keptBlocks = 128;

} // namespace

bool HexMemoryStore::read(qint64 offset, char* buffer, qint64 length) const
{
    if (offset < 0 || length < 0 || offset > m_bytes.size() - length) {
        return false;
    }
    std::memcpy(buffer, m_bytes.constData() + offset, size_t(length));
    return true;
}

HexFileStore::HexFileStore(BlockReader reader)
    : m_reader(std::move(reader))
    , m_blocks(keptBlocks)
{
}

bool HexFileStore::read(qint64 offset, char* buffer, qint64 length) const
{
    const FileResult<QByteArray> bytes = m_reader.read(offset, length);
    if (!bytes.ok() || bytes.value->size() != length) {
        return false;
    }
    std::memcpy(buffer, bytes.value->constData(), size_t(length));
    return true;
}

bool HexFileStore::tryRead(qint64 offset, char* buffer, qint64 length) const
{
    const std::lock_guard lock(m_mutex);
    while (length > 0) {
        const QByteArray* block = m_blocks.object(offset / blockSize);
        const qint64 inBlock = offset % blockSize;
        if (block == nullptr || inBlock >= block->size()) {
            return false;
        }
        const qint64 part = std::min(length, block->size() - inBlock);
        std::memcpy(buffer, block->constData() + inBlock, size_t(part));
        offset += part;
        buffer += part;
        length -= part;
    }
    return true;
}

void HexFileStore::fetch(qint64 offset, qint64 length)
{
    for (qint64 index = offset / blockSize; index * blockSize < std::min(offset + length, size()); ++index) {
        {
            const std::lock_guard lock(m_mutex);
            if (m_blocks.contains(index)) {
                continue;
            }
        }
        const FileResult<QByteArray> bytes = m_reader.read(index * blockSize, blockSize);
        const std::lock_guard lock(m_mutex);
        if (bytes.ok() && bytes.value->size() == std::min(blockSize, size() - index * blockSize)) {
            m_blocks.insert(index, new QByteArray(*bytes.value));
            m_failed.remove(index);
        } else {
            m_failed.insert(index);
        }
    }
}

bool HexFileStore::isReadable(qint64 offset) const
{
    const std::lock_guard lock(m_mutex);
    return !m_failed.contains(offset / blockSize);
}

} // namespace chrono_compare
