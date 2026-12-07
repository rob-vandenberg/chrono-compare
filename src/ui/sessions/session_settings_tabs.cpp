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


#include "sessions/session_settings_tabs.h"

#include <QTabWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// session_settings_tabs.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: A tab can be shown first
// v0.0.9: Initial release

namespace chrono_compare {

SessionSettingsTabs::SessionSettingsTabs(const QList<SessionSettingsTab*>& tabs, QWidget* parent)
    : SessionSettingsEditor(parent)
    , m_widget(new QTabWidget)
    , m_tabs(tabs)
{
    for (SessionSettingsTab* tab : tabs) {
        m_widget->addTab(tab, tab->caption());
        m_widget->setTabVisible(m_widget->count() - 1, !tab->isSpecs());
    }
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_widget);
}

void SessionSettingsTabs::showSpecs()
{
    m_specsShown = true;
    for (int index = 0; index < m_widget->count(); ++index) {
        m_widget->setTabVisible(index, true);
    }
    m_widget->setCurrentIndex(0);
}

void SessionSettingsTabs::showTab(int index)
{
    m_widget->setCurrentIndex(index);
}

void SessionSettingsTabs::load(const SessionRecord& record)
{
    for (SessionSettingsTab* tab : std::as_const(m_tabs)) {
        tab->load(record);
    }
}

void SessionSettingsTabs::store(SessionRecord& record) const
{
    for (const SessionSettingsTab* tab : m_tabs) {
        // Where it is not shown its fields are not the person's.
        if (m_specsShown || !tab->isSpecs()) {
            tab->store(record);
        }
    }
}

} // namespace chrono_compare
