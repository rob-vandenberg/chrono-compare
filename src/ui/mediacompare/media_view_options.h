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
// media_view_options.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

class QSettings;

namespace chrono_compare {

// How a Media Compare is shown; the same for all of them, kept by the program.
struct MediaViewOptions
{
    bool sideBySide = true;
    bool showDetails = true;
    bool showFileInfo = true;
    bool visibleWhitespace = false;
    bool ignoreUnimportant = false;
    QString fontFamily{}; // empty: the program's own
    int fontSize = 0;     // 0: the program's own

    // At 100%.
    QFont font() const;
    void setFont(const QFont& font);
    static MediaViewOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

inline constexpr int smallestMediaFont = 5;
inline constexpr int largestMediaFont = 48;

} // namespace chrono_compare
