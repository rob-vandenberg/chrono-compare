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

#include "compare/text_compare_settings.h"

#include <QSet>
#include <QVariantMap>

#include <array>

// --- Version ------------------------------------------------------------
// text_session_settings.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// Text that does not count in a session.
struct UnimportantText
{
    QString text{};
    bool regularExpression = false;
    bool matchCase = false;

    bool operator==(const UnimportantText&) const = default;
};

// The rules of a Text Compare session, as its settings hold them.
struct TextSessionSettings
{
    struct Side
    {
        QString formatId{}; // empty: detected
        QString encoding{}; // empty: what the format says
        bool disableEditing = false;

        bool operator==(const Side&) const = default;
    };

    std::array<Side, 2> sides{};
    bool rightFormatSameAsLeft = true;

    QList<UnimportantText> unimportantTexts{};
    bool leadingWhitespace = false;
    bool embeddedWhitespace = false;
    bool trailingWhitespace = false;
    bool everythingElse = true;
    bool characterCase = false;
    QSet<QString> unimportantElements{}; // of the grammar
    bool orphanLinesAlwaysImportant = false;
    bool compareLineEndings = false;

    AlignmentSettings alignment{};
    QList<TextReplacement> replacements{};

    // The format the side asks for; empty: detected.
    QString formatId(int side) const { return sides[side == 1 && rightFormatSameAsLeft ? 0 : size_t(side)].formatId; }

    // What is missing or makes no sense gets its usual value.
    static TextSessionSettings fromMap(const QVariantMap& map);
    // Keeps what else the map holds.
    void store(QVariantMap& map) const;
};

} // namespace chrono_compare
