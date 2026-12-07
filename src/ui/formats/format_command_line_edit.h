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

#include <QWidget>

// --- Version ------------------------------------------------------------
// format_command_line_edit.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QLineEdit;

namespace chrono_compare {

// A command line, with a button to find the program and one for the placeholders.
class FormatCommandLineEdit : public QWidget
{
    Q_OBJECT

public:
    explicit FormatCommandLineEdit(QWidget* parent = nullptr);

    QString text() const;
    void setText(const QString& text);

signals:
    void textChanged();

private:
    void browse();

    QLineEdit* m_edit;
};

} // namespace chrono_compare
