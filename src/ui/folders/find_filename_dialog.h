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

#include "folders/folder_selection.h"

#include <QDialog>
#include <QRegularExpression>

// --- Version ------------------------------------------------------------
// find_filename_dialog.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QCheckBox;
class QComboBox;
class QLineEdit;

namespace chrono_compare {

struct FilenameSearch
{
    QString text;
    bool matchCase = false;
    bool wholeWords = false;
    bool regularExpression = false;
    bool wrap = true;
    bool up = false;
    SideMark sides{true, true};

    QRegularExpression expression() const;
    bool matches(const folders::FolderNode& node, const QRegularExpression& expression) const;
};

class FindFilenameDialog : public QDialog
{
    Q_OBJECT

public:
    explicit FindFilenameDialog(const FilenameSearch& search, QWidget* parent = nullptr);

    FilenameSearch search() const;

private:
    QLineEdit* m_text;
    QCheckBox* m_matchCase;
    QCheckBox* m_wholeWords;
    QCheckBox* m_regularExpression;
    QCheckBox* m_wrap;
    QCheckBox* m_up;
    QComboBox* m_sides;
};

} // namespace chrono_compare
