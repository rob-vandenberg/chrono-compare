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

#include "frame/session_view_registry.h"

// --- Version ------------------------------------------------------------
// session_settings_tabs.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: A tab can be shown first
// v0.0.9: Initial release

class QTabWidget;

namespace chrono_compare {

// One tab of a session type's settings.
class SessionSettingsTab : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;
    virtual QString caption() const = 0;
    virtual void load(const SessionRecord& record) = 0;
    virtual void store(SessionRecord& record) const = 0;
    // The tab with the files or folders, which the Home view shows in its own way.
    virtual bool isSpecs() const { return false; }
};

// The tabs of a session type together: the editor of the Home view and the
// inside of the Session Settings dialog. A type registers it as its editor:
//   SessionViewRegistrar<TextCompareView> registrar(SessionType::TextCompare, [](QWidget* parent) {
//       return new SessionSettingsTabs({new TextFormatTab, new TextImportanceTab}, parent); });
class SessionSettingsTabs : public SessionSettingsEditor
{
    Q_OBJECT

public:
    explicit SessionSettingsTabs(const QList<SessionSettingsTab*>& tabs, QWidget* parent = nullptr);

    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;
    void showSpecs();
    void showTab(int index);

private:
    QTabWidget* m_widget;
    QList<SessionSettingsTab*> m_tabs;
    bool m_specsShown = false;
};

} // namespace chrono_compare
