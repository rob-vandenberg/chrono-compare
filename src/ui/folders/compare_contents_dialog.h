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
// compare_contents_dialog.h 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

class QRadioButton;

namespace chrono_compare {

// Asks how the contents of the selected items are compared.
class CompareContentsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CompareContentsDialog(folders::ContentMethod method, QWidget* parent = nullptr);

    folders::ContentMethod method() const;

private:
    QRadioButton* m_crc;
    QRadioButton* m_binary;
    QRadioButton* m_rules;
};

} // namespace chrono_compare
