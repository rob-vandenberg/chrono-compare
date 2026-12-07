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

#include "text/row_heights.h"

#include <QList>
#include <QObject>
#include <QPointer>

// --- Version ------------------------------------------------------------
// text_pane_link.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

class TextPane;

// Keeps the panes of a view together: they scroll as one, have their carets in
// the same row, the same zoom, and rows of the same height when wrapped.
class TextPaneLink : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    void add(TextPane& pane);
    // The one the person was last in.
    TextPane* activePane() const { return m_active; }

    const RowHeights& heights() const;
    qreal widestLine() const;
    void forgetHeights() { m_heightsKnown = false; }
    // While one pane follows another it does not move what is on the screen.
    bool isFollowing() const { return m_following; }

signals:
    void activePaneChanged();

private:
    void activate(TextPane* pane);
    void followCaret(TextPane* from);
    void followSettings(TextPane* from);

    QList<QPointer<TextPane>> m_panes;
    QPointer<TextPane> m_active;
    mutable RowHeights m_heights;
    mutable bool m_heightsKnown = false;
    bool m_following = false;
};

} // namespace chrono_compare
