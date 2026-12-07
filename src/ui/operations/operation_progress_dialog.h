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

#include "operations/operation_events.h"

#include <QDialog>

class QLabel;
class QProgressBar;
class QPushButton;

// --- Version ------------------------------------------------------------
// operation_progress_dialog.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Shows how far an operation is; closing it is cancelling.
class OperationProgressDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OperationProgressDialog(const QString& title, QWidget* parent = nullptr);

    void show(const Progress& progress);
    void showCancelling();
    using QDialog::show;

    void reject() override;

signals:
    void cancelRequested();

private:
    QLabel* m_current;
    QProgressBar* m_file;
    QProgressBar* m_all;
    QLabel* m_counts;
    QPushButton* m_cancel;
};

} // namespace chrono_compare::operations
