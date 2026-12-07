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

#include <QColor>
#include <QList>

// --- Version ------------------------------------------------------------
// media_colors.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

class QPalette;
class QSettings;

namespace chrono_compare {

class TextColors;

// The colors of a Media Compare, for one theme. What the person changed is kept for each theme apart.
struct MediaColors
{
    QColor text{};
    QColor background{};
    QColor importantText{};
    QColor importantBackground{};
    QColor unimportantText{};
    QColor unimportantBackground{};
    QColor orphanText{};
    QColor orphanBackground{};
    QColor selection{};
    QColor whitespace{};
    QColor gap{}; // the hatching where the side has no item

    // The light or the dark ones, as suits the windows.
    static MediaColors standard(const QPalette& palette);
    static MediaColors load(const QSettings& settings, const QPalette& palette);
    void save(QSettings& settings, const QPalette& palette) const;

    // For the details, which are a text pane.
    TextColors textColors(const QPalette& palette) const;
};

// A color the person can change.
struct MediaColorElement
{
    const char* name = "";    // in the settings
    const char* caption = ""; // in the context of MediaColorsSection
    QColor MediaColors::*color = nullptr;
};
const QList<MediaColorElement>& mediaColorElements();

} // namespace chrono_compare
