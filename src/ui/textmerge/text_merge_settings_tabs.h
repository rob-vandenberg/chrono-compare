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

#include "textcompare/text_settings_tabs.h"
#include "textmerge/text_merge_settings.h"

class QRadioButton;

// --- Version ------------------------------------------------------------
// text_merge_settings_tabs.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

// The files of a Text Merge session: left, right, center and output in the record.
class TextMergeSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextMergeSpecsTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Specs"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;
    bool isSpecs() const override { return true; }

private:
    std::array<PathEdit*, 4> m_paths;
    QRadioButton* m_toLeft;
    QRadioButton* m_toRight;
    QRadioButton* m_toOther;
    QPlainTextEdit* m_description;
};

// How the files of a merge are read.
class TextMergeFormatTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextMergeFormatTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Format"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QComboBox* m_format;
    std::array<QComboBox*, 3> m_encodings; // left, center, right
};

// How lines are lined up, and what a conflict is.
class TextMergeAlignmentTab : public TextAlignmentTab
{
    Q_OBJECT

public:
    explicit TextMergeAlignmentTab(QWidget* parent = nullptr);

    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QRadioButton* m_onlyDifferent;
    QRadioButton* m_separated;
    QSpinBox* m_distance;
};

SessionSettingsEditor* createTextMergeSettingsEditor(QWidget* parent);

} // namespace chrono_compare
