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

#include "formats/grammar.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// grammar_item_dialog.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QStackedWidget;

namespace chrono_compare {

// Edits one grammar item.
class GrammarItemDialog : public QDialog
{
    Q_OBJECT

public:
    GrammarItemDialog(const GrammarItem& item, const QStringList& elementNames, QWidget* parent = nullptr);

    GrammarItem item() const;
    void accept() override;

private:
    QWidget* newBasicPage();
    QWidget* newDelimitedPage();
    QWidget* newListPage();
    QWidget* newColumnsPage();
    QWidget* newLinesPage();
    void show(const GrammarItem& item);
    void showKind(int kind);
    void updateEnabled();

    QComboBox* m_element;
    QButtonGroup* m_kinds;
    QStackedWidget* m_pages;
    QLineEdit* m_basicText;
    QLineEdit* m_startText;
    QLineEdit* m_endText;
    QCheckBox* m_stopAtEndOfLine;
    QLineEdit* m_escape;
    QPlainTextEdit* m_tokens;
    QSpinBox* m_firstColumn;
    QSpinBox* m_lastColumn;
    QCheckBox* m_toEndOfLine;
    QLineEdit* m_linesText;
    QCheckBox* m_orFirstLine;
    QSpinBox* m_lineCount;
    QCheckBox* m_matchCase;
    QCheckBox* m_regularExpression;
    QCheckBox* m_caseSensitive;
    QLabel* m_problem;
};

} // namespace chrono_compare
