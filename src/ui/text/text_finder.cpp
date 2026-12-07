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

#include "text/text_finder.h"

#include "text/text_pane.h"
#include "textdocument/line_columns.h"

#include <climits>
#include <tuple>

// --- Version ------------------------------------------------------------
// text_finder.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

void TextFinder::addPane(TextPane& pane)
{
    m_panes.append(&pane);
    if (pane.hasFocus()) {
        m_last = &pane;
    }
    connect(&pane, &TextPane::activated, this, [this, added = &pane] { m_last = added; });
}

TextPane* TextFinder::currentPane() const
{
    if (m_last) {
        return m_last;
    }
    return m_panes.isEmpty() ? nullptr : m_panes.first().data();
}

QList<TextPane*> TextFinder::searchedPanes() const
{
    QList<TextPane*> panes;
    for (const int side : m_request.sides) {
        if (side >= 0 && side < m_panes.size() && m_panes.at(side)) {
            panes.append(m_panes.at(side));
        }
    }
    if (panes.isEmpty() && currentPane()) {
        panes.append(currentPane());
    }
    return panes;
}

TextSearch TextFinder::searchFor(const TextPane& pane) const
{
    TextSearch::LineFilter filter;
    if (pane.rows().hidesLines()) {
        filter = [&pane](int line) { return pane.rows().isLineShown(line); };
    }
    return TextSearch(m_request.search, filter);
}

QString TextFinder::suggestedText(bool useCurrentWord) const
{
    const TextPane* pane = currentPane();
    if (!pane) {
        return {};
    }
    const QString selected = pane->selectedText();
    if (!selected.isEmpty()) {
        return selected.contains(QLatin1Char('\n')) ? QString() : selected;
    }
    return useCurrentWord ? wordAt(pane->document().line(pane->caret().line), pane->caret().column) : QString();
}

bool TextFinder::reportWrongExpression()
{
    const TextSearch search(m_request.search);
    if (search.errorText().isEmpty()) {
        return false;
    }
    emit message(tr("The regular expression is wrong: %1").arg(search.errorText()));
    return true;
}

bool TextFinder::find(bool forward)
{
    TextPane* current = currentPane();
    if (!current || !canFind() || reportWrongExpression()) {
        return false;
    }
    struct Candidate
    {
        TextPane* pane = nullptr;
        SearchMatch match;
        std::tuple<bool, int, qsizetype> order; // a match before wrapping is nearer
    };
    std::optional<Candidate> best;
    const QList<TextPane*> panes = searchedPanes();
    const qsizetype currentSide = m_panes.indexOf(current);
    const int currentRow = current->caretRow();
    for (TextPane* pane : panes) {
        const qsizetype side = m_panes.indexOf(pane);
        // The panes are read row by row, from the first side to the last.
        TextPosition from = forward ? pane->selection().range().end : pane->selection().range().start;
        if (pane != current) {
            const bool sameRowCounts = forward ? side > currentSide : side < currentSide;
            from = {pane->caret().line, sameRowCounts == forward ? 0 : INT_MAX};
        }
        const TextSearch search = searchFor(*pane);
        const std::optional<SearchMatch> match = forward ? search.next(pane->document(), from)
                                                         : search.previous(pane->document(), from);
        if (!match) {
            continue;
        }
        const int row = pane->rows().rowOfLine(match->range.start.line);
        const int step = forward ? 1 : -1;
        const bool wrapped = match->wrapped || (pane != current && (row - currentRow) * step < 0);
        Candidate candidate{pane, *match, {wrapped, row * step, side * step}};
        if (!best || candidate.order < best->order) {
            best = candidate;
        }
    }
    if (!best) {
        emit message(tr("Text not found: %1").arg(m_request.search.text));
        return false;
    }
    const TextRange range = best->match.range;
    m_last = best->pane;
    best->pane->showRow(best->pane->rows().rowOfLine(range.start.line));
    best->pane->setSelection({range.start, range.end});
    if (best->pane != current && current->hasFocus()) {
        best->pane->setFocus();
    }
    const bool wrapped = std::get<0>(best->order);
    emit message(wrapped ? tr("The search went on at the other end.") : QString());
    emit found(best->pane);
    return true;
}

int TextFinder::selectAll()
{
    if (!canFind() || reportWrongExpression()) {
        return 0;
    }
    const QList<TextPane*> panes = searchedPanes();
    TextPane* pane = panes.contains(currentPane()) ? currentPane() : panes.value(0);
    if (!pane) {
        return 0;
    }
    const TextSearch search = searchFor(*pane);
    const TextDocument& document = pane->document();
    QList<TextRange> ranges;
    int count = 0;
    for (int line = 0; line < document.lineCount(); ++line) {
        if (!pane->rows().isLineShown(line) || !search.matches(document.line(line))) {
            continue;
        }
        ++count;
        const TextPosition end = line + 1 < document.lineCount() ? TextPosition{line + 1, 0} : document.end();
        if (!ranges.isEmpty() && ranges.last().end == TextPosition{line, 0}) {
            ranges.last().end = end;
        } else {
            ranges.append(TextRange{{line, 0}, end});
        }
    }
    if (ranges.isEmpty()) {
        emit message(tr("Text not found: %1").arg(m_request.search.text));
        return 0;
    }
    pane->setSelectedRanges(ranges);
    m_last = pane;
    emit message(count == 1 ? tr("1 line selected.") : tr("%1 lines selected.").arg(count));
    emit found(pane);
    return count;
}

bool TextFinder::replaceNext()
{
    TextPane* pane = currentPane();
    if (pane && canFind() && !pane->isReadOnly() && searchedPanes().contains(pane)) {
        const TextRange range = pane->selection().range();
        const auto text = searchFor(*pane).replacementAt(pane->document(), range, m_request.replaceWith);
        if (text && !pane->blockSelection()) {
            pane->insertText(*text);
        }
    }
    return findNext();
}

int TextFinder::replaceAll()
{
    if (!canFind() || reportWrongExpression()) {
        return 0;
    }
    int count = 0;
    for (TextPane* pane : searchedPanes()) {
        if (!pane->isReadOnly()) {
            count += searchFor(*pane).replaceAll(pane->document(), m_request.replaceWith);
        }
    }
    if (count == 0) {
        emit message(tr("Text not found: %1").arg(m_request.search.text));
    } else {
        emit message(count == 1 ? tr("1 match replaced.") : tr("%1 matches replaced.").arg(count));
    }
    return count;
}

} // namespace chrono_compare
