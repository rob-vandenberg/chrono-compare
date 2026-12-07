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


#include "settings/section_startup.h"

#include "frame/window_manager.h"
#include "sessions/startup_options.h"
#include "sessions/workspace_store.h"
#include "settings/settings_section_registry.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_startup.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<StartupSection> registrar(QStringLiteral("startup"),
                                                         QT_TRANSLATE_NOOP("SettingsSections", "Startup"), 200);

} // namespace

StartupSection::StartupSection(const SettingsContext& context)
    : m_context(context)
    , m_loadWorkspace(new QComboBox)
    , m_saveWorkspace(new QComboBox)
    , m_quickCompare(new QCheckBox(tr("When starting with file comparison, show quick compare dialog")))
    , m_binary(new QRadioButton(tr("Binary quick compare")))
    , m_byRules(new QRadioButton(tr("Rules-based quick compare")))
    , m_openView(new QCheckBox(tr("Open view automatically if files are different")))
{
    addHeading(tr("Startup"));
    auto* workspaces = new QGridLayout;
    auto* loadLabel = new QLabel(tr("&Load workspace:"));
    loadLabel->setBuddy(m_loadWorkspace);
    auto* saveLabel = new QLabel(tr("On exit, sa&ve workspace as:"));
    saveLabel->setBuddy(m_saveWorkspace);
    workspaces->addWidget(loadLabel, 0, 0);
    workspaces->addWidget(saveLabel, 0, 1);
    workspaces->addWidget(m_loadWorkspace, 1, 0);
    workspaces->addWidget(m_saveWorkspace, 1, 1);
    workspaces->setColumnStretch(0, 1);
    workspaces->setColumnStretch(1, 1);
    rows()->addLayout(workspaces);
    for (QComboBox* box : {m_loadWorkspace, m_saveWorkspace}) {
        box->setEditable(true);
        box->addItem(QString());
        box->addItems(context.workspaces.names());
    }
    rows()->addWidget(m_quickCompare);
    addIndented(m_binary);
    addIndented(m_byRules);
    addIndented(m_openView);
    for (QWidget* widget : {static_cast<QWidget*>(m_binary), static_cast<QWidget*>(m_byRules),
                            static_cast<QWidget*>(m_openView)}) {
        connect(m_quickCompare, &QCheckBox::toggled, widget, &QWidget::setEnabled);
    }
}

void StartupSection::show(const StartupOptions& options)
{
    m_loadWorkspace->setCurrentText(options.loadWorkspace);
    m_saveWorkspace->setCurrentText(options.saveWorkspaceOnExit);
    // Both ways, so that what depends on it is right the first time too.
    m_quickCompare->setChecked(!options.showQuickCompare);
    m_quickCompare->setChecked(options.showQuickCompare);
    (options.quickCompareByRules ? m_byRules : m_binary)->setChecked(true);
    m_openView->setChecked(options.openViewIfDifferent);
}

void StartupSection::load()
{
    show(StartupOptions::load(m_context.windows.settings()));
}

void StartupSection::apply()
{
    StartupOptions options;
    options.loadWorkspace = m_loadWorkspace->currentText().trimmed();
    options.saveWorkspaceOnExit = m_saveWorkspace->currentText().trimmed();
    options.showQuickCompare = m_quickCompare->isChecked();
    options.quickCompareByRules = m_byRules->isChecked();
    options.openViewIfDifferent = m_openView->isChecked();
    options.save(m_context.windows.settings());
}

void StartupSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
