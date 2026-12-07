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

#include "textdocument/comparison_rows.h"

#include <optional>

class QSettings;

// --- Version ------------------------------------------------------------
// text_view_state.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Shared with the other views of text
// v0.0.12: Initial release

namespace chrono_compare {

// What the View menu switches; kept for the next Text Compare view.
struct TextViewState
{
    ComparisonRowFilter::Show show = ComparisonRowFilter::Show::All;
    bool context = false;
    bool ignoreUnimportant = false;
    bool visibleWhitespace = false;
    bool lineNumbers = false;
    bool syntaxHighlighting = true;
    bool wordWrap = false;
    bool overUnder = false;
    bool thumbnail = true;
    bool textDetails = true;
    bool hexDetails = false;
    bool alignmentDetails = false;
    bool ruler = false;
    bool fileInfo = true;
    bool fullEdit = true;

    static TextViewState load(const QSettings& settings);
    void save(QSettings& settings) const;
};

// The switch a command of the View menu turns; nothing: another command.
std::optional<bool TextViewState::*> viewSwitchOf(const QString& commandId);

// The files that were opened before, the latest first.
QStringList loadFileHistory(const QSettings& settings);
void addToFileHistory(QSettings& settings, const QString& path);

} // namespace chrono_compare
