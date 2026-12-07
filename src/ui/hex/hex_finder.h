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

#include "hex/hex_cursor.h"
#include "hex/hex_search.h"

// --- Version ------------------------------------------------------------
// hex_finder.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

namespace chrono_compare {

struct HexFindRequest
{
    HexPattern pattern{};
    QByteArray replacement{};
    bool wrap = true;
    bool left = true; // the sides that are searched
    bool right = true;
};

// Finds and replaces bytes, on another thread.
class HexFinder : public QObject
{
    Q_OBJECT

public:
    HexFinder(HexSession& session, HexCursor& cursor, QObject* parent = nullptr);

    bool hasRequest() const { return !m_request.pattern.bytes.isEmpty(); }
    void setRequest(const HexFindRequest& request);
    void find(bool forward);
    // Replaces the match that is selected and goes to the next one.
    void replace();
    void replaceAll();

signals:
    void found();
    void message(const QString& text); // empty: the last one no longer holds

private:
    struct Step
    {
        HexSide side;
        HexContent content;
        qint64 offset;
    };
    std::vector<Step> steps(bool forward) const;
    void search(const std::vector<Step>& steps, bool forward);
    bool isMatchSelected() const;

    HexSession& m_session;
    HexCursor& m_cursor;
    HexFindRequest m_request;
    quint64 m_job = 0;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
