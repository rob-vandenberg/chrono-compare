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

#include "settings/settings_section.h"
#include "settings/staged_commands.h"

// --- Version ------------------------------------------------------------
// section_commands.h 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: The shortcuts moved to Settings > Keyboard shortcuts
// v0.0.9: Initial release

class QCheckBox;
class QComboBox;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

namespace chrono_compare {

// Which commands stand in the menus and on the toolbar; their shortcuts are on the Keyboard shortcuts page.
class CommandsSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit CommandsSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

    QTreeWidget* list() const { return m_list; }
    QComboBox* viewBox() const { return m_view; }

private:
    SessionType currentType() const;
    const Command* currentCommand() const;
    void fillList();
    void filterList();
    void showItem(QTreeWidgetItem* item);
    void showCurrent();
    void showDisplayFilterMode();
    void takeChecks(QTreeWidgetItem* item);
    void takeDisplayFilterMode(int index);

    CommandSettings& m_settings;
    StagedCommands m_staged;
    QComboBox* m_view;
    QLineEdit* m_search;
    QTreeWidget* m_list;
    QLabel* m_description;
    QLabel* m_modeLabel;
    QComboBox* m_mode;
    QCheckBox* m_largeButtons;
};

} // namespace chrono_compare
