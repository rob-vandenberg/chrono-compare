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

#include "hex/hex_content.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_content.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

// Runs that go on in the same store are one piece.
void append(HexPieces& pieces, const HexPiece& piece)
{
    if (piece.length == 0) {
        return;
    }
    if (!pieces.empty() && pieces.back().store == piece.store
        && pieces.back().offset + pieces.back().length == piece.offset) {
        pieces.back().length += piece.length;
    } else {
        pieces.push_back(piece);
    }
}

} // namespace

qint64 piecesLength(const HexPieces& pieces)
{
    qint64 length = 0;
    for (const HexPiece& piece : pieces) {
        length += piece.length;
    }
    return length;
}

HexPieces piecesOf(const QByteArray& bytes)
{
    HexPieces pieces;
    if (!bytes.isEmpty()) {
        pieces.push_back({std::make_shared<HexMemoryStore>(bytes), 0, bytes.size()});
    }
    return pieces;
}

HexContent::HexContent()
    : HexContent(HexPieces{})
{
}

HexContent::HexContent(HexPieces pieces)
{
    auto data = std::make_shared<Data>();
    qint64 start = 0;
    data->starts.reserve(pieces.size() + 1);
    for (const HexPiece& piece : pieces) {
        data->starts.push_back(start);
        start += piece.length;
    }
    data->starts.push_back(start);
    data->pieces = std::move(pieces);
    m_data = std::move(data);
}

qint64 HexContent::size() const
{
    return m_data->starts.back();
}

// Calls visitPart(piece, offset in the store, length) for every run, until it answers false.
template <typename Visit>
bool HexContent::visit(qint64 offset, qint64 length, const Visit& visitPart) const
{
    if (offset < 0 || length < 0 || offset > size() - length) {
        return false;
    }
    const std::vector<qint64>& starts = m_data->starts;
    auto index = size_t(std::upper_bound(starts.begin(), starts.end(), offset) - starts.begin());
    for (index = index == 0 ? 0 : index - 1; length > 0; ++index) {
        const HexPiece& piece = m_data->pieces[index];
        const qint64 inPiece = offset - starts[index];
        const qint64 part = std::min(length, piece.length - inPiece);
        if (part > 0 && !visitPart(piece, piece.offset + inPiece, part)) {
            return false;
        }
        offset += part;
        length -= part;
    }
    return true;
}

bool HexContent::read(qint64 offset, char* buffer, qint64 length) const
{
    return visit(offset, length, [&buffer](const HexPiece& piece, qint64 start, qint64 part) {
        const bool done = piece.store->read(start, buffer, part);
        buffer += part;
        return done;
    });
}

bool HexContent::tryRead(qint64 offset, char* buffer, qint64 length) const
{
    return visit(offset, length, [&buffer](const HexPiece& piece, qint64 start, qint64 part) {
        const bool done = piece.store->tryRead(start, buffer, part);
        buffer += part;
        return done;
    });
}

void HexContent::fetch(qint64 offset, qint64 length) const
{
    offset = std::clamp<qint64>(offset, 0, size());
    visit(offset, std::clamp<qint64>(length, 0, size() - offset), [](const HexPiece& piece, qint64 start, qint64 part) {
        piece.store->fetch(start, part);
        return true;
    });
}

bool HexContent::isReadable(qint64 offset) const
{
    return visit(offset, 1, [](const HexPiece& piece, qint64 start, qint64) { return piece.store->isReadable(start); });
}

bool HexContent::isUnchanged() const
{
    const HexByteStore* last = nullptr;
    for (const HexPiece& piece : m_data->pieces) {
        if (piece.store.get() != last && !piece.store->isUnchanged()) {
            return false;
        }
        last = piece.store.get();
    }
    return true;
}

HexPieces HexContent::slice(qint64 offset, qint64 length) const
{
    HexPieces pieces;
    visit(offset, length, [&pieces](const HexPiece& piece, qint64 start, qint64 part) {
        append(pieces, {piece.store, start, part});
        return true;
    });
    return pieces;
}

HexContent HexContent::replaced(const HexSpans& spans) const
{
    HexPieces result;
    const auto add = [&result](const HexPieces& pieces) {
        for (const HexPiece& piece : pieces) {
            append(result, piece);
        }
    };
    qint64 done = 0;
    for (const HexSpan& span : spans) {
        add(slice(done, span.offset - done));
        add(span.inserted);
        done = span.offset + span.removed;
    }
    add(slice(done, size() - done));
    return HexContent(std::move(result));
}

} // namespace chrono_compare
