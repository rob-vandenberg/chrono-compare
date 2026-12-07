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

#include <QDialog>
#include <QString>

class QCheckBox;
class QDialogButtonBox;
class QVBoxLayout;

// --- Version ------------------------------------------------------------
// operation_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// What is selected, for the sentence at the top of a dialog.
struct SelectionSummary
{
    qsizetype files = 0;
    qsizetype folders = 0;
    QString onlyName; // of the one item, when there is one
};

// What the dialogs of the operations share: a sentence, their own part, OK and Cancel.
class OperationDialog : public QDialog
{
    Q_OBJECT

protected:
    OperationDialog(const QString& title, const QString& sentence, QWidget* parent);

    // "notes.txt", or "3 file(s) and 1 folder(s)".
    static QString describe(const SelectionSummary& selection);

    QVBoxLayout* content() const { return m_content; }
    QCheckBox* addIncludeHidden(bool checked);
    void setAcceptable(bool acceptable);
    void setAcceptText(const QString& text);

private:
    QVBoxLayout* m_content;
    QDialogButtonBox* m_buttons;
};

} // namespace chrono_compare::operations
