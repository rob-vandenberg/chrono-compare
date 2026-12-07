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

#include "compare/line_classifier.h"
#include "text/text_decorations.h"
#include "textmerge/merge_display.h"

#include <QCache>

// --- Version ------------------------------------------------------------
// merge_decorator.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

// What the display of a merge depends on, shared by its panes.
struct MergeLook
{
    MergeRowFilter filter{};
    QList<MergeSection> sections{}; // by the filter
    bool favorLeft = false;
    bool favorRight = false;
};

// Colors one side of a merge, and gives its gutter the take buttons.
class MergeDecorator : public TextDecorator
{
    Q_OBJECT

public:
    enum ButtonId { Conflict, TakeLeft, TakeCenter, TakeRight };

    // All of it outlives the decorator.
    MergeDecorator(const AlignedRows& rows, const MergeOutput& output, const MergeLook& look, MergeSide side,
                   QObject* parent = nullptr);

    // Set when the merge is another one.
    void setClassifier(std::shared_ptr<const LineClassifier> classifier);
    void setButtonsShown(bool shown) { m_buttonsShown = shown; }
    void update();

    RowDecoration decoration(int row) const override;
    int buttonCount() const override;

private:
    const AlignedRow* shownRow(int row) const;
    std::optional<TextElement> elementOf(MergeState state, const AlignedRow& row) const;
    QList<DecorationRun> runsOf(const AlignedRow& row) const;
    QList<GutterButton> buttonsOf(MergeState state) const;

    const AlignedRows& m_rows;
    const MergeOutput& m_output;
    const MergeLook& m_look;
    const MergeSide m_side;
    std::shared_ptr<const LineClassifier> m_classifier;
    bool m_buttonsShown = true;
    mutable QCache<int, QList<DecorationRun>> m_runs{300};
};

// What the thumbnail shows for a state; nothing for an unchanged row.
std::optional<TextElement> mergeStateElement(MergeState state);

} // namespace chrono_compare
