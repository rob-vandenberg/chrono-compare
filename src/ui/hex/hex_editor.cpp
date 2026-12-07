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

#include "hex/hex_editor.h"

#include "hex/hex_search.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_editor.cpp 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: Text that is no hex is refused in the hex column
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

const QString bytesType = QStringLiteral("application/octet-stream");
constexpr qint64 largestClipboard = 64 * 1024 * 1024;

int digitOf(QChar character)
{
    bool isDigit = false;
    const int digit = QString(character).toInt(&isDigit, 16);
    return isDigit ? digit : -1;
}

} // namespace

HexEditor::HexEditor(HexSession& session, HexCursor& cursor, QObject* parent)
    : QObject(parent)
    , m_session(session)
    , m_cursor(cursor)
    , m_jobs(4)
{
}

bool HexEditor::canEdit() const
{
    return m_session.canEdit(m_cursor.side());
}

bool HexEditor::type(const QString& text)
{
    if (text.isEmpty() || !text.at(0).isPrint()) {
        return false;
    }
    if (m_cursor.column() == HexColumn::Hex) {
        const int digit = digitOf(text.at(0));
        if (digit < 0) {
            return false;
        }
        if (canEdit()) {
            typeDigit(digit);
        }
        return true;
    }
    if (canEdit()) {
        // As it is shown: one byte for a character.
        const bool isLatin = std::ranges::all_of(text, [](QChar character) { return character.unicode() < 256; });
        insertBytes(isLatin ? text.toLatin1() : text.toUtf8());
    }
    return true;
}

void HexEditor::typeDigit(int digit)
{
    const HexSide side = m_cursor.side();
    const qint64 offset = m_cursor.offset();
    const bool hasByte = offset < m_session.content(side).size();
    char byte = 0;
    const bool isKnown = hasByte && m_session.content(side).tryRead(offset, &byte, 1);
    if (m_cursor.isSecondDigit() && isKnown) {
        byte = char((byte & 0xF0) | digit);
        m_session.edit(side, {{offset, 1, piecesOf(QByteArray(1, byte))}}, true);
        m_cursor.setOffset(side, offset + 1);
        return;
    }
    if (m_cursor.isInserting() || m_cursor.hasSelection() || !hasByte) {
        replaceSelection(piecesOf(QByteArray(1, char(digit << 4))));
        m_cursor.setOffset(side, m_cursor.offset() - 1);
    } else if (isKnown) {
        m_session.edit(side, {{offset, 1, piecesOf(QByteArray(1, char((digit << 4) | (byte & 0x0F))))}});
        m_cursor.setOffset(side, offset);
    } else {
        return;
    }
    m_cursor.setSecondDigit(true);
}

HexSpans HexEditor::selectionSpans(const HexPieces& inserted) const
{
    const HexSide side = m_cursor.side();
    HexSpans spans;
    if (!m_cursor.hasSelection()) {
        return {{m_cursor.offset(), 0, inserted}};
    }
    for (const HexVisibleCells::Run& run : m_cursor.selectedRuns()) {
        const qint64 start = m_session.alignment().offsetAt(side, run.start);
        spans.push_back({start, m_session.alignment().offsetAt(side, run.end) - start, {}});
    }
    if (!spans.empty()) {
        spans.front().inserted = inserted;
    }
    std::erase_if(spans, [](const HexSpan& span) { return span.removed == 0 && span.inserted.empty(); });
    return spans;
}

void HexEditor::replaceSelection(const HexPieces& inserted)
{
    const HexSide side = m_cursor.side();
    const HexSpans spans = selectionSpans(inserted);
    if (spans.empty() || !canEdit()) {
        return;
    }
    const qint64 offset = spans.front().offset;
    m_session.edit(side, spans);
    m_cursor.setOffset(side, offset + piecesLength(inserted));
}

void HexEditor::insertBytes(const QByteArray& bytes)
{
    const HexSide side = m_cursor.side();
    if (m_cursor.isInserting() || m_cursor.hasSelection()) {
        replaceSelection(piecesOf(bytes));
        return;
    }
    const qint64 offset = m_cursor.offset();
    const qint64 removed = std::min<qint64>(bytes.size(), m_session.content(side).size() - offset);
    m_session.edit(side, {{offset, removed, piecesOf(bytes)}});
    m_cursor.setOffset(side, offset + bytes.size());
}

void HexEditor::backspace()
{
    const qint64 offset = m_cursor.offset();
    if (m_cursor.hasSelection()) {
        replaceSelection({});
    } else if (canEdit() && offset > 0) {
        m_session.edit(m_cursor.side(), {{offset - 1, 1, {}}});
        m_cursor.setOffset(m_cursor.side(), offset - 1);
    }
}

