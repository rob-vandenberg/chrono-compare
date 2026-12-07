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

#include <QDialog>

class QCheckBox;
class QLabel;
class QLineEdit;
class QRadioButton;

// --- Version ------------------------------------------------------------
// text_replacement_dialog.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// Edits one item of the replacements of a session.
class TextReplacementDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TextReplacementDialog(const TextReplacement& replacement, QWidget* parent = nullptr);

    TextReplacement replacement() const;
    // Tells about a wrong regular expression and stays.
    void accept() override;

private:
    QLineEdit* m_find;
    QLineEdit* m_replaceWith;
    QCheckBox* m_matchCase;
    QCheckBox* m_wholeWords;
    QCheckBox* m_regularExpression;
    QRadioButton* m_left;
    QRadioButton* m_right;
    QRadioButton* m_either;
    QLabel* m_problem;
};

// Edits one text that does not count in a session.
class UnimportantTextDialog : public QDialog
{
    Q_OBJECT

public:
    explicit UnimportantTextDialog(const UnimportantText& text, QWidget* parent = nullptr);

    UnimportantText text() const;
    void accept() override;

private:
    QLineEdit* m_text;
    QCheckBox* m_regularExpression;
    QCheckBox* m_matchCase;
    QLabel* m_problem;
};

} // namespace chrono_compare
