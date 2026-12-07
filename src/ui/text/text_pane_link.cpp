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

#include "text/text_pane_link.h"

#include "text/text_pane.h"

#include <QScopedValueRollback>
#include <QScrollBar>

// --- Version ------------------------------------------------------------
// text_pane_link.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

void TextPaneLink::add(TextPane& pane)
{
    m_panes.append(&pane);
    pane.m_link = this;
    if (!m_active) {
        m_active = &pane;
    }
    m_heightsKnown = false;
    TextPane* self = &pane;
    connect(self, &TextPane::activated, this, [this, self] { activate(self); });
    connect(self, &TextPane::caretMoved, this, [this, self] { followCaret(self); });
    connect(self, &TextPane::settingsChanged, this, [this, self] { followSettings(self); });
    const auto follow = [this, self](QScrollBar* (QAbstractScrollArea::*bar)() const) {
        connect((self->*bar)(), &QScrollBar::valueChanged, this, [this, self, bar](int value) {
            if (m_following) {
                return;
            }
            const QScopedValueRollback guard(m_following, true);
            for (TextPane* other : std::as_const(m_panes)) {
                if (other && other != self) {
                    (other->*bar)()->setValue(value);
                }
            }
        });
    };
    follow(&QAbstractScrollArea::verticalScrollBar);
    follow(&QAbstractScrollArea::horizontalScrollBar);
}

const RowHeights& TextPaneLink::heights() const
{
    if (m_heightsKnown) {
        return m_heights;
    }
    m_heightsKnown = true;
    std::vector<int> parts;
    bool wrapped = false;
    int rows = 0;
    for (const TextPane* pane : std::as_const(m_panes)) {
        if (!pane) {
            continue;
        }
        rows = std::max(rows, pane->rows().rowCount());
        if (pane->settings().wordWrap) {
            wrapped = true;
            const std::vector<int> own = pane->partsPerRow();
            parts.resize(std::max(parts.size(), own.size()), 1);
            for (size_t row = 0; row < own.size(); ++row) {
                parts[row] = std::max(parts[row], own[row]);
            }
        }
    }
    if (wrapped) {
        m_heights.setParts(parts);
    } else {
        m_heights.setUniform(rows);
    }
    return m_heights;
}

qreal TextPaneLink::widestLine() const
{
    qreal widest = 0;
    for (const TextPane* pane : m_panes) {
        if (pane) {
            pane->measureLines();
            widest = std::max(widest, pane->m_widest);
        }
    }
    return widest;
}

void TextPaneLink::activate(TextPane* pane)
{
    if (m_active == pane) {
        return;
    }
    m_active = pane;
    for (TextPane* other : std::as_const(m_panes)) {
        if (other) {
            other->viewport()->update();
        }
    }
    emit activePaneChanged();
}

void TextPaneLink::followCaret(TextPane* from)
{
    if (m_following) {
        return;
    }
    const QScopedValueRollback guard(m_following, true);
    const int row = from->caretRow();
    const int column = from->caret().column;
    for (TextPane* other : std::as_const(m_panes)) {
        // While a selection grows, what is selected beside it stays.
        if (other && other != from && other->rows().rowCount() > row && other->caretRow() != row) {
            other->setCaretRow(row, column);
        }
    }
}

void TextPaneLink::followSettings(TextPane* from)
{
    if (m_following) {
        return;
    }
    const QScopedValueRollback guard(m_following, true);
    forgetHeights();
    for (TextPane* other : std::as_const(m_panes)) {
        if (other && other != from) {
            TextPaneSettings settings = other->settings();
            settings.font.setPointSizeF(from->settings().font.pointSizeF());
            settings.wordWrap = from->settings().wordWrap;
            const qreal normal = other->m_normalPointSize;
            other->setSettings(settings);
            other->m_normalPointSize = normal;
        }
    }
}

} // namespace chrono_compare
