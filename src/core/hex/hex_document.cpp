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

#include "hex/hex_document.h"

// --- Version ------------------------------------------------------------
// hex_document.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

HexSpans reversedSpans(const HexContent& before, const HexSpans& spans)
{
    HexSpans back;
    back.reserve(spans.size());
    qint64 moved = 0;
    for (const HexSpan& span : spans) {
        const qint64 inserted = piecesLength(span.inserted);
        back.push_back({span.offset + moved, inserted, before.slice(span.offset, span.removed)});
        moved += inserted - span.removed;
    }
    return back;
}

void HexDocument::reset(const HexContent& content)
{
    m_content = content;
    m_undo.clear();
    m_redo.clear();
    m_firstState = ++m_lastState;
    m_savedState = m_firstState;
}

void HexDocument::apply(const HexSpans& spans)
{
    Edit edit{spans, reversedSpans(m_content, spans), ++m_lastState};
    m_content = m_content.replaced(spans);
    m_undo.push_back(std::move(edit));
    m_redo.clear();
}

void HexDocument::amend(const HexSpans& spans)
{
    const auto isSingle = [](const HexSpans& list) { return list.size() == 1; };
    if (m_undo.empty() || !isSingle(spans) || !isSingle(m_undo.back().forward)
        || m_undo.back().forward.front().offset != spans.front().offset
        || piecesLength(m_undo.back().forward.front().inserted) != spans.front().removed
        || piecesLength(spans.front().inserted) != spans.front().removed) {
        apply(spans);
        return;
    }
    m_content = m_content.replaced(spans);
    m_undo.back().forward.front().inserted = spans.front().inserted;
    m_undo.back().state = ++m_lastState;
    m_redo.clear();
}

HexSpans HexDocument::undo()
{
    if (m_undo.empty()) {
        return {};
    }
    Edit edit = std::move(m_undo.back());
    m_undo.pop_back();
    m_content = m_content.replaced(edit.back);
    HexSpans spans = edit.back;
    m_redo.push_back(std::move(edit));
    return spans;
}

HexSpans HexDocument::redo()
{
    if (m_redo.empty()) {
        return {};
    }
    Edit edit = std::move(m_redo.back());
    m_redo.pop_back();
    m_content = m_content.replaced(edit.forward);
    HexSpans spans = edit.forward;
    m_undo.push_back(std::move(edit));
    return spans;
}

void HexDocument::forgetHistory()
{
    m_firstState = state();
    m_undo.clear();
    m_redo.clear();
}

} // namespace chrono_compare
