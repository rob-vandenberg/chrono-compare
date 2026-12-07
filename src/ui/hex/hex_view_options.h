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
// hex_view_options.h 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: The backup settings are read by their own file
// v0.0.11: Initial release

class QSettings;

namespace chrono_compare {

// How a Hex Compare is shown; the same for all of them, kept by the program.
struct HexViewOptions
{
    int bytesPerRow = 0;   // 0: as many as fit, at most 16
    int bytesPerGroup = 8; // 0: no groups
    bool showAddresses = true;
    bool sideBySide = true;
    bool showThumbnail = true;
    bool showFileInfo = true;
    QString fontFamily{}; // empty: the program's own
    int fontSize = 9;
    // What the corner of a pane shows: the address, or a value of hexCornerValues.
    int corner = 0;

    QFont font() const;
    static HexViewOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace chrono_compare
