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

#include "textcompare/text_session_settings.h"

// --- Version ------------------------------------------------------------
// text_merge_settings.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

// The rules of a Text Merge session, as its settings hold them.
struct TextMergeSettings
{
    // The format of the left side is that of all files; the encodings are in its sides.
    TextSessionSettings text{};
    QString centerEncoding{};
    bool onlyDifferentChangeLines = false;
    int conflictDistance = 1;

    // Of the left (0), the center (1) and the right file (2).
    QString encoding(int input) const
    {
        return input == 1 ? centerEncoding : text.sides[input == 0 ? 0 : 1].encoding;
    }

    static TextMergeSettings fromMap(const QVariantMap& map);
    // Keeps what else the map holds.
    void store(QVariantMap& map) const;
};

} // namespace chrono_compare
