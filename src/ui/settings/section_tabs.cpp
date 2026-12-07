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


#include "settings/section_tabs.h"

#include "frame/window_manager.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "settings/settings_section_registry.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_tabs.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<TabsSection> registrar(QStringLiteral("tabs"),
                                                      QT_TRANSLATE_NOOP("SettingsSections", "Tabs"), 300);

} // namespace

TabsSection::TabsSection(const SettingsContext& context)
    : m_windows(context.windows)
    , m_sessionsInWindow(new QRadioButton(tr("A new window")))
    , m_sessionsInTab(new QRadioButton(tr("A new tab")))
    , m_childrenInWindow(new QRadioButton(tr("A new window")))
    , m_childrenInTab(new QRadioButton(tr("A new tab")))
    , m_nextToActive(new QCheckBox(tr("Open new tab next to active tab")))
    , m_lastClosesWindow(new QCheckBox(tr("Closing last remaining tab closes the window")))
    , m_warnTabs(new QCheckBox(tr("Warn when closing multiple tabs")))
    , m_warnWindows(new QCheckBox(tr("Warn when closing multiple windows")))
    , m_hideSingle(new QCheckBox(tr("Hide tab bar if single tab")))
{
    const auto addGroup = [this](const QString& text, QRadioButton* window, QRadioButton* tab) {
        rows()->addWidget(new QLabel(text));
        auto* group = new QButtonGroup(this);
        for (QRadioButton* button : {window, tab}) {
            group->addButton(button);
            rows()->addWidget(button);
        }
        addScaledSpacing(rows(), QFontMetrics(programFontAtFullSize()).height() / 2);
    };
    addHeading(tr("Tabs"));
    addGroup(tr("Open sessions in:"), m_sessionsInWindow, m_sessionsInTab);
    addGroup(tr("Open child sessions in:"), m_childrenInWindow, m_childrenInTab);
    for (QCheckBox* box : {m_nextToActive, m_lastClosesWindow, m_warnTabs, m_warnWindows, m_hideSingle}) {
        rows()->addWidget(box);
    }
    auto* note = new QLabel(tr("For settings that control tab stops in text files, see Tools > File Formats."));
    note->setTextFormat(Qt::PlainText);
    note->setWordWrap(true);
    addScaledSpacing(rows(), QFontMetrics(programFontAtFullSize()).height() / 2);
    rows()->addWidget(note);
}

void TabsSection::show(const TabOptions& options)
{
    (options.newSessionsInNewWindow ? m_sessionsInWindow : m_sessionsInTab)->setChecked(true);
    (options.childSessionsInNewWindow ? m_childrenInWindow : m_childrenInTab)->setChecked(true);
    m_nextToActive->setChecked(options.openNextToActiveTab);
    m_lastClosesWindow->setChecked(options.closingLastTabClosesWindow);
    m_warnTabs->setChecked(options.warnWhenClosingMultipleTabs);
    m_warnWindows->setChecked(options.warnWhenClosingMultipleWindows);
    m_hideSingle->setChecked(options.hideTabBarIfSingleTab);
}

void TabsSection::load()
{
    show(m_windows.tabOptions());
}

void TabsSection::apply()
{
    TabOptions options;
    options.newSessionsInNewWindow = m_sessionsInWindow->isChecked();
    options.childSessionsInNewWindow = m_childrenInWindow->isChecked();
    options.openNextToActiveTab = m_nextToActive->isChecked();
    options.closingLastTabClosesWindow = m_lastClosesWindow->isChecked();
    options.warnWhenClosingMultipleTabs = m_warnTabs->isChecked();
    options.warnWhenClosingMultipleWindows = m_warnWindows->isChecked();
    options.hideTabBarIfSingleTab = m_hideSingle->isChecked();
    m_windows.setTabOptions(options);
}

void TabsSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
