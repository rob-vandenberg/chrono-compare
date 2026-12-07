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

#include "mediacompare/media_settings.h"
#include "sessions/session_settings_tabs.h"

// --- Version ------------------------------------------------------------
// media_settings_tabs.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

class QLineEdit;
class QListWidget;
class QPlainTextEdit;

namespace chrono_compare {

class MediaSpecsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit MediaSpecsTab(QWidget* parent = nullptr);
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

// Which fields make an important difference.
class MediaImportanceTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit MediaImportanceTab(QWidget* parent = nullptr);
    QString caption() const override { return tr("Importance"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    void setAll(bool important);

    QListWidget* m_fields;
};

// All of them, in their order.
QList<SessionSettingsTab*> createMediaSettingsTabs();

MediaSettings mediaSettingsOf(const SessionRecord& record);
void storeMediaSettings(SessionRecord& record, const MediaSettings& settings);

} // namespace chrono_compare
