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

#include "picturecompare/picture_colors.h"
#include "settings/settings_section.h"

class QCheckBox;
class QLabel;
class QTreeWidget;

// --- Version ------------------------------------------------------------
// section_picture_colors.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

class ColorChoice;

// The colors of the picture views.
class PictureColorsSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit PictureColorsSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

private:
    QColor* current();
    void showCurrent();

    QSettings& m_settings;
    QTreeWidget* m_tree;
    QLabel* m_label;
    ColorChoice* m_color;
    QCheckBox* m_checkerboard;
    PictureColors m_colors;
};

} // namespace chrono_compare
