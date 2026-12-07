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

// --- Version ------------------------------------------------------------
// fixed_dialog.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release: the dialog box of the update window

namespace chrono_compare {

// Centres a window or dialog box on the main window (the window of its parent), or on the desktop when that is not
// visible.
void centreOnMainWindow(QWidget* shown);

// A dialog box: a fixed size that follows the UI scaling up and down, only a
// close button, and centred on the main window, or on the desktop when that is not visible.
class FixedDialog : public QDialog
{
    Q_OBJECT

public:
    explicit FixedDialog(QWidget* parent = nullptr);

protected:
    void showEvent(QShowEvent* event) override;

private:
    void fitAndCentre();
};

} // namespace chrono_compare
