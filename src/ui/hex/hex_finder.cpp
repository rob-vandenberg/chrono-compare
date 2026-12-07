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

#include "hex/hex_finder.h"

#include <QLocale>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_finder.cpp 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr size_t mostReplacements = 2000000;

} // namespace

HexFinder::HexFinder(HexSession& session, HexCursor& cursor, QObject* parent)
    : QObject(parent)
    , m_session(session)
    , m_cursor(cursor)
    , m_jobs(4)
{
}

void HexFinder::setRequest(const HexFindRequest& request)
{
    m_request = request;
}

// Where to look, one place after the other: from the cursor, then the other side, then from the start.
std::vector<HexFinder::Step> HexFinder::steps(bool forward) const
{
    std::vector<Step> result;
    const HexSide current = m_cursor.side();
    const auto isSearched = [this](HexSide side) {
        return side == HexSide::Left ? m_request.left : m_request.right;
    };
    const auto add = [&](HexSide side, qint64 offset) {
        if (isSearched(side)) {
            result.push_back({side, m_session.content(side), offset});
        }
    };
    const qint64 before = m_cursor.hasSelection()
        ? m_session.alignment().offsetAt(current, m_session.visible().toCell(m_cursor.selectionStart()))
        : m_cursor.offset();
    // A selected match is left behind.
    add(current, forward && m_cursor.hasSelection() ? before + 1 : before);
    const HexSide other = otherSide(current);
    const bool otherComesNext = forward == (current == HexSide::Left);
    const auto start = [&](HexSide side) { return forward ? 0 : m_session.content(side).size(); };
    if (otherComesNext || m_request.wrap) {
        add(other, start(other));
    }
    if (m_request.wrap) {
        add(current, start(current));
    }
    return result;
}

void HexFinder::find(bool forward)
{
    if (hasRequest()) {
        search(steps(forward), forward);
    }
}

void HexFinder::search(const std::vector<Step>& steps, bool forward)
{
    m_jobs.cancel(m_job);
    emit message(tr("Searching..."));
    m_job = m_jobs.start([this, steps, forward,
                          pattern = m_request.pattern](const folders::JobToken& token) -> std::function<void()> {
        for (const Step& step : steps) {
            const HexSearchResult result =
                findHex(step.content, pattern, step.offset, forward, [&token] { return token.isCancelled(); });
            if (result.readError) {
                return [this] { emit message(tr("The file could not be read.")); };
            }
            if (!result.matches.empty()) {
                return [this, side = step.side, match = result.matches.front(), length = pattern.bytes.size()] {
                    emit message({});
                    m_cursor.setOffset(side, match, length);
                    emit found();
                };
            }
        }
        return [this] { emit message(tr("The bytes were not found.")); };
    });
}

bool HexFinder::isMatchSelected() const
{
    const HexContent& content = m_session.content(m_cursor.side());
    const std::vector<HexVisibleCells::Run> runs = m_cursor.selectedRuns();
    if (runs.size() != 1) {
        return false;
    }
    const qint64 start = m_session.alignment().offsetAt(m_cursor.side(), runs.front().start);
    const qint64 end = m_session.alignment().offsetAt(m_cursor.side(), runs.front().end);
    QByteArray bytes(end - start, Qt::Uninitialized);
    if (bytes.size() != m_request.pattern.bytes.size() || !content.tryRead(start, bytes.data(), bytes.size())) {
        return false;
    }
    const HexContent selected(piecesOf(bytes));
    return !findHex(selected, m_request.pattern, 0, true).matches.empty();
}

void HexFinder::replace()
{
    const HexSide side = m_cursor.side();
    if (!hasRequest()) {
        return;
    }
    if (isMatchSelected() && m_session.canEdit(side)) {
        const qint64 start =
            m_session.alignment().offsetAt(side, m_session.visible().toCell(m_cursor.selectionStart()));
        m_session.edit(side, {{start, m_request.pattern.bytes.size(), piecesOf(m_request.replacement)}});
        m_cursor.setOffset(side, start + m_request.replacement.size());
    }
    find(true);
}

void HexFinder::replaceAll()
{
    if (!hasRequest()) {
        return;
    }
    m_jobs.cancel(m_job);
    std::vector<Step> sides;
    for (const HexSide side : {HexSide::Left, HexSide::Right}) {
        if ((side == HexSide::Left ? m_request.left : m_request.right) && m_session.canEdit(side)) {
            sides.push_back({side, m_session.content(side), qint64(m_session.document(side).state())});
        }
    }
    emit message(tr("Searching..."));
    m_job = m_jobs.start([this, sides, request = m_request](const folders::JobToken& token) -> std::function<void()> {
        std::vector<std::pair<Step, std::vector<qint64>>> matches;
        for (const Step& step : sides) {
            HexSearchResult result = findAllHex(step.content, request.pattern, mostReplacements,
                                                [&token] { return token.isCancelled(); });
            if (result.readError || result.tooMany) {
                return [this, result] {
                    emit message(result.readError ? tr("The file could not be read.")
                                                  : tr("There are too many places to replace at once."));
                };
            }
            matches.emplace_back(step, std::move(result.matches));
        }
        return [this, matches, request] {
            qsizetype count = 0;
            const HexPieces replacement = piecesOf(request.replacement);
            for (const auto& [step, places] : matches) {
                // Edited meanwhile, the places no longer fit.
                if (places.empty() || qint64(m_session.document(step.side).state()) != step.offset) {
                    continue;
                }
                HexSpans spans;
                spans.reserve(places.size());
                for (const qint64 place : places) {
                    spans.push_back({place, request.pattern.bytes.size(), replacement});
                }
                m_session.edit(step.side, spans);
                count += qsizetype(places.size());
            }
            emit message(tr("%n places replaced.", nullptr, int(count)));
        };
    });
}

} // namespace chrono_compare
