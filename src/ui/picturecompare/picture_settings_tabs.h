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

#include "picturecompare/picture_settings.h"
#include "sessions/session_settings_tabs.h"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QToolButton;
class QTreeWidget;

// --- Version ------------------------------------------------------------
// picture_settings_tabs.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

class PictureSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit PictureSpecsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Specs"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;
    bool isSpecs() const override { return true; }

private:
    void browse(QLineEdit* edit);

    QLineEdit* m_left;
    QLineEdit* m_right;
    QPlainTextEdit* m_description;
};

class PictureFormatTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit PictureFormatTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Format"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    QComboBox* m_left;
    QComboBox* m_right;
    QCheckBox* m_same;
};

class PictureReplacementsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit PictureReplacementsTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Replacements"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    void showItems();
    void updateButtons();
    void edit(int row);

    QList<PictureReplacement> m_replacements;
    QTreeWidget* m_list;
    QToolButton* m_remove;
    QToolButton* m_edit;
};

// All of them, in their order.
QList<SessionSettingsTab*> createPictureSettingsTabs();

PictureSettings pictureSettingsOf(const SessionRecord& record);
void storePictureSettings(SessionRecord& record, const PictureSettings& settings);

} // namespace chrono_compare
