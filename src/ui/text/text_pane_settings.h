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

#include <QFont>

// --- Version ------------------------------------------------------------
// text_pane_settings.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

// How a text pane looks and edits: options, file format and view menu together.
struct TextPaneSettings
{
    // The editor font, Noto Sans Mono 10, with the point size to zoom from.
    static QFont defaultFont();

    QFont font = defaultFont();
    // Of the file format.
    int tabStop = 8;
    bool insertSpaces = false;
    // Text editing options.
    bool autoIndent = true;
    bool backspaceUnindents = true;
    // The view menu.
    bool visibleWhitespace = false;
    bool lineNumbers = false;
    bool syntaxHighlighting = true;
    bool wordWrap = false;
    // Editor display tweaks.
    bool syntaxOnDifferences = false;
    bool crosshatchBeyondEnd = true;
    bool gutterOnRight = false;
    bool useOrphanColor = false;
    int extraLineSpacing = 0;
    int columnLine = 0; // 0: none
    int dimInactivePercent = 2;
    // A pane that shows one line only: Enter, and the wheel, are not its own.
    bool singleLine = false;
    bool showGutter = true;
    bool showCurrentLine = true;
};

} // namespace chrono_compare
