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

#include <QWidget>

// --- Version ------------------------------------------------------------
// text_pane_status.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

class QLabel;

namespace chrono_compare {

class TextPane;

// The strip beside the horizontal scroll bar of a pane: the place of the caret,
// the grammar element there, and whether the pane can be edited.
class TextPaneStatus : public QWidget
{
    Q_OBJECT

public:
    // Puts itself in the pane.
    explicit TextPaneStatus(TextPane& pane);

    QSize sizeHint() const override;

private:
    void showState();

    TextPane& m_pane;
    QLabel* m_place;
    QLabel* m_element;
    QLabel* m_editing;
};

} // namespace chrono_compare
