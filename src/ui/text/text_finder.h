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

#include "text/text_pane.h"
#include "textdocument/text_search.h"

#include <QList>
#include <QObject>
#include <QPointer>

// --- Version ------------------------------------------------------------
// text_finder.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// What the person searches for.
struct FindRequest
{
    SearchOptions search;
    QString replaceWith;
    // The sides to search, by their number; empty means the pane the person is in.
    QList<int> sides;
};

// Finds and replaces in the panes of a view.
class TextFinder : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    // In the order of the sides.
    void addPane(TextPane& pane);
    void setRequest(const FindRequest& request) { m_request = request; }
    const FindRequest& request() const { return m_request; }
    bool canFind() const { return !m_request.search.text.isEmpty(); }

    // What the search starts with: the selection within a line, else, when
    // wanted, the word at the caret (text editing option).
    QString suggestedText(bool useCurrentWord) const;

    bool findNext() { return find(true); }
    bool findPrevious() { return find(false); }
    // Selects every line that holds a match, in the pane the person is in, or
    // in the first side that is searched. Returns how many.
    int selectAll();
    // Replaces the match that is selected, if any, and goes on to the next one.
    bool replaceNext();
    int replaceAll();

signals:
    // Nothing found, the search went on at the other end, or a wrong expression.
    void message(const QString& text);
    // A match was shown in this pane.
    void found(chrono_compare::TextPane* pane);

private:
    bool find(bool forward);
    QList<TextPane*> searchedPanes() const;
    TextPane* currentPane() const;
    TextSearch searchFor(const TextPane& pane) const;
    bool reportWrongExpression();

    QList<QPointer<TextPane>> m_panes;
    FindRequest m_request;
    QPointer<TextPane> m_last; // the pane the person was last in, or the search
};

} // namespace chrono_compare
