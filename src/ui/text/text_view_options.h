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

#include "text/text_colors.h"

#include <QFont>
#include <QObject>

class QSettings;

// --- Version ------------------------------------------------------------
// text_view_options.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// The Text Editing options.
struct TextEditingOptions
{
    bool autoIndent = true;
    bool backspaceUnindents = true;
    bool findCurrentWord = true;
    bool showFilteredLineCounts = true;
    int contextLines = 6;

    static TextEditingOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

// The Next Difference options.
struct NextDifferenceOptions
{
    bool goToFirstWhenLoaded = false;
    bool goToNextAfterCopy = false;
    bool onlyCurrentFolder = true;
    bool wrapAround = false;
    bool showMessage = true;

    static NextDifferenceOptions load(const QSettings& settings);
    void save(QSettings& settings) const;
};

// The colors of the file views for the windows' palette, with what the person changed.
TextColors loadTextColors(const QSettings& settings, const QPalette& palette);
// Keeps what differs from the standard colors of that theme.
void saveTextColors(QSettings& settings, const QPalette& palette, const TextColors& colors);

// The editor font of the file views.
QFont loadEditorFont(const QSettings& settings);
void saveEditorFont(QSettings& settings, const QFont& font);

// Tells the open views that the person changed the options of the file views.
class TextViewOptionsNotifier : public QObject
{
    Q_OBJECT

public:
    static TextViewOptionsNotifier& instance();
    void notify() { emit changed(); }

signals:
    void changed();
};

} // namespace chrono_compare
