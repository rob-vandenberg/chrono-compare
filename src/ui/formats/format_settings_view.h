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

#include <QTabWidget>

// --- Version ------------------------------------------------------------
// format_settings_view.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

class FormatPage;

// The tabs of one kind of format.
class FormatSettingsView : public QTabWidget
{
    Q_OBJECT

public:
    explicit FormatSettingsView(FileFormatKind kind, QWidget* parent = nullptr);

    void load(const FileFormat& format);
    void store(FileFormat& format) const;
    void showGrammar();

signals:
    void changed(); // by the person

private:
    void add(FormatPage* page);

    QList<FormatPage*> m_pages;
};

} // namespace chrono_compare
