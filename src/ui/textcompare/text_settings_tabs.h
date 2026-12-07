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

#include "sessions/session_settings_tabs.h"
#include "textcompare/text_session_settings.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QToolButton;
class QTreeWidget;

// --- Version ------------------------------------------------------------
// text_settings_tabs.h 0.0.12

// --- Version history ----------------------------------------------------
// v0.0.12: Initial release

namespace chrono_compare {

class PathEdit;

// The files of a Text Compare session.
class TextSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextSpecsTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Specs"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;
    bool isSpecs() const override { return true; }

private:
    std::array<PathEdit*, 2> m_paths;
    std::array<QCheckBox*, 2> m_disableEditing;
    QPlainTextEdit* m_description;
};

// How the files are read.
class TextFormatTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextFormatTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Format"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    std::array<QComboBox*, 2> m_formats;
    QCheckBox* m_same;
    std::array<QComboBox*, 2> m_encodings;
};

// Which differences count.
class TextImportanceTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextImportanceTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Importance"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    void showTexts();
    void editText(int row);
    void fillElements();
    void updateButtons();

    QList<UnimportantText> m_texts;
    TextSessionSettings m_settings;
    QString m_formatId; // whose grammar is listed
    QListWidget* m_textList;
    QToolButton* m_remove;
    QToolButton* m_edit;
    QListWidget* m_elements;
    QLabel* m_formatName;
    QPushButton* m_editGrammar;
    QCheckBox* m_orphans;
    QCheckBox* m_lineEndings;
};

// How lines are lined up.
class TextAlignmentTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextAlignmentTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Alignment"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QCheckBox* m_neverAlign;
    QButtonGroup* m_methods;
    QSpinBox* m_skew;
    QCheckBox* m_closeness;
};

// Changes that do not count.
class TextReplacementsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit TextReplacementsTab(QWidget* parent = nullptr);

    QString caption() const override { return tr("Replacements"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    void showItems();
    void edit(int row);
    void updateButtons();

    QList<TextReplacement> m_replacements;
    QTreeWidget* m_list;
    QToolButton* m_remove;
    QToolButton* m_edit;
};

// All of them.
SessionSettingsEditor* createTextSettingsEditor(QWidget* parent);

} // namespace chrono_compare
