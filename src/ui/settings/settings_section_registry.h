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

#include <QCoreApplication>
#include <QList>

// --- Version ------------------------------------------------------------
// settings_section_registry.h 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: Keyboard shortcuts
// v0.0.9: Initial release

namespace chrono_compare {

// The ids of the sections that are opened directly.
namespace settings_sections {
inline const QString general = QStringLiteral("general");
inline const QString commands = QStringLiteral("commands");
inline const QString shortcuts = QStringLiteral("shortcuts");
} // namespace settings_sections

struct SettingsSectionEntry
{
    QString id{};
    const char* caption = ""; // QT_TRANSLATE_NOOP("SettingsSections", ...)
    int position = 0;         // in the sidebar
    std::function<SettingsSection*(const SettingsContext& context)> create{};
};

// The sections of the settings window, each put here from its own file.
class SettingsSectionRegistry
{
public:
    static SettingsSectionRegistry& instance();

    void add(SettingsSectionEntry entry);
    // In the order of the sidebar.
    QList<SettingsSectionEntry> entries() const;

private:
    QList<SettingsSectionEntry> m_entries;
};

// In the file of a section:
//   static const SettingsSectionRegistrar<BackupsSection> registrar(QStringLiteral("backups"),
//       QT_TRANSLATE_NOOP("SettingsSections", "Backups"), 400);
// The section's constructor takes (const SettingsContext&).
template <typename Section>
class SettingsSectionRegistrar
{
public:
    SettingsSectionRegistrar(const QString& id, const char* caption, int position)
    {
        SettingsSectionRegistry::instance().add(
            {.id = id, .caption = caption, .position = position, .create = [](const SettingsContext& context) {
                 return static_cast<SettingsSection*>(new Section(context));
             }});
    }
};

} // namespace chrono_compare
