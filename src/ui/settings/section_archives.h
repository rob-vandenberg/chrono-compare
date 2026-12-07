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

// --- Version ------------------------------------------------------------
// section_archives.h 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

class QSettings;
class QTreeWidget;

namespace chrono_compare {

// The kinds of archives, and the names of the files that are opened as each.
class ArchivesSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit ArchivesSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

private:
    void show(const QMap<QString, QString>& masks);

    QSettings& m_settings;
    QTreeWidget* m_types;
};

} // namespace chrono_compare