void HexEditor::removeForward()
{
    const qint64 offset = m_cursor.offset();
    if (m_cursor.hasSelection()) {
        replaceSelection({});
    } else if (canEdit() && offset < m_session.content(m_cursor.side()).size()) {
        m_session.edit(m_cursor.side(), {{offset, 1, {}}});
        m_cursor.setOffset(m_cursor.side(), offset);
    }
}

void HexEditor::collect(const std::vector<HexVisibleCells::Run>& runs,
                        const std::function<void(const QByteArray&)>& done)
{
    const HexSide side = m_cursor.side();
    HexPieces pieces;
    for (const HexVisibleCells::Run& run : runs) {
        const qint64 start = m_session.alignment().offsetAt(side, run.start);
        const qint64 length = m_session.alignment().offsetAt(side, run.end) - start;
        for (const HexPiece& piece : m_session.content(side).slice(start, length)) {
            pieces.push_back(piece);
        }
    }
    if (piecesLength(pieces) > largestClipboard) {
        emit message(tr("The selection is too large for the clipboard."));
        return;
    }
    m_jobs.start([this, content = HexContent(pieces), done](const folders::JobToken&) -> std::function<void()> {
        QByteArray bytes(content.size(), Qt::Uninitialized);
        const bool isRead = content.read(0, bytes.data(), bytes.size());
        return [this, bytes, isRead, done] {
            if (isRead) {
                done(bytes);
            } else {
                emit message(tr("The selected bytes could not be read."));
            }
        };
    });
}

void HexEditor::toClipboard(const QByteArray& bytes) const
{
    auto* data = new QMimeData;
    data->setData(bytesType, bytes);
    data->setText(m_cursor.column() == HexColumn::Hex ? QString::fromLatin1(bytes.toHex(' ').toUpper())
                                                      : QString::fromLatin1(bytes));
    QApplication::clipboard()->setMimeData(data);
}

void HexEditor::copy()
{
    if (canCopy()) {
        collect(m_cursor.selectedRuns(), [this](const QByteArray& bytes) { toClipboard(bytes); });
    }
}

void HexEditor::cut()
{
    if (!canCopy() || !canEdit()) {
        return;
    }
    const HexSide side = m_cursor.side();
    const quint64 state = m_session.document(side).state();
    collect(m_cursor.selectedRuns(), [this, side, state](const QByteArray& bytes) {
        toClipboard(bytes);
        // Only what was copied is removed.
        if (m_cursor.side() == side && m_session.document(side).state() == state && canEdit()) {
            replaceSelection({});
        }
    });
}

bool HexEditor::canPaste() const
{
    const QMimeData* data = QApplication::clipboard()->mimeData();
    return canEdit() && data != nullptr && (data->hasFormat(bytesType) || data->hasText());
}

void HexEditor::paste()
{
    if (!canPaste()) {
        return;
    }
    const QMimeData* data = QApplication::clipboard()->mimeData();
    if (data->hasFormat(bytesType)) {
        insertBytes(data->data(bytesType));
        return;
    }
    if (m_cursor.column() == HexColumn::Text) {
        if (!data->text().isEmpty()) {
            insertBytes(data->text().toUtf8());
        }
    } else if (const std::optional<QByteArray> bytes = bytesOfHex(data->text())) {
        insertBytes(*bytes);
    } else {
        emit notice(tr("The clipboard holds no hex bytes."));
    }
}

bool HexEditor::canCopyToOtherSide() const
{
    return m_session.canEdit(otherSide(m_cursor.side())) && m_session.hasBothSides();
}

void HexEditor::copyToOtherSide(HexSide from)
{
    const HexSide to = otherSide(from);
    if (!m_session.canEdit(to)) {
        return;
    }
    const HexAlignment& alignment = m_session.alignment();
    HexSpans spans;
    for (const HexVisibleCells::Run& run : m_cursor.runsToCopy()) {
        const qint64 start = alignment.offsetAt(to, run.start);
        const qint64 source = alignment.offsetAt(from, run.start);
        HexSpan span{start, alignment.offsetAt(to, run.end) - start,
                     m_session.content(from).slice(source, alignment.offsetAt(from, run.end) - source)};
        if (span.removed == 0 && span.inserted.empty()) {
            continue;
        }
        // Two runs that hold nothing between them on this side.
        if (!spans.empty() && spans.back().offset + spans.back().removed == span.offset) {
            spans.back().removed += span.removed;
            spans.back().inserted.insert(spans.back().inserted.end(), span.inserted.begin(), span.inserted.end());
        } else {
            spans.push_back(std::move(span));
        }
    }
    m_session.edit(to, spans);
}

} // namespace chrono_compare
