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

#include "text/text_decorations.h"
#include "text/text_pane_settings.h"

#include <QPointer>
#include <QWidget>

#include <vector>

// --- Version ------------------------------------------------------------
// line_details_view.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

class QScrollBar;
class QVBoxLayout;

namespace chrono_compare {

class LineRuler;
class SingleLineRowModel;
class TextDocument;
class TextPane;
class TextPaneLink;

// Shows one row of another decorator, with a button of its own.
class SingleRowDecorator : public TextDecorator
{
    Q_OBJECT

public:
    SingleRowDecorator(TextDecorator* rows, const GutterButton& button, QObject* parent = nullptr);

    void setRow(int row);
    RowDecoration decoration(int row) const override;

private:
    QPointer<TextDecorator> m_rows;
    GutterButton m_button;
    int m_row = 0;
};

// The strip below the panes: the current line of each, above each other, in
// the whole width of the window. The lines are edited as in the panes.
class LineDetailsView : public QWidget
{
    Q_OBJECT

public:
    explicit LineDetailsView(QWidget* parent = nullptr);

    // From the top down; the document and the decorator outlive the view. The
    // button copies the line; an empty icon leaves it out.
    TextPane& addSide(TextDocument& document, TextDecorator* decorator, const GutterButton& copyButton);
    TextPane& pane(int side) const { return *m_sides[size_t(side)].pane; }
    // The line of every side, -1 for none, in this row of the decorators.
    void showRow(int row, const QList<int>& lines);
    void setSettings(const TextPaneSettings& settings);
    void setRulerVisible(bool visible);

signals:
    void copyLineClicked(int side);
    // Up or Down was pressed.
    void rowStepRequested(int step);

private:
    struct Side
    {
        SingleLineRowModel* model = nullptr;
        SingleRowDecorator* decorator = nullptr;
        TextPane* pane = nullptr;
    };

    void fitHeight(TextPane& pane);
    void followScrollBar();

    std::vector<Side> m_sides;
    TextPaneLink* m_link = nullptr;
    LineRuler* m_ruler = nullptr;
    QVBoxLayout* m_layout = nullptr;
    QScrollBar* m_scrollBar = nullptr;
};

} // namespace chrono_compare
