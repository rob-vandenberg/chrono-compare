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

#include <QColor>
#include <QFont>
#include <QHash>

class QCheckBox;
class QListWidget;
class QPushButton;

// --- Version ------------------------------------------------------------
// section_folder_views.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

// The colors and the font of the folder views.
class FolderViewsSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit FolderViewsSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

private:
    void showElements();
    void showCurrent();
    void chooseColor();
    void chooseFont();
    QColor colorOf(const QString& name) const;

    WindowManager& m_windows;
    QListWidget* m_elements;
    QPushButton* m_color;
    QPushButton* m_standard;
    QCheckBox* m_stripes;
    QCheckBox* m_colorFolders;
    QCheckBox* m_systemFont;
    QPushButton* m_chooseFont;
    QHash<QString, QColor> m_changed; // the colors that are not the standard ones
    QFont m_font;
};

} // namespace chrono_compare
