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

#include "frame/fixed_dialog.h"

// --- Version ------------------------------------------------------------
// update_available_dialog.h 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Initial release

class QDialogButtonBox;
class QLabel;
class QProgressBar;
class QPushButton;

namespace chrono_compare {

class Updater;

// The update's dialog box. It follows the update step by step: "Update
// available" (Download, Skip this update, Cancel; the download's progress and Stop), "Update downloaded" (Install,
// Close) and, once installed, Restart or Close. It closes by itself when there is nothing left to offer.
class UpdateAvailableDialog : public FixedDialog
{
    Q_OBJECT

public:
    explicit UpdateAvailableDialog(Updater& updater, QWidget* parent = nullptr);

    // Found by the automatic check: shown without taking the keyboard from someone who is typing.
    void showQuietly();

    QPushButton* downloadButton() const { return m_download; }
    QPushButton* skipButton() const { return m_skip; }
    QPushButton* stopButton() const { return m_stop; }
    QPushButton* installButton() const { return m_install; }
    QPushButton* restartButton() const { return m_restart; }
    QLabel* problemLabel() const { return m_problem; }

public slots:
    // Cancel, Close, Esc or the close button: a download under way stops; after the install only
    // the box closes, and Check for update in the About box brings it back with Restart.
    void reject() override;

private:
    void showState();
    void refit();

    Updater& m_updater;
    QLabel* m_message;
    QLabel* m_notes;
    QLabel* m_folder;
    QProgressBar* m_progress;
    QLabel* m_problem;
    QDialogButtonBox* m_buttons;
    QPushButton* m_skip;
    QPushButton* m_download;
    QPushButton* m_stop;
    QPushButton* m_install;
    QPushButton* m_restart;
    QPushButton* m_close;
};

} // namespace chrono_compare
