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

// --- Version ------------------------------------------------------------
// operation_question_dialogs.h 0.0.7

// --- Version history ----------------------------------------------------
// v0.0.7: Initial release

namespace chrono_compare::operations {

// Yes, Yes to All, No, No to All, Cancel.
class OperationQuestionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OperationQuestionDialog(const Question& question, QWidget* parent = nullptr);

    Answer answer() const { return m_answer; } // Cancel when the window was closed

private:
    Answer m_answer = Answer::Cancel;
};

// Skip, Skip All, Retry, Abort.
class OperationErrorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OperationErrorDialog(const FailedItem& item, QWidget* parent = nullptr);

    ErrorAnswer answer() const { return m_answer; } // Abort when the window was closed

private:
    ErrorAnswer m_answer = ErrorAnswer::Abort;
};

} // namespace chrono_compare::operations
