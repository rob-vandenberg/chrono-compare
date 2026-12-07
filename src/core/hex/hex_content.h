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

#include "hex/hex_byte_store.h"

#include <vector>

// --- Version ------------------------------------------------------------
// hex_content.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

// A run of bytes of a store.
struct HexPiece
{
    std::shared_ptr<HexByteStore> store{};
    qint64 offset = 0;
    qint64 length = 0;
};
using HexPieces = std::vector<HexPiece>;

qint64 piecesLength(const HexPieces& pieces);
HexPieces piecesOf(const QByteArray& bytes);

// One replacement: `removed` bytes at `offset` give way to the inserted ones.
struct HexSpan
{
    qint64 offset = 0;
    qint64 removed = 0;
    HexPieces inserted{};
};
// In ascending order and not overlapping; every offset is one of the content before any of them.
using HexSpans = std::vector<HexSpan>;

// The bytes of one side as they are now: runs of the file and of what was
// edited, never the bytes themselves. A copy costs nothing and stays as it is,
// so that another thread can read it.
class HexContent
{
public:
    HexContent();
    explicit HexContent(HexPieces pieces);

    qint64 size() const;
    // Exactly these bytes; false when they could not be read. Not for the GUI thread.
    bool read(qint64 offset, char* buffer, qint64 length) const;
    // From memory only.
    bool tryRead(qint64 offset, char* buffer, qint64 length) const;
    // Brings the bytes into memory. Not for the GUI thread.
    void fetch(qint64 offset, qint64 length) const;
    bool isReadable(qint64 offset) const;
    bool isUnchanged() const;

    HexPieces slice(qint64 offset, qint64 length) const;
    HexContent replaced(const HexSpans& spans) const;

private:
    struct Data
    {
        HexPieces pieces;
        std::vector<qint64> starts; // of every piece, and the size at the end
    };
    template <typename Visit>
    bool visit(qint64 offset, qint64 length, const Visit& visitPart) const;

    std::shared_ptr<const Data> m_data;
};

} // namespace chrono_compare
