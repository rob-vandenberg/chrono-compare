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

#include "formats/format_page.h"

// --- Version ------------------------------------------------------------
// format_general_page.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QLineEdit;
class QPlainTextEdit;

namespace chrono_compare {

// Mask and description; for external formats also the command lines.
class FormatGeneralPage : public FormatPage
{
    Q_OBJECT

public:
    explicit FormatGeneralPage(FileFormatKind kind, QWidget* parent = nullptr);

    QString title() const override;
    void store(FileFormat& format) const override;

protected:
    void display(const FileFormat& format) override;

private:
    QLineEdit* m_mask;
    QLineEdit* m_quickCompare = nullptr;
    QLineEdit* m_compareView = nullptr;
    QLineEdit* m_quickMerge = nullptr;
    QLineEdit* m_mergeView = nullptr;
    QPlainTextEdit* m_description;
};

} // namespace chrono_compare
