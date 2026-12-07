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

#include "operations/operation_dialog.h"

#include <QStringList>

class QLabel;
class QLineEdit;
class QRadioButton;

// --- Version ------------------------------------------------------------
// rename_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

class RenameDialog : public OperationDialog
{
    Q_OBJECT

public:
    // The different names of the selected items.
    explicit RenameDialog(const QStringList& names, QWidget* parent = nullptr);

    // The new name of each, in their order.
    QStringList newNames() const { return m_newNames; }

private:
    void changeKind();
    void update();

    QStringList m_names;
    QStringList m_newNames;
    QString m_overlap;
    QRadioButton* m_dosCompatible;
    QRadioButton* m_regularExpressions;
    QLineEdit* m_oldMask;
    QLineEdit* m_newMask;
    QLabel* m_message;
};

} // namespace chrono_compare::operations
