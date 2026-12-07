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

#include "formats/file_format.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// format_page.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

// One tab of the File Formats window: it edits some settings of one format.
class FormatPage : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;

    virtual QString title() const = 0;
    // Shows the settings, without changed().
    void load(const FileFormat& format);
    // Puts what is shown into the format, and touches nothing else of it.
    virtual void store(FileFormat& format) const = 0;

signals:
    void changed(); // by the person

protected:
    virtual void display(const FileFormat& format) = 0;
    void notifyChanged();

private:
    bool m_loading = false;
};

} // namespace chrono_compare
