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

#include "mediacompare/media_colors.h"
#include "mediacompare/media_comparison.h"
#include "text/line_details_view.h"
#include "textdocument/text_document.h"

// --- Version ------------------------------------------------------------
// media_details.h 0.2.33

// --- Version history ----------------------------------------------------
// v0.2.33: The details follow the theme
// v0.2.25: Initial release

namespace chrono_compare {

class MediaDetailsDecorator;

// The value of the current item of both sides, above each other in the whole width of the window.
class MediaDetails : public LineDetailsView
{
    Q_OBJECT

public:
    explicit MediaDetails(QWidget* parent = nullptr);

    // Null: nothing is shown. The differences are those of the shown texts.
    void showItem(const MediaRow* row, DifferenceKind kind, const QList<LineDifference>& differences);
    // The palette is that of the view: a new one reaches this widget later.
    void setColors(const MediaColors& colors, const QFont& font, const QPalette& palette);
    QString text(MediaSide side) const;

private:
    TextDocument m_left;
    TextDocument m_right;
    MediaDetailsDecorator* m_leftDecorator;
    MediaDetailsDecorator* m_rightDecorator;
};

} // namespace chrono_compare
