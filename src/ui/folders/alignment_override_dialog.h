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

#include "folders/folder_settings.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// alignment_override_dialog.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QCheckBox;
class QLineEdit;

namespace chrono_compare {

// Edits one alignment override.
class AlignmentOverrideDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AlignmentOverrideDialog(const folders::AlignmentOverride& item, QWidget* parent = nullptr);

    folders::AlignmentOverride alignmentOverride() const;

private:
    QLineEdit* m_left;
    QLineEdit* m_right;
    QCheckBox* m_regularExpression;
    QLineEdit* m_folder;
};

} // namespace chrono_compare
