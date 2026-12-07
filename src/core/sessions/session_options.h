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

#include <QString>

// --- Version ------------------------------------------------------------
// session_options.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

class QSettings;

namespace chrono_compare {

// What is set about the saved sessions as a whole.
struct SessionOptions
{
    int maximumAutoSaved = 100; // 0: none is kept
    QString sharedFile{};       // the sessions file others share; empty: none

    static SessionOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

} // namespace chrono_compare
