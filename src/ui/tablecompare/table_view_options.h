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

#include "tablecompare/table_display.h"

class QSettings;

// --- Version ------------------------------------------------------------
// table_view_options.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// How the Table Compare view is laid out, as the person keeps it.
struct TableViewOptions
{
    TableDisplay::Filter filter{};
    bool visibleWhitespace = false;
    bool rowNumbers = true;
    bool overUnder = false;
    bool thumbnail = true;
    bool details = true;
    bool fileInfo = true;

    static TableViewOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace chrono_compare
