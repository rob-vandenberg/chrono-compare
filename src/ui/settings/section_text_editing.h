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
#include "text/text_view_options.h"

class QCheckBox;
class QSpinBox;

// --- Version ------------------------------------------------------------
// section_text_editing.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

// How text is edited in the file views.
class TextEditingSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit TextEditingSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

private:
    void show(const TextEditingOptions& options);

    QSettings& m_settings;
    QCheckBox* m_autoIndent;
    QCheckBox* m_backspaceUnindents;
    QCheckBox* m_findCurrentWord;
    QCheckBox* m_showFilteredLineCounts;
    QSpinBox* m_contextLines;
};

} // namespace chrono_compare
