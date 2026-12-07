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

#include "tablecompare/table_display.h"
#include "tablecompare/table_look.h"

#include <QTabBar>

// --- Version ------------------------------------------------------------
// table_sheet_tabs.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// The sheets, with a spot in the color of what they differ in. Not shown for a single one.
class TableSheetTabs : public QTabBar
{
    Q_OBJECT

public:
    explicit TableSheetTabs(TableDisplay& display, QWidget* parent = nullptr);

    void setLook(const TableLook& look);

private:
    void showSheets();

    TableDisplay& m_display;
    TableLook m_look;
    bool m_showing = false;
};

} // namespace chrono_compare
