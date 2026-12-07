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

#include "picturecompare/picture_settings.h"

#include <QDialog>

class QRadioButton;

// --- Version ------------------------------------------------------------
// picture_replacement_dialog.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

class ColorChoice;

// Edits one item of the replacements of a session.
class PictureReplacementDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PictureReplacementDialog(const PictureReplacement& replacement, QWidget* parent = nullptr);

    PictureReplacement replacement() const;

private:
    ColorChoice* m_find;
    ColorChoice* m_replaceWith;
    QRadioButton* m_left;
    QRadioButton* m_right;
    QRadioButton* m_either;
};

} // namespace chrono_compare
