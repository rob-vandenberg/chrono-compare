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
// picture_view_options.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

class QSettings;

namespace chrono_compare {

// How a Picture Compare is shown; the same for all of them, kept by the program.
struct PictureViewOptions
{
    bool showFileInfo = true;
    bool isShaded = true; // the colors of the differences, as bright as the pictures
    bool visibleWhitespace = false;
    QString fontFamily{}; // of the metadata; empty: the program's own
    int fontSize = 0;     // 0: the program's own

    // At 100%.
    QFont font() const;
    static PictureViewOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace chrono_compare
